#pragma once
#include "DelayLine.h"
#include "Filters.h"

namespace irx
{
// Stereo tapped-delay early reflections. Tap times scale with size; taps
// beyond the density fade out smoothly. Each channel has its own pattern and
// a little crossfeed from the opposite side for a natural image.
class EarlyReflections
{
public:
    static constexpr int maxTaps = 24;

    void prepare (float sr, float minMs, float maxMs, int taps, float maxScale, uint32_t seed)
    {
        sampleRate = sr;
        count = std::min (taps, maxTaps);
        const int maxLen = static_cast<int> (maxMs * maxScale * 0.001f * sr) + 16;
        lineL.prepare (maxLen); lineR.prepare (maxLen);
        Random rng; rng.seed (seed * 1103515245u + 12345u);
        float energy = 0.0f;
        for (int ch = 0; ch < 2; ++ch)
            for (int k = 0; k < count; ++k) {
                const float t = (static_cast<float> (k) + 0.5f + 0.4f * rng.bipolar()) / static_cast<float> (count);
                auto& tap = taps2[static_cast<size_t> (ch)][static_cast<size_t> (k)];
                tap.ms = minMs + (maxMs - minMs) * std::pow (std::clamp (t, 0.0f, 1.0f), 1.4f);
                tap.gain = std::pow (1.0f - 0.85f * t, 1.6f) * (0.55f + 0.45f * rng.uniform()) * ((rng.next() & 1) ? 1.0f : -1.0f);
                tap.cross = 0.15f + 0.35f * rng.uniform();
                energy += tap.gain * tap.gain;
            }
        norm = 1.0f / std::sqrt (std::max (1.0e-3f, energy * 0.5f));
        tone.prepare (sr, 3.0f);
        reset();
    }

    void reset() noexcept { lineL.clear(); lineR.clear(); lpL.reset(); lpR.reset(); }

    void setBlock (float density, float dampHz) noexcept
    {
        active = std::clamp (density, 0.05f, 1.0f) * static_cast<float> (count);
        lpL.setCutoff (dampHz * 1.4f, sampleRate);
        lpR.setCutoff (dampHz * 1.4f, sampleRate);
    }

    void process (float inL, float inR, float& outL, float& outR, float scale, Interp interp) noexcept
    {
        lineL.push (inL);
        lineR.push (inR);
        float l = 0.0f, r = 0.0f;
        const float msToSamples = scale * 0.001f * sampleRate;
        for (int k = 0; k < count; ++k) {
            const float fade = std::clamp (active - static_cast<float> (k), 0.0f, 1.0f);
            if (fade <= 0.0f) break;
            const auto& a = taps2[0][static_cast<size_t> (k)];
            const auto& b = taps2[1][static_cast<size_t> (k)];
            const float da = std::max (2.0f, a.ms * msToSamples), db = std::max (2.0f, b.ms * msToSamples);
            l += fade * a.gain * (lineL.read (da, interp) + a.cross * lineR.read (da, interp));
            r += fade * b.gain * (lineR.read (db, interp) + b.cross * lineL.read (db, interp));
        }
        outL = lpL.process (l * norm);
        outR = lpR.process (r * norm);
    }

private:
    struct Tap { float ms = 10.0f, gain = 0.0f, cross = 0.2f; };
    float sampleRate = 48000.0f, active = 1.0f, norm = 1.0f;
    int count = 0;
    DelayLine lineL, lineR;
    std::array<std::array<Tap, maxTaps>, 2> taps2 {};
    OnePoleLP lpL, lpR;
    DCBlocker tone;
};
}
