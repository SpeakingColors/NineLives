// Tests of the sound engine without JUCE. Run: sh tests/run.sh
#include "nl/Dsp.h"
#include "nl/Assistant.h"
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
    { Engine e; e.prepare (FS); CHECK (e.latency() == e.max.latency() + Warmth::latency() + Repair::latency(), "engine latency adds up"); }
    // 19. low end punch: zero leaves the sound alone, full punch tucks a loud low note
    {
        auto lv = [&] (float punch) { LowEnd w; w.prepare (FS); w.punch = punch; double e = 0; for (int i = 0; i < 44100; ++i) { float l = 0.5f * (float) std::sin (2 * kPi * 60.0 * i / FS), r = l; w.process (l, r); if (i > 22050) e += (double) l * l; } return 10 * std::log10 (e / 22050.0 + 1e-20); };
        const double a = lv (0), b = lv (100); CHECK (a - b > 1.0, "low end punch 100 tucks a loud 60 Hz note by only %.2f dB", a - b);
    }
    // 20. genre targets: 20 curves, each centred, and the hardstyle low bump is there
    {
        using namespace as; CHECK (genres().size() == 20, "genre count %d", (int) genres().size());
        for (size_t g = 0; g < genres().size(); ++g) { const Target t = genreTarget ((int) g); double s = 0; int n = 0; for (int i = 0; i < NB; ++i) if (bandHz (i) >= 100 && bandHz (i) <= 8000) { s += t.bands[i]; ++n; } CHECK (std::abs (s / n) < 1e-3, "genre %s mean %.4f", genres()[g].id, s / n); }
        const Target h = genreTarget (1); auto at = [&] (float f) { int b = 0; for (int i = 0; i < NB; ++i) if (std::abs (std::log2 (as::bandHz (i) / f)) < std::abs (std::log2 (as::bandHz (b) / f))) b = i; return h.bands[b]; };
        CHECK (at (55) > at (1000), "hardstyle low bump missing: %.2f vs %.2f", at (55), at (1000)); CHECK (at (12000) < at (1000) - 6, "hardstyle top not rolled off: %.2f", at (12000));
    }
    // 21. analysis: independent pink noise is flat per band with side equal to mid; a mono track has no side; levels are read correctly
    {
        using namespace as; Pink pa, pb; pb.g.seed (77); Buf b; b.fs = FS; for (int i = 0; i < 44100 * 10; ++i) { b.L.push_back (0.2f * pa.next()); b.R.push_back (0.2f * pb.next()); }
        const Analysis a = analyze (b); CHECK (a.ok, "analysis failed");
        double mx = 0; for (int i = 0; i < NB; ++i) if (bandHz (i) >= 150 && bandHz (i) <= 8000) mx = std::max (mx, (double) std::abs (a.bands[i])); CHECK (mx < 2.5, "pink noise band deviates %.2f dB from flat", mx);
        for (int r = 1; r < 4; ++r) CHECK (a.side[r] > 0.7f && a.side[r] < 1.4f, "uncorrelated side/mid in region %d is %.2f", r, a.side[r]);
        Buf m = b; m.R = m.L; const Analysis am = analyze (m); for (int r = 0; r < 4; ++r) CHECK (am.side[r] < 1e-3f, "mono side/mid in region %d is %.5f", r, am.side[r]);
        Buf sn; sn.fs = FS; for (int i = 0; i < 44100 * 4; ++i) { const float x = db2g (-20.0f) * (float) std::sin (2 * kPi * 997 * i / FS); sn.L.push_back (x); sn.R.push_back (x); }
        const Analysis asn = analyze (sn); CHECK (std::abs (asn.lufs - (-20.0f)) < 0.3f, "analysis LUFS %.2f", asn.lufs); CHECK (std::abs (asn.peak - (-20.0f)) < 0.5f, "analysis true peak %.2f", asn.peak);
        Buf silent; silent.fs = FS; silent.L.assign (44100, 0.0f); silent.R.assign (44100, 0.0f); CHECK (! analyze (silent).ok, "silence should not be analysed"); Buf tiny; tiny.fs = FS; tiny.L.assign (100, 0.1f); tiny.R.assign (100, 0.1f); CHECK (! analyze (tiny).ok, "too short to analyse");
    }
    // 22. EQ fit follows a wanted curve over the whole spectrum
    {
        using namespace as; Eq eq; static const float F[8] = { 45, 110, 250, 550, 1200, 2600, 5200, 11000 };
        for (int i = 0; i < 8; ++i) { eq.p[i].f = F[i]; eq.p[i].g = 0; eq.p[i].q = (i == 0 || i == 7) ? 0.7f : 0.9f; eq.p[i].type = i == 0 ? 1 : i == 7 ? 2 : 0; eq.p[i].on = true; }
        float want[NB], got[NB]; for (int j = 0; j < NB; ++j) want[j] = clampv (-2.0f * std::log2 (bandHz (j) / 1000.0f) * 0.8f, -6.0f, 6.0f); fitEQ (eq, want, 6.0f); eqCurve (eq, got);
        double err = 0; int n = 0; for (int j = 0; j < NB; ++j) if (bandHz (j) >= 50 && bandHz (j) <= 10000) { err += std::abs (want[j] - got[j]); ++n; } CHECK (err / n < 0.9, "EQ fit mean error %.2f dB", err / n);
        for (int i = 0; i < 8; ++i) CHECK (std::abs (eq.p[i].g) <= 6.0f + 1e-4f, "EQ fit gain %.2f out of limit", eq.p[i].g);
    }
    // 23. the plain-maths Maximizer agrees with the real one (loudness within half a dB)
    {
        using namespace as; Pink pa, pb; pb.g.seed (77); Buf b; b.fs = FS; for (int i = 0; i < 44100 * 3; ++i) { const float k = (i % 22050) < 2000 ? 1.0f : 0.35f; b.L.push_back (0.25f * k * pa.next()); b.R.push_back (0.25f * k * pb.next()); }
        Maximizer m; m.gain = 8; m.clip = 40; m.ceil = -1; m.mode = 1; std::vector<float> oL, oR; const MaxStats st = simMax (b, m, oL, oR);
        Buf real = render (Engine(), b, false); (void) real; Maximizer rm = m; rm.on = true; rm.prepare (FS); Loudness ld; ld.prepare (FS);
        for (size_t i = 0; i < b.size(); ++i) { float l = b.L[i], r = b.R[i]; rm.process (l, r); ld.process (l, r); }
        CHECK (std::abs (st.lufs - ld.integ) < 0.5f, "simMax %.2f LUFS, real Maximizer %.2f", st.lufs, ld.integ); CHECK (st.clipPk > 0.0f && st.limAvg > 0.0f, "simMax statistics empty");
        CHECK (rm.cEn > 0 && rm.cErr > 0 && rm.lim.gSum > 0, "Maximizer statistics empty");
    }
    // 24. the assistant end to end: all modules set, tone closer to the target, loudness lands on the target, peaks stay under the ceiling
    {
        using namespace as; Pink pa, pb, pc; pb.g.seed (77); Buf b; b.fs = FS; const size_t N = 44100 * 3;
        for (size_t i = 0; i < N; ++i) { const double t = (double) i / FS, ph = std::fmod (t, 0.5); const float kick = 0.5f * (float) (std::exp (-ph / 0.08) * std::sin (2 * kPi * 55.0 * ph)), m = 0.06f * pa.next(), s = 0.02f * pb.next(); b.L.push_back (m + s + kick); b.R.push_back (m - s + kick); }
        (void) pc; Engine e; e.prepare (FS); Macros ma; ma.lufs = -9.0f; Report rep; const Target t = genreTarget (1);
        apply (e, analyze (b), b, t, ma, true, rep);
        CHECK (rep.changed.size() == 8, "assistant touched %d modules", (int) rep.changed.size()); CHECK (e.max.on && e.max.gain > 0, "maximizer push %.1f", e.max.gain); CHECK (std::abs (e.max.ceil - (-2.0f)) < 1e-3f, "ceiling %.1f", e.max.ceil);
        CHECK (rep.fitDone && rep.fitAfter <= rep.fitBefore + 1e-3f, "tone fit %.2f before, %.2f after", rep.fitBefore, rep.fitAfter);
        const Buf out = render (e, b, true); const float lu = integratedLufs (out); CHECK (std::abs (lu - ma.lufs) < 0.6f, "assistant loudness %.2f LUFS, wanted %.1f", lu, ma.lufs); CHECK (std::abs (rep.measured - lu) < 0.6f, "report says %.2f, render says %.2f", rep.measured, lu);
        CHECK (truePeakDb (out) < e.max.ceil + 0.5f, "true peak %.2f over ceiling %.1f", truePeakDb (out), e.max.ceil);
        for (int i = 0; i < Eq::N; ++i) CHECK (std::abs (e.eq.p[i].g) <= 6.0f + 1e-4f, "assistant EQ gain %.2f", e.eq.p[i].g);
        // modules the person excludes stay as they were
        Engine e2; e2.prepare (FS); Macros m2; m2.eq = false; m2.max = false; m2.warm = false; Report r2; apply (e2, analyze (b), b, t, m2, true, r2);
        bool flat = true; for (auto& p : e2.eq.p) flat = flat && p.g == 0.0f; CHECK (flat, "excluded EQ was changed"); CHECK (! r2.loudDone && e2.max.gain == 0.0f, "excluded Maximizer was changed"); CHECK (! e2.warm.on || e2.warm.drive == Warmth().drive, "excluded Warmth was changed");
    }
    // 25. Repair: fixed delay, clean pass-through, hum notch, click removal, de-clip, azimuth
    {
        Repair r; r.prepare (FS); r.on = true; std::vector<float> h; for (int i = 0; i < 6000; ++i) { float l = i == 100 ? 0.5f : 0.0f, rr = l; r.process (l, rr); h.push_back (l); }
        size_t pk = 0; for (size_t i = 0; i < h.size(); ++i) if (std::abs (h[i]) > std::abs (h[pk])) pk = i; CHECK ((int) pk - 100 == Repair::latency(), "Repair impulse at +%d, latency %d", (int) pk - 100, Repair::latency());
        { Repair q; q.prepare (FS); q.on = true; std::vector<float> x; for (int i = 0; i < 44100; ++i) { float v = 0.3f * (float) std::sin (2 * kPi * 440 * i / FS), l = v, rr = v; q.process (l, rr); x.push_back (l); }
          double e = 0, ee = 0; for (int i = 20000; i < 40000; ++i) { const double ref = 0.3 * std::sin (2 * kPi * 440 * (i - Repair::latency()) / FS); e += (x[(size_t) i] - ref) * (x[(size_t) i] - ref); ee += ref * ref; } CHECK (10 * std::log10 (e / ee) < -80, "idle Repair is not transparent: %.1f dB", 10 * std::log10 (e / ee)); }
        { Pink pn; Repair q; q.prepare (FS); q.on = true; q.humOn = true; q.humF0 = 60; q.humDepth = 30; q.humHarm = 4; std::vector<float> x, y;
          for (int i = 0; i < 44100 * 3; ++i) { const float v = 0.1f * pn.next() + 0.1f * (float) std::sin (2 * kPi * 60 * i / FS), l = v, rr = v, a = l, b2 = rr; (void) a; (void) b2; float L = l, R = rr; q.process (L, R); x.push_back (v); y.push_back (L); }
          const double before = magAt (x, 60), after = magAt (y, 60); CHECK (20 * std::log10 (after / before) < -20, "hum only %.1f dB lower", 20 * std::log10 (after / before)); }
        { // click removal: a sparse click in a sine is gone, the sine around it is untouched
          Repair q; q.prepare (FS); q.on = true; q.clkOn = true; std::vector<float> x, y; for (int i = 0; i < 44100; ++i) { float v = 0.3f * (float) std::sin (2 * kPi * 300 * i / FS); if (i == 20000) v += 0.6f; if (i == 30000 || i == 30001) v -= 0.5f; float L = v, R = v; q.process (L, R); x.push_back (v); y.push_back (L); }
          double worst = 0; for (int i = 19990; i < 20010; ++i) worst = std::max (worst, (double) std::abs (y[(size_t) (i + Repair::latency())] - 0.3 * std::sin (2 * kPi * 300 * i / FS))); CHECK (worst < 0.05, "click left %.3f", worst);
          double w2 = 0; for (int i = 29990; i < 30012; ++i) w2 = std::max (w2, (double) std::abs (y[(size_t) (i + Repair::latency())] - 0.3 * std::sin (2 * kPi * 300 * i / FS))); CHECK (w2 < 0.05, "two sample click left %.3f", w2);
          double far = 0; for (int i = 6000; i < 19000; ++i) far = std::max (far, (double) std::abs (y[(size_t) (i + Repair::latency())] - x[(size_t) i])); CHECK (far < 1e-3, "clean audio changed by %.5f", far); }
        { // de-clip: a loud sine clipped at 0.6 is rebuilt above the clip level and closer to the original
          Repair q; q.prepare (FS); q.on = true; q.clipOn = true; std::vector<float> y, ref; for (int i = 0; i < 44100; ++i) { const float o = 0.9f * (float) std::sin (2 * kPi * 200 * i / FS), v = clampv (o, -0.6f, 0.6f); float L = v, R = v; q.process (L, R); y.push_back (L); ref.push_back (o); }
          double eIn = 0, eOut = 0; float mx = 0; for (int i = 8000; i < 40000; ++i) { const float c = clampv (ref[(size_t) i], -0.6f, 0.6f), o = y[(size_t) (i + Repair::latency())]; eIn += (c - ref[(size_t) i]) * (c - ref[(size_t) i]); eOut += (o - ref[(size_t) i]) * (o - ref[(size_t) i]); mx = std::max (mx, std::abs (o)); }
          CHECK (eOut < eIn * 0.6, "de-clip error %.4f vs clipped %.4f", eOut, eIn); CHECK (mx > 0.65f, "de-clip peak only %.2f", mx); }
        { // azimuth: a right channel 6 samples late is lined up again
          Repair q; q.prepare (FS); q.on = true; q.azOn = true; q.azLag = 6; Pink pn; std::vector<float> src; for (int i = 0; i < 20000; ++i) src.push_back (0.2f * pn.next()); double d0 = 0, d1 = 0; std::vector<float> oL, oR;
          for (int i = 0; i < 20000; ++i) { float L = src[(size_t) i], R = i >= 6 ? src[(size_t) (i - 6)] : 0.0f; q.process (L, R); oL.push_back (L); oR.push_back (R); }
          for (int i = 8000; i < 18000; ++i) { d0 += std::abs (src[(size_t) i] - (i >= 6 ? src[(size_t) (i - 6)] : 0.0f)); d1 += std::abs (oL[(size_t) i] - oR[(size_t) i]); } CHECK (d1 < d0 * 0.05, "azimuth left %.3f of %.3f", d1, d0); }
    }
    // 26. Repair de-noise: learned hiss goes down, a tone stays; the scan finds hum, clicks, clipping, whines and a time offset
    {
        Pink pa, pb; pb.g.seed (5); as::Buf b; b.fs = FS; const size_t N = 44100 * 8; for (size_t i = 0; i < N; ++i) { const double t = (double) i / FS; const bool on = std::fmod (t, 2.0) < 1.0; const float tone = on ? 0.2f * (float) std::sin (2 * kPi * 1000 * t) : 0.0f; b.L.push_back (tone + 0.01f * pa.next()); b.R.push_back (tone + 0.01f * pb.next()); }
        const std::vector<float> nz = as::learnNoise (b); Repair q; q.prepare (FS); q.on = true; q.dnOn = true; q.dnAmt = 18; q.dnSens = 50; q.noise = nz.data(); q.noiseBins = (int) nz.size();
        std::vector<float> o; for (size_t i = 0; i < N; ++i) { float L = b.L[i], R = b.R[i]; q.process (L, R); o.push_back (L); }
        std::vector<float> qi (b.L.begin() + 44100 * 5 + 22050, b.L.begin() + 44100 * 6 + 22050 - 1), qo (o.begin() + 44100 * 5 + 22050 + Repair::latency(), o.begin() + 44100 * 6 + 22050 - 1 + Repair::latency()); // a quiet second (t 5.5 to 6.5 mixes; use 6.0 to 7.0 below)
        std::vector<float> ni (b.L.begin() + 44100 * 7 + 10000, b.L.begin() + 44100 * 7 + 30000), no (o.begin() + 44100 * 7 + 10000 + Repair::latency(), o.begin() + 44100 * 7 + 30000 + Repair::latency()); // t 7.2 to 7.7 is silent apart from hiss
        CHECK (rmsDb (no, 0, no.size()) < rmsDb (ni, 0, ni.size()) - 9, "de-noise: hiss %.1f dB to %.1f dB", rmsDb (ni, 0, ni.size()), rmsDb (no, 0, no.size()));
        std::vector<float> ti (b.L.begin() + 44100 * 4 + 5000, b.L.begin() + 44100 * 4 + 25000), to (o.begin() + 44100 * 4 + 5000 + Repair::latency(), o.begin() + 44100 * 4 + 25000 + Repair::latency()); // t 4.11 to 4.57 has the tone
        CHECK (std::abs (rmsDb (to, 0, to.size()) - rmsDb (ti, 0, ti.size())) < 1.5, "de-noise changed the tone by %.2f dB", rmsDb (to, 0, to.size()) - rmsDb (ti, 0, ti.size())); (void) qi; (void) qo;
    }
    {
        Pink pa, pb; pb.g.seed (9); as::Buf b; b.fs = FS; const size_t N = 44100 * 10; for (size_t i = 0; i < N; ++i) { const double t = (double) i / FS; const float music = 0.15f * (float) (std::sin (2 * kPi * 220 * t) * (0.5 + 0.5 * std::sin (2 * kPi * 0.7 * t))), hum = 0.02f * (float) (std::sin (2 * kPi * 50 * t) + 0.6 * std::sin (2 * kPi * 100 * t)), whine = 0.01f * (float) std::sin (2 * kPi * 7000 * t), n = 0.003f; b.L.push_back (music + hum + whine + n * pa.next()); b.R.push_back (music + hum + whine + n * pb.next()); }
        for (size_t k = 0; k < 12; ++k) { b.L[44100 + k * 30000] += 0.7f; }
        for (size_t k = 0; k < 6; ++k) for (int j = 0; j < 8; ++j) { b.L[200000 + k * 50000 + (size_t) j] = 0.5f; b.R[200000 + k * 50000 + (size_t) j] = 0.5f; }
        const as::Scan sc = as::scanIssues (b); CHECK (sc.ok, "scan failed"); CHECK (std::abs (sc.humHz - 50.0f) < 0.5f && sc.humDb > 6.0f, "hum %.1f Hz %.1f dB", sc.humHz, sc.humDb); CHECK (sc.clicks >= 8, "clicks found %d", sc.clicks);
        bool whine = false; for (auto& w : sc.whines) whine = whine || std::abs (w.first - 7000.0f) < 30.0f; CHECK (whine, "7 kHz whine not found (%d found)", (int) sc.whines.size());
        Repair r; const auto F = as::repairFromScan (sc, r, true); CHECK (r.on && r.humOn && r.clkOn && r.toneOn, "scan did not switch the tools on"); CHECK (std::abs (r.humF0 - 50.0f) < 0.5f, "hum set to %.1f", r.humF0); CHECK (F.size() >= 8, "findings %d", (int) F.size());
        as::Buf clean; clean.fs = FS; for (size_t i = 0; i < N; ++i) { const double t = (double) i / FS; const float v = 0.15f * (float) (std::sin (2 * kPi * 220 * t) + 0.5 * std::sin (2 * kPi * 331 * t)); clean.L.push_back (v); clean.R.push_back (v * 0.9f); }
        const as::Scan sc2 = as::scanIssues (clean); Repair r2; as::repairFromScan (sc2, r2, true); CHECK (! r2.humOn && ! r2.clkOn && ! r2.clipOn && ! r2.dnOn, "clean music flagged: hum %d click %d clip %d noise %d", r2.humOn, r2.clkOn, r2.clipOn, r2.dnOn);
        as::Buf off = clean; for (size_t i = 0; i < N; ++i) off.R[i] = i >= 5 ? clean.L[i - 5] : 0.0f; const as::Scan sc3 = as::scanIssues (off); CHECK (std::abs (sc3.azLag - 5) <= 1, "offset found %d", sc3.azLag);
    }
    // 27. module order: a new order really changes the chain, is the same as starting with it, never clicks and refuses nonsense
    {
        auto setup = [] (Engine& e) { e.warm.on = true; e.warm.drive = 60; e.eq.p[1].g = 9; e.eq.p[1].f = 200; e.max.on = false; };
        const int eqLast[Engine::NM] = { 0, 2, 3, 4, 5, 6, 7, 1, 8 }, bad1[Engine::NM] = { 0, 1, 2, 3, 4, 5, 6, 8, 7 }, bad2[Engine::NM] = { 0, 0, 2, 3, 4, 5, 6, 7, 8 };
        CHECK (Engine::validOrder (eqLast) && ! Engine::validOrder (bad1) && ! Engine::validOrder (bad2), "order check");
        Engine a, b, c; for (Engine* e : { &a, &b, &c }) { setup (*e); e->prepare (FS); } for (int i = 0; i < Engine::NM; ++i) c.order[i] = eqLast[i];
        const size_t N = 44100; std::vector<float> A[2], B[2], C[2]; for (auto* o : { A, B, C }) for (int ch = 0; ch < 2; ++ch) { o[ch].resize (N); for (size_t i = 0; i < N; ++i) o[ch][i] = 0.3f * (float) std::sin (2 * kPi * 200 * (double) i / FS); }
        for (size_t p = 0; p < N; p += 300) { const int n = (int) std::min<size_t> (300, N - p); if (p == 15000) b.setOrder (eqLast); a.process (&A[0][p], &A[1][p], n); b.process (&B[0][p], &B[1][p], n); c.process (&C[0][p], &C[1][p], n); }
        double dAB = 0, dBC = 0; float stepA = 0, stepB = 0; for (size_t i = 30000; i < N; ++i) { dAB += std::abs (A[0][i] - B[0][i]); dBC += std::abs (B[0][i] - C[0][i]); }
        for (size_t i = 10000; i < N; ++i) { stepA = std::max (stepA, std::max (std::abs (A[0][i] - A[0][i - 1]), std::abs (C[0][i] - C[0][i - 1]))); stepB = std::max (stepB, std::abs (B[0][i] - B[0][i - 1])); }
        CHECK (dAB / 14100 > 0.005, "a new order changes nothing (%.5f)", dAB / 14100); CHECK (dBC / 14100 < 0.0005, "a new order while playing differs from starting with it (%.5f)", dBC / 14100); CHECK (stepB < stepA * 1.2f, "click at the order change: %.4f vs %.4f", stepB, stepA);
    }
    // 28. taps and Delta: the window sees the sound before and after one module, Delta is exactly the difference, and listening in does not change the sound
    {
        for (int m : { (int) Engine::mEq, (int) Engine::mWarm, (int) Engine::mMax })
        {
            Engine e, f; for (Engine* x : { &e, &f }) { x->eq.p[2].g = 6; x->warm.on = true; x->max.gain = 0; x->max.ceil = 0; x->prepare (FS); }
            const size_t N = 20000; std::vector<float> L (N), R (N), L2, t[4], d[2]; Pink pk; for (size_t i = 0; i < N; ++i) { L[i] = 0.1f * pk.next(); R[i] = 0.1f * pk.next(); } L2 = L; auto R2 = R;
            for (auto& v : t) v.resize (N); for (auto& v : d) v.resize (N); for (int i = 0; i < 4; ++i) e.tap[i] = t[i].data(); e.deltaOut[0] = d[0].data(); e.deltaOut[1] = d[1].data(); e.tapAt = m; e.delta = m;
            e.process (L.data(), R.data(), (int) N); f.process (L2.data(), R2.data(), (int) N); double diff = 0, err = 0; const size_t lat = m == Engine::mMax ? (size_t) e.max.latency() : m == Engine::mWarm ? (size_t) Warmth::latency() : 0;
            for (size_t i = 5000; i < N; ++i) { diff += std::abs (L[i] - L2[i]); err += std::abs (d[0][i] - (t[2][i] - t[0][i - lat])); }
            CHECK (diff == 0.0, "listening in changed the sound of module %d", m); CHECK (err < 1.0e-3, "Delta of module %d is not the difference (%.5f)", m, err);
        }
        Engine e; e.eq.on = false; e.prepare (FS); std::vector<float> L (8000, 0.1f), R (8000, 0.1f), d[2]; for (auto& v : d) v.assign (8000, 1.0f); e.delta = Engine::mEq; e.deltaOut[0] = d[0].data(); e.deltaOut[1] = d[1].data(); e.process (L.data(), R.data(), 8000); CHECK (d[0][7000] == 0.0f, "Delta of a module that is off must be silent");
    }
    std::printf (fails ? "%d test(s) FAILED\n" : "all core tests passed\n", fails); return fails ? 1 : 0;
}
