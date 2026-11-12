#pragma once
#include "Common.h"
#include "DelayLine.h"
#include "Modulation.h"
#include <memory>

namespace irx
{
enum class Algorithm { room = 0, hall, plate, vintage, shimmer, infinite, ambient, experimental };
constexpr int numAlgorithms = 8;

enum class VintageMode { seventies = 0, eighties, nineties, modern };
enum class Quality { low = 0, medium, high };

// Parameters for one block, already converted to engine units.
struct ReverbParams
{
    float decay = 2.5f;          // RT60, seconds (0.1..60)
    float size = 1.0f;           // 0..2 (0..200 %)
    float diffusion = 0.8f;      // 0..1
    float dampingHz = 8000.0f;   // 500..20000
    float early = 1.0f;          // linear gain
    float late = 1.0f;           // linear gain
    float modRate = 0.6f;        // Hz
    float modDepth = 0.35f;      // 0..1
    float feedback = 0.4f;       // 0..1 (engine specific: echoes, pitch feedback, loops)
    float shimmer = 0.4f;        // 0..1 shimmer amount
    float pitch = 12.0f;         // semitones
    float stereoMod = 0.3f;      // 0..1
    float grain = 0.3f;          // 0..1 vintage digital grain
    float freeze = 0.0f;         // 0/1 target (engines smooth it)
    bool modulation = true;
    bool shimmerOn = false;
    LfoShape modShape = LfoShape::sine;
    Quality quality = Quality::high;
    VintageMode vintageMode = VintageMode::eighties;

    Interp interp() const noexcept { return quality == Quality::low ? Interp::linear : Interp::cubic; }
    float effectiveModDepth() const noexcept { return modulation ? modDepth : 0.0f; }
    float sizeScale() const noexcept { return 0.3f + 0.85f * std::clamp (size, 0.0f, 2.0f); } // 0 % -> 0.3, 100 % -> 1.15, 200 % -> 2.0
};

// A complete stereo reverb (100 % wet). Implementations must not allocate
// after prepare() and must stay finite for every parameter combination.
class ReverbEngine
{
public:
    virtual ~ReverbEngine() = default;
    virtual void prepare (float sampleRate, int maxBlock) = 0;
    virtual void reset() = 0;
    virtual void reseed (uint32_t seed) = 0;          // Refresh: new modulation randomness
    virtual void process (const float* inL, const float* inR, float* outL, float* outR, int n, const ReverbParams&) = 0;
    virtual Algorithm algorithm() const = 0;
    // Settings that change the topology (sample-rate reduction etc.) are only
    // adopted by configure() + reset(); the host crossfades to a fresh instance.
    virtual bool needsResetFor (const ReverbParams&) const { return false; }
    virtual void configure (const ReverbParams&) {}
};

std::unique_ptr<ReverbEngine> createEngine (Algorithm);

const char* algorithmName (Algorithm) noexcept;      // "Hall"
const char* algorithmSlug (Algorithm) noexcept;      // "hall"
}
