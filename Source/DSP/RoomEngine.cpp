// Room: dense early-reflection pattern (24 taps per side) drives a short
// 8-line FDN, so the late field grows out of the reflections like in a real
// room. Very little modulation, absorptive damping on reflections.
#include "ReverbEngine.h"
#include "Diffuser.h"
#include "EarlyReflections.h"
#include "FDN.h"

namespace irx
{
class RoomEngine final : public ReverbEngine
{
public:
    Algorithm algorithm() const override { return Algorithm::room; }

    void prepare (float sr, int) override
    {
        er.prepare (sr, 1.3f, 38.0f, 24, 2.0f, 7);
        static constexpr float dl[] { 1.7f, 2.9f, 1.1f };
        static constexpr float dr[] { 1.9f, 2.6f, 1.3f };
        diffL.prepare (sr, dl, 3, 2.0f);
        diffR.prepare (sr, dr, 3, 2.0f);
        FDN::Config c;
        c.lines = 8; c.minMs = 6.5f; c.maxMs = 27.0f; c.modMaxMs = 0.4f; c.maxSizeScale = 2.0f;
        fdn.prepare (sr, c, 31);
        reset();
    }

    void reset() override { er.reset(); diffL.clear(); diffR.clear(); fdn.reset(); primed = false; }
    void reseed (uint32_t seed) override { fdn.reseed (seed); }

    void process (const float* inL, const float* inR, float* outL, float* outR, int n, const ReverbParams& p) override
    {
        const float scale = p.sizeScale() * 0.9f;
        er.setBlock (0.3f + 0.7f * p.diffusion, p.dampingHz);
        scaleRamp.setTarget (scale, primed ? n : 0); primed = true;
        FDN::BlockParams b;
        b.rt60 = p.decay * 1.1f; b.sizeScale = scale; b.dampHz = p.dampingHz * 0.8f;
        b.modDepth = p.effectiveModDepth() * 0.4f; b.modRate = p.modRate; b.shape = p.modShape;
        b.freeze = p.freeze; b.interp = p.interp();
        fdn.setBlock (b, n);
        const float g = 0.3f + 0.4f * p.diffusion;
        const Interp interp = p.interp();
        for (int i = 0; i < n; ++i) {
            const float sc = scaleRamp.next();
            float el, erR;
            er.process (inL[i], inR[i], el, erR, sc, interp);
            // Late field fed by reflections plus a little direct input.
            const float xl = diffL.process (0.6f * el + 0.4f * inL[i], sc, g, 3, interp);
            const float xr = diffR.process (0.6f * erR + 0.4f * inR[i], sc, g, 3, interp);
            float yl, yr;
            fdn.process (xl, xr, yl, yr);
            outL[i] = p.early * el + p.late * 0.8f * yl;
            outR[i] = p.early * erR + p.late * 0.8f * yr;
        }
    }

private:
    EarlyReflections er;
    Ramp scaleRamp;
    bool primed = false;
    DiffuserChain<3> diffL, diffR;
    FDN fdn;
};

std::unique_ptr<ReverbEngine> createRoom() { return std::make_unique<RoomEngine>(); }
}
