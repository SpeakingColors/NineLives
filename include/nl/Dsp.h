// Nine Lives sound engine (pure C++17, no JUCE, no allocation after prepare()).
// Mirrors the approved mockup's engine: same crossovers, clipper curve and lookahead limiter.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <vector>

namespace nl
{
constexpr double kPi = 3.14159265358979323846;
inline float db2g (float d) { return std::pow (10.0f, d / 20.0f); }
inline float g2db (float g) { return 20.0f * std::log10 (std::max (g, 1.0e-10f)); }
template <typename T> inline T clampv (T v, T lo, T hi) { return v < lo ? lo : (v > hi ? hi : v); }

// ---------------------------------------------------------------- biquad (RBJ cookbook, transposed direct form 2, stereo)
struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    double z1[2] = { 0, 0 }, z2[2] = { 0, 0 };
    void reset() { z1[0] = z1[1] = z2[0] = z2[1] = 0; }
    inline float tick (float x, int ch)
    {
        const double y = b0 * x + z1[ch];
        z1[ch] = b1 * x - a1 * y + z2[ch];
        z2[ch] = b2 * x - a2 * y;
        return (float) y;
    }
    void set (double B0, double B1, double B2, double A0, double A1, double A2) { b0 = B0 / A0; b1 = B1 / A0; b2 = B2 / A0; a1 = A1 / A0; a2 = A2 / A0; }
    void lowpass (double fs, double f, double q)  { const double w = 2 * kPi * clampv (f, 10.0, fs * 0.49) / fs, c = std::cos (w), al = std::sin (w) / (2 * q); set ((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al); }
    void highpass (double fs, double f, double q) { const double w = 2 * kPi * clampv (f, 10.0, fs * 0.49) / fs, c = std::cos (w), al = std::sin (w) / (2 * q); set ((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al); }
    void bandpass (double fs, double f, double q) { const double w = 2 * kPi * clampv (f, 10.0, fs * 0.49) / fs, c = std::cos (w), al = std::sin (w) / (2 * q); set (al, 0, -al, 1 + al, -2 * c, 1 - al); }
    void allpass (double fs, double f, double q)  { const double w = 2 * kPi * clampv (f, 10.0, fs * 0.49) / fs, c = std::cos (w), al = std::sin (w) / (2 * q); set (1 - al, -2 * c, 1 + al, 1 + al, -2 * c, 1 - al); }
    void peaking (double fs, double f, double q, double gainDb)
    {
        const double A = std::pow (10.0, gainDb / 40.0), w = 2 * kPi * clampv (f, 10.0, fs * 0.49) / fs, c = std::cos (w), al = std::sin (w) / (2 * q);
        set (1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
    }
    void lowshelf (double fs, double f, double gainDb)
    {
        const double A = std::pow (10.0, gainDb / 40.0), w = 2 * kPi * clampv (f, 10.0, fs * 0.49) / fs, c = std::cos (w), al = std::sin (w) / 2 * std::sqrt (2.0), s = 2 * std::sqrt (A) * al;
        set (A * ((A + 1) - (A - 1) * c + s), 2 * A * ((A - 1) - (A + 1) * c), A * ((A + 1) - (A - 1) * c - s), (A + 1) + (A - 1) * c + s, -2 * ((A - 1) + (A + 1) * c), (A + 1) + (A - 1) * c - s);
    }
    void highshelf (double fs, double f, double gainDb)
    {
        const double A = std::pow (10.0, gainDb / 40.0), w = 2 * kPi * clampv (f, 10.0, fs * 0.49) / fs, c = std::cos (w), al = std::sin (w) / 2 * std::sqrt (2.0), s = 2 * std::sqrt (A) * al;
        set (A * ((A + 1) + (A - 1) * c + s), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - s), (A + 1) - (A - 1) * c + s, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - s);
    }
};

// ---------------------------------------------------------------- Linkwitz-Riley 24 dB/oct and the 4-band split (bands add up flat)
struct LR4
{
    Biquad a, b; bool high = false;
    void set (double fs, double f) { if (high) { a.highpass (fs, f, 0.70710678); b.highpass (fs, f, 0.70710678); } else { a.lowpass (fs, f, 0.70710678); b.lowpass (fs, f, 0.70710678); } }
    inline float tick (float x, int ch) { return b.tick (a.tick (x, ch), ch); }
    void reset() { a.reset(); b.reset(); }
};
struct Split4
{
    LR4 lp1, hp1, lp2, hp2, lp3, hp3; Biquad a2, a3, a3b; double x[3] = { 0, 0, 0 };
    Split4() { hp1.high = hp2.high = hp3.high = true; }
    void set (double fs, double x0, double x1, double x2)
    {
        if (x0 == x[0] && x1 == x[1] && x2 == x[2]) return;
        x[0] = x0; x[1] = x1; x[2] = x2;
        lp1.set (fs, x0); hp1.set (fs, x0); lp2.set (fs, x1); hp2.set (fs, x1); lp3.set (fs, x2); hp3.set (fs, x2);
        a2.allpass (fs, x1, 0.70710678); a3.allpass (fs, x2, 0.70710678); a3b.allpass (fs, x2, 0.70710678);
    }
    inline void tick (float in, int ch, float out[4])
    {
        const float lo = lp1.tick (in, ch), hi = hp1.tick (in, ch);
        out[0] = a3.tick (a2.tick (lo, ch), ch);
        out[1] = a3b.tick (lp2.tick (hi, ch), ch);
        const float h2 = hp2.tick (hi, ch);
        out[2] = lp3.tick (h2, ch); out[3] = hp3.tick (h2, ch);
    }
    void reset() { lp1.reset(); hp1.reset(); lp2.reset(); hp2.reset(); lp3.reset(); hp3.reset(); a2.reset(); a3.reset(); a3b.reset(); x[0] = -1; }
};

// ---------------------------------------------------------------- oversampling: linear phase half-band FIR stages (no allocation)
// Os2<N>: up 2x and down 2x. Even output samples are an exact delayed copy of the input, so the pair up+down delays by (N-1)/2 samples.
inline double bessel0 (double x) { double s = 1, t = 1; for (int k = 1; k < 40; ++k) { const double h = x / (2.0 * k); t *= h * h; s += t; } return s; }
template <int N>
struct Os2
{
    static_assert ((N - 1) % 4 == 0, "N-1 must be a multiple of 4");
    static constexpr int K = (N - 1) / 2, C = (N - 1) / 2;
    struct Taps
    {
        float odd[K];
        Taps()
        {
            double t[K], sum = 0;
            for (int k = 0; k < K; ++k)
            {
                const double d = (2 * k + 1) - C, r = d / C, w = bessel0 (7.857 * std::sqrt (std::max (0.0, 1 - r * r))) / bessel0 (7.857), x = 0.5 * d * kPi;
                t[k] = 0.5 * (std::sin (x) / x) * w; sum += t[k];
            }
            for (int k = 0; k < K; ++k) odd[k] = (float) (t[k] * 0.5 / sum);
        }
    };
    static const Taps& taps() { static const Taps t; return t; }
    static constexpr int latency() { return (N - 1) / 2; } // base-rate samples for up + down together
    float ub[2 * K] = {}, db[2 * N] = {}; int up_ = 0, dp = 0; const float* h = taps().odd;
    void reset() { for (auto& v : ub) v = 0; for (auto& v : db) v = 0; up_ = dp = 0; }
    inline void up (float x, float& e, float& o)
    {
        up_ = up_ == 0 ? K - 1 : up_ - 1; ub[up_] = ub[up_ + K] = x;
        const float* p = ub + up_; float s = 0; for (int k = 0; k < K; ++k) s += h[k] * p[k];
        e = p[K / 2]; o = 2.0f * s;
    }
    inline float down (float a0, float a1) // a0 is the older sample of the pair
    {
        dp = dp == 0 ? N - 1 : dp - 1; db[dp] = db[dp + N] = a0;
        const float* p = db + dp; float s = 0.5f * p[C]; for (int k = 0; k < K; ++k) s += h[k] * p[2 * k + 1];
        dp = dp == 0 ? N - 1 : dp - 1; db[dp] = db[dp + N] = a1;
        return s;
    }
};
struct Os4 // 4x: a sharp stage at the base rate, then a gentle stage at 2x
{
    Os2<97> a; Os2<21> b;
    static constexpr int latency() { return Os2<97>::latency() + Os2<21>::latency() / 2; }
    void reset() { a.reset(); b.reset(); }
    inline void up (float x, float u[4]) { float e, o; a.up (x, e, o); b.up (e, u[0], u[1]); b.up (o, u[2], u[3]); }
    inline float down (const float u[4]) { const float e = b.down (u[0], u[1]), o = b.down (u[2], u[3]); return a.down (e, o); }
};

// ---------------------------------------------------------------- compressor pieces shared by MultiPaw, ClawShaper and Rebalance
inline float compGrDb (float over, float ratio, float knee) // gain reduction in dB (0 or more), soft knee
{
    const float s = 1.0f - 1.0f / std::max (1.0f, ratio);
    if (knee <= 0.01f) return over > 0 ? over * s : 0.0f;
    if (2.0f * over < -knee) return 0.0f;
    if (2.0f * over > knee) return over * s;
    const float x = over + 0.5f * knee; return s * x * x / (2.0f * knee);
}
struct Comp // feed-forward peak compressor; the output gain includes the makeup mk (dB)
{
    float th = -24, ra = 2, kn = 6, at = 20, re = 150, mk = 0, gr = 0; double fs = 44100; float ca = 0, cr = 0, lat = -1, lre = -1;
    void prepare (double sr) { fs = sr; gr = 0; lat = lre = -1; }
    inline float gain (float pk)
    {
        if (at != lat) { lat = at; ca = 1.0f - std::exp (-1.0f / (0.001f * std::max (0.05f, at) * (float) fs)); }
        if (re != lre) { lre = re; cr = 1.0f - std::exp (-1.0f / (0.001f * std::max (1.0f, re) * (float) fs)); }
        const float want = compGrDb (g2db (pk) - th, ra, kn);
        gr += (want - gr) * (want > gr ? ca : cr);
        return db2g (mk - gr);
    }
};

// ---------------------------------------------------------------- EQ: low cut + 8 bands; any band can be dynamic (Gain at rest, Range above Threshold)
struct EqBand { float f = 1000, g = 0, q = 0.9f, th = -24, dr = 0; int type = 0; /* 0 bell, 1 low shelf, 2 high shelf */ bool on = true, dyn = false; };
struct Eq
{
    static constexpr int N = 8;
    EqBand p[N]; float hp = 15; bool on = true;
    double fs = 44100; Biquad bq[N], det[N], hp1, hp2; float env[N] = {}, k[N] = {}, lv[N] = {}; int cnt = 0; EqBand cur[N]; float curHp = -1; float lastK[N] = {};
    void prepare (double sr) { fs = sr; for (int i = 0; i < N; ++i) { bq[i].reset(); det[i].reset(); env[i] = 0; k[i] = 0; lv[i] = -120; cur[i].f = -1; } hp1.reset(); hp2.reset(); curHp = -1; cnt = 0; }
    void update (int i, bool force)
    {
        const EqBand& b = p[i]; EqBand& c = cur[i];
        const float gg = b.on ? b.g + (b.dyn ? b.dr * k[i] : 0.0f) : 0.0f;
        if (! force && c.f == b.f && c.q == b.q && c.type == b.type && c.g == gg) return;
        c.f = b.f; c.q = b.q; c.type = b.type; c.g = gg;
        if (b.type == 1) bq[i].lowshelf (fs, b.f, gg); else if (b.type == 2) bq[i].highshelf (fs, b.f, gg); else bq[i].peaking (fs, b.f, b.q, gg);
        det[i].bandpass (fs, b.f, std::max (0.5f, b.q));
    }
    inline void process (float& l, float& r)
    {
        if ((cnt++ & 31) == 0)
        {
            if (curHp != hp) { curHp = hp; hp1.highpass (fs, std::max (10.0f, hp), 0.70710678); hp2.highpass (fs, std::max (10.0f, hp), 0.70710678); }
            for (int i = 0; i < N; ++i) update (i, false);
        }
        const float m = 0.5f * (l + r), a = 1.0f - std::exp (-1.0f / (0.05f * (float) fs));
        for (int i = 0; i < N; ++i) if (p[i].dyn)
        {
            const float d = det[i].tick (m, 0); env[i] += (d * d - env[i]) * a;
            if ((cnt & 31) == 1)
            {
                lv[i] = 10.0f * std::log10 (env[i] + 1.0e-20f);
                const float want = clampv ((lv[i] - p[i].th) / 10.0f, 0.0f, 1.0f);
                k[i] += (want - k[i]) * (want > k[i] ? 0.5f : 0.08f);
            }
        }
        else k[i] = 0;
        if (! on) return;
        if (hp > 16.0f) { l = hp2.tick (hp1.tick (l, 0), 0); r = hp2.tick (hp1.tick (r, 1), 1); }
        for (int i = 0; i < N; ++i) { l = bq[i].tick (l, 0); r = bq[i].tick (r, 1); }
    }
};

// ---------------------------------------------------------------- Low End: mono below a frequency, balance, sub weight
struct LowEnd
{
    bool on = true; float mono = 110, bal = 0, sub = 0, punch = 0;
    double fs = 44100; LR4 lp, hp; Biquad subF; float cm = -1, cs = -99; Comp cp;
    LowEnd() { hp.high = true; }
    void prepare (double sr) { fs = sr; lp.reset(); hp.reset(); subF.reset(); cm = -1; cs = -99; cp.prepare (sr); cp.kn = 6; cp.at = 28; cp.re = 140; }
    inline void process (float& l, float& r)
    {
        if (! on) return;
        if (cm != mono) { cm = mono; lp.set (fs, std::max (20.0f, mono)); hp.set (fs, std::max (20.0f, mono)); }
        if (cs != sub) { cs = sub; subF.peaking (fs, 48.0, 1.1, sub); }
        const float sl = subF.tick (l, 0), sr = subF.tick (r, 1);
        float lo = 0.5f * (lp.tick (sl, 0) + lp.tick (sr, 1));
        if (punch > 0.0f) { const float p = punch / 100.0f; cp.th = -12.0f - 18.0f * p; cp.ra = 1.0f + 3.0f * p; cp.mk = 1.5f * p; lo *= cp.gain (std::abs (lo)); }
        lo *= db2g (bal);
        l = lo + hp.tick (sl, 0); r = lo + hp.tick (sr, 1);
    }
};

// ---------------------------------------------------------------- MultiPaw: 4-band compressor
struct MbBand { float th = -24, ra = 2, at = 20, re = 150, g = 0; };
struct MultiPaw
{
    bool on = false; float x[3] = { 120, 800, 5000 }; MbBand b[4];
    double fs = 44100; Split4 sp; float gr[4] = {};
    void prepare (double sr) { fs = sr; sp.reset(); for (auto& v : gr) v = 0; }
    inline void process (float& l, float& r)
    {
        if (! on) return;
        sp.set (fs, x[0], x[1], x[2]);
        float bl[4], br[4]; sp.tick (l, 0, bl); sp.tick (r, 1, br);
        float ol = 0, orr = 0;
        for (int i = 0; i < 4; ++i)
        {
            const float pk = std::max (std::abs (bl[i]), std::abs (br[i])), over = g2db (pk) - b[i].th;
            const float want = compGrDb (over, b[i].ra, 6.0f);
            const float c = 1.0f - std::exp (-1.0f / (0.001f * (want > gr[i] ? b[i].at : b[i].re) * (float) fs));
            gr[i] += (want - gr[i]) * c;
            const float g = db2g (b[i].g - gr[i]);
            ol += bl[i] * g; orr += br[i] * g;
        }
        l = ol; r = orr;
    }
};

// ---------------------------------------------------------------- Rebalance (stand-in split: bass under 150 Hz, drums above 5 kHz, vocals = the centre between 250 Hz and 5 kHz, other = the rest; a stem model replaces this later)
// The parts come from one crossover whose bands add up flat, so a part moved by 6 dB really moves by 6 dB.
struct Rebalance
{
    bool on = true; float g[4] = {}, pc[4] = {}; // order: vocals, drums, bass, other; level in dB and punch in percent
    double fs = 44100; Split4 sp; Comp cp[4]; float sg[4] = { 1, 1, 1, 1 }, sq[4] = {}, cs = 0.002f, pk[4] = {}; // pk: peak of each part (before its gain) since the host last cleared it
    void prepare (double sr)
    {
        fs = sr; sp.reset();
        for (auto& c : cp) { c.prepare (sr); c.th = -48; c.kn = 6; c.at = 25; c.re = 120; }
        for (int i = 0; i < 4; ++i) { sg[i] = db2g (g[i]); sq[i] = pc[i] / 100.0f; }
        cs = 1.0f - std::exp (-1.0f / (0.01f * (float) fs));
    }
    inline void process (float& l, float& r)
    {
        if (! on) return;
        sp.set (fs, 150, 250, 5000);
        float bl[4], br[4]; sp.tick (l, 0, bl); sp.tick (r, 1, br);
        const float m = 0.5f * (bl[2] + br[2]);
        const float xl[4] = { m, bl[3], bl[0], bl[1] + (bl[2] - m) }, xr[4] = { m, br[3], br[0], br[1] + (br[2] - m) };
        float ol = 0, orr = 0;
        for (int i = 0; i < 4; ++i)
        {
            sg[i] += (db2g (g[i]) - sg[i]) * cs; sq[i] += (pc[i] / 100.0f - sq[i]) * cs;
            float a = xl[i], b = xr[i]; pk[i] = std::max (pk[i], std::max (std::abs (a), std::abs (b)));
            if (sq[i] > 0.0005f)
            {
                cp[i].ra = 1.0f + 5.0f * sq[i]; cp[i].mk = 9.0f * sq[i];
                const float gg = cp[i].gain (std::max (std::abs (a), std::abs (b))), k = sq[i];
                a += (a * gg - a) * k; b += (b * gg - b) * k;
            }
            ol += a * sg[i]; orr += b * sg[i];
        }
        l = ol; r = orr;
    }
};

// ---------------------------------------------------------------- Softer Paws: 24 fixed bands, each compared with its neighbours; only what pokes out is pulled down
struct SofterPaws
{
    static constexpr int N = 24;
    bool on = false; float depth = 30, sharp = 50, lo = 250, hi = 12000, att = 20, rel = 150;
    double fs = 44100; Biquad det[N], pk[N]; float env[N] = {}, red[N] = {}, app[N] = {}, ae[N] = {}, fk[N] = {}, qk[N] = {}, lv[N] = {};
    int cnt = 0; float cLo = -1, cHi = -1, cSh = -1; bool busy = false;
    void prepare (double sr)
    {
        fs = sr; cnt = 0; busy = false; cLo = cHi = cSh = -1;
        for (int k = 0; k < N; ++k) { det[k].reset(); pk[k].reset(); env[k] = 0; red[k] = 0; app[k] = 0; lv[k] = -120; }
    }
    void configure()
    {
        cLo = lo; cHi = hi; cSh = sharp;
        const double l0 = clampv<double> (lo, 20.0, fs * 0.2), h0 = clampv<double> (std::max<double> (hi, l0 * 1.5), 30.0, fs * 0.45);
        const double sp = std::log2 (h0 / l0) / N, q0 = clampv (1.0 / (std::pow (2.0, sp / 2) - std::pow (2.0, -sp / 2)), 0.7, 12.0);
        const double qp = clampv (1.0 / (std::pow (2.0, sp / 2) - std::pow (2.0, -sp / 2)) * (0.45 + 0.55 * sharp / 100.0), 0.7, 12.0);
        for (int k = 0; k < N; ++k)
        {
            fk[k] = (float) (l0 * std::pow (2.0, sp * (k + 0.5))); qk[k] = (float) qp;
            det[k].bandpass (fs, fk[k], q0);
            const double bw = fk[k] / q0, tau = clampv (3.0 / bw, 0.03, 0.12);
            ae[k] = (float) (1.0 - std::exp (-1.0 / (tau * fs)));
            pk[k].peaking (fs, fk[k], qk[k], -app[k]);
        }
    }
    void update()
    {
        const double l0 = clampv<double> (lo, 20.0, fs * 0.2), h0 = clampv<double> (std::max<double> (hi, l0 * 1.5), 30.0, fs * 0.45), sp = std::log2 (h0 / l0) / N;
        const int W = std::max (3, (int) std::lround ((1.2 - 0.6 * sharp / 100.0) / sp));
        for (int k = 0; k < N; ++k) lv[k] = 10.0f * std::log10 (env[k] + 1.0e-20f);
        const float dt = 32.0f / (float) fs, dEff = on ? depth / 100.0f : 0.0f; float mx = 0;
        for (int k = 0; k < N; ++k)
        {
            float sN = 0; int c = 0;
            for (int j = k - W; j <= k + W; ++j) if (j >= 0 && j < N && std::abs (j - k) > 1) { sN += lv[j]; ++c; }
            const float ex = c ? lv[k] - sN / (float) c - 6.0f : 0.0f, want = lv[k] > -85.0f ? std::min (9.0f, std::max (0.0f, ex) * 0.6f) * dEff : 0.0f;
            const float tau = std::max (0.005f, (want > red[k] ? att : rel) / 1000.0f);
            red[k] += (want - red[k]) * (1.0f - std::exp (-dt / tau));
            if (std::abs (red[k] - app[k]) > 0.01f) { pk[k].peaking (fs, fk[k], qk[k], -red[k]); app[k] = red[k]; }
            mx = std::max (mx, red[k]);
        }
        busy = mx > 0.02f;
    }
    inline void process (float& l, float& r)
    {
        if (! on && ! busy) return;
        if (cLo != lo || cHi != hi || cSh != sharp) configure();
        const float m = 0.5f * (l + r);
        for (int k = 0; k < N; ++k) { const float d = det[k].tick (m, 0); env[k] += (d * d - env[k]) * ae[k]; }
        if ((++cnt & 31) == 0) update();
        for (int k = 0; k < N; ++k) { l = pk[k].tick (l, 0); r = pk[k].tick (r, 1); }
    }
};

// ---------------------------------------------------------------- ClawShaper: punch (slow attack lets the hit through) and sustain (fast attack, long release lifts the tail)
struct ClawShaper
{
    bool on = false; float punch = 0, sus = 0, dry = 0, wet = 100; Comp c1, c2;
    void prepare (double sr) { c1.prepare (sr); c2.prepare (sr); c1.kn = c2.kn = 8; c1.at = 30; c1.re = 150; c2.at = 1; c2.re = 300; }
    inline void process (float& l, float& r)
    {
        if (! on) return;
        const float p = punch / 100.0f, s = sus / 100.0f;
        c1.th = -10.0f - 20.0f * p; c1.ra = 1.0f + 5.0f * p; c1.mk = 7.0f * p; c2.th = -10.0f - 20.0f * s; c2.ra = 1.0f + 5.0f * s; c2.mk = 7.0f * s;
        const float g1 = c1.gain (std::max (std::abs (l), std::abs (r))); float a = l * g1, b = r * g1;
        const float g2 = c2.gain (std::max (std::abs (a), std::abs (b))); a *= g2; b *= g2;
        l = l * dry / 100.0f + a * wet / 100.0f; r = r * dry / 100.0f + b * wet / 100.0f;
    }
};

// ---------------------------------------------------------------- Warmth: colour per band plus a narrow focus band
inline float satFn (int mode, float x) // 0 tape, 1 tube, 2 transistor
{
    if (mode == 1) { const float y = x + 0.18f * x * x; return std::tanh (y * 1.1f) / 1.1f - 0.02f * std::tanh (x * x); }
    if (mode == 2) return x / std::pow (1.0f + std::pow (std::abs (x), 2.5f), 1.0f / 2.5f);
    return std::tanh (x);
}
struct SatStage // level matched: a quiet signal comes out as loud as it went in
{
    int mode = -1; float drive = -1, g = 1, mk = 1;
    void set (int m, float d)
    {
        if (m == mode && d == drive) return;
        mode = m; drive = d; g = db2g (d * 0.18f);
        double a = 0, b = 0; for (int i = 0; i < 512; ++i) { const float x = 0.25f * (float) std::sin (2 * kPi * i / 512.0); a += x * x; const float y = satFn (m, x * g); b += y * y; }
        mk = (float) std::sqrt (a / std::max (b, 1.0e-20));
    }
    inline float tick (float x) const { return mk * satFn (mode, x * g); }
};
struct Warmth // the colour stages run at 2x the sample rate; the dry path goes through the same up and down filters, so nothing combs
{
    bool on = false; int mode = 0; float drive = 15, tone = 0, dry = 50, wet = 50, amt[4] = { 100, 100, 100, 100 };
    bool foOn = false; int foMode = 1; float foF = 3000, foQ = 3, foDrive = 40, foMix = 50;
    double fs = 44100; using Os = Os2<97>; static constexpr int LAT = Os::latency();
    Split4 sp; SatStage st[4], fst; Biquad toneF, bp; float cTone = -99, cF = -1, cQ = -1;
    Os os[2]; float dl[2][64] = {}; int di = 0; float mix = 0, cm = 0.002f;
    static constexpr int latency() { return LAT; }
    void prepare (double sr)
    {
        fs = sr; sp.reset(); toneF.reset(); bp.reset(); cTone = -99; cF = -1; cQ = -1; os[0].reset(); os[1].reset();
        for (auto& d : dl) for (auto& v : d) v = 0;
        di = 0; mix = 0; cm = 1.0f - std::exp (-1.0f / (0.02f * (float) sr));
    }
    inline void core (float& l, float& r) // one sample at the doubled rate
    {
        const double f2 = fs * 2.0;
        sp.set (f2, 120, 800, 5000);
        if (cTone != tone) { cTone = tone; toneF.highshelf (f2, 5000.0, tone); }
        float in[2] = { l, r }, out[2];
        for (int ch = 0; ch < 2; ++ch)
        {
            float b[4]; sp.tick (in[ch], ch, b); float d = 0, w = 0;
            for (int i = 0; i < 4; ++i)
            {
                const float a = amt[i] / 100.0f, wg = wet / 100.0f * std::min (1.0f, a);
                st[i].set (mode, clampv (drive * a, 0.0f, 100.0f));
                d += b[i] * (dry / 100.0f + wet / 100.0f - wg); w += st[i].tick (b[i]) * wg;
            }
            out[ch] = d + toneF.tick (w, ch);
        }
        if (foOn)
        {
            if (cF != foF || cQ != foQ) { cF = foF; cQ = foQ; bp.bandpass (f2, foF, foQ); }
            fst.set (foMode, foDrive);
            for (int ch = 0; ch < 2; ++ch) { const float x = bp.tick (out[ch], ch); out[ch] += (fst.tick (x) - x) * foMix / 100.0f; }
        }
        l = out[0]; r = out[1];
    }
    inline void process (float& l, float& r)
    {
        dl[0][di] = l; dl[1][di] = r; const int rd = (di + 64 - LAT) & 63; const float xl = dl[0][rd], xr = dl[1][rd]; di = (di + 1) & 63;
        mix += ((on ? 1.0f : 0.0f) - mix) * cm; if (! on && mix < 1.0e-4f) mix = 0.0f; if (on && mix > 0.9999f) mix = 1.0f;
        if (mix <= 0.0f) { l = xl; r = xr; return; }
        float l0, l1, r0, r1; os[0].up (l, l0, l1); os[1].up (r, r0, r1);
        core (l0, r0); core (l1, r1);
        const float pl = os[0].down (l0, l1), pr = os[1].down (r0, r1);
        l = xl + (pl - xl) * mix; r = xr + (pr - xr) * mix;
    }
};

// ---------------------------------------------------------------- Width per band (0 = mono, 1 = unchanged, 2 = double)
struct Width
{
    bool on = true; float x[3] = { 120, 800, 5000 }, w[4] = { 0, 100, 100, 100 };
    double fs = 44100; Split4 sp;
    void prepare (double sr) { fs = sr; sp.reset(); }
    inline void process (float& l, float& r)
    {
        if (! on) return;
        sp.set (fs, x[0], x[1], x[2]);
        float bl[4], br[4]; sp.tick (l, 0, bl); sp.tick (r, 1, br); float ol = 0, orr = 0;
        for (int i = 0; i < 4; ++i) { const float m = 0.5f * (bl[i] + br[i]), s = 0.5f * (bl[i] - br[i]) * w[i] / 100.0f; ol += m + s; orr += m - s; }
        l = ol; r = orr;
    }
};

// ---------------------------------------------------------------- Maximizer: clipper, then a lookahead limiter that cannot overshoot
inline float softClip (float x, float T, float t) { const float a = std::abs (x); if (a <= t) return x; const float y = t + (T - t) * std::tanh ((a - t) / (T - t)); return x < 0 ? -y : y; }
struct Limiter
{
    int N = 221; std::vector<float> d0, d1, gq, rq; std::vector<double> dq; int h = 0, t = 0, i = 0; double n = 0, rsum = 0, gSum = 0; float r = 1, minG = 1;
    void prepare (double fs, double lookSeconds = 0.005)
    {
        N = std::max (8, (int) std::lround (lookSeconds * fs));
        d0.assign ((size_t) N, 0.0f); d1.assign ((size_t) N, 0.0f); gq.assign ((size_t) N, 1.0f); rq.assign ((size_t) N, 1.0f); dq.assign ((size_t) N + 1, 0.0);
        h = t = i = 0; n = 0; rsum = N; r = 1; minG = 1; gSum = 0;
    }
    int latency() const { return N - 1; }
    inline void process (float& l, float& rr, float thr, float relCoef)
    {
        const int M = N + 1; const float pk = std::max (std::abs (l), std::abs (rr)), g = pk > thr ? thr / pk : 1.0f;
        const int qi = (int) std::fmod (n, (double) N); gq[(size_t) qi] = g;
        while (t != h && gq[(size_t) std::fmod (dq[(size_t) ((t - 1 + M) % M)], (double) N)] >= g) t = (t - 1 + M) % M;
        dq[(size_t) t] = n; t = (t + 1) % M; if (dq[(size_t) h] <= n - N) h = (h + 1) % M;
        const float mn = gq[(size_t) std::fmod (dq[(size_t) h], (double) N)];
        r = mn < r ? mn : r + (mn - r) * relCoef;
        rsum += r - rq[(size_t) i]; rq[(size_t) i] = r;
        if (i == 0) { rsum = 0; for (float v : rq) rsum += v; }
        const float sg = std::min (1.0f, (float) (rsum / N)); const int j = (i + 1) % N;
        const float ol = d0[(size_t) j] * sg, orr = d1[(size_t) j] * sg; d0[(size_t) i] = l; d1[(size_t) i] = rr; i = j; n += 1; if (sg < minG) minG = sg; gSum += sg;
        l = ol; rr = orr;
    }
};
struct Maximizer
{
    bool on = true; float gain = 0, clip = 0, ceil = -1, chr = 50; int mode = 0; /* 0 clean, 1 punch, 2 loud, 3 warm */ bool tp = true;
    double fs = 44100; Limiter lim; Os4 os[2]; float sg = 1, shave = 1; double cErr = 0, cEn = 0; // clipper statistics (energy removed, energy in) for the assistant
    void prepare (double sr) { fs = sr; lim.prepare (sr); os[0].reset(); os[1].reset(); sg = db2g (gain); cErr = cEn = 0; shave = 1; }
    int latency() const { return lim.latency() + Os4::latency(); }
    inline void process (float& l, float& r)
    {
        static constexpr float md[4] = { 0.6f, 0.35f, 0.25f, 0.9f }, kn[4] = { 0.8f, 0.94f, 0.94f, 0.6f };
        const float thrDb = ceil - (tp ? 0.3f : 0.0f), thr = db2g (thrDb), target = on ? db2g (gain) : 1.0f;
        sg += (target - sg) * 0.002f; l *= sg; r *= sg;
        // the clipper runs at 4x so the shaved tops do not fold back as aliasing; the up and down filters always run so the delay never changes
        float ul[4], ur[4]; os[0].up (l, ul); os[1].up (r, ur);
        if (on && clip > 0.0f)
        {
            const float T = db2g (thrDb + 9.0f * (1.0f - clip / 100.0f)), t = kn[mode & 3] * T;
            for (int i = 0; i < 4; ++i)
            {
                const float a = std::max (std::abs (ul[i]), std::abs (ur[i]));
                const float pl = ul[i], pr = ur[i];
                ul[i] = softClip (ul[i], T, t); ur[i] = softClip (ur[i], T, t);
                cErr += (double) (pl - ul[i]) * (pl - ul[i]) + (double) (pr - ur[i]) * (pr - ur[i]); cEn += (double) pl * pl + (double) pr * pr;
                const float b = std::max (std::abs (ul[i]), std::abs (ur[i])); if (a > b && b > 0 && a / b > shave) shave = a / b;
            }
        }
        l = os[0].down (ul); r = os[1].down (ur);
        const float rel = (0.02f + 0.2f * (chr / 100.0f)) * md[mode & 3];
        lim.process (l, r, on ? thr : 100.0f, 1.0f - std::exp (-1.0f / (rel * (float) fs)));
    }
};

// ---------------------------------------------------------------- Loudness (ITU-R BS.1770 K-weighting, 400 ms / 3 s / gated integrated) and peak
struct Loudness
{
    double fs = 44100; Biquad sh, hp; int blk = 4410, c = 0; double acc = 0; double ring[30] = {}; int ri = 0, filled = 0;
    static constexpr int HB = 760; double hist[HB] = {}; long long hcnt[HB] = {};
    float mom = -120, shortT = -120, integ = -120;
    void prepare (double sr)
    {
        fs = sr; blk = (int) std::lround (sr * 0.1);
        { const double f0 = 1681.974450955533, G = 3.999843853973347, Q = 0.7071752369554196, K = std::tan (kPi * f0 / fs), Vh = std::pow (10.0, G / 20.0), Vb = std::pow (Vh, 0.4996667741545416), a0 = 1 + K / Q + K * K;
          sh.set ((Vh + Vb * K / Q + K * K), 2 * (K * K - Vh), (Vh - Vb * K / Q + K * K), a0, 2 * (K * K - 1), (1 - K / Q + K * K)); }
        { const double f0 = 38.13547087602444, Q = 0.5003270373238773, K = std::tan (kPi * f0 / fs), a0 = 1 + K / Q + K * K; hp.set (1, -2, 1, a0, 2 * (K * K - 1), (1 - K / Q + K * K)); }
        reset();
    }
    void reset() { sh.reset(); hp.reset(); c = 0; acc = 0; ri = 0; filled = 0; for (auto& v : ring) v = 0; for (auto& v : hist) v = 0; for (auto& v : hcnt) v = 0; mom = shortT = integ = -120; }
    static float lk (double ms) { return (float) (-0.691 + 10.0 * std::log10 (ms + 1.0e-20)); }
    inline void process (float l, float r)
    {
        const float kl = hp.tick (sh.tick (l, 0), 0), kr = hp.tick (sh.tick (r, 1), 1); acc += (double) kl * kl + (double) kr * kr;
        if (++c < blk) return;
        ring[ri] = acc / blk; ri = (ri + 1) % 30; filled = std::min (30, filled + 1); c = 0; acc = 0;
        double m = 0; for (int j = 1; j <= 4; ++j) m += ring[(ri - j + 30) % 30]; m /= 4; mom = lk (m);
        double s = 0; for (int j = 0; j < filled; ++j) s += ring[j]; shortT = lk (s / std::max (1, filled));
        if (filled >= 4 && mom > -70.0f) { const int b = clampv ((int) ((mom + 70.0f) * 10.0f), 0, HB - 1); hist[b] += m; ++hcnt[b]; }
        double e = 0; long long cn = 0; for (int b = 0; b < HB; ++b) { e += hist[b]; cn += hcnt[b]; }
        if (cn > 0) { const float rel = lk (e / (double) cn) - 10.0f; double e2 = 0; long long c2 = 0; for (int b = std::max (0, (int) ((rel + 70.0f) * 10.0f)); b < HB; ++b) { e2 += hist[b]; c2 += hcnt[b]; } if (c2 > 0) integ = lk (e2 / (double) c2); }
    }
};
struct TruePeak // 4x interpolation with a short windowed-sinc filter
{
    static constexpr int T = 12; float h[4][T] = {}; float z[2][T] = {}; int p = 0; float peak = 0;
    TruePeak()
    {
        for (int ph = 0; ph < 4; ++ph) for (int k = 0; k < T; ++k)
        {
            const double x = (k - T / 2 + 1) - ph / 4.0, w = 0.5 - 0.5 * std::cos (2 * kPi * (k + 1 - ph / 4.0) / (T + 1));
            h[ph][k] = (float) ((std::abs (x) < 1e-9 ? 1.0 : std::sin (kPi * x) / (kPi * x)) * w);
        }
    }
    inline void process (float l, float r)
    {
        z[0][p] = l; z[1][p] = r; p = (p + 1) % T;
        for (int ch = 0; ch < 2; ++ch) for (int ph = 0; ph < 4; ++ph) { float s = 0; for (int k = 0; k < T; ++k) s += h[ph][k] * z[ch][(p + T - 1 - k) % T]; const float a = std::abs (s); if (a > peak) peak = a; }
    }
};

// ---------------------------------------------------------------- the chain
struct Engine
{
    Rebalance reb; Eq eq; SofterPaws res; LowEnd low; MultiPaw mb; ClawShaper tr; Warmth warm; Width width; Maximizer max; Loudness loud; TruePeak tp;
    float inPk[2] = {}, outPk[2] = {};
    void prepare (double fs) { reb.prepare (fs); eq.prepare (fs); res.prepare (fs); low.prepare (fs); mb.prepare (fs); tr.prepare (fs); warm.prepare (fs); width.prepare (fs); max.prepare (fs); loud.prepare (fs); tp = TruePeak(); }
    int latency() const { return max.latency() + Warmth::latency(); }
    void process (float* L, float* R, int n)
    {
        for (int s = 0; s < n; ++s)
        {
            float l = L[s], r = R[s];
            inPk[0] = std::max (inPk[0], std::abs (l)); inPk[1] = std::max (inPk[1], std::abs (r));
            reb.process (l, r); eq.process (l, r); res.process (l, r); low.process (l, r); mb.process (l, r); tr.process (l, r); warm.process (l, r); width.process (l, r); max.process (l, r);
            outPk[0] = std::max (outPk[0], std::abs (l)); outPk[1] = std::max (outPk[1], std::abs (r));
            loud.process (l, r); tp.process (l, r);
            L[s] = l; R[s] = r;
        }
    }
};
} // namespace nl
