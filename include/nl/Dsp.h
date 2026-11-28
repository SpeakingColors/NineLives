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
    bool on = true; float mono = 110, bal = 0, sub = 0;
    double fs = 44100; LR4 lp, hp; Biquad subF; float cm = -1, cs = -99;
    LowEnd() { hp.high = true; }
    void prepare (double sr) { fs = sr; lp.reset(); hp.reset(); subF.reset(); cm = -1; cs = -99; }
    inline void process (float& l, float& r)
    {
        if (! on) return;
        if (cm != mono) { cm = mono; lp.set (fs, std::max (20.0f, mono)); hp.set (fs, std::max (20.0f, mono)); }
        if (cs != sub) { cs = sub; subF.peaking (fs, 48.0, 1.1, sub); }
        const float sl = subF.tick (l, 0), sr = subF.tick (r, 1);
        const float lo = 0.5f * (lp.tick (sl, 0) + lp.tick (sr, 1)) * db2g (bal);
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
            const float want = over > 0 ? over * (1.0f - 1.0f / std::max (1.0f, b[i].ra)) : 0.0f;
            const float c = 1.0f - std::exp (-1.0f / (0.001f * (want > gr[i] ? b[i].at : b[i].re) * (float) fs));
            gr[i] += (want - gr[i]) * c;
            const float g = db2g (b[i].g - gr[i]);
            ol += bl[i] * g; orr += br[i] * g;
        }
        l = ol; r = orr;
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
struct Warmth
{
    bool on = false; int mode = 0; float drive = 15, tone = 0, dry = 50, wet = 50, amt[4] = { 100, 100, 100, 100 };
    bool foOn = false; int foMode = 1; float foF = 3000, foQ = 3, foDrive = 40, foMix = 50;
    double fs = 44100; Split4 sp; SatStage st[4], fst; Biquad toneF, bp; float cTone = -99, cF = -1, cQ = -1;
    void prepare (double sr) { fs = sr; sp.reset(); toneF.reset(); bp.reset(); cTone = -99; cF = -1; }
    inline void process (float& l, float& r)
    {
        if (! on) return;
        sp.set (fs, 120, 800, 5000);
        if (cTone != tone) { cTone = tone; toneF.highshelf (fs, 5000.0, tone); }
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
            if (cF != foF || cQ != foQ) { cF = foF; cQ = foQ; bp.bandpass (fs, foF, foQ); }
            fst.set (foMode, foDrive);
            for (int ch = 0; ch < 2; ++ch) { const float x = bp.tick (out[ch], ch); out[ch] += (fst.tick (x) - x) * foMix / 100.0f; }
        }
        l = out[0]; r = out[1];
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
    int N = 221; std::vector<float> d0, d1, gq, rq; std::vector<double> dq; int h = 0, t = 0, i = 0; double n = 0, rsum = 0; float r = 1, minG = 1;
    void prepare (double fs, double lookSeconds = 0.005)
    {
        N = std::max (8, (int) std::lround (lookSeconds * fs));
        d0.assign ((size_t) N, 0.0f); d1.assign ((size_t) N, 0.0f); gq.assign ((size_t) N, 1.0f); rq.assign ((size_t) N, 1.0f); dq.assign ((size_t) N + 1, 0.0);
        h = t = i = 0; n = 0; rsum = N; r = 1; minG = 1;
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
        const float ol = d0[(size_t) j] * sg, orr = d1[(size_t) j] * sg; d0[(size_t) i] = l; d1[(size_t) i] = rr; i = j; n += 1; if (sg < minG) minG = sg;
        l = ol; rr = orr;
    }
};
struct Maximizer
{
    bool on = true; float gain = 0, clip = 0, ceil = -1, chr = 50; int mode = 0; /* 0 clean, 1 punch, 2 loud, 3 warm */ bool tp = true;
    double fs = 44100; Limiter lim; float sg = 1, shave = 1;
    void prepare (double sr) { fs = sr; lim.prepare (sr); sg = db2g (gain); }
    int latency() const { return lim.latency(); }
    inline void process (float& l, float& r)
    {
        static constexpr float md[4] = { 0.6f, 0.35f, 0.25f, 0.9f }, kn[4] = { 0.8f, 0.94f, 0.94f, 0.6f };
        const float thrDb = ceil - (tp ? 0.3f : 0.0f), thr = db2g (thrDb), target = on ? db2g (gain) : 1.0f;
        sg += (target - sg) * 0.002f; l *= sg; r *= sg;
        if (on && clip > 0.0f)
        {
            const float T = db2g (thrDb + 9.0f * (1.0f - clip / 100.0f)), t = kn[mode & 3] * T, a = std::max (std::abs (l), std::abs (r));
            l = softClip (l, T, t); r = softClip (r, T, t);
            const float b = std::max (std::abs (l), std::abs (r)); if (a > b && b > 0 && a / b > shave) shave = a / b;
        }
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
    Eq eq; LowEnd low; MultiPaw mb; Warmth warm; Width width; Maximizer max; Loudness loud; TruePeak tp;
    float inPk[2] = {}, outPk[2] = {};
    void prepare (double fs) { eq.prepare (fs); low.prepare (fs); mb.prepare (fs); warm.prepare (fs); width.prepare (fs); max.prepare (fs); loud.prepare (fs); tp = TruePeak(); }
    int latency() const { return max.latency(); }
    void process (float* L, float* R, int n)
    {
        for (int s = 0; s < n; ++s)
        {
            float l = L[s], r = R[s];
            inPk[0] = std::max (inPk[0], std::abs (l)); inPk[1] = std::max (inPk[1], std::abs (r));
            eq.process (l, r); low.process (l, r); mb.process (l, r); warm.process (l, r); width.process (l, r); max.process (l, r);
            outPk[0] = std::max (outPk[0], std::abs (l)); outPk[1] = std::max (outPk[1], std::abs (r));
            loud.process (l, r); tp.process (l, r);
            L[s] = l; R[s] = r;
        }
    }
};
} // namespace nl
