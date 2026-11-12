// Ambient: diffused input feeds a ring of four modulated, cross-coupled echo
// lines (spatial echoes, 150-520 ms x size) whose outputs are blurred by
// all-passes and pour into a long 8-line FDN. The image is slowly auto-panned
// (stereo modulation). Feedback = echo regeneration.
#include "ReverbEngine.h"
#include "Diffuser.h"
#include "FDN.h"
#include "ShimmerLoop.h"

namespace irx
{
class AmbientEngine final : public ReverbEngine
{
public:
    Algorithm algorithm() const override { return Algorithm::ambient; }

    void prepare (float sr, int) override
    {
        sampleRate = sr;
        static constexpr float dl[] { 6.3f, 9.7f, 14.9f, 4.1f };
        static constexpr float dr[] { 7.1f, 10.3f, 13.7f, 4.7f };
        diffL.prepare (sr, dl, 4, 2.0f);
        diffR.prepare (sr, dr, 4, 2.0f);
        for (int i = 0; i < 4; ++i) {
            const auto s = static_cast<size_t> (i);
            echo[s].prepare (static_cast<int> (echoMs[i] * 2.0f * 0.001f * sr + 0.02f * sr) + 16);
            static constexpr float bl[] { 11.0f, 7.0f };
            blur[s].prepare (sr, bl, 2, 1.0f);
            lfo[s].seed (60u + static_cast<uint32_t> (i));
            lfo[s].setPhase (0.25f * static_cast<float> (i));
        }
        FDN::Config c;
        c.lines = 8; c.minMs = 59.0f; c.maxMs = 181.0f; c.modMaxMs = 2.5f; c.maxSizeScale = 2.0f; c.safety = true;
        fdn.prepare (sr, c, 505);
        panner.seed (66);
        shimmer.prepare (sr);
        reset();
    }

    void reset() override
    {
        primed = false;
        diffL.clear(); diffR.clear(); fdn.reset(); shimmer.reset();
        for (int i = 0; i < 4; ++i) {
            const auto s = static_cast<size_t> (i);
            echo[s].clear(); blur[s].clear(); lp[s].reset(); hp[s].reset(); state[s] = 0.0f;
        }
        lastMono = 0.0f;
    }
    void reseed (uint32_t seed) override
    {
        fdn.reseed (seed);
        for (int i = 0; i < 4; ++i) lfo[static_cast<size_t> (i)].seed (seed + 13u * static_cast<uint32_t> (i));
    }

    void process (const float* inL, const float* inR, float* outL, float* outR, int n, const ReverbParams& p) override
    {
        const float scale = p.sizeScale();
        FDN::BlockParams b;
        b.rt60 = p.decay; b.sizeScale = scale; b.dampHz = p.dampingHz;
        b.modDepth = p.effectiveModDepth(); b.modRate = p.modRate * 0.7f; b.shape = p.modShape;
        b.freeze = p.freeze; b.interp = p.interp();
        fdn.setBlock (b, n);
        const float fb = std::clamp (p.feedback, 0.0f, 1.0f) * 0.82f;
        const float echoFb = fb + p.freeze * (0.97f - fb);
        const float depth = p.effectiveModDepth() * 0.006f * sampleRate;   // up to 6 ms of drift
        for (int i = 0; i < 4; ++i) {
            const auto s = static_cast<size_t> (i);
            lfo[s].setRate (p.modRate * (0.15f + 0.07f * static_cast<float> (i)), sampleRate);
            lp[s].setCutoff (p.dampingHz, sampleRate);
            hp[s].setCutoff (120.0f, sampleRate);
        }
        panner.setRate (0.05f + 0.2f * p.modRate, sampleRate);
        const float g = 0.4f + 0.35f * p.diffusion;
        const float blurG = 0.3f + 0.4f * p.diffusion;
        const float panAmount = std::clamp (p.stereoMod, 0.0f, 1.0f);
        const float shimmerGain = p.shimmerOn ? 0.4f * p.shimmer : 0.0f;
        const Interp interp = p.interp();
        scaleRamp.setTarget (scale, primed ? n : 0); primed = true;
        for (int i = 0; i < n; ++i) {
            const float sc = scaleRamp.next();
            const float xl = diffL.process (inL[i], sc, g, 4, interp);
            const float xr = diffR.process (inR[i], sc, g, 4, interp);
            const float feed[4] { xl, xr, xl, xr };
            float eL = 0.0f, eR = 0.0f;
            for (int k = 0; k < 4; ++k) {
                const auto s = static_cast<size_t> (k);
                const float d = echoMs[k] * sc * 0.001f * sampleRate + depth * (1.0f + lfo[s].next (p.modShape));
                float y = echo[s].read (d + 2.0f, interp);
                y = blur[s].process (lp[s].lowpass (hp[s].highpass (y)), 1.0f, blurG, 2, interp);
                state[s] = y;
                if (k & 1) eR += y; else eL += y;
            }
            // Ping-pong ring: each line is fed by its neighbour.
            for (int k = 0; k < 4; ++k) {
                const auto s = static_cast<size_t> (k);
                const float w = feed[k] * (1.0f - p.freeze) * 0.5f + echoFb * state[static_cast<size_t> ((k + 3) % 4)];
                echo[s].push (softLimit (w));
            }
            float sl = 0.6f * xl + 0.5f * eL, sr = 0.6f * xr + 0.5f * eR;
            if (shimmerGain > 0.0f) {
                const float sh = shimmerGain * shimmer.process (lastMono, p.pitch, 0.3f, interp);
                sl += sh; sr += sh;
            }
            float yl, yr;
            fdn.process (sl, sr, yl, yr);
            lastMono = 0.5f * (yl + yr);
            // Output trim: matches the loudness of the other algorithms (measured by dsp_tests).
            float l = 1.8f * (p.late * yl + p.early * 0.6f * eL);
            float r = 1.8f * (p.late * yr + p.early * 0.6f * eR);
            // Auto-pan: equal-power rotation of the image.
            const float pan = 0.25f * pi * panAmount * panner.next (LfoShape::sine);
            const float c = std::cos (pan), s = std::sin (pan);
            outL[i] = softLimit (c * l - s * r);
            outR[i] = softLimit (s * l + c * r);
        }
    }

private:
    Ramp scaleRamp;
    bool primed = false;
    static constexpr float echoMs[4] { 151.0f, 233.0f, 367.0f, 521.0f };
    float sampleRate = 48000.0f, lastMono = 0.0f;
    DiffuserChain<4> diffL, diffR;
    std::array<DelayLine, 4> echo;
    std::array<DiffuserChain<2>, 4> blur;
    std::array<SVF, 4> lp, hp;
    std::array<Lfo, 4> lfo;
    std::array<float, 4> state {};
    FDN fdn;
    Lfo panner;
    ShimmerLoop shimmer;
};

std::unique_ptr<ReverbEngine> createAmbient() { return std::make_unique<AmbientEngine>(); }
}
