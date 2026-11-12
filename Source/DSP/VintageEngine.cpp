// Vintage: early digital reverb character. The network runs at a reduced
// internal sample rate (decimation with 24 dB/oct anti-alias filtering and a
// matching reconstruction filter), with limited bandwidth, word-length
// reduction ("grain") and stronger delay modulation. Four colour modes:
//   1970s: ~16 kHz internal, 6 kHz bandwidth, 10 bit, 8 lines, wow
//   1980s: ~24 kHz internal, 9 kHz bandwidth, 12 bit, 8 lines
//   1990s: ~32 kHz internal, 13 kHz bandwidth, 16 bit, 16 lines
//   Modern: full rate, 18 kHz bandwidth, no quantisation, 16 lines
#include "ReverbEngine.h"
#include "Diffuser.h"
#include "EarlyReflections.h"
#include "FDN.h"

namespace irx
{
namespace
{
struct ModeSpec { float internalRate, bandwidth, bits; int lines; float minMs, maxMs, modMaxMs, outGain; };
constexpr ModeSpec specs[4] {
    { 16000.0f, 6000.0f,  10.0f, 8,  23.0f, 71.0f,  3.5f, 1.15f },
    { 24000.0f, 9000.0f,  12.0f, 8,  29.0f, 97.0f,  1.6f, 1.05f },
    { 32000.0f, 13000.0f, 16.0f, 16, 27.0f, 103.0f, 1.0f, 1.0f },
    { 0.0f,     18000.0f, 24.0f, 16, 31.0f, 113.0f, 0.8f, 1.0f },
};
}

class VintageEngine final : public ReverbEngine
{
public:
    Algorithm algorithm() const override { return Algorithm::vintage; }

    void prepare (float sr, int) override
    {
        sampleRate = sr;
        for (int m = 0; m < 4; ++m) {
            const auto& s = specs[m];
            divisor[m] = s.internalRate > 0.0f ? std::max (1, static_cast<int> (std::lround (sr / s.internalRate))) : 1;
            const float rate = sr / static_cast<float> (divisor[m]);
            FDN::Config c;
            c.lines = s.lines; c.minMs = s.minMs; c.maxMs = s.maxMs; c.modMaxMs = s.modMaxMs; c.maxSizeScale = 2.0f;
            fdn[m].prepare (rate, c, 200u + static_cast<uint32_t> (m));
            static constexpr float dl[] { 3.1f, 4.3f, 7.9f, 11.3f };
            static constexpr float dr[] { 3.7f, 4.9f, 7.1f, 12.1f };
            diffL[m].prepare (rate, dl, 4, 2.0f);
            diffR[m].prepare (rate, dr, 4, 2.0f);
        }
        er.prepare (sr, 6.0f, 60.0f, 8, 2.0f, 77);
        reset();
    }

    void configure (const ReverbParams& p) override { pendingMode = static_cast<int> (p.vintageMode); }
    bool needsResetFor (const ReverbParams& p) const override { return static_cast<int> (p.vintageMode) != mode; }

    void reset() override
    {
        mode = std::clamp (pendingMode, 0, 3);
        const auto& s = specs[mode];
        const float bw = std::min (s.bandwidth, 0.45f * sampleRate / static_cast<float> (divisor[mode]));
        for (auto* f : { &aaL, &aaR, &recL, &recR }) { f->setCutoff (bw, sampleRate); f->reset(); }
        fdn[mode].reset(); diffL[mode].clear(); diffR[mode].clear(); er.reset();
        counter = 0; heldL = heldR = 0.0f; primed = false;
    }

    void reseed (uint32_t seed) override { for (auto& f : fdn) f.reseed (seed); }

    void process (const float* inL, const float* inR, float* outL, float* outR, int n, const ReverbParams& p) override
    {
        const auto& s = specs[mode];
        const int div = divisor[mode];
        const float internalRate = sampleRate / static_cast<float> (div);
        const float scale = p.sizeScale();
        FDN::BlockParams b;
        b.rt60 = p.decay; b.sizeScale = scale;
        b.dampHz = std::min (p.dampingHz, s.bandwidth);
        b.modDepth = p.effectiveModDepth(); b.modRate = p.modRate * (mode == 0 ? 0.7f : 1.0f);
        b.shape = p.modShape; b.freeze = p.freeze; b.interp = p.interp();
        fdn[mode].setBlock (b, std::max (1, n / div));
        er.setBlock (0.6f, std::min (p.dampingHz, s.bandwidth));
        scaleRamp.setTarget (scale, primed ? n : 0); primed = true;
        (void) internalRate;

        const float bits = std::max (6.0f, s.bits - 5.0f * std::clamp (p.grain, 0.0f, 1.0f));
        const bool quantise = bits < 23.0f;
        const float steps = std::exp2 (bits - 1.0f);
        const auto q = [quantise, steps] (float x) { return quantise ? std::round (x * steps) / steps : x; };
        const float g = (mode == 0 ? 0.3f : 0.45f) + 0.3f * p.diffusion;
        const Interp interp = mode == 3 ? p.interp() : Interp::linear; // old boxes interpolated linearly

        for (int i = 0; i < n; ++i) {
            const float sc = scaleRamp.next();
            const float al = aaL.process (inL[i]), ar = aaR.process (inR[i]);
            if (++counter >= div) {
                counter = 0;
                const float xl = diffL[mode].process (q (al), sc, g, 4, interp);
                const float xr = diffR[mode].process (q (ar), sc, g, 4, interp);
                float yl, yr;
                fdn[mode].process (xl, xr, yl, yr);
                heldL = q (yl) * static_cast<float> (div);   // zero-stuffing gain compensation
                heldR = q (yr) * static_cast<float> (div);
            }
            // Zero-stuffed reconstruction through the band-limiting filter.
            const float yl = recL.process (counter == 0 ? heldL : 0.0f);
            const float yr = recR.process (counter == 0 ? heldR : 0.0f);
            float el, erR;
            er.process (al, ar, el, erR, sc, Interp::linear);
            outL[i] = s.outGain * (p.late * yl + p.early * 0.5f * el);
            outR[i] = s.outGain * (p.late * yr + p.early * 0.5f * erR);
        }
    }

private:
    float sampleRate = 48000.0f;
    int mode = 1, pendingMode = 1, counter = 0;
    std::array<int, 4> divisor { 1, 1, 1, 1 };
    std::array<FDN, 4> fdn;
    std::array<DiffuserChain<4>, 4> diffL, diffR;
    EarlyReflections er;
    LowPass4 aaL, aaR, recL, recR;
    float heldL = 0.0f, heldR = 0.0f;
    Ramp scaleRamp;
    bool primed = false;
};

std::unique_ptr<ReverbEngine> createVintage() { return std::make_unique<VintageEngine>(); }
}
