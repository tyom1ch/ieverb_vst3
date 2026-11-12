#pragma once
#include "Common.h"

namespace irx
{
enum class LfoShape { sine = 0, triangle = 1, random = 2 };

// Bipolar LFO (-1..1). Random shape = smoothly interpolated random targets.
class Lfo
{
public:
    void setRate (float hz, float sampleRate) noexcept { increment = std::max (0.0f, hz) / sampleRate; }
    void setPhase (float p) noexcept { phase = p - std::floor (p); }
    void seed (uint32_t s) noexcept { rng.seed (s); from = rng.bipolar(); to = rng.bipolar(); }

    float next (LfoShape shape) noexcept
    {
        phase += increment;
        if (phase >= 1.0f) { phase -= 1.0f; from = to; to = rng.bipolar(); }
        switch (shape) {
            case LfoShape::sine:     return fastSin01 (phase);
            case LfoShape::triangle: return phase < 0.5f ? 4.0f * phase - 1.0f : 3.0f - 4.0f * phase;
            case LfoShape::random: {
                const float t = phase * phase * (3.0f - 2.0f * phase); // smoothstep
                return from + (to - from) * t;
            }
        }
        return 0.0f;
    }

private:
    float phase = 0.0f, increment = 0.0f, from = 0.0f, to = 0.0f;
    Random rng;
};
}
