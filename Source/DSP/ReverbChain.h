#pragma once
// Complete processing chain shared by the plugin and the native tests:
//   input gate (Stop / spillover bypass / freeze) -> pre-delay -> low/high cut
//   -> algorithm engine (crossfaded between two instance slots on algorithm,
//      quality or topology changes) -> optional reverse -> width -> output
//   -> equal-power dry/wet -> bypass (cut or spillover)
// No allocation after prepare(); all continuous parameters are smoothed.
#include "ReverbEngine.h"
#include "Filters.h"
#include "ReverseChunker.h"
#include <atomic>

namespace irx
{
struct ChainSettings
{
    Algorithm algorithm = Algorithm::hall;
    ReverbParams engine;
    float predelayMs = 30.0f;
    float width = 1.2f;            // 0..2
    float mix = 0.5f;              // 0..1
    float lowCutHz = 20.0f, highCutHz = 20000.0f;
    float outputDb = 0.0f;
    bool reverse = false;
    bool bypass = false;
    bool spillover = true;         // tail preservation on bypass
    bool stop = false;             // browser "Stop": no new input into the tail
    float freezeFadeSeconds = 0.25f;
};

// Single-producer/single-consumer float FIFO (audio thread -> GUI).
class EnergyFifo
{
public:
    static constexpr int capacity = 2048;
    void push (float v) noexcept
    {
        const int w = write.load (std::memory_order_relaxed);
        const int next = (w + 1) % capacity;
        if (next == read.load (std::memory_order_acquire)) return; // full: drop
        data[static_cast<size_t> (w)] = v;
        write.store (next, std::memory_order_release);
    }
    bool pop (float& v) noexcept
    {
        const int r = read.load (std::memory_order_relaxed);
        if (r == write.load (std::memory_order_acquire)) return false;
        v = data[static_cast<size_t> (r)];
        read.store ((r + 1) % capacity, std::memory_order_release);
        return true;
    }
private:
    std::array<float, capacity> data {};
    std::atomic<int> write { 0 }, read { 0 };
};

class ReverbChain
{
public:
    static constexpr int blockSize = 256;      // internal processing block
    static constexpr float crossfadeSeconds = 0.6f;
    static constexpr int energyHop = 256;      // samples per visualiser value

    ReverbChain()
    {
        for (int s = 0; s < 2; ++s)
            for (int a = 0; a < numAlgorithms; ++a)
                engines[static_cast<size_t> (s)][static_cast<size_t> (a)] = createEngine (static_cast<Algorithm> (a));
    }

    void prepare (double newSampleRate, int maxHostBlock)
    {
        sampleRate = static_cast<float> (newSampleRate);
        for (auto& bank : engines)
            for (auto& e : bank) e->prepare (sampleRate, blockSize);
        predelayL.prepare (static_cast<int> (0.52f * sampleRate) + 8);
        predelayR.prepare (static_cast<int> (0.52f * sampleRate) + 8);
        reverser.prepare (sampleRate, 1000.0f);
        (void) maxHostBlock;
        prepared = true;
        reset();
    }

    void reset()
    {
        for (auto& bank : engines)
            for (auto& e : bank) { e->configure (settings.engine); e->reset(); }
        predelayL.clear(); predelayR.clear(); reverser.reset();
        lowL.reset(); lowR.reset(); highL.reset(); highR.reset();
        slot = 0;
        current = engines[0][static_cast<size_t> (settings.algorithm)].get();
        previous = nullptr;
        currentAlgorithm = settings.algorithm;
        currentQuality = settings.engine.quality;
        fadePos = fadeLen = 0;
        const float mixAngle = settings.mix * 0.5f * pi;
        dryGain.reset (std::cos (mixAngle)); wetGain.reset (std::sin (mixAngle));
        widthRamp.reset (settings.width); outRamp.reset (dbToGain (settings.outputDb));
        predelayRamp.reset (settings.predelayMs * 0.001f * sampleRate);
        inputGate.reset (settings.stop || settings.bypass ? 0.0f : 1.0f);
        bypassRamp.reset (settings.bypass ? 1.0f : 0.0f);
        reverseRamp.reset (settings.reverse ? 1.0f : 0.0f);
        freezeValue = settings.engine.freeze;
        lowCut = settings.lowCutHz; highCut = settings.highCutHz;
        energyAccum = 0.0f; energyCount = 0;
        engineIdle = false;
    }

    void setSettings (const ChainSettings& s) noexcept { settings = s; }
    const ChainSettings& getSettings() const noexcept { return settings; }

    void requestReseed (uint32_t seed) noexcept { pendingSeed.store (seed != 0 ? seed : 1u); } // any thread

    // In-place stereo processing; numChannels 1 or 2.
    void process (float* const* channels, int numChannels, int numSamples, bool hostBypass = false) noexcept
    {
        if (! prepared) return;
        float* left = channels[0];
        float* right = numChannels > 1 ? channels[1] : channels[0];
        for (int offset = 0; offset < numSamples; offset += blockSize) {
            const int n = std::min (blockSize, numSamples - offset);
            processBlock (left + offset, right + offset, numChannels, n, hostBypass);
        }
    }

