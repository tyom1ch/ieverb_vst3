#pragma once
#include "DelayLine.h"
#include "Filters.h"
#include "Modulation.h"

namespace irx
{
// Fast in-place Walsh-Hadamard transform, normalised (orthogonal => lossless).
inline void hadamard (float* v, int n) noexcept
{
    for (int h = 1; h < n; h <<= 1)
        for (int i = 0; i < n; i += h << 1)
            for (int j = i; j < i + h; ++j) {
                const float a = v[j], b = v[j + h];
                v[j] = a + b; v[j + h] = a - b;
            }
    const float norm = 1.0f / std::sqrt (static_cast<float> (n));
    for (int i = 0; i < n; ++i) v[i] *= norm;
}

// Feedback delay network with modulated, interpolated lines, per-line RT60
// gains, low-pass damping in the loop, freeze (lossless loop) and optional
// rotation of the mixing matrix (still orthogonal, used by Experimental).
class FDN
{
public:
    static constexpr int maxLines = 16;

    struct Config
    {
        int lines = 8;            // 8 or 16
        float minMs = 30.0f, maxMs = 100.0f;
        float modMaxMs = 1.5f;    // modulation depth at 100%
        float maxSizeScale = 2.0f;
        bool safety = false;      // soft limiter + DC blocker inside the loop
    };

    struct BlockParams
    {
        float rt60 = 2.0f;        // seconds
        float sizeScale = 1.0f;   // multiplies all delay lengths
        float dampHz = 8000.0f;
        float modDepth = 0.3f;    // 0..1
        float modRate = 0.5f;     // Hz
        LfoShape shape = LfoShape::sine;
        float freeze = 0.0f;      // 0..1 target
        float rotation = 0.0f;    // radians per sample of matrix rotation (0 = fixed)
        Interp interp = Interp::cubic;
    };

    void prepare (float sr, const Config& c, uint32_t seed)
    {
        sampleRate = sr;
        cfg = c;
        n = c.lines >= 16 ? 16 : 8;
        Random rng; rng.seed (seed * 2654435761u + 17u);
        for (int i = 0; i < n; ++i) {
            // Geometric spacing between min and max with jitter: avoids common factors.
            const float t = n > 1 ? static_cast<float> (i) / static_cast<float> (n - 1) : 0.0f;
            const float ms = c.minMs * std::pow (c.maxMs / c.minMs, t) * (1.0f + 0.07f * rng.bipolar());
            baseSamples[static_cast<size_t> (i)] = ms * 0.001f * sr;
            const int maxLen = static_cast<int> (ms * 0.001f * sr * c.maxSizeScale + c.modMaxMs * 0.001f * sr * 2.0f) + 16;
            lines[static_cast<size_t> (i)].prepare (maxLen);
            inSign[static_cast<size_t> (i)] = (rng.next() & 1) ? 1.0f : -1.0f;
            outL[static_cast<size_t> (i)] = (i % 2 == 0 ? 1.0f : 0.35f) * ((rng.next() & 1) ? 1.0f : -1.0f);
            outR[static_cast<size_t> (i)] = (i % 2 == 1 ? 1.0f : 0.35f) * ((rng.next() & 1) ? 1.0f : -1.0f);
            dc[static_cast<size_t> (i)].prepare (sr, 3.0f);
        }
        reseed (seed);
        freezeSmooth.prepare (sr, 0.08f);
        reset();
    }

    void reseed (uint32_t seed) noexcept
    {
        Random rng; rng.seed (seed * 747796405u + 2891336453u);
        for (int i = 0; i < n; ++i) {
            lfo[static_cast<size_t> (i)].seed (rng.next());
            lfo[static_cast<size_t> (i)].setPhase (rng.uniform());
            rateJitter[static_cast<size_t> (i)] = 0.6f + 0.8f * rng.uniform();
            depthJitter[static_cast<size_t> (i)] = 0.5f + 0.5f * rng.uniform();
        }
    }

