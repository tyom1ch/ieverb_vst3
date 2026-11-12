#pragma once
#include "DelayLine.h"

namespace irx
{
// Two-grain delay-line pitch shifter with Hann crossfades (sin^2 windows sum
// to one). Used inside shimmer feedback loops, so it must be artefact-tolerant
// rather than transparent; the caller band-limits its output.
class PitchShifter
{
public:
    void prepare (float sr, float maxWindowMs = 120.0f)
    {
        sampleRate = sr;
        line.prepare (static_cast<int> (maxWindowMs * 0.001f * sr) + 16);
        reset();
    }
    void reset() noexcept { line.clear(); phase = 0.0f; }

    float process (float x, float semitones, float windowMs, Interp interp) noexcept
    {
        line.push (x);
        const float window = std::clamp (windowMs, 10.0f, 110.0f) * 0.001f * sampleRate;
        const float ratio = std::exp2 (semitones / 12.0f);
        phase += (1.0f - ratio) / window;
        phase -= std::floor (phase);
        const float p2 = phase + 0.5f - std::floor (phase + 0.5f);
        const float w1 = std::sin (pi * phase), w2 = std::sin (pi * p2);
        return w1 * w1 * line.read (2.0f + phase * window, interp) + w2 * w2 * line.read (2.0f + p2 * window, interp);
    }

private:
    float sampleRate = 48000.0f, phase = 0.0f;
    DelayLine line;
};
}