    // Diagnostics / GUI
    EnergyFifo energy;
    std::atomic<int> nanResets { 0 }, transitions { 0 };
    std::atomic<int> activeAlgorithm { 1 };
    std::atomic<bool> transitioning { false };
    float getSampleRate() const noexcept { return sampleRate; }

private:
    void startTransitionIfNeeded()
    {
        const bool algorithmChanged = settings.algorithm != currentAlgorithm;
        const bool qualityChanged = settings.engine.quality != currentQuality;
        const bool topology = current->needsResetFor (settings.engine);
        if (! (algorithmChanged || qualityChanged || topology) || previous != nullptr) return;
        slot = 1 - slot;
        auto* next = engines[static_cast<size_t> (slot)][static_cast<size_t> (settings.algorithm)].get();
        next->configure (settings.engine);
        next->reset();
        previous = current;
        current = next;
        currentAlgorithm = settings.algorithm;
        currentQuality = settings.engine.quality;
        fadeLen = std::max (1, static_cast<int> (crossfadeSeconds * sampleRate));
        fadePos = 0;
        // The outgoing engine keeps ringing; its input is faded rather than cut (a hard
        // input cut would be convolved into clicks by the early reflections).
        previousInput.reset (1.0f);
        previousInput.setTarget (0.0f, static_cast<int> (0.12f * sampleRate));
        transitions.fetch_add (1, std::memory_order_relaxed);
    }