    void reset() noexcept
    {
        for (int i = 0; i < n; ++i) {
            lines[static_cast<size_t> (i)].clear();
            damp[static_cast<size_t> (i)].reset();
            dc[static_cast<size_t> (i)].reset();
            gain[static_cast<size_t> (i)].reset (0.0f);
            delay[static_cast<size_t> (i)].reset (baseSamples[static_cast<size_t> (i)] * sizeTarget);
        }
        freezeSmooth.reset (0.0f);
        angle = 0.0f;
        primed = false;
    }

    // Call once per block before processing `blockSize` samples.
    void setBlock (const BlockParams& p, int blockSize) noexcept
    {
        params = p;
        sizeTarget = std::clamp (p.sizeScale, 0.05f, cfg.maxSizeScale);
        const float rt60 = std::max (0.05f, p.rt60);
        const float depthSamples = std::clamp (p.modDepth, 0.0f, 1.0f) * cfg.modMaxMs * 0.001f * sampleRate;
        for (int i = 0; i < n; ++i) {
            const auto s = static_cast<size_t> (i);
            const float len = baseSamples[s] * sizeTarget;
            delay[s].setTarget (len, primed ? blockSize : 0);
            const float g = std::pow (10.0f, -3.0f * len / (rt60 * sampleRate));
            gain[s].setTarget (g, primed ? blockSize : 0);
            damp[s].setCutoff (p.dampHz * (1.0f + 0.15f * static_cast<float> (i % 3)), sampleRate);
            lfo[s].setRate (p.modRate * rateJitter[s], sampleRate);
            modDepth[s] = depthSamples * depthJitter[s];
        }
        primed = true;
    }

    // inL/inR: injection into the loop. inject: extra mono feed (e.g. shimmer).
    void process (float inL, float inR, float& yL, float& yR) noexcept
    {
        const float fr = freezeSmooth.process (params.freeze);
        const float inGain = 1.0f - fr;
        std::array<float, maxLines> v {};
        float sumL = 0.0f, sumR = 0.0f;
        for (int i = 0; i < n; ++i) {
            const auto s = static_cast<size_t> (i);
            const float mod = modDepth[s] > 0.0f ? modDepth[s] * (0.5f + 0.5f * lfo[s].next (params.shape)) : 0.0f;
            float y = lines[s].read (delay[s].next() + mod + 2.0f, params.interp);
            const float damped = damp[s].process (y);
            y = damped + fr * (y - damped);                    // freeze: no damping
            const float g = gain[s].next();
            y *= g + fr * (1.0f - g);                            // freeze: unity loop gain
            v[s] = y;
            sumL += y * outL[s];
            sumR += y * outR[s];
        }
        if (params.rotation != 0.0f) rotate (v.data());
        hadamard (v.data(), n);
        for (int i = 0; i < n; ++i) {
            const auto s = static_cast<size_t> (i);
            float w = v[s] + inGain * inSign[s] * ((i & 1) ? inR : inL);
            if (cfg.safety) { w = dc[s].process (softLimit (w)); }
            lines[s].push (w);
        }
        const float norm = 1.0f / std::sqrt (static_cast<float> (n) * 0.5f);
        yL = sumL * norm;
        yR = sumR * norm;
    }

    int lineCount() const noexcept { return n; }

private:
    // Pairwise Givens rotation by a slowly advancing angle: keeps the matrix orthogonal.
    void rotate (float* v) noexcept
    {
        angle += params.rotation;
        if (angle > twoPi) angle -= twoPi;
        const float c = std::cos (angle), s = std::sin (angle);
        for (int i = 0; i + 1 < n; i += 2) {
            const float a = v[i], b = v[i + 1];
            v[i] = c * a - s * b;
            v[i + 1] = s * a + c * b;
        }
    }

    float sampleRate = 48000.0f;
    Config cfg;
    BlockParams params;
    int n = 8;
    bool primed = false;
    float sizeTarget = 1.0f, angle = 0.0f;
    std::array<DelayLine, maxLines> lines;
    std::array<OnePoleLP, maxLines> damp;
    std::array<DCBlocker, maxLines> dc;
    std::array<Lfo, maxLines> lfo;
    std::array<Ramp, maxLines> gain, delay;
    std::array<float, maxLines> baseSamples {}, inSign {}, outL {}, outR {}, rateJitter {}, depthJitter {}, modDepth {};
    Smoother freezeSmooth;
};
}
