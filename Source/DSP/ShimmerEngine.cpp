// Shimmer: long modulated 16-line FDN with two pitch shifters in the
// feedback path — the selected interval (default +12) and a quieter octave
// down (-12) — whose output is band-limited and smeared through all-passes
// before re-entering the network, so the shifted grains blur into a halo.
// "Feedback" sets pitch feedback (cascading intervals).
#include "ReverbEngine.h"
#include "Diffuser.h"
#include "FDN.h"
#include "ShimmerLoop.h"

namespace irx
{
class ShimmerEngine final : public ReverbEngine
{
public:
    Algorithm algorithm() const override { return Algorithm::shimmer; }

    void prepare (float sr, int) override
    {
        static constexpr float dl[] { 5.1f, 3.3f, 13.7f, 8.9f };
        static constexpr float dr[] { 4.6f, 3.9f, 12.1f, 9.7f };
        diffL.prepare (sr, dl, 4, 2.0f);
        diffR.prepare (sr, dr, 4, 2.0f);
        static constexpr float sm[] { 17.3f, 23.9f };
        smear.prepare (sr, sm, 2, 1.0f);
        FDN::Config c;
        c.lines = 16; c.minMs = 43.0f; c.maxMs = 151.0f; c.modMaxMs = 2.4f; c.maxSizeScale = 2.0f; c.safety = true;
        fdn.prepare (sr, c, 303);
        up.prepare (sr); down.prepare (sr);
        reset();
    }

    void reset() override
    {
        primed = false;
        diffL.clear(); diffR.clear(); smear.clear(); fdn.reset(); up.reset(); down.reset();
        lastL = lastR = 0.0f;
    }
    void reseed (uint32_t seed) override { fdn.reseed (seed); }

    void process (const float* inL, const float* inR, float* outL, float* outR, int n, const ReverbParams& p) override
    {
        const float scale = p.sizeScale();
        FDN::BlockParams b;
        b.rt60 = p.decay; b.sizeScale = scale; b.dampHz = p.dampingHz;
        b.modDepth = p.effectiveModDepth(); b.modRate = p.modRate; b.shape = p.modShape;
        b.freeze = p.freeze; b.interp = p.interp();
        fdn.setBlock (b, n);
        const float g = 0.4f + 0.35f * p.diffusion;
        const float amount = 0.6f * std::clamp (p.shimmer, 0.0f, 1.0f);
        const float downInterval = p.pitch >= 0.0f ? -12.0f : 12.0f;
        const Interp interp = p.interp();
        scaleRamp.setTarget (scale, primed ? n : 0); primed = true;
        for (int i = 0; i < n; ++i) {
            const float sc = scaleRamp.next();
            float xl = diffL.process (inL[i], sc, g, 4, interp);
            float xr = diffR.process (inR[i], sc, g, 4, interp);
            if (amount > 0.0f) {
                const float a = up.process (lastL, p.pitch, p.feedback, interp);
                const float d = down.process (lastR, downInterval, p.feedback * 0.5f, interp);
                const float s = smear.process (a + 0.35f * d, 1.0f, 0.5f, 2, interp) * amount;
                xl += s; xr += s * 0.9f;
            }
            float yl, yr;
            fdn.process (xl, xr, yl, yr);
            lastL = yl; lastR = yr;
            outL[i] = p.late * yl + p.early * 0.25f * xl;
            outR[i] = p.late * yr + p.early * 0.25f * xr;
        }
    }

private:
    Ramp scaleRamp;
    bool primed = false;
    DiffuserChain<4> diffL, diffR;
    DiffuserChain<2> smear;
    FDN fdn;
    ShimmerLoop up, down;
    float lastL = 0.0f, lastR = 0.0f;
};

std::unique_ptr<ReverbEngine> createShimmer() { return std::make_unique<ShimmerEngine>(); }
}
