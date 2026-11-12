#pragma once
#include "DelayLine.h"

namespace irx
{
// Plays the signal back in reversed chunks. Two heads offset by half a chunk,
// each reading backwards (delay 0 -> 2*L over a chunk) under sin^2 windows
// that sum to one, so there are no clicks at chunk boundaries.
class ReverseChunker
{
public:
    void prepare (float sr, float maxChunkMs)
    {
        sampleRate = sr;
        const int maxLen = static_cast<int> (2.0f * maxChunkMs * 0.001f * sr) + 16;
        l.prepare (maxLen); r.prepare (maxLen);
        maxChunk = maxChunkMs;
        reset();
    }
    void reset() noexcept { l.clear(); r.clear(); phase = 0.0f; len1 = len2 = 0.0f; }

    void process (float& xl, float& xr, float chunkMs, Interp interp) noexcept
    {
        l.push (xl); r.push (xr);
        const float len = std::clamp (chunkMs, 20.0f, maxChunk) * 0.001f * sampleRate;
        const float prev = phase;
        phase += 1.0f / len;
        if (phase >= 1.0f) phase -= 1.0f;
        const float p2 = phase + 0.5f >= 1.0f ? phase - 0.5f : phase + 0.5f;
        // Each head adopts a new chunk length only when its window is silent,
        // so automating the length never makes a read position jump.
        if (phase < prev || len1 <= 0.0f) len1 = len;
        if ((prev < 0.5f && phase >= 0.5f) || (phase < prev && phase >= 0.5f) || len2 <= 0.0f) len2 = len;
        const float w1 = std::sin (pi * phase), w2 = std::sin (pi * p2);
        const float d1 = 2.0f + 2.0f * phase * len1, d2 = 2.0f + 2.0f * p2 * len2;
        xl = w1 * w1 * l.read (d1, interp) + w2 * w2 * l.read (d2, interp);
        xr = w1 * w1 * r.read (d1, interp) + w2 * w2 * r.read (d2, interp);
    }

private:
    float sampleRate = 48000.0f, phase = 0.0f, maxChunk = 1000.0f, len1 = 0.0f, len2 = 0.0f;
    DelayLine l, r;
};
}
