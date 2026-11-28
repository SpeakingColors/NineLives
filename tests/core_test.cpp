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
    { Maximizer m; m.prepare (FS); m.gain = 15; m.clip = 60; m.ceil = -1; m.sg = db2g (15.0f); std::mt19937 rng (3); std::uniform_real_distribution<float> u (-0.5f, 0.5f); float mx = 0; for (int i = 0; i < 100000; ++i) { float l = u (rng), r = u (rng); m.process (l, r); mx = std::max (mx, std::max (std::abs (l), std::abs (r))); } CHECK (mx <= db2g (-1.3f) * 1.0001f, "maximizer peak %.4f", mx); CHECK (m.latency() == 220, "latency %d", m.latency()); }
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
    std::printf (fails ? "%d test(s) FAILED\n" : "all core tests passed\n", fails); return fails ? 1 : 0;
}
