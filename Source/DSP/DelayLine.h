#pragma once
#include "Common.h"

namespace irx
{
enum class Interp { linear = 0, cubic = 1 };

// Power-of-two circular delay line. Read before push: read(d) returns the
// sample pushed d samples ago (d >= 1 for integer, >= 2 for cubic reads).
class DelayLine
{
public:
    void prepare (int maxDelaySamples)
    {
        size_t size = 16;
        while (size < static_cast<size_t> (maxDelaySamples) + 8) size <<= 1;
        buffer.assign (size, 0.0f);
        mask = size - 1;
        write = 0;
        maxDelay = static_cast<float> (size - 4);
    }
    void clear() noexcept { std::fill (buffer.begin(), buffer.end(), 0.0f); write = 0; }
    float getMaxDelay() const noexcept { return maxDelay; }

    void push (float x) noexcept { buffer[write] = x; write = (write + 1) & mask; }

    float readInt (int d) const noexcept { return buffer[(write - static_cast<size_t> (d)) & mask]; }

    float read (float d, Interp mode) const noexcept
    {
        d = std::clamp (d, 2.0f, maxDelay);
        const int i = static_cast<int> (d);
        const float f = d - static_cast<float> (i);
        const float x1 = readInt (i), x2 = readInt (i + 1);
        if (mode == Interp::linear) return x1 + f * (x2 - x1);
        const float x0 = readInt (i - 1), x3 = readInt (i + 2);
        // Catmull-Rom / Hermite
        const float c1 = 0.5f * (x2 - x0);
        const float c2 = x0 - 2.5f * x1 + 2.0f * x2 - 0.5f * x3;
        const float c3 = 0.5f * (x3 - x0) + 1.5f * (x1 - x2);
        return ((c3 * f + c2) * f + c1) * f + x1;
    }

private:
    std::vector<float> buffer;
    size_t mask = 0, write = 0;
    float maxDelay = 0.0f;
};
}
