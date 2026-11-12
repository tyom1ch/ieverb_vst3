#pragma once
#include "PitchShifter.h"
#include "Filters.h"

namespace irx
{
// Pitch-shifted feedback path for shimmer: interval shifter with optional
// pitch feedback (cascading octaves), band-limited to hide grain artefacts.
class ShimmerLoop
{
public:
    void prepare (float sr)
    {
        sampleRate = sr;
        shifter.prepare (sr, 120.0f);
        hp.setCutoff (220.0f, sr);
        lp.setCutoff (7500.0f, sr);
        reset();
    }
    void reset() noexcept { shifter.reset(); hp.reset(); lp.reset(); feedbackState = 0.0f; }

    // x: mono signal from the reverb loop. Returns the shimmer feed (not yet scaled by amount).
    float process (float x, float semitones, float pitchFeedback, Interp interp) noexcept
    {
        const float in = x + std::clamp (pitchFeedback, 0.0f, 0.7f) * feedbackState;
        float y = shifter.process (in, semitones, 75.0f, interp);
        y = lp.lowpass (hp.highpass (y));
        feedbackState = softLimit (y);
        return y;
    }

private:
    float sampleRate = 48000.0f, feedbackState = 0.0f;
    PitchShifter shifter;
    SVF hp, lp;
};
}
