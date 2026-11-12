// Native DSP tests (no JUCE). Build: see Tests/CMakeLists.txt or README.
// Usage: dsp_tests [output_dir_for_wavs]
#include "DSP/ReverbChain.h"
#include <cstdio>
#include <cstring>
#include <functional>
#include <map>
#include <string>

using namespace irx;

static int failures = 0, checks = 0;
static void check (bool ok, const std::string& what)
{
    ++checks;
    if (! ok) { ++failures; std::printf ("  FAIL: %s\n", what.c_str()); }
}

struct Stereo { std::vector<float> l, r; };

static void writeWav (const std::string& path, const Stereo& s, int rate)
{
    FILE* f = std::fopen (path.c_str(), "wb");
    if (f == nullptr) return;
    const uint32_t frames = static_cast<uint32_t> (s.l.size());
    const uint32_t dataBytes = frames * 2 * 4;
    auto u32 = [f] (uint32_t v) { std::fwrite (&v, 4, 1, f); };
    auto u16 = [f] (uint16_t v) { std::fwrite (&v, 2, 1, f); };
    std::fwrite ("RIFF", 1, 4, f); u32 (36 + dataBytes); std::fwrite ("WAVE", 1, 4, f);
    std::fwrite ("fmt ", 1, 4, f); u32 (16); u16 (3); u16 (2); u32 (static_cast<uint32_t> (rate));
    u32 (static_cast<uint32_t> (rate) * 8); u16 (8); u16 (32);
    std::fwrite ("data", 1, 4, f); u32 (dataBytes);
    for (uint32_t i = 0; i < frames; ++i) { std::fwrite (&s.l[i], 4, 1, f); std::fwrite (&s.r[i], 4, 1, f); }
    std::fclose (f);
}

static ChainSettings defaults (Algorithm a)
{
    ChainSettings s;
    s.algorithm = a;
    s.mix = 1.0f;              // wet only for analysis
    s.predelayMs = 0.0f;
    s.width = 1.0f;
    s.engine.decay = 2.5f;
    s.engine.size = 1.0f;
    s.engine.diffusion = 0.85f;
    s.engine.dampingHz = 7000.0f;
    s.engine.shimmer = 0.6f;
    s.engine.feedback = 0.4f;
    if (a == Algorithm::room) { s.engine.decay = 0.8f; s.engine.size = 0.6f; }
    if (a == Algorithm::plate) s.engine.dampingHz = 12000.0f;
    if (a == Algorithm::infinite) s.engine.decay = 8.0f;
    return s;
}

static Stereo render (ReverbChain& chain, const ChainSettings& s, int rate, int frames, int hostBlock,
                      const std::function<void (int, float&, float&)>& source,
                      const std::function<void (int, ChainSettings&)>& automate = nullptr)
{
    chain.setSettings (s);
    chain.prepare (rate, hostBlock);
    Stereo out; out.l.assign (static_cast<size_t> (frames), 0.0f); out.r.assign (static_cast<size_t> (frames), 0.0f);
    for (int i = 0; i < frames; ++i) source (i, out.l[static_cast<size_t> (i)], out.r[static_cast<size_t> (i)]);
    ChainSettings cur = s;
    for (int off = 0; off < frames; off += hostBlock) {
        const int n = std::min (hostBlock, frames - off);
        if (automate) { automate (off, cur); chain.setSettings (cur); }
        float* ch[2] { out.l.data() + off, out.r.data() + off };
        chain.process (ch, 2, n);
    }
    return out;
}

static auto impulse = [] (int i, float& l, float& r) { l = r = (i == 0) ? 1.0f : 0.0f; };

static uint32_t noiseState = 1;
static float noise() { noiseState ^= noiseState << 13; noiseState ^= noiseState >> 17; noiseState ^= noiseState << 5; return static_cast<float> (noiseState >> 8) / 8388608.0f - 1.0f; }

