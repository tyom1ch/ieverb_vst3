#pragma once
#include "Common.h"

namespace irx
{
// One-pole low-pass, coefficient from cutoff.
struct OnePoleLP
{
    float a = 0.0f, z = 0.0f;
    void setCutoff (float hz, float sampleRate) noexcept
    {
        hz = std::clamp (hz, 10.0f, sampleRate * 0.49f);
        a = std::exp (-twoPi * hz / sampleRate);
    }
    float process (float x) noexcept { z = x + a * (z - x); return z; }
    void reset() noexcept { z = 0.0f; }
};

struct DCBlocker
{
    float r = 0.9995f, x1 = 0.0f, y1 = 0.0f;
    void prepare (float sampleRate, float hz = 5.0f) noexcept { r = std::exp (-twoPi * hz / sampleRate); }
    float process (float x) noexcept { const float y = x - x1 + r * y1; x1 = x; y1 = y; return y; }
    void reset() noexcept { x1 = y1 = 0.0f; }
};

// TPT state-variable filter (Simper). Smoothly modulatable; 12 dB/oct LP/HP.
struct SVF
{
    float g = 0.0f, k = 1.41421356f, a1 = 0.0f, a2 = 0.0f, a3 = 0.0f, ic1 = 0.0f, ic2 = 0.0f;
    void setCutoff (float hz, float sampleRate, float q = 0.7071f) noexcept
    {
        hz = std::clamp (hz, 5.0f, sampleRate * 0.49f);
        g = std::tan (pi * hz / sampleRate);
        k = 1.0f / q;
        a1 = 1.0f / (1.0f + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }
    void reset() noexcept { ic1 = ic2 = 0.0f; }
    // Returns low-pass; high-pass written to hp.
    float process (float x, float& hp) noexcept
    {
        const float v3 = x - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;
        hp = x - k * v1 - v2;
        return v2;
    }
    float lowpass (float x) noexcept { float hp; return process (x, hp); }
    float highpass (float x) noexcept { float hp; process (x, hp); return hp; }
};

// Two cascaded SVF low-passes (24 dB/oct, Butterworth-ish) for anti-aliasing.
struct LowPass4
{
    SVF a, b;
    void setCutoff (float hz, float sampleRate) noexcept { a.setCutoff (hz, sampleRate, 0.5412f); b.setCutoff (hz, sampleRate, 1.3066f); }
    void reset() noexcept { a.reset(); b.reset(); }
    float process (float x) noexcept { return b.lowpass (a.lowpass (x)); }
};
}