    void processBlock (float* left, float* right, int numChannels, int n, bool hostBypass) noexcept
    {
        if (const uint32_t seed = pendingSeed.exchange (0); seed != 0)
            for (auto& s : engines) for (auto& e : s) e->reseed (seed);
        startTransitionIfNeeded();
        activeAlgorithm.store (static_cast<int> (currentAlgorithm), std::memory_order_relaxed);
        transitioning.store (previous != nullptr, std::memory_order_relaxed);

        const bool bypassed = hostBypass || settings.bypass;
        const float mixAngle = std::clamp (settings.mix, 0.0f, 1.0f) * 0.5f * pi;
        dryGain.setTarget (std::cos (mixAngle), n);
        wetGain.setTarget (std::sin (mixAngle), n);
        widthRamp.setTarget (std::clamp (settings.width, 0.0f, 2.0f), n);
        outRamp.setTarget (dbToGain (settings.outputDb), n);
        predelayRamp.setTarget (std::clamp (settings.predelayMs, 0.0f, 500.0f) * 0.001f * sampleRate, n);
        const float gateTarget = (settings.stop || bypassed) ? 0.0f : 1.0f;
        inputGate.setTarget (gateTarget, std::max (n, static_cast<int> (0.03f * sampleRate)) );
        bypassRamp.setTarget (bypassed ? 1.0f : 0.0f, std::max (n, static_cast<int> (0.03f * sampleRate)));
        reverseRamp.setTarget (settings.reverse ? 1.0f : 0.0f, std::max (n, static_cast<int> (0.05f * sampleRate)));

        // Freeze: block-rate approach to the target with the chosen fade time.
        const float freezeTarget = settings.engine.freeze > 0.5f ? 1.0f : 0.0f;
        const float freezeStep = static_cast<float> (n) / (std::max (0.01f, settings.freezeFadeSeconds) * sampleRate);
        freezeValue += std::clamp (freezeTarget - freezeValue, -freezeStep, freezeStep);
        ReverbParams params = settings.engine;
        params.freeze = freezeValue;

        // Filters: per-block cutoff glide (1/8 of the way) to avoid zipper noise.
        lowCut += 0.125f * (std::clamp (settings.lowCutHz, 10.0f, 2000.0f) - lowCut);
        highCut += 0.125f * (std::clamp (settings.highCutHz, 500.0f, 22000.0f) - highCut);
        lowL.setCutoff (lowCut, sampleRate); lowR.setCutoff (lowCut, sampleRate);
        highL.setCutoff (std::min (highCut, 0.45f * sampleRate), sampleRate);
        highR.setCutoff (std::min (highCut, 0.45f * sampleRate), sampleRate);

        // Cut-mode bypass: once fully bypassed, stop computing and clear the tail.
        const bool idle = bypassed && ! settings.spillover && bypassRamp.current >= 1.0f && bypassRamp.remaining == 0;
        if (idle) {
            if (! engineIdle) { for (auto& s : engines) for (auto& e : s) e->reset(); predelayL.clear(); predelayR.clear(); reverser.reset(); engineIdle = true; }
            for (int i = 0; i < n; ++i) { dryGain.next(); wetGain.next(); widthRamp.next(); outRamp.next(); predelayRamp.next(); inputGate.next(); bypassRamp.next(); reverseRamp.next(); }
            energy.push (0.0f);
            return; // dry passes untouched
        }
        engineIdle = false;

        // Engine input: gated, pre-delayed, filtered.
        const float freezeIn = 1.0f - freezeValue;
        for (int i = 0; i < n; ++i) {
            const float gate = inputGate.next() * freezeIn;
            const float xl = left[i] * gate;
            const float xr = (numChannels > 1 ? right[i] : left[i]) * gate;
            predelayL.push (xl); predelayR.push (xr);
            const float d = predelayRamp.next();
            float pl = d < 2.0f ? xl : predelayL.read (d, Interp::cubic);
            float pr = d < 2.0f ? xr : predelayR.read (d, Interp::cubic);
            pl = highL.lowpass (lowL.highpass (pl));
            pr = highR.lowpass (lowR.highpass (pr));
            inL[static_cast<size_t> (i)] = pl; inR[static_cast<size_t> (i)] = pr;
        }

        current->process (inL.data(), inR.data(), wetL.data(), wetR.data(), n, params);
        if (previous != nullptr) {
            for (int i = 0; i < n; ++i) {
                const float g = previousInput.next();
                oldInL[static_cast<size_t> (i)] = g * inL[static_cast<size_t> (i)];
                oldInR[static_cast<size_t> (i)] = g * inR[static_cast<size_t> (i)];
            }
            previous->process (oldInL.data(), oldInR.data(), oldL.data(), oldR.data(), n, params);
            for (int i = 0; i < n; ++i) {
                const float t = std::min (1.0f, static_cast<float> (fadePos++) / static_cast<float> (fadeLen));
                const float gi = std::sin (0.5f * pi * t), go = std::cos (0.5f * pi * t);
                wetL[static_cast<size_t> (i)] = gi * wetL[static_cast<size_t> (i)] + go * oldL[static_cast<size_t> (i)];
                wetR[static_cast<size_t> (i)] = gi * wetR[static_cast<size_t> (i)] + go * oldR[static_cast<size_t> (i)];
            }
            if (fadePos >= fadeLen) previous = nullptr;
        }

        // Guard: any non-finite or runaway output resets the engines (never reaches the host).
        bool ok = true;
        for (int i = 0; i < n && ok; ++i) ok = isFiniteSample (wetL[static_cast<size_t> (i)]) && isFiniteSample (wetR[static_cast<size_t> (i)]);
        if (! ok) {
            for (auto& s : engines) for (auto& e : s) e->reset();
            previous = nullptr;
            std::fill (wetL.begin(), wetL.begin() + n, 0.0f);
            std::fill (wetR.begin(), wetR.begin() + n, 0.0f);
            nanResets.fetch_add (1, std::memory_order_relaxed);
        }

        for (int i = 0; i < n; ++i) {
            float wl = wetL[static_cast<size_t> (i)], wr = wetR[static_cast<size_t> (i)];
            const float rev = reverseRamp.next();
            if (rev > 0.0f || settings.reverse) {
                float rl = wl, rr = wr;
                reverser.process (rl, rr, 120.0f + 300.0f * std::clamp (settings.engine.size, 0.0f, 2.0f), Interp::cubic);
                wl += rev * (rl - wl); wr += rev * (rr - wr);
            }
            const float w = widthRamp.next();
            const float mid = 0.5f * (wl + wr), side = 0.5f * (wl - wr) * w;
            const float og = outRamp.next();
            wl = (mid + side) * og; wr = (mid - side) * og;

            const float a = std::max (std::abs (wl), std::abs (wr));
            energyAccum = std::max (energyAccum, a);
            if (++energyCount >= energyHop) { energy.push (energyAccum); energyAccum = 0.0f; energyCount = 0; }

            const float dl = left[i], dr = numChannels > 1 ? right[i] : left[i];
            const float dg = dryGain.next(), wg = wetGain.next(), b = bypassRamp.next();
            const float spill = settings.spillover ? 1.0f : 0.0f;
            const float normalL = dg * dl + wg * wl, normalR = dg * dr + wg * wr;
            const float bypL = dl + spill * wg * wl, bypR = dr + spill * wg * wr;
            const float ol = normalL + b * (bypL - normalL), orr = normalR + b * (bypR - normalR);
            if (numChannels > 1) { left[i] = ol; right[i] = orr; }
            else left[i] = 0.5f * (ol + orr);
        }
    }

    float sampleRate = 48000.0f;
    bool prepared = false, engineIdle = false;
    ChainSettings settings;
    std::array<std::array<std::unique_ptr<ReverbEngine>, numAlgorithms>, 2> engines;
    ReverbEngine* current = nullptr;
    ReverbEngine* previous = nullptr;
    Algorithm currentAlgorithm = Algorithm::hall;
    Quality currentQuality = Quality::high;
    int slot = 0, fadePos = 0, fadeLen = 1;
    std::atomic<uint32_t> pendingSeed { 0 };
    DelayLine predelayL, predelayR;
    SVF lowL, lowR, highL, highR;
    ReverseChunker reverser;
    Ramp dryGain, wetGain, widthRamp, outRamp, predelayRamp, inputGate, bypassRamp, reverseRamp, previousInput;
    float freezeValue = 0.0f, lowCut = 20.0f, highCut = 20000.0f;
    float energyAccum = 0.0f;
    int energyCount = 0;
    std::array<float, blockSize> inL {}, inR {}, wetL {}, wetR {}, oldL {}, oldR {}, oldInL {}, oldInR {};
};
}