// Schroeder backward integration -> RT60 from the -5..-25 dB slope (T20).
static float estimateRt60 (const Stereo& s, int rate)
{
    const size_t n = s.l.size();
    std::vector<double> e (n);
    double acc = 0;
    for (size_t i = n; i-- > 0;) { acc += double (s.l[i]) * s.l[i] + double (s.r[i]) * s.r[i]; e[i] = acc; }
    if (acc <= 0) return 0;
    const double total = e[0];
    int t5 = -1, t25 = -1;
    for (size_t i = 0; i < n; ++i) {
        const double db = 10.0 * std::log10 (std::max (1e-30, e[i] / total));
        if (t5 < 0 && db <= -5.0) t5 = static_cast<int> (i);
        if (t25 < 0 && db <= -25.0) { t25 = static_cast<int> (i); break; }
    }
    if (t5 < 0 || t25 < 0) return 999.0f;
    return static_cast<float> (3.0 * (t25 - t5) / double (rate)); // 20 dB * 3 = 60 dB
}

struct Profile { float rt60, centroid, density, correlation, early, energy; };

static Profile analyse (const Stereo& s, int rate)
{
    Profile p {};
    p.rt60 = estimateRt60 (s, rate);
    // Spectral centroid proxy: ratio of first-difference energy to signal energy (higher = brighter).
    double e = 0, d = 0, lr = 0, ll = 0, rr = 0, early = 0;
    for (size_t i = 1; i < s.l.size(); ++i) {
        const double x = s.l[i], y = s.r[i];
        e += x * x + y * y;
        const double dx = x - s.l[i - 1], dy = y - s.r[i - 1];
        d += dx * dx + dy * dy;
        lr += x * y; ll += x * x; rr += y * y;
        if (i < static_cast<size_t> (0.08 * rate)) early += x * x + y * y;
    }
    p.energy = static_cast<float> (e);
    p.centroid = static_cast<float> (std::sqrt (d / std::max (1e-30, e)) * rate / (2.0 * pi));
    p.correlation = static_cast<float> (lr / std::sqrt (std::max (1e-30, ll * rr)));
    p.early = static_cast<float> (early / std::max (1e-30, e));
    // Echo density: fraction of 1 ms windows (20-120 ms) with non-negligible energy.
    int dense = 0, windows = 0;
    const int w = rate / 1000;
    for (int start = static_cast<int> (0.02 * rate); start + w < static_cast<int> (0.12 * rate); start += w) {
        double we = 0; for (int i = start; i < start + w; ++i) we += double (s.l[static_cast<size_t> (i)]) * s.l[static_cast<size_t> (i)];
        ++windows; if (we > 1e-9) ++dense;
    }
    p.density = windows ? float (dense) / float (windows) : 0.0f;
    return p;
}

static bool allFinite (const Stereo& s, float limit, float* peakOut = nullptr)
{
    float peak = 0;
    for (size_t i = 0; i < s.l.size(); ++i) {
        if (! std::isfinite (s.l[i]) || ! std::isfinite (s.r[i])) return false;
        peak = std::max ({ peak, std::abs (s.l[i]), std::abs (s.r[i]) });
    }
    if (peakOut) *peakOut = peak;
    return peak <= limit;
}

