// Hall: input diffusion -> 16-line modulated FDN with frequency dependent
// decay, sparse early reflections, optional shimmer feed.
#include "ReverbEngine.h"
#include "Diffuser.h"
#include "EarlyReflections.h"
#include "FDN.h"
#include "ShimmerLoop.h"

namespace irx
{
class HallEngine final : public ReverbEngine
{
public:
    Algorithm algorithm() const override { return Algorithm::hall; }

    void prepare (float sr, int) override
    {
        sampleRate = sr;
        static constexpr float dl[] { 4.7f, 3.6f, 12.7f, 9.3f, 2.9f, 6.1f };
        static constexpr float dr[] { 5.3f, 3.1f, 11.3f, 8.7f, 3.3f, 6.9f };
        diffL.prepare (sr, dl, 6, 2.0f);
        diffR.prepare (sr, dr, 6, 2.0f);
        er.prepare (sr, 8.0f, 95.0f, 14, 2.0f, 11);
        FDN::Config c;
        c.lines = 16; c.minMs = 31.0f; c.maxMs = 113.0f; c.modMaxMs = 1.8f; c.maxSizeScale = 2.0f; c.safety = true;
        fdn.prepare (sr, c, 101);
        shimmer.prepare (sr);
        reset();
    }

    void reset() override
    {
        diffL.clear(); diffR.clear(); er.reset(); fdn.reset(); shimmer.reset();
        lastMono = 0.0f; primed = false;
    }

    void reseed (uint32_t seed) override { fdn.reseed (seed); }

    void process (const float* inL, const float* inR, float* outL, float* outR, int n, const ReverbParams& p) override
    {
        const float scale = p.sizeScale();
        FDN::BlockParams b;
        // Damping shortens the broadband RT; compensate so the knob reads true.
        b.rt60 = p.decay * 1.15f; b.sizeScale = scale; b.dampHz = p.dampingHz;
        b.modDepth = p.effectiveModDepth(); b.modRate = p.modRate; b.shape = p.modShape;
        b.freeze = p.freeze; b.interp = p.interp();
        fdn.setBlock (b, n);
        er.setBlock (0.4f + 0.6f * p.diffusion, p.dampingHz);
        scaleRamp.setTarget (scale, primed ? n : 0); primed = true;
        const float g = 0.35f + 0.4f * p.diffusion;
        const float shimmerGain = p.shimmerOn ? 0.55f * p.shimmer : 0.0f;
        const Interp interp = p.interp();
        const int stages = p.quality == Quality::low ? 4 : 6;
        for (int i = 0; i < n; ++i) {
            const float sc = scaleRamp.next();
            float el, erR;
            er.process (inL[i], inR[i], el, erR, sc, interp);
            float xl = diffL.process (inL[i], sc, g, stages, interp);
            float xr = diffR.process (inR[i], sc, g, stages, interp);
            if (shimmerGain > 0.0f) {
                const float s = shimmerGain * shimmer.process (lastMono, p.pitch, p.feedback, interp);
                xl += s; xr += s;
            }
            float yl, yr;
            fdn.process (xl, xr, yl, yr);
            lastMono = 0.5f * (yl + yr);
            outL[i] = p.early * el * 0.7f + p.late * yl;
            outR[i] = p.early * erR * 0.7f + p.late * yr;
        }
    }

private:
    float sampleRate = 48000.0f, lastMono = 0.0f;
    bool primed = false;
    Ramp scaleRamp;
    DiffuserChain<6> diffL, diffR;
    EarlyReflections er;
    FDN fdn;
    ShimmerLoop shimmer;
};

std::unique_ptr<ReverbEngine> createHall() { return std::make_unique<HallEngine>(); }
}
