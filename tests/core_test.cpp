// Tests of the sound engine without JUCE. Run: sh tests/run.sh
#include "nl/Dsp.h"
#include <cstdio>
#include <random>
using namespace nl;
static int fails = 0;
#define CHECK(c, ...) do { if (! (c)) { ++fails; std::printf ("FAIL %s:%d  ", __FILE__, __LINE__); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)
static const double FS = 44100;

template <typename F> static float sineGainDb (F&& proc, double f, float amp = 0.1f)
{
    const int n = 44100; double e = 0; for (int i = 0; i < n; ++i) { float l = amp * (float) std::sin (2 * kPi * f * i / FS), r = l; proc (l, r); if (i > n / 2) e += (double) l * l; }
    return (float) (10 * std::log10 (e / (n / 2 - 1) / (amp * amp / 2.0)));
}
template <typename F> static float thdPct (F&& proc, double f, float amp)
{
    const int n = 88200, N = 32768; std::vector<float> y ((size_t) N);
    for (int i = 0; i < n; ++i) { float l = amp * (float) std::sin (2 * kPi * f * i / FS), r = l; proc (l, r); if (i >= n - N) y[(size_t) (i - (n - N))] = l; }
    auto mag2 = [&] (double fr) { double re = 0, im = 0; for (int i = 0; i < N; ++i) { const double w = 0.5 - 0.5 * std::cos (2 * kPi * i / N); re += y[(size_t) i] * w * std::cos (2 * kPi * fr * i / FS); im += y[(size_t) i] * w * std::sin (2 * kPi * fr * i / FS); } return re * re + im * im; };
    double h = 0; for (int k = 2; k <= 7; ++k) h += mag2 (f * k); return (float) (100 * std::sqrt (h / mag2 (f)));
}


static double magAt (const std::vector<float>& y, double f) // Hann windowed single-frequency magnitude (peak amplitude of a sine)
{
    const size_t N = y.size(); double re = 0, im = 0, ws = 0;
    for (size_t i = 0; i < N; ++i) { const double w = 0.5 - 0.5 * std::cos (2 * kPi * (double) i / (double) N); re += y[i] * w * std::cos (2 * kPi * f * (double) i / FS); im += y[i] * w * std::sin (2 * kPi * f * (double) i / FS); ws += w; }
    return 2.0 * std::sqrt (re * re + im * im) / ws;
}
static double rmsDb (const std::vector<float>& y, size_t a, size_t b) { double e = 0; for (size_t i = a; i < b; ++i) e += (double) y[i] * y[i]; return 10 * std::log10 (e / (double) (b - a) + 1e-30); }
struct Pink { std::mt19937 g { 11 }; std::uniform_real_distribution<float> u { -1, 1 }; float b0 = 0, b1 = 0, b2 = 0, b3 = 0, b4 = 0, b5 = 0, b6 = 0;
    float next() { const float w = u (g); b0 = 0.99886f * b0 + w * 0.0555179f; b1 = 0.99332f * b1 + w * 0.0750759f; b2 = 0.96900f * b2 + w * 0.1538520f; b3 = 0.86650f * b3 + w * 0.3104856f; b4 = 0.55000f * b4 + w * 0.5329522f; b5 = -0.7616f * b5 - w * 0.0168980f; const float p = b0 + b1 + b2 + b3 + b4 + b5 + b6 + w * 0.5362f; b6 = w * 0.115926f; return p; } };
static float pinkRms() { Pink p; double e = 0; for (int i = 0; i < 200000; ++i) { const float v = p.next(); e += (double) v * v; } return (float) std::sqrt (e / 200000.0); }