int main (int argc, char** argv)
{
    const std::string outDir = argc > 1 ? argv[1] : "";
    const int rate = 48000;
    ReverbChain chain;
    std::map<int, Profile> profiles;

    std::printf ("== Impulse responses (48 kHz, wet only)\n");
    std::printf ("%-13s %8s %9s %8s %8s %8s %10s\n", "algorithm", "RT60", "centroid", "density", "corrLR", "early%", "energy");
    for (int a = 0; a < numAlgorithms; ++a) {
        const auto alg = static_cast<Algorithm> (a);
        auto s = defaults (alg);
        const int frames = rate * (alg == Algorithm::infinite ? 14 : 7);
        auto ir = render (chain, s, rate, frames, 512, impulse);
        float peak = 0;
        check (allFinite (ir, 8.0f, &peak), std::string (algorithmName (alg)) + " IR finite/bounded");
        const auto p = analyse (ir, rate);
        profiles[a] = p;
        std::printf ("%-13s %8.2f %9.0f %8.2f %8.2f %8.1f %10.3f\n", algorithmName (alg), p.rt60, p.centroid,
                     p.density, p.correlation, 100.0f * p.early, p.energy);
        if (! outDir.empty()) writeWav (outDir + "/ir_" + algorithmSlug (alg) + ".wav", ir, rate);
        check (p.energy > 1e-3f, std::string (algorithmName (alg)) + " produces a tail");
        check (std::abs (p.correlation) < 0.9f, std::string (algorithmName (alg)) + " stereo is decorrelated");
    }
    // RT60 accuracy for the "physical" algorithms.
    for (auto a : { Algorithm::hall, Algorithm::room, Algorithm::plate }) {
        const float target = defaults (a).engine.decay;
        const float got = profiles[static_cast<int> (a)].rt60;
        check (got > target * 0.6f && got < target * 1.5f,
               std::string (algorithmName (a)) + " RT60 " + std::to_string (got) + " vs " + std::to_string (target));
    }
    // Distinctness: every pair differs clearly in at least one descriptor.
    for (int a = 0; a < numAlgorithms; ++a)
        for (int b = a + 1; b < numAlgorithms; ++b) {
            const auto& x = profiles[a]; const auto& y = profiles[b];
            const float dRt = std::abs (std::log (std::max (0.01f, x.rt60) / std::max (0.01f, y.rt60)));
            const float dC = std::abs (std::log (std::max (1.0f, x.centroid) / std::max (1.0f, y.centroid)));
            const float dE = std::abs (x.early - y.early) + std::abs (x.density - y.density) + std::abs (x.correlation - y.correlation);
            check (dRt > 0.15f || dC > 0.12f || dE > 0.12f,
                   std::string ("distinct ") + algorithmName ((Algorithm) a) + " / " + algorithmName ((Algorithm) b));
        }

    std::printf ("== Decay parameter tracks RT60 (Hall)\n");
    for (float d : { 0.5f, 2.0f, 8.0f }) {
        auto s = defaults (Algorithm::hall); s.engine.decay = d;
        auto ir = render (chain, s, rate, static_cast<int> (rate * std::max (3.0f, d * 1.6f)), 512, impulse);
        const float got = estimateRt60 (ir, rate);
        std::printf ("  decay %.1f s -> RT60 %.2f s\n", d, got);
        check (got > d * 0.55f && got < d * 1.6f, "Hall RT60 tracks decay " + std::to_string (d));
    }

    std::printf ("== Stability at extreme settings (20 s noise bursts)\n");
    for (int a = 0; a < numAlgorithms; ++a) {
        const auto alg = static_cast<Algorithm> (a);
        for (int variant = 0; variant < 3; ++variant) {
            auto s = defaults (alg);
            s.engine.decay = 60.0f; s.engine.size = variant == 0 ? 2.0f : 0.0f; s.engine.diffusion = 1.0f;
            s.engine.feedback = 1.0f; s.engine.shimmer = 1.0f; s.engine.shimmerOn = true; s.engine.modDepth = 1.0f;
            s.engine.modRate = variant == 2 ? 5.0f : 0.5f; s.engine.dampingHz = 20000.0f; s.engine.early = 2.0f; s.engine.late = 2.0f;
            s.engine.pitch = variant == 1 ? -24.0f : 24.0f; s.engine.grain = 1.0f; s.engine.stereoMod = 1.0f;
            s.engine.vintageMode = static_cast<VintageMode> (variant);
            s.engine.quality = static_cast<Quality> (variant);
            auto out = render (chain, s, rate, rate * 20, 480, [] (int i, float& l, float& r) {
                const bool on = (i / 24000) % 4 == 0;
                l = on ? 0.5f * noise() : 0.0f; r = on ? 0.5f * noise() : 0.0f;
            });
            float peak = 0;
            const bool ok = allFinite (out, 12.0f, &peak);
            // Late window must not be growing: last 2 s not louder than the loudest earlier 2 s + 6 dB.
            double lastE = 0, maxE = 0;
            for (int w = 0; w < 10; ++w) {
                double e = 0;
                for (int i = w * 2 * rate; i < (w + 1) * 2 * rate; ++i) e += double (out.l[static_cast<size_t> (i)]) * out.l[static_cast<size_t> (i)];
                if (w == 9) lastE = e; else maxE = std::max (maxE, e);
            }
            check (ok, std::string (algorithmName (alg)) + " finite/bounded at extremes, variant " + std::to_string (variant) + " peak " + std::to_string (peak));
            check (lastE <= maxE * 4.0 + 1e-6, std::string (algorithmName (alg)) + " no runaway growth, variant " + std::to_string (variant));
        }
    }

    std::printf ("== Freeze holds energy (10 s)\n");
    for (auto alg : { Algorithm::hall, Algorithm::plate, Algorithm::infinite, Algorithm::room }) {
        auto s = defaults (alg);
        auto out = render (chain, s, rate, rate * 12, 512, [] (int i, float& l, float& r) {
            l = i < rate / 2 ? 0.3f * noise() : 0.0f; r = i < rate / 2 ? 0.3f * noise() : 0.0f; },
            [] (int off, ChainSettings& c) { c.engine.freeze = off > rate * 6 / 10 ? 1.0f : 0.0f; });
        const auto energyAt = [&out] (int startSec) {
            double e = 0;
            for (int i = startSec * rate; i < (startSec + 1) * rate; ++i) e += double (out.l[static_cast<size_t> (i)]) * out.l[static_cast<size_t> (i)];
            return e;
        };
        const double e2 = energyAt (2), e10 = energyAt (10);
        const double ratioDb = 10.0 * std::log10 (std::max (1e-30, e10) / std::max (1e-30, e2));
        std::printf ("  %-9s energy change 2 s -> 10 s: %+.1f dB\n", algorithmName (alg), ratioDb);
        check (e2 > 1e-6 && ratioDb > -6.0 && ratioDb < 3.0, std::string (algorithmName (alg)) + " freeze keeps energy");
    }

    std::printf ("== Silence, denormals and decay to zero\n");
    for (int a = 0; a < numAlgorithms; ++a) {
        auto s = defaults (static_cast<Algorithm> (a));
        auto out = render (chain, s, rate, rate * 2, 512, [] (int, float& l, float& r) { l = r = 0.0f; });
        float peak = 0; allFinite (out, 1.0f, &peak);
        check (peak == 0.0f, std::string (algorithmName ((Algorithm) a)) + " silence in -> silence out");
        auto s2 = defaults (static_cast<Algorithm> (a)); s2.engine.decay = 0.3f;
        auto tail = render (chain, s2, rate, rate * 12, 512, impulse);
        float last = 0;
        for (size_t i = tail.l.size() - static_cast<size_t> (rate); i < tail.l.size(); ++i) last = std::max (last, std::abs (tail.l[i]));
        check (last < 1e-4f, std::string (algorithmName ((Algorithm) a)) + " short decay dies away (" + std::to_string (last) + ")");
    }

    std::printf ("== Host block size independence\n");
    for (auto alg : { Algorithm::hall, Algorithm::vintage, Algorithm::experimental }) {
        auto s = defaults (alg);
        auto src = [] (int i, float& l, float& r) { l = std::sin (0.01f * static_cast<float> (i)) * ((i / 9000) % 2 ? 0.0f : 0.5f); r = l * 0.7f; };
        auto a = render (chain, s, rate, rate * 2, 512, src);
        auto b = render (chain, s, rate, rate * 2, 37, src);
        float maxDiff = 0;
        for (size_t i = 0; i < a.l.size(); ++i) maxDiff = std::max (maxDiff, std::abs (a.l[i] - b.l[i]));
        std::printf ("  %-12s max diff 512 vs 37: %.2e\n", algorithmName (alg), maxDiff);
        check (maxDiff < 2e-3f, std::string (algorithmName (alg)) + " block size independent");
    }

    std::printf ("== Algorithm switching and automation are click-free\n");
    {
        // Steady sine through the reverb; switch algorithm every 1.5 s. A click shows up as a
        // sample-to-sample jump far above the steady-state maximum.
        auto s = defaults (Algorithm::hall); s.mix = 0.5f;
        auto src = [] (int i, float& l, float& r) { l = r = 0.3f * std::sin (0.0573f * static_cast<float> (i)); };
        // Reference: the largest step any algorithm produces on its own in steady state.
        float steadyJump = 0;
        for (int a = 0; a < numAlgorithms; ++a) {
            auto sa = s; sa.algorithm = static_cast<Algorithm> (a);
            auto steady = render (chain, sa, rate, rate * 3, 256, src);
            for (size_t i = static_cast<size_t> (rate); i < steady.l.size(); ++i) steadyJump = std::max (steadyJump, std::abs (steady.l[i] - steady.l[i - 1]));
        }
        auto switched = render (chain, s, rate, rate * 14, 256, src, [] (int off, ChainSettings& c) {
            c.algorithm = static_cast<Algorithm> ((off / (rate * 3 / 2)) % numAlgorithms);
            c.engine.decay = 1.0f + 3.0f * std::sin (off * 1e-5f) * std::sin (off * 1e-5f);   // continuous automation
            c.mix = 0.3f + 0.4f * std::abs (std::sin (off * 2e-6f));
            c.width = 0.5f + std::abs (std::sin (off * 3e-6f));
            c.engine.size = 0.5f + std::abs (std::sin (off * 1.3e-6f));
            c.predelayMs = 20.0f + 100.0f * std::abs (std::sin (off * 7e-7f));
        });
        float jump = 0;
        for (size_t i = static_cast<size_t> (rate); i < switched.l.size(); ++i) jump = std::max (jump, std::abs (switched.l[i] - switched.l[i - 1]));
        std::printf ("  max step steady %.4f, while switching/automating %.4f\n", steadyJump, jump);
        check (allFinite (switched, 4.0f), "switching output finite");
        check (jump < steadyJump * 1.5f + 0.01f, "no clicks when switching algorithms / automating");
        if (! outDir.empty()) writeWav (outDir + "/switching.wav", switched, rate);
    }

    std::printf ("== Bypass policies, mono, sample rates\n");
    {
        auto s = defaults (Algorithm::hall); s.mix = 0.5f;
        auto src = [] (int i, float& l, float& r) { l = r = i < 4800 ? 0.5f * noise() : 0.0f; };
        auto cut = render (chain, s, rate, rate * 2, 256, src, [] (int off, ChainSettings& c) { c.bypass = off > 9600; c.spillover = false; });
        float after = 0; for (int i = rate; i < 2 * rate; ++i) after = std::max (after, std::abs (cut.l[static_cast<size_t> (i)]));
        check (after == 0.0f, "cut bypass: tail stops, dry passes");
        auto spill = render (chain, s, rate, rate * 2, 256, src, [] (int off, ChainSettings& c) { c.bypass = off > 9600; c.spillover = true; });
        float tail = 0; for (int i = rate / 2; i < rate; ++i) tail = std::max (tail, std::abs (spill.l[static_cast<size_t> (i)]));
        check (tail > 1e-3f, "spillover bypass: tail keeps ringing");

        // Mono in place
        chain.setSettings (defaults (Algorithm::plate));
        chain.prepare (rate, 256);
        std::vector<float> mono (static_cast<size_t> (rate), 0.0f); mono[0] = 1.0f;
        float* ch[1] { mono.data() };
        chain.process (ch, 1, rate);
        bool ok = true; for (float v : mono) ok = ok && std::isfinite (v);
        check (ok && std::abs (mono[static_cast<size_t> (rate / 2)]) < 1.0f, "mono processing");

        for (int sr : { 44100, 96000, 192000 }) {
            auto ir = render (chain, defaults (Algorithm::hall), sr, sr * 4, 1024, impulse);
            const float rt = estimateRt60 (ir, sr);
            std::printf ("  %6d Hz: RT60 %.2f s\n", sr, rt);
            check (allFinite (ir, 8.0f) && rt > 1.5f && rt < 3.8f, "Hall at " + std::to_string (sr) + " Hz");
        }
    }

    std::printf ("\n%d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
