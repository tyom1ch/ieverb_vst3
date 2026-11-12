// Infinite: very large, slowly moving space. Six long input diffusers, a
// 16-line FDN with 70-300 ms lines and deep random modulation, decay times
// stretched x4 (60 s knob = 4 minutes), DC blockers and soft limiting inside
// the loop. Freeze makes the loop lossless. Density = output smearing,
// stereo modulation = slow rotation of the stereo image.
#include "ReverbEngine.h"
#include "Diffuser.h"
#include "FDN.h"
#include "ShimmerLoop.h"

namespace irx
{
class InfiniteEngine final : public ReverbEngine
{
public:
    Algorithm algorithm() const override { return Algorithm::infinite; }

    void prepare (float sr, int) override
    {
        sampleRate = sr;
        static constexpr float dl[] { 7.3f, 11.9f, 19.1f, 29.3f, 5.1f, 23.7f };
        static constexpr float dr[] { 8.1f, 12.7f, 17.9f, 31.1f, 5.9f, 21.3f };
        diffL.prepare (sr, dl, 6, 2.0f);
        diffR.prepare (sr, dr, 6, 2.0f);
        static constexpr float ol[] { 37.0f, 53.0f };
        static constexpr float orr[] { 41.0f, 59.0f };
        outDiffL.prepare (sr, ol, 2, 1.0f);
        outDiffR.prepare (sr, orr, 2, 1.0f);
        FDN::Config c;
        c.lines = 16; c.minMs = 67.0f; c.maxMs = 293.0f; c.modMaxMs = 4.0f; c.maxSizeScale = 2.0f; c.safety = true;
        fdn.prepare (sr, c, 404);
        shimmer.prepare (sr);
        rotor.seed (44);
        reset();
    }

    void reset() override
    {
        primed = false;
        diffL.clear(); diffR.clear(); outDiffL.clear(); outDiffR.clear(); fdn.reset(); shimmer.reset();
        lastMono = 0.0f;
    }
    void reseed (uint32_t seed) override { fdn.reseed (seed); rotor.seed (seed + 7u); }

    void process (const float* inL, const float* inR, float* outL, float* outR, int n, const ReverbParams& p) override
    {
        const float scale = p.sizeScale();
        FDN::BlockParams b;
        b.rt60 = p.decay * 4.0f; b.sizeScale = scale; b.dampHz = p.dampingHz;
        b.modDepth = p.effectiveModDepth(); b.modRate = p.modRate * 0.5f; b.shape = p.modShape;
        b.freeze = p.freeze; b.interp = p.interp();
        fdn.setBlock (b, n);
        rotor.setRate (0.03f + 0.12f * p.modRate, sampleRate);
        const float g = 0.5f + 0.25f * p.diffusion;
        const float density = 0.2f + 0.5f * p.diffusion;
        const float spin = 0.5f * pi * std::clamp (p.stereoMod, 0.0f, 1.0f);
        const float shimmerGain = p.shimmerOn ? 0.45f * p.shimmer : 0.0f;
        const Interp interp = p.interp();
        scaleRamp.setTarget (scale, primed ? n : 0); primed = true;
        for (int i = 0; i < n; ++i) {
            const float sc = scaleRamp.next();
            float xl = diffL.process (inL[i], sc, g, 6, interp);
            float xr = diffR.process (inR[i], sc, g, 6, interp);
            if (shimmerGain > 0.0f) {
                const float s = shimmerGain * shimmer.process (lastMono, p.pitch, p.feedback, interp);
                xl += s; xr += s;
            }
            float yl, yr;
            fdn.process (xl, xr, yl, yr);
            lastMono = 0.5f * (yl + yr);
            yl = outDiffL.process (yl, 1.0f, density, 2, interp);
            yr = outDiffR.process (yr, 1.0f, density, 2, interp);
            // Slow image rotation (motion).
            const float a = spin * rotor.next (LfoShape::random);
            const float c = std::cos (a), s = std::sin (a);
            const float rl = c * yl - s * yr, rr = s * yl + c * yr;
            outL[i] = softLimit (p.late * 0.8f * rl + p.early * 0.2f * xl);
            outR[i] = softLimit (p.late * 0.8f * rr + p.early * 0.2f * xr);
        }
    }

private:
    Ramp scaleRamp;
    bool primed = false;
    float sampleRate = 48000.0f, lastMono = 0.0f;
    DiffuserChain<6> diffL, diffR;
    DiffuserChain<2> outDiffL, outDiffR;
    FDN fdn;
    ShimmerLoop shimmer;
    Lfo rotor;
};

std::unique_ptr<ReverbEngine> createInfinite() { return std::make_unique<InfiniteEngine>(); }
}
