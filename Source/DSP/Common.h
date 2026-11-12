#pragma once
// Pure C++ DSP helpers (no JUCE) so the engines can be tested natively.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace irx
{
constexpr float pi = 3.14159265358979323846f;
constexpr float twoPi = 2.0f * pi;

inline float dbToGain (float db) noexcept { return std::pow (10.0f, db * 0.05f); }
inline float gainToDb (float g) noexcept { return 20.0f * std::log10 (std::max (g, 1.0e-9f)); }
inline bool isFiniteSample (float x) noexcept { return std::abs (x) < 1.0e6f; } // false for NaN/Inf/runaway

// Smooth saturation that is transparent below ~|1|; guards feedback loops.
inline float softLimit (float x) noexcept
{
    const float a = std::abs (x);
    if (a < 1.5f) return x;
    const float y = 1.5f + (a - 1.5f) / (1.0f + (a - 1.5f) * 0.5f); // asymptote 3.5
    return x < 0.0f ? -y : y;
}

// Parabolic sine approximation on phase 0..1 (max error ~0.1%).
inline float fastSin01 (float phase) noexcept
{
    const float x = phase * 2.0f - 1.0f;              // -1..1 maps to -pi..pi
    const float y = 4.0f * x * (1.0f - std::abs (x)); // parabola
    return -(0.225f * (y * std::abs (y) - y) + y);    // sin(pi*x) negated -> sin(2*pi*phase)
}

struct Random
{
    uint32_t state = 0x1234567u;
    void seed (uint32_t s) noexcept { state = s != 0 ? s : 0x1234567u; }
    uint32_t next() noexcept { state ^= state << 13; state ^= state >> 17; state ^= state << 5; return state; }
    float uniform() noexcept { return static_cast<float> (next() >> 8) * (1.0f / 16777216.0f); } // [0,1)
    float bipolar() noexcept { return uniform() * 2.0f - 1.0f; }
};

// Linear per-sample ramp toward a target set once per block.
struct Ramp
{
    float current = 0.0f, target = 0.0f, step = 0.0f;
    int remaining = 0;
    void reset (float v) noexcept { current = target = v; step = 0.0f; remaining = 0; }
    void setTarget (float v, int samples) noexcept
    {
        if (v == target && remaining > 0) return;   // already gliding there: keep the original pace
        target = v;
        if (samples <= 0 || v == current) { current = v; remaining = 0; step = 0.0f; return; }
        remaining = samples; step = (v - current) / static_cast<float> (samples);
    }
    float next() noexcept
    {
        if (remaining > 0) { current += step; if (--remaining == 0) current = target; }
        return current;
    }
};

// One-pole smoother (time constant in seconds).
struct Smoother
{
    float value = 0.0f, coeff = 0.0f;
    void prepare (double sampleRate, float seconds)
    {
        coeff = static_cast<float> (std::exp (-1.0 / (std::max (1.0e-4, static_cast<double> (seconds)) * sampleRate)));
    }
    void reset (float v) noexcept { value = v; }
    float process (float target) noexcept { value = target + coeff * (value - target); return value; }
};
}
