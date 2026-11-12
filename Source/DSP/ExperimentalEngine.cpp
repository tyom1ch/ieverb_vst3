// Experimental: granular reflections + rotating-matrix FDN + reverse.
//   * A cloud of up to 12 grains reads the recent signal (input + loop) at
//     random delays 30-1200 ms x size, some transposed by the pitch interval.
//   * Grains feed an 8-line FDN whose mixing matrix slowly rotates (time
//     varying, but orthogonal at every instant, so it stays stable).
//   * The tail is played back in reversed chunks and partly fed back into the
//     grain buffer (Feedback), producing evolving, unusual spaces.
// Randomisation is seeded (Refresh re-rolls it) and bounded.
#include "ReverbEngine.h"
#include "FDN.h"
#include "ReverseChunker.h"

namespace irx
{
class ExperimentalEngine final : public ReverbEngine
{
public:
    Algorithm algorithm() const override { return Algorithm::experimental; }

    void prepare (float sr, int) override
    {
        sampleRate = sr;
        histL.prepare (static_cast<int> (2.6f * sr));
        histR.prepare (static_cast<int> (2.6f * sr));
        FDN::Config c;
        c.lines = 8; c.minMs = 37.0f; c.maxMs = 143.0f; c.modMaxMs = 3.0f; c.maxSizeScale = 2.0f; c.safety = true;
        fdn.prepare (sr, c, 606);
        reverse.prepare (sr, 700.0f);
        rng.seed (777);
        reset();
    }

    void reset() override
    {
        histL.clear(); histR.clear(); fdn.reset(); reverse.reset();
        for (auto& g : grains) g.active = false;
        spawnCountdown = 0; loopL = loopR = 0.0f;
    }
    void reseed (uint32_t seed) override { fdn.reseed (seed); rng.seed (seed * 31u + 5u); }

    void process (const float* inL, const float* inR, float* outL, float* outR, int n, const ReverbParams& p) override
    {
        const float scale = p.sizeScale();
        FDN::BlockParams b;
        b.rt60 = p.decay; b.sizeScale = scale; b.dampHz = p.dampingHz;
        b.modDepth = p.effectiveModDepth(); b.modRate = p.modRate * 1.7f; b.shape = p.modShape;
        b.freeze = p.freeze; b.interp = p.interp();
        b.rotation = twoPi * (0.02f + 0.3f * p.modRate * (p.modulation ? 1.0f : 0.0f)) / sampleRate;
        fdn.setBlock (b, n);
        const float fb = std::clamp (p.feedback, 0.0f, 1.0f) * 0.6f;
        const float spawnMs = 140.0f - 110.0f * p.diffusion;           // denser cloud with diffusion
        const float randomness = std::clamp (p.stereoMod, 0.0f, 1.0f);
        const float chunkMs = 150.0f + 250.0f * std::clamp (p.size, 0.0f, 2.0f);
        const Interp interp = p.interp();
        const bool writeHistory = p.freeze < 0.5f;

        for (int i = 0; i < n; ++i) {
            if (writeHistory) {
                histL.push (softLimit (inL[i] + fb * loopL));
                histR.push (softLimit (inR[i] + fb * loopR));
            }
            if (--spawnCountdown <= 0) {
                spawn (scale, randomness, p.pitch);
                spawnCountdown = std::max (1, static_cast<int> (spawnMs * (0.5f + rng.uniform()) * 0.001f * sampleRate));
            }
            float gl = 0.0f, gr = 0.0f;
            for (auto& g : grains) {
                if (! g.active) continue;
                const float t = g.age / g.length;
                const float w = std::sin (pi * t);
                const float env = w * w * g.amp;
                const float d = std::clamp (g.delay, 2.0f, histL.getMaxDelay() - 2.0f);
                const float sl = histL.read (d, interp), sr = histR.read (d, interp);
                gl += env * (g.panL * sl + (1.0f - g.panL) * sr);
                gr += env * ((1.0f - g.panL) * sl + g.panL * sr);
                g.delay += 1.0f - g.rate + (writeHistory ? 0.0f : -1.0f); // frozen buffer: keep position relative
                if (++g.age >= g.length) g.active = false;
            }
            float yl, yr;
            fdn.process (0.5f * inL[i] + 0.7f * gl, 0.5f * inR[i] + 0.7f * gr, yl, yr);
            float rl = yl, rr = yr;
            reverse.process (rl, rr, chunkMs, interp);
            loopL = rr; loopR = rl;                                      // cross-fed loop
            outL[i] = softLimit (1.9f * (p.late * (0.55f * yl + 0.65f * rl) + p.early * 0.5f * gl));   // loudness trim
            outR[i] = softLimit (1.9f * (p.late * (0.55f * yr + 0.65f * rr) + p.early * 0.5f * gr));
        }
    }

private:
    struct Grain { bool active = false; float delay = 0, rate = 1, age = 0, length = 1, amp = 0, panL = 0.5f; };

    void spawn (float scale, float randomness, float pitch) noexcept
    {
        for (auto& g : grains) {
            if (g.active) continue;
            g.active = true;
            g.age = 0.0f;
            g.length = (40.0f + 120.0f * rng.uniform()) * 0.001f * sampleRate;
            g.delay = (30.0f + 1170.0f * rng.uniform()) * std::min (scale, 1.9f) * 0.001f * sampleRate;
            const float pick = rng.uniform();
            const float semis = pick < 0.25f * randomness ? pitch : pick < 0.4f * randomness ? -12.0f : 0.0f;
            g.rate = std::exp2 (semis / 12.0f);
            // A rising grain must not overtake the write head.
            if (g.rate > 1.0f) g.delay = std::max (g.delay, (g.rate - 1.0f) * g.length + 8.0f);
            g.amp = 0.35f + 0.3f * rng.uniform();
            g.panL = 0.5f + 0.5f * randomness * rng.bipolar();
            return;
        }
    }

    float sampleRate = 48000.0f, loopL = 0.0f, loopR = 0.0f;
    int spawnCountdown = 0;
    DelayLine histL, histR;
    FDN fdn;
    ReverseChunker reverse;
    std::array<Grain, 12> grains {};
    Random rng;
};

std::unique_ptr<ReverbEngine> createExperimental() { return std::make_unique<ExperimentalEngine>(); }
}
