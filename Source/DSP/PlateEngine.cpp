// Plate: figure-of-eight tank after J. Dattorro, "Effect Design Part 1"
// (JAES 1997, published topology). Four input diffusers, two cross-coupled
// branches with modulated decay diffusers, damping and multi-tap outputs.
// Dense from the first milliseconds, bright and smooth.
#include "ReverbEngine.h"
#include "Diffuser.h"
#include "Filters.h"

namespace irx
{
namespace
{
constexpr float refRate = 29761.0f;
}

class PlateEngine final : public ReverbEngine
{
public:
    Algorithm algorithm() const override { return Algorithm::plate; }

    void prepare (float sr, int) override
    {
        sampleRate = sr;
        k = sr / refRate;
        const float maxScale = 1.8f;
        const auto len = [this, maxScale] (float samples) { return static_cast<int> (samples * k * maxScale) + 64; };
        for (int i = 0; i < 4; ++i) inDiff[static_cast<size_t> (i)].prepare (len (inDiffLen[i]));
        apL1.prepare (len (672.0f + 40.0f)); apR1.prepare (len (908.0f + 40.0f));
        dlL1.prepare (len (4453.0f)); dlR1.prepare (len (4217.0f));
        apL2.prepare (len (1800.0f)); apR2.prepare (len (2656.0f));
        dlL2.prepare (len (3720.0f)); dlR2.prepare (len (3163.0f));
        lfoL.seed (5); lfoR.seed (9); lfoR.setPhase (0.25f);
        freezeSmooth.prepare (sr, 0.08f);
        reset();
    }

    void reset() override
    {
        for (auto& a : inDiff) a.clear();
        apL1.clear(); apR1.clear(); dlL1.clear(); dlR1.clear();
        apL2.clear(); apR2.clear(); dlL2.clear(); dlR2.clear();
        bandwidth.reset(); dampL.reset(); dampR.reset();
        feedL = feedR = 0.0f;
        freezeSmooth.reset (0.0f);
        decay.reset (0.0f);
        primed = false;
    }

    void reseed (uint32_t seed) override { lfoL.seed (seed); lfoR.seed (seed * 3u + 1u); }

    void process (const float* inL, const float* inR, float* outL, float* outR, int n, const ReverbParams& p) override
    {
        const float scale = 0.5f + 0.55f * std::clamp (p.size, 0.0f, 2.0f) * 0.9f + 0.05f; // 0.55 .. 1.6
        const float ks = k * scale;
        const float loopSeconds = (672.0f + 4453.0f + 1800.0f + 3720.0f) * ks / sampleRate;
        // loop gain is applied twice per branch, so each application covers half the decay
        decay.setTarget (std::min (0.9995f, std::pow (10.0f, -1.5f * loopSeconds / std::max (0.1f, p.decay * 1.1f))), primed ? n : 0);
        primed = true;
        bandwidth.setCutoff (std::min (18000.0f, p.dampingHz * 1.6f), sampleRate);
        dampL.setCutoff (p.dampingHz, sampleRate);
        dampR.setCutoff (p.dampingHz, sampleRate);
        const float d1 = 0.45f + 0.3f * p.diffusion, d2 = 0.35f + 0.275f * p.diffusion; // input diffusion 1/2
        const float dd1 = -(0.5f + 0.2f * p.diffusion), dd2 = 0.35f + 0.15f * p.diffusion;
        const float exc = p.effectiveModDepth() * 24.0f * k;
        lfoL.setRate (p.modRate, sampleRate); lfoR.setRate (p.modRate * 1.13f, sampleRate);
        const Interp interp = p.interp();

        for (int i = 0; i < n; ++i) {
            const float fr = freezeSmooth.process (p.freeze);
            float x = bandwidth.process (0.5f * (inL[i] + inR[i]));
            x = inDiff[0].process (x, inDiffLen[0] * ks, d1, interp);
            x = inDiff[1].process (x, inDiffLen[1] * ks, d1, interp);
            x = inDiff[2].process (x, inDiffLen[2] * ks, d2, interp);
            x = inDiff[3].process (x, inDiffLen[3] * ks, d2, interp);
            x *= 1.0f - fr;

            const float g = decay.next();
            const float loopGain = g + fr * (1.0f - g);

            // Left branch
            float l = x + feedR;
            l = apL1.process (l, 672.0f * ks + exc * (1.0f + lfoL.next (p.modShape)), dd1, interp);
            dlL1.push (l);
            float lt = dlL1.read (4453.0f * ks, interp);
            const float ld = dampL.process (lt);
            lt = (ld + fr * (lt - ld)) * loopGain;
            lt = apL2.process (lt, 1800.0f * ks, dd2, interp);
            dlL2.push (lt);
            feedL = softLimit (dlL2.read (3720.0f * ks, interp) * loopGain);

            // Right branch
            float r = x + feedL;
            r = apR1.process (r, 908.0f * ks + exc * (1.0f + lfoR.next (p.modShape)), dd1, interp);
            dlR1.push (r);
            float rt = dlR1.read (4217.0f * ks, interp);
            const float rd = dampR.process (rt);
            rt = (rd + fr * (rt - rd)) * loopGain;
            rt = apR2.process (rt, 2656.0f * ks, dd2, interp);
            dlR2.push (rt);
            feedR = softLimit (dlR2.read (3163.0f * ks, interp) * loopGain);

            const auto tap = [ks, interp] (const DelayLine& d, float samples) { return d.read (std::max (2.0f, samples * ks), interp); };
            const float yl = tap (dlR1, 266.0f) + tap (dlR1, 2974.0f) - tap (apR2.line, 1913.0f) + tap (dlR2, 1996.0f)
                           - tap (dlL1, 1990.0f) - tap (apL2.line, 187.0f) - tap (dlL2, 1066.0f);
            const float yr = tap (dlL1, 353.0f) + tap (dlL1, 3627.0f) - tap (apL2.line, 1228.0f) + tap (dlL2, 2673.0f)
                           - tap (dlR1, 2111.0f) - tap (apR2.line, 335.0f) - tap (dlR2, 121.0f);
            // Plates have no discrete early reflections: "early" scales the onset taps.
            const float onsetL = tap (dlR1, 266.0f), onsetR = tap (dlL1, 353.0f);
            outL[i] = p.late * 0.45f * yl + (p.early - 1.0f) * 0.3f * onsetL;
            outR[i] = p.late * 0.45f * yr + (p.early - 1.0f) * 0.3f * onsetR;
        }
    }

private:
    static constexpr float inDiffLen[4] { 142.0f, 107.0f, 379.0f, 277.0f };
    float sampleRate = 48000.0f, k = 1.0f, feedL = 0.0f, feedR = 0.0f;
    bool primed = false;
    std::array<Allpass, 4> inDiff;
    Allpass apL1, apR1, apL2, apR2;
    DelayLine dlL1, dlR1, dlL2, dlR2;
    OnePoleLP bandwidth, dampL, dampR;
    Lfo lfoL, lfoR;
    Ramp decay;
    Smoother freezeSmooth;
};

std::unique_ptr<ReverbEngine> createPlate() { return std::make_unique<PlateEngine>(); }
}
