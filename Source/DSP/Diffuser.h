#pragma once
#include "DelayLine.h"
#include "Modulation.h"

namespace irx
{
// Schroeder all-pass with an optionally modulated delay.
class Allpass
{
public:
    void prepare (int maxSamples) { line.prepare (maxSamples + 64); }
    void clear() noexcept { line.clear(); }
    float process (float x, float delaySamples, float g, Interp interp) noexcept
    {
        const float z = line.read (delaySamples, interp);
        const float w = x + g * z;
        line.push (w);
        return z - g * w;
    }
    DelayLine line;
};

// Series all-pass diffuser with fixed base delays (ms), scaled by size.
template <int MaxStages>
class DiffuserChain
{
public:
    void prepare (float sr, const float* delaysMs, int count, float maxScale)
    {
        sampleRate = sr;
        stages = std::min (count, MaxStages);
        for (int i = 0; i < stages; ++i) {
            baseMs[static_cast<size_t> (i)] = delaysMs[i];
            ap[static_cast<size_t> (i)].prepare (static_cast<int> (delaysMs[i] * maxScale * sr * 0.001f) + 8);
        }
    }
    void clear() noexcept { for (int i = 0; i < stages; ++i) ap[static_cast<size_t> (i)].clear(); }

    float process (float x, float scale, float g, int activeStages, Interp interp) noexcept
    {
        const int n = std::min (activeStages, stages);
        for (int i = 0; i < n; ++i) {
            const float d = std::max (2.0f, baseMs[static_cast<size_t> (i)] * scale * sampleRate * 0.001f);
            x = ap[static_cast<size_t> (i)].process (x, d, (i & 1) ? g * 0.85f : g, interp);
        }
        return x;
    }
    int getStages() const noexcept { return stages; }

private:
    std::array<Allpass, MaxStages> ap;
    std::array<float, MaxStages> baseMs {};
    int stages = 0;
    float sampleRate = 48000.0f;
};
}