int main()
{
    // 1. the four bands add up flat (this was wrong in the first mockups: Q given in the wrong unit)
    for (double f : { 40.0, 120.0, 300.0, 800.0, 2000.0, 5000.0, 12000.0 })
    {
        Split4 s; s.set (FS, 120, 800, 5000);
        const float g = sineGainDb ([&] (float& l, float& r) { float b[4]; s.tick (l, 0, b); l = b[0] + b[1] + b[2] + b[3]; r = l; }, f);
        CHECK (std::abs (g) < 0.05f, "split sum at %.0f Hz is %.3f dB", f, g);
    }
    // 2. modules at their default settings do not change level or tone
    for (double f : { 60.0, 250.0, 1000.0, 6000.0 })
    {
        { Width w; w.prepare (FS); const float g = sineGainDb ([&] (float& l, float& r) { w.process (l, r); }, f); CHECK (std::abs (g) < 0.05f, "width default at %.0f Hz %.3f dB", f, g); }
        { Warmth w; w.prepare (FS); w.on = true; const float g = sineGainDb ([&] (float& l, float& r) { w.process (l, r); }, f, 0.02f); CHECK (std::abs (g) < 0.2f, "warmth default at %.0f Hz %.3f dB", f, g); }
        { LowEnd w; w.prepare (FS); const float g = sineGainDb ([&] (float& l, float& r) { w.process (l, r); }, f); CHECK (std::abs (g) < 0.05f, "low end default at %.0f Hz %.3f dB", f, g); }
        { Eq e; e.prepare (FS); for (int i = 0; i < 8; ++i) e.p[i].f = 100.0f * (float) std::pow (2.0, i); const float g = sineGainDb ([&] (float& l, float& r) { e.process (l, r); }, f); CHECK (std::abs (g) < 0.05f, "eq flat at %.0f Hz %.3f dB", f, g); }
    }
    // 3. EQ: a bell gives its gain at its centre; a dynamic band moves only above the threshold
    { Eq e; e.prepare (FS); e.p[3].f = 1000; e.p[3].g = 6; e.p[3].q = 1; const float g = sineGainDb ([&] (float& l, float& r) { e.process (l, r); }, 1000); CHECK (std::abs (g - 6) < 0.1f, "bell +6 gives %.2f", g); }
    { Eq e; e.prepare (FS); e.p[3].f = 1000; e.p[3].dyn = true; e.p[3].dr = -6; e.p[3].th = -30;
      const float quiet = sineGainDb ([&] (float& l, float& r) { e.process (l, r); }, 1000, 0.003f);
      Eq e2; e2.prepare (FS); e2.p[3] = e.p[3]; const float loudG = sineGainDb ([&] (float& l, float& r) { e2.process (l, r); }, 1000, 0.5f);
      CHECK (std::abs (quiet) < 0.2f, "dynamic band acts below threshold: %.2f", quiet); CHECK (loudG < -5.0f && loudG > -6.5f, "dynamic band full range: %.2f", loudG); }
    // 4. limiter: output never goes over the threshold, on noise bursts and on a sudden full-scale hit
    {
        Limiter lim; lim.prepare (FS); std::mt19937 rng (7); std::uniform_real_distribution<float> u (-1, 1); const float thr = db2g (-2.0f), rc = 1 - std::exp (-1.0f / (0.07f * (float) FS)); float mx = 0;
        for (int i = 0; i < 200000; ++i) { const float burst = (i / 5000) % 3 == 0 ? 4.0f : 0.05f; float l = u (rng) * burst, r = u (rng) * burst; if (i == 100000) l = 8.0f; lim.process (l, r, thr, rc); mx = std::max (mx, std::max (std::abs (l), std::abs (r))); }
        CHECK (mx <= thr * 1.0001f, "limiter overshoot: %.4f over %.4f", mx, thr);
    }
    // 5. limiter on a steady tone pushed 10 dB: almost no distortion (the old compressor-based one gave about 2 percent)
    { Maximizer m; m.prepare (FS); m.gain = 10; m.ceil = -2; m.sg = db2g (10.0f); const float t = thdPct ([&] (float& l, float& r) { m.process (l, r); }, 60, 0.4f); CHECK (t < 0.2f, "limiter THD at 60 Hz %.3f%%", t); }
    // 6. clipper: nothing above its level, and quiet audio is untouched
    { const float T = db2g (-1.0f), t = 0.94f * T; for (float x = -8; x <= 8; x += 0.01f) CHECK (std::abs (softClip (x, T, t)) <= T * 1.0001f, "clip over at %.2f", x); CHECK (softClip (0.3f, T, t) == 0.3f, "clip changes quiet audio"); }
    // 7. maximizer with clipper: holds the ceiling and reports latency
    { Maximizer m; m.prepare (FS); m.gain = 15; m.clip = 60; m.ceil = -1; m.sg = db2g (15.0f); std::mt19937 rng (3); std::uniform_real_distribution<float> u (-0.5f, 0.5f); float mx = 0; for (int i = 0; i < 100000; ++i) { float l = u (rng), r = u (rng); m.process (l, r); mx = std::max (mx, std::max (std::abs (l), std::abs (r))); } CHECK (mx <= db2g (-1.3f) * 1.0001f, "maximizer peak %.4f", mx); CHECK (m.latency() == 220 + Os4::latency(), "latency %d", m.latency()); }
    // 8. warmth: the focus band colours only its own area; a band set to 0 percent stays clean
    { Warmth w; w.prepare (FS); w.on = true; for (auto& a : w.amt) a = 0; w.foOn = true; w.foF = 3000; w.foQ = 4; w.foDrive = 80; w.foMix = 100; w.foMode = 2;
      const float in = thdPct ([&] (float& l, float& r) { w.process (l, r); }, 3000, 0.5f); Warmth w2 = w; w2.prepare (FS); const float outb = thdPct ([&] (float& l, float& r) { w2.process (l, r); }, 300, 0.5f);
      CHECK (in > 5.0f, "focus adds too little at 3 kHz: %.2f%%", in); CHECK (outb < 0.05f, "focus leaks to 300 Hz: %.3f%%", outb); }
    // 9. width: 0 percent makes a band mono, 100 percent leaves a side-only signal alone
    { Width w; w.prepare (FS); for (auto& v : w.w) v = 0; double e = 0; for (int i = 0; i < 44100; ++i) { float l = 0.3f * (float) std::sin (2 * kPi * 1000 * i / FS), r = -l; w.process (l, r); if (i > 22050) e += (double) l * l; } CHECK (e < 1e-6, "width 0 leaves side energy %.3g", e); }
    // 10. loudness meter: a 1 kHz stereo sine at -20 dBFS reads about -20 LUFS minus 3 dB crest... (BS.1770: 0 dBFS sine in both channels = 0 LUFS, so RMS -23 dBFS per channel reads -20 LUFS)
    { Loudness m; m.prepare (FS); const float a = db2g (-20.0f); for (int i = 0; i < 44100 * 5; ++i) { const float x = a * (float) std::sin (2 * kPi * 997 * i / FS); m.process (x, x); } CHECK (std::abs (m.integ - (-20.0f)) < 0.3f, "LUFS of -20 dBFS stereo sine: %.2f", m.integ); CHECK (std::abs (m.mom - (-20.0f)) < 0.3f, "momentary %.2f", m.mom); }
    // 11. true peak: a sine at a quarter of the sample rate with 45 degree phase has sample peaks 3 dB under its real peak
    { TruePeak t; for (int i = 0; i < 4000; ++i) { const float x = (float) std::sin (2 * kPi * 0.25 * i + kPi / 4); t.process (x, x); } CHECK (g2db (t.peak) > -0.5f && g2db (t.peak) < 0.5f, "true peak %.2f dB", g2db (t.peak)); }
    // 12. whole chain at defaults: no level change apart from nothing happening, and it never produces NaN
    { Engine e; e.prepare (FS); std::vector<float> L (44100), R (44100); for (size_t i = 0; i < L.size(); ++i) L[i] = R[i] = 0.1f * (float) std::sin (2 * kPi * 440 * (double) i / FS); e.process (L.data(), R.data(), (int) L.size()); double en = 0; bool bad = false; for (size_t i = 22050; i < L.size(); ++i) { en += (double) L[i] * L[i]; bad = bad || ! std::isfinite (L[i]); } const double db = 10 * std::log10 (en / 22050.0 / 0.005); CHECK (! bad, "NaN in chain"); CHECK (std::abs (db) < 0.1, "chain default gain %.3f dB", db); }

    // 13. oversampler: exact delay, flat in the audio band, no aliasing when a hard clipper runs inside it
    {
        Os4 o; float u[4]; std::vector<float> h; for (int i = 0; i < 600; ++i) { o.up (i == 100 ? 1.0f : 0.0f, u); h.push_back (o.down (u)); }
        size_t pk = 0; for (size_t i = 0; i < h.size(); ++i) if (std::abs (h[i]) > std::abs (h[pk])) pk = i;
        CHECK ((int) pk == 100 + Os4::latency(), "Os4 impulse peak at %d, reported latency %d", (int) pk - 100, Os4::latency()); CHECK (std::abs (h[pk] - 1.0f) < 0.03f, "Os4 impulse peak height %.3f", h[pk]);
        for (double f : { 1000.0, 8000.0, 16000.0, 19000.0 })
        {
            Os4 q; std::vector<float> y; for (int i = 0; i < 44100; ++i) { float v = 0.5f * (float) std::sin (2 * kPi * f * i / FS); q.up (v, u); y.push_back (q.down (u)); }
            std::vector<float> t (y.begin() + 4096, y.begin() + 4096 + 32768); const double g = 20 * std::log10 (magAt (t, f) / 0.5);
            CHECK (std::abs (g) < (f > 18000 ? 0.6 : 0.15), "Os4 gain at %.0f Hz is %.3f dB", f, g);
        }
        const float T = 0.2f, tk = 0.05f; std::vector<float> a, b; Os4 q; Os2<97> unusedX; (void) unusedX;
        for (int i = 0; i < 80000; ++i) { const float v = 0.8f * (float) std::sin (2 * kPi * 15000.0 * i / FS); a.push_back (softClip (v, T, tk)); q.up (v, u); for (auto& z : u) z = softClip (z, T, tk); b.push_back (q.down (u)); }
        std::vector<float> ta (a.end() - 32768, a.end()), tb (b.end() - 32768, b.end());
        const double alBase = 20 * std::log10 (magAt (ta, 900.0) / magAt (ta, 15000.0)), alOs = 20 * std::log10 (magAt (tb, 900.0) / magAt (tb, 15000.0));
        CHECK (alBase > -40.0, "test setup: base rate alias only %.1f dBc", alBase); CHECK (alOs < -60.0, "oversampled clipper alias %.1f dBc (base rate %.1f)", alOs, alBase);
    }
    // 14. Softer Paws: pulls a sharp peak down, leaves a smooth pink spectrum alone, depth 0 does nothing, lets go afterwards
    {
        const float nr = 0.03f / pinkRms(); const size_t N = 44100 * 4;
        auto run = [&] (float depth, float tone, std::vector<float>* outp) { SofterPaws sp; sp.prepare (FS); sp.on = true; sp.depth = depth; Pink pk; std::vector<float> y (N), x (N);
            for (size_t i = 0; i < N; ++i) { float v = nr * pk.next() + tone * (float) std::sin (2 * kPi * 3000.0 * (double) i / FS), l = v, r = v; sp.process (l, r); y[i] = l; x[i] = v; } if (outp) *outp = x; return y; };
        std::vector<float> xin, y0 = run (0.0f, 0.05f, &xin); double md = 0; for (size_t i = 0; i < N; ++i) md = std::max (md, (double) std::abs (y0[i] - xin[i])); CHECK (md < 1.0e-4, "Softer Paws depth 0 changes the signal by %.2g", md);
        std::vector<float> yn = run (100.0f, 0.0f, &xin); const double dn = rmsDb (yn, N - 44100, N) - rmsDb (xin, N - 44100, N); CHECK (std::abs (dn) < 1.2, "Softer Paws on plain pink noise changes level by %.2f dB", dn);
        std::vector<float> yt = run (100.0f, 0.05f, &xin); std::vector<float> a (xin.end() - 32768, xin.end()), b (yt.end() - 32768, yt.end()); const double cut = 20 * std::log10 (magAt (b, 3000.0) / magAt (a, 3000.0));
        CHECK (cut < -3.0, "Softer Paws only cut the 3 kHz peak by %.2f dB", cut);
        std::vector<float> a2 (xin.end() - 32768, xin.end()), b2 (yt.end() - 32768, yt.end()); const double side = 20 * std::log10 (magAt (b2, 9000.0) / magAt (a2, 9000.0)); CHECK (std::abs (side) < 1.5, "Softer Paws changed 9 kHz by %.2f dB", side);
        SofterPaws sp; sp.prepare (FS); sp.on = true; sp.depth = 100; sp.rel = 150; Pink pk; float mxRed = 0; for (size_t i = 0; i < N * 2; ++i) { float v = nr * pk.next() + (i < N ? 0.05f * (float) std::sin (2 * kPi * 3000.0 * (double) i / FS) : 0.0f), l = v, r = v; sp.process (l, r); if (i == N - 1) for (float v2 : sp.red) mxRed = std::max (mxRed, v2); }
        float after = 0; for (float v2 : sp.red) after = std::max (after, v2); CHECK (mxRed > 3.0f, "reduction while the peak is there: %.2f dB", mxRed); CHECK (after < 1.5f, "reduction left %.2f dB after the peak is gone", after);
    }
    // 15. ClawShaper: punch lets the start of a hit through and tucks the body; sustain lifts the tail; both at zero change nothing
    {
        auto burst = [&] (float punch, float sus, bool decay) { ClawShaper c; c.prepare (FS); c.on = true; c.punch = punch; c.sus = sus; std::vector<float> y; const size_t N = 44100;
            for (size_t i = 0; i < N; ++i) { const double t = (double) i / FS; float v = (decay ? 0.5f * (float) std::exp (-t / 0.15) : 0.3f) * (float) std::sin (2 * kPi * 200.0 * t), l = v, r = v; c.process (l, r); y.push_back (l); } return y; };
        auto z = burst (0, 0, false); double md = 0; for (size_t i = 0; i < z.size(); ++i) md = std::max (md, (double) std::abs (z[i] - 0.3f * (float) std::sin (2 * kPi * 200.0 * (double) i / FS))); CHECK (md < 1e-5, "ClawShaper at zero changes the signal by %.2g", md);
        auto p0 = burst (0, 0, false), p1 = burst (100, 0, false); const double r0 = rmsDb (p0, 220, 1100) - rmsDb (p0, 8800, 17600), r1 = rmsDb (p1, 220, 1100) - rmsDb (p1, 8800, 17600);
        CHECK (std::abs (r0) < 0.5, "start/body ratio with punch 0: %.2f dB", r0); CHECK (r1 > 6.0, "punch 100 start/body ratio only %.2f dB", r1);
        auto s0 = burst (0, 0, true), s1 = burst (0, 100, true); const double d0 = rmsDb (s0, 880, 2640) - rmsDb (s0, 17640, 19400), d1 = rmsDb (s1, 880, 2640) - rmsDb (s1, 17640, 19400);
        CHECK (d0 - d1 > 3.0, "sustain 100 lifts the tail by only %.2f dB (decay %.1f dB vs %.1f dB)", d0 - d1, d0, d1);
    }
    // 16. Rebalance: flat at zero; bass, vocals and drums move their own part
    {
        for (double f : { 40.0, 150.0, 400.0, 1500.0, 7000.0 }) { Rebalance rb; rb.prepare (FS); const float g = sineGainDb ([&] (float& l, float& r) { rb.process (l, r); }, f); CHECK (std::abs (g) < 0.05f, "Rebalance at zero changes %.0f Hz by %.3f dB", f, g); }
        auto gainAt = [&] (int part, float db, double f, bool side) { Rebalance rb; rb.g[part] = db; rb.prepare (FS); return sineGainDb ([&] (float& l, float& r) { if (side) r = -l; rb.process (l, r); }, f); };
        const float b60 = gainAt (2, 6, 60, false), b4k = gainAt (2, 6, 4000, false); CHECK (b60 > 5.0f, "bass +6 moves 60 Hz by %.2f dB", b60); CHECK (std::abs (b4k) < 0.3f, "bass +6 moves 4 kHz by %.2f dB", b4k);
        const float v1 = gainAt (0, 6, 1000, false), vs = gainAt (0, 6, 1000, true); CHECK (v1 > 5.0f, "vocals +6 moves the centre at 1 kHz by %.2f dB", v1); CHECK (std::abs (vs) < 0.3f, "vocals +6 moves the side at 1 kHz by %.2f dB", vs);
        const float d8 = gainAt (1, 6, 8000, false), d1k = gainAt (1, 6, 1000, false); CHECK (d8 > 5.0f, "drums +6 moves 8 kHz by %.2f dB", d8); CHECK (std::abs (d1k) < 0.3f, "drums +6 moves 1 kHz by %.2f dB", d1k);
    }
    // 17. Warmth is delay compensated: off it is a plain delay; on it keeps the same delay and does not alias hard
    {
        Warmth w; w.prepare (FS); std::vector<float> h; for (int i = 0; i < 400; ++i) { float l = i == 50 ? 0.5f : 0.0f, r = l; w.process (l, r); h.push_back (l); }
        size_t pk = 0; for (size_t i = 0; i < h.size(); ++i) if (std::abs (h[i]) > std::abs (h[pk])) pk = i; CHECK ((int) pk == 50 + Warmth::latency() && std::abs (h[pk] - 0.5f) < 1e-6f, "Warmth off: peak at %d (latency %d), height %.4f", (int) pk - 50, Warmth::latency(), h[pk]);
        Warmth q; q.prepare (FS); q.on = true; q.mode = 1; q.drive = 40; q.dry = 0; q.wet = 100; std::vector<float> y; for (int i = 0; i < 90000; ++i) { float l = 0.3f * (float) std::sin (2 * kPi * 12000.0 * i / FS), r = l; q.process (l, r); y.push_back (l); }
        std::vector<float> t (y.end() - 32768, y.end()); const double al = 20 * std::log10 (magAt (t, 8100.0) / magAt (t, 12000.0)); CHECK (al < -50.0, "Warmth alias at 8.1 kHz is %.1f dBc", al);
    }
    // 18. the whole chain reports the latency it really has (measured with the maximizer, the only part that must be a pure delay at defaults)
    { Maximizer m; m.prepare (FS); std::vector<float> h; for (int i = 0; i < 1200; ++i) { float l = i == 100 ? 0.3f : 0.0f, r = l; m.process (l, r); h.push_back (l); } size_t pk = 0; for (size_t i = 0; i < h.size(); ++i) if (std::abs (h[i]) > std::abs (h[pk])) pk = i; CHECK ((int) pk == 100 + m.latency(), "maximizer impulse at %d, reports %d", (int) pk - 100, m.latency()); }
    { Engine e; e.prepare (FS); CHECK (e.latency() == e.max.latency() + Warmth::latency(), "engine latency adds up"); }
    std::printf (fails ? "%d test(s) FAILED\n" : "all core tests passed\n", fails); return fails ? 1 : 0;
}
