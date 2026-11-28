// Nine Lives assistant (pure C++17, no JUCE): targets, track analysis and the rules that set every module.
// A port of the approved mockup's assistant. It reads the track, compares it with a target and writes the
// module settings into an Engine; the tone and loudness are then checked by rendering through the real engine.
#pragma once
#include "Dsp.h"
#include <cctype>
#include <memory>
#include <string>
#include <vector>

namespace nl
{
namespace as
{
constexpr int NB = 60; // 60 bands, 6 per octave, from 20 Hz
inline float bandHz (int n) { return 20.0f * std::pow (2.0f, (float) n / 6.0f); }

inline void normBands (float* b) // tone is judged against its own average between 100 Hz and 8 kHz, so loudness does not matter
{
    double s = 0; int n = 0;
    for (int i = 0; i < NB; ++i) { const float f = bandHz (i); if (f >= 100.0f && f <= 8000.0f) { s += b[i]; ++n; } }
    const float m = (float) (s / std::max (1, n));
    for (int i = 0; i < NB; ++i) b[i] -= m;
}

// ---------------------------------------------------------------- genre targets: a formula, a starting point (rule of thumb, not a measurement)
struct GenParams { float lt, ht, lf, lg, pf, pg, ag, sub; };
struct Genre { const char* id; const char* name; GenParams p; float lufs, plr; float side[4]; };
inline const std::vector<Genre>& genres()
{
    static const std::vector<Genre> g = {
        { "allpurpose", "All-purpose",      { -1.2f, -3.2f, 60, 2.0f, 3000, 0.0f, 0.0f, 28 }, -9.0f, 9.0f, { .02f, .18f, .32f, .42f } },
        { "hardstyle", "Hardstyle",         { -0.8f, -2.9f, 55, 4.0f, 2500, 1.5f, 1.0f, 32 }, -6.5f, 7.0f, { .01f, .20f, .40f, .52f } },
        { "rawstyle", "Rawstyle",           { -0.7f, -2.7f, 55, 4.5f, 2000, 2.0f, 0.5f, 32 }, -5.5f, 6.5f, { .01f, .15f, .35f, .48f } },
        { "happyhc", "Happy Hardcore",      { -1.0f, -2.6f, 60, 3.0f, 3000, 2.0f, 1.5f, 35 }, -6.5f, 7.0f, { .01f, .22f, .42f, .55f } },
        { "ukhc", "UK Hardcore",            { -1.0f, -2.7f, 60, 3.0f, 2800, 1.5f, 1.5f, 35 }, -6.5f, 7.0f, { .01f, .22f, .42f, .55f } },
        { "trance", "Trance",               { -1.2f, -3.0f, 55, 3.0f, 3500, 1.0f, 1.5f, 30 }, -8.0f, 8.0f, { .02f, .25f, .45f, .58f } },
        { "uplift", "Uplifting Trance",     { -1.3f, -2.8f, 55, 2.5f, 3500, 1.5f, 2.0f, 30 }, -7.5f, 8.0f, { .02f, .28f, .48f, .60f } },
        { "psy", "Psytrance",               { -0.9f, -3.0f, 50, 3.5f, 3000, 0.5f, 1.0f, 30 }, -7.5f, 8.0f, { .01f, .18f, .40f, .55f } },
        { "handsup", "Hands Up",            { -1.1f, -2.8f, 60, 3.0f, 3000, 1.5f, 1.5f, 32 }, -7.0f, 7.5f, { .01f, .22f, .42f, .55f } },
        { "techno", "Techno",               { -0.6f, -3.4f, 55, 3.0f, 2500, 0.0f, 0.0f, 30 }, -8.0f, 8.0f, { .01f, .15f, .30f, .45f } },
        { "house", "House",                 { -1.0f, -3.3f, 60, 3.0f, 3000, 0.5f, 0.5f, 30 }, -8.0f, 8.5f, { .02f, .18f, .35f, .48f } },
        { "dnb", "Drum & Bass",             { -0.6f, -3.0f, 50, 3.5f, 3000, 1.0f, 1.0f, 28 }, -7.0f, 7.5f, { .01f, .15f, .35f, .50f } },
        { "dubstep", "Dubstep",             { -0.5f, -2.9f, 50, 4.0f, 2500, 1.5f, 0.5f, 28 }, -6.0f, 6.5f, { .01f, .15f, .35f, .50f } },
        { "bigroom", "Big Room EDM",        { -0.9f, -2.8f, 55, 3.5f, 2500, 1.5f, 1.0f, 32 }, -6.5f, 7.0f, { .01f, .20f, .40f, .52f } },
        { "futurebass", "Future Bass",      { -1.2f, -2.8f, 55, 3.0f, 3500, 1.0f, 2.0f, 30 }, -7.5f, 8.0f, { .02f, .28f, .48f, .60f } },
        { "pop", "Pop",                     { -1.4f, -3.1f, 60, 2.0f, 3000, 1.5f, 1.5f, 30 }, -9.0f, 9.0f, { .02f, .18f, .30f, .42f } },
        { "hiphop", "Hip-Hop",              { -0.6f, -3.6f, 55, 4.0f, 2500, 1.0f, 0.5f, 28 }, -8.5f, 8.5f, { .01f, .12f, .25f, .40f } },
        { "lofi", "Lo-Fi",                  { -1.6f, -4.4f, 80, 2.0f, 2000, -1.0f, -2.0f, 40 }, -12.0f, 10.0f, { .02f, .15f, .25f, .30f } },
        { "rock", "Rock",                   { -1.8f, -3.0f, 90, 1.5f, 2500, 1.5f, 0.5f, 40 }, -9.0f, 9.0f, { .02f, .15f, .32f, .42f } },
        { "ambient", "Ambient",             { -1.6f, -3.4f, 70, 1.0f, 3000, 0.0f, 1.0f, 35 }, -14.0f, 13.0f, { .05f, .35f, .50f, .60f } },
    };
    return g;
}

inline void gcurve (const GenParams& p, float* out)
{
    for (int i = 0; i < NB; ++i)
    {
        const double f = bandHz (i), o = std::log2 (f / 1000.0);
        double v = (o < 0 ? p.lt : p.ht) * o;
        v += p.lg * std::exp (-std::pow (std::log2 (f / p.lf) / 0.9, 2.0));
        v += p.pg * std::exp (-std::pow (std::log2 (f / p.pf) / 1.1, 2.0));
        v += p.ag / (1.0 + std::pow (10000.0 / f, 3.0));
        if (f < p.sub) v -= 12.0 * std::log2 (p.sub / f);
        if (f > 16000) v -= 10.0 * std::log2 (f / 16000.0);
        out[i] = (float) v;
    }
    normBands (out);
}

struct Target
{
    std::string id, name, genre; float bands[NB] = {}; float lufs = -9, plr = 9, side[4] = {};
};
inline Target genreTarget (int idx)
{
    const Genre& g = genres()[(size_t) clampv (idx, 0, (int) genres().size() - 1)];
    Target t; t.id = std::string ("g:") + g.id; t.name = g.name; t.genre = g.name; gcurve (g.p, t.bands); t.lufs = g.lufs; t.plr = g.plr;
    for (int i = 0; i < 4; ++i) t.side[i] = g.side[i];
    return t;
}

// ---------------------------------------------------------------- audio buffer used by the assistant
struct Buf
{
    std::vector<float> L, R; double fs = 44100;
    size_t size() const { return L.size(); }
    double seconds() const { return fs > 0 ? (double) L.size() / fs : 0.0; }
};
inline Buf slice (const Buf& b, size_t from, size_t len)
{
    Buf o; o.fs = b.fs; from = std::min (from, b.size()); len = std::min (len, b.size() - from);
    o.L.assign (b.L.begin() + (long) from, b.L.begin() + (long) (from + len)); o.R.assign (b.R.begin() + (long) from, b.R.begin() + (long) (from + len));
    return o;
}

// the loudest stretch of the track (0.5 s steps), start in samples
inline size_t loudestWindow (const Buf& b, double dur)
{
    const size_t win = (size_t) std::lround (dur * b.fs);
    if (b.size() <= win) return 0;
    const size_t hop = (size_t) std::lround (b.fs * 0.5); std::vector<double> e;
    for (size_t s = 0; s + hop <= b.size(); s += hop) { double a = 0; for (size_t i = s; i < s + hop; i += 4) a += (double) b.L[i] * b.L[i] + (double) b.R[i] * b.R[i]; e.push_back (a); }
    const size_t w = (size_t) std::lround (dur / 0.5); double best = 0, cur = 0; size_t bi = 0;
    for (size_t i = 0; i < e.size(); ++i) { cur += e[i]; if (i >= w) cur -= e[i - w]; if (i + 1 >= w && cur > best) { best = cur; bi = i + 1 - w; } }
    return bi * hop;
}

// ---------------------------------------------------------------- analysis
inline void fft (double* re, double* im, int n)
{
    for (int i = 1, j = 0; i < n; ++i)
    {
        int bit = n >> 1; for (; j & bit; bit >>= 1) j ^= bit; j ^= bit;
        if (i < j) { std::swap (re[i], re[j]); std::swap (im[i], im[j]); }
    }
    for (int len = 2; len <= n; len <<= 1)
    {
        const double ang = -2.0 * kPi / len, wr = std::cos (ang), wi = std::sin (ang); const int h = len / 2;
        for (int i = 0; i < n; i += len)
        {
            double cr = 1, ci = 0;
            for (int k = 0; k < h; ++k)
            {
                const double ur = re[i + k], ui = im[i + k], vr = re[i + k + h] * cr - im[i + k + h] * ci, vi = re[i + k + h] * ci + im[i + k + h] * cr;
                re[i + k] = ur + vr; im[i + k] = ui + vi; re[i + k + h] = ur - vr; im[i + k + h] = ui - vi;
                const double nr = cr * wr - ci * wi; ci = cr * wi + ci * wr; cr = nr;
            }
        }
    }
}

struct Analysis
{
    bool ok = false; float bands[NB] = {}, raw[NB] = {}, side[4] = {}, regLv[4] = {}; float lufs = -120, peak = -120, plr = 0;
};

inline float integratedLufs (const Buf& b)
{
    Loudness ld; ld.prepare (b.fs);
    for (size_t i = 0; i < b.size(); ++i) ld.process (b.L[i], b.R[i]);
    return ld.integ > -119.0f ? ld.integ : ld.shortT;
}
inline float truePeakDb (const Buf& b)
{
    TruePeak tp; for (size_t i = 0; i < b.size(); ++i) tp.process (b.L[i], b.R[i]);
    return g2db (tp.peak);
}

inline Analysis analyze (const Buf& b)
{
    Analysis out; constexpr int N = 8192; const double fs = b.fs;
    if (b.size() < (size_t) N) return out;
    static const std::vector<double> win = [] { constexpr int N = 8192; std::vector<double> w ((size_t) N); for (int i = 0; i < N; ++i) w[(size_t) i] = 0.5 - 0.5 * std::cos (2.0 * kPi * i / N); return w; }();
    std::vector<double> pm ((size_t) N / 2, 0.0), ps ((size_t) N / 2, 0.0), re ((size_t) N), im ((size_t) N), re2 ((size_t) N), im2 ((size_t) N);
    const int total = std::max (1, (int) ((b.size() - (size_t) N) / (size_t) N)), step = std::max (1, total / 160); int used = 0;
    for (int f = 0; f < total; f += step)
    {
        const size_t o = (size_t) f * N; if (o + N > b.size()) break;
        double e = 0; for (int i = 0; i < N; ++i) { const double m = (b.L[o + (size_t) i] + b.R[o + (size_t) i]) * 0.5; e += m * m; }
        if (10.0 * std::log10 (e / N + 1.0e-20) < -50.0) continue;
        for (int i = 0; i < N; ++i)
        {
            const double l = b.L[o + (size_t) i], r = b.R[o + (size_t) i], w = win[(size_t) i];
            re[(size_t) i] = (l + r) * 0.5 * w; im[(size_t) i] = 0; re2[(size_t) i] = (l - r) * 0.5 * w; im2[(size_t) i] = 0;
        }
        fft (re.data(), im.data(), N); fft (re2.data(), im2.data(), N);
        for (int k = 0; k < N / 2; ++k) { pm[(size_t) k] += re[(size_t) k] * re[(size_t) k] + im[(size_t) k] * im[(size_t) k]; ps[(size_t) k] += re2[(size_t) k] * re2[(size_t) k] + im2[(size_t) k] * im2[(size_t) k]; }
        ++used;
    }
    if (! used) return out;
    const double bw = fs / N;
    auto band = [&] (const std::vector<double>& p, double lo, double hi)
    {
        double a = 0; int n = 0; const int k0 = (int) std::ceil (lo / bw), k1 = (int) std::floor (hi / bw);
        for (int k = std::max (1, k0); k <= std::min (N / 2 - 1, k1); ++k) { a += p[(size_t) k]; ++n; }
        if (! n) { const int k = clampv ((int) std::lround (std::sqrt (lo * hi) / bw), 1, N / 2 - 1); return p[(size_t) k] / used * (std::log2 (hi / lo) * std::sqrt (lo * hi) / bw); }
        return a / used;
    };
    for (int i = 0; i < NB; ++i) { const double f = bandHz (i); out.raw[i] = (float) (10.0 * std::log10 (band (pm, f * std::pow (2.0, -1.0 / 12), f * std::pow (2.0, 1.0 / 12)) + 1.0e-20)); out.bands[i] = out.raw[i]; }
    normBands (out.bands);
    static const double R4[4][2] = { { 20, 120 }, { 120, 800 }, { 800, 5000 }, { 5000, 20000 } };
    for (int r = 0; r < 4; ++r)
    {
        const double m = band (pm, R4[r][0], R4[r][1]), s = band (ps, R4[r][0], R4[r][1]);
        out.side[r] = (float) (s / (m + 1.0e-20)); out.regLv[r] = (float) (10.0 * std::log10 (m / ((double) N * N / 8.0) + 1.0e-20));
    }
    out.lufs = integratedLufs (b); out.peak = truePeakDb (b); out.plr = out.peak - out.lufs; out.ok = true;
    return out;
}

// the genre whose formula curve is closest to this track's tone balance
inline int guessGenre (const Analysis& a)
{
    int best = 1; double bd = 1.0e9;
    for (int g = 1; g < (int) genres().size(); ++g)
    {
        Target t = genreTarget (g); double d = 0; int n = 0;
        for (int i = 0; i < NB; ++i) if (bandHz (i) > 40 && bandHz (i) < 12000) { const double x = a.bands[i] - t.bands[i]; d += x * x; ++n; }
        d = std::sqrt (d / n); if (d < bd) { bd = d; best = g; }
    }
    return best;
}

// a target made from a reference track (the user's own target)
inline Target targetFromAnalysis (const Analysis& a, const std::string& name)
{
    Target t; t.id = "u:" + name; t.name = name; t.genre = "mine"; for (int i = 0; i < NB; ++i) t.bands[i] = a.bands[i];
    t.lufs = a.lufs; t.plr = a.plr; for (int i = 0; i < 4; ++i) t.side[i] = a.side[i];
    return t;
}

// ---------------------------------------------------------------- EQ fit: least squares over the whole spectrum, so no ripple is left between the 8 bands
inline Biquad bandBq (const EqBand& b, float g, double fs)
{
    Biquad q; if (b.type == 1) q.lowshelf (fs, b.f, g); else if (b.type == 2) q.highshelf (fs, b.f, g); else q.peaking (fs, b.f, b.q, g);
    return q;
}
inline double magDb (const Biquad& q, double f, double fs)
{
    const double w = 2.0 * kPi * f / fs, c1 = std::cos (w), s1 = -std::sin (w), c2 = std::cos (2 * w), s2 = -std::sin (2 * w);
    const double nr = q.b0 + q.b1 * c1 + q.b2 * c2, ni = q.b1 * s1 + q.b2 * s2, dr = 1 + q.a1 * c1 + q.a2 * c2, di = q.a1 * s1 + q.a2 * s2;
    return 10.0 * std::log10 ((nr * nr + ni * ni) / (dr * dr + di * di) + 1.0e-30);
}
inline void eqCurve (const Eq& eq, float* out) // resting response at the 60 band centres, in dB
{
    constexpr double FS = 48000.0; Biquad bq[Eq::N]; bool use[Eq::N] = {};
    for (int i = 0; i < Eq::N; ++i) if (eq.p[i].on && std::abs (eq.p[i].g) > 1.0e-3f) { bq[i] = bandBq (eq.p[i], eq.p[i].g, FS); use[i] = true; }
    Biquad hp; if (eq.hp > 16.0f) hp.highpass (FS, eq.hp, 0.7071);
    for (int j = 0; j < NB; ++j)
    {
        double s = 0; for (int i = 0; i < Eq::N; ++i) if (use[i]) s += magDb (bq[i], bandHz (j), FS);
        if (eq.hp > 16.0f) s += 2.0 * magDb (hp, bandHz (j), FS);
        out[j] = (float) s;
    }
}
inline void fitEQ (Eq& eq, const float* want, float lim)
{
    constexpr double FS = 48000.0; static float B[Eq::N][NB]; float w[NB], r[NB], cur[NB];
    for (int i = 0; i < Eq::N; ++i) { const Biquad q = bandBq (eq.p[i], 3.0f, FS); for (int j = 0; j < NB; ++j) B[i][j] = (float) (magDb (q, bandHz (j), FS) / 3.0); }
    for (int j = 0; j < NB; ++j) { const float f = bandHz (j); w[j] = (f < 35 || f > 14000) ? 0.15f : (f < 50 || f > 10000) ? 0.5f : 1.0f; }
    for (int it = 0; it < 80; ++it)
    {
        eqCurve (eq, cur); for (int j = 0; j < NB; ++j) r[j] = (want[j] - cur[j]) * w[j];
        for (int i = 0; i < Eq::N; ++i)
        {
            double n = 0, d = 0; for (int j = 0; j < NB; ++j) { n += r[j] * B[i][j]; d += (double) B[i][j] * B[i][j] * w[j]; }
            eq.p[i].g = clampv (eq.p[i].g + (float) (0.35 * n / (d + 1.0e-9)) - 0.01f * eq.p[i].g, -lim, lim);
        }
    }
    for (int i = 0; i < Eq::N; ++i) eq.p[i].g = std::round (eq.p[i].g * 10.0f) / 10.0f;
}

// ---------------------------------------------------------------- the Maximizer tried out in plain maths: same clipper curve and the same lookahead limiter, many settings per second
struct MaxStats { float lufs = -120, clipDb = -120, clipPk = 0, limAvg = 0, limMax = 0, score = 0; const char* word = "clean"; };
inline MaxStats simMax (const Buf& pre, const Maximizer& m, std::vector<float>& oL, std::vector<float>& oR)
{
    static constexpr float md[4] = { 0.6f, 0.35f, 0.25f, 0.9f }, kn[4] = { 0.8f, 0.94f, 0.94f, 0.6f };
    const size_t n = pre.size(); oL.resize (n); oR.resize (n);
    const float push = db2g (m.gain), thrDb = m.ceil - (m.tp ? 0.3f : 0.0f), thr = db2g (thrDb), cl = m.clip;
    const float T = db2g (cl > 0 ? thrDb + 9.0f * (1.0f - cl / 100.0f) : 18.0f), t = kn[m.mode & 3] * T;
    const float rel = (0.02f + 0.2f * (m.chr / 100.0f)) * md[m.mode & 3], rc = 1.0f - std::exp (-1.0f / (rel * (float) pre.fs));
    Limiter lim; lim.prepare (pre.fs); Loudness ld; ld.prepare (pre.fs);
    double e = 0, d = 0; float pkCut = 0;
    auto cf = [&] (float x) { const float a = std::abs (x); if (a <= t) return x; const float y = t + (T - t) * std::tanh ((a - t) / (T - t)); d += (double) (a - y) * (a - y); if (a / y > pkCut) pkCut = a / y; return x < 0 ? -y : y; };
    for (size_t s = 0; s < n; ++s)
    {
        const float xl = pre.L[s] * push, xr = pre.R[s] * push; e += (double) xl * xl + (double) xr * xr;
        float yl = cf (xl), yr = cf (xr); lim.process (yl, yr, thr, rc); oL[s] = yl; oR[s] = yr; ld.process (yl, yr);
    }
    MaxStats st; st.lufs = ld.integ > -119.0f ? ld.integ : ld.shortT;
    st.clipDb = d > 0 ? (float) (10.0 * std::log10 (d / (e + 1.0e-20))) : -120.0f; st.clipPk = pkCut > 0 ? g2db (pkCut) : 0.0f;
    st.limAvg = n ? -g2db ((float) (lim.gSum / (double) n)) : 0.0f; st.limMax = -g2db (lim.minG);
    st.score = std::max (0.0f, (st.clipDb + 46.0f) / 5.0f) + st.limAvg / 4.0f; // clipping distortion counts most; a limiter held down all the time counts a little
    st.word = st.score < 1.3f ? "clean" : st.score < 2.9f ? "loud, mostly clean" : st.score < 4.3f ? "hot: clipping on the hits" : "very hot: heavy clipping, check it by ear";
    return st;
}

// ---------------------------------------------------------------- render through the real engine
inline Buf render (const Engine& base, const Buf& in, bool maxOn)
{
    auto e = std::make_unique<Engine> (base); e->max.on = maxOn; e->prepare (in.fs); if (! maxOn) e->max.sg = 1.0f;
    Buf o = in; const size_t n = in.size();
    for (size_t pos = 0; pos < n;) { const size_t c = std::min ((size_t) 4096, n - pos); e->process (&o.L[pos], &o.R[pos], (int) c); pos += c; }
    return o;
}

// ---------------------------------------------------------------- repair: find what is wrong with a track (a port of the mockup's scan), learn its noise, set the Repair tools
struct Scan
{
    bool ok = false; float floorDb = -120, flat = 0, humHz = 60, humDb = 0, sibPct = 0, azGain = 0, secs = 0; int clicks = 0, crackle = 0, clips = 0, azLag = 0; std::vector<std::pair<float, float>> whines; // whines: frequency, dB above its surroundings
};
inline std::vector<double> avgSpec (const std::vector<float>& x, int N)
{
    std::vector<double> p ((size_t) N / 2, 0.0), re ((size_t) N), im ((size_t) N); const int fr = std::min (40, (int) (x.size() / (size_t) N)); if (fr < 1) return p;
    const int step = std::max (1, (int) (x.size() / (size_t) N / (size_t) std::max (1, fr))); int used = 0;
    for (int f = 0; f < fr; ++f)
    {
        const size_t o = (size_t) f * step * N; if (o + N > x.size()) break;
        for (int i = 0; i < N; ++i) { re[(size_t) i] = x[o + (size_t) i] * (0.5 - 0.5 * std::cos (2 * kPi * i / N)); im[(size_t) i] = 0; }
        fft (re.data(), im.data(), N); for (int k = 0; k < N / 2; ++k) p[(size_t) k] += re[(size_t) k] * re[(size_t) k] + im[(size_t) k] * im[(size_t) k]; ++used;
    }
    for (auto& v : p) v /= std::max (1, used);
    return p;
}
inline Scan scanIssues (const Buf& b)
{
    Scan sc; const double fs = b.fs; const size_t n = std::min (b.size(), (size_t) (fs * 60)); if (n < 16384) return sc;
    const std::vector<float> Lw (b.L.begin(), b.L.begin() + (long) n), Rw (b.R.begin(), b.R.begin() + (long) n);
    std::vector<std::pair<double, size_t>> fr; for (size_t o = 0; o + 2048 <= n; o += 2048) { double e = 0; for (size_t i = o; i < o + 2048; ++i) e += (double) Lw[i] * Lw[i]; fr.push_back ({ 10.0 * std::log10 (e / 2048 + 1e-20), o }); }
    std::sort (fr.begin(), fr.end()); const auto q = fr[(size_t) std::floor ((double) fr.size() * 0.05)]; sc.floorDb = (float) q.first;
    { std::vector<double> re (2048), im (2048, 0.0); for (int i = 0; i < 2048; ++i) re[(size_t) i] = Lw[q.second + (size_t) i] * (0.5 - 0.5 * std::cos (2 * kPi * i / 2048)); fft (re.data(), im.data(), 2048);
      double lg = 0, ar = 0; int c = 0; for (int k = 20; k < 900; ++k) { const double p = re[(size_t) k] * re[(size_t) k] + im[(size_t) k] * im[(size_t) k] + 1e-20; lg += std::log (p); ar += p; ++c; } sc.flat = (float) (std::exp (lg / c) / (ar / c)); }
    std::vector<float> quiet; if (q.first < -40.0) { const size_t m = std::max<size_t> (1, fr.size() / 10); for (size_t i = 0; i < m; ++i) quiet.insert (quiet.end(), Lw.begin() + (long) fr[i].second, Lw.begin() + (long) fr[i].second + 2048); }
    const int N = 16384; const double bw = fs / N; const std::vector<double> P = avgSpec (quiet.size() >= (size_t) N ? quiet : Lw, N);
    double bestSc = 0; float bestF = 0;
    for (float f0 : { 50.0f, 60.0f })
    {
        double s = 0; for (int h = 1; h <= 4; ++h) { const int k = (int) std::lround (f0 * h / bw); std::vector<double> nb; for (int j = k - 14; j <= k + 14; ++j) if (std::abs (j - k) > 3 && j > 0) nb.push_back (P[(size_t) j]); std::sort (nb.begin(), nb.end());
            const double med = nb[nb.size() / 2] + 1e-20, pk = std::max ({ P[(size_t) k - 1], P[(size_t) k], P[(size_t) k + 1] }); s += std::max (0.0, 10.0 * std::log10 (pk / med)); }
        s /= 4; if (s > bestSc) { bestSc = s; bestF = f0; }
    }
    sc.humHz = bestF > 0 ? bestF : 60.0f; sc.humDb = (float) bestSc;
    { Declick d; d.reset(); for (size_t i = 0; i < n; ++i) d.tick (Lw[i], true, true, 50.0f, false); Declick e; e.reset(); for (size_t i = 0; i < n; ++i) e.tick (Rw[i], true, true, 50.0f, false); sc.clicks = d.fixedClicks + e.fixedClicks; sc.clips = d.fixedClips + e.fixedClips;
      Declick c; c.reset(); for (size_t i = 0; i < n; ++i) c.tick (Lw[i], false, true, 50.0f, true); sc.crackle = c.fixedClicks; }
    { int sib = 0, tot = 0; std::vector<double> re (1024), im (1024); for (size_t o = 0; o + 1024 <= n; o += 4096) { double e0 = 0; for (int i = 0; i < 1024; ++i) { re[(size_t) i] = Lw[o + (size_t) i]; im[(size_t) i] = 0; e0 += re[(size_t) i] * re[(size_t) i]; } if (e0 < 1.0e-4) continue;
        fft (re.data(), im.data(), 1024); double hf = 0, al = 0; for (int k = 1; k < 512; ++k) { const double p = re[(size_t) k] * re[(size_t) k] + im[(size_t) k] * im[(size_t) k], f = k * fs / 1024; al += p; if (f > 5000 && f < 10000) hf += p; } ++tot; if (hf / al > 0.3) ++sib; }
      sc.sibPct = tot ? 100.0f * (float) sib / (float) tot : 0.0f; }
    { const size_t na = std::min (b.size(), (size_t) (fs * 20)), st = (size_t) ((double) na * 0.3), len = std::min ((size_t) (fs * 4), na - st - 200); const int mx = (int) std::lround (fs * 0.001); int best = 0; double bv = -1e30, c0 = 0;
      for (int lag = -mx; lag <= mx; ++lag) { double s = 0; for (size_t i = st; i < st + len; i += 2) s += (double) b.L[i] * b.R[(size_t) ((long) i + lag)]; if (lag == 0) c0 = s; if (s > bv) { bv = s; best = lag; } }
      sc.azLag = best; sc.azGain = bv > 0 && c0 > 0 ? (float) (10.0 * std::log10 (bv / c0)) : 0.0f; }
    { // steady whines: tones that are there nearly all the time, far above their surroundings, and not mains hum
      std::vector<std::pair<float, float>> out; const std::vector<double>& PP = P;
      for (int k = (int) std::ceil (1000 / bw); k < std::min (N / 2 - 41, (int) (18000 / bw)); ++k)
      {
          if (! (PP[(size_t) k] >= PP[(size_t) k - 1] && PP[(size_t) k] >= PP[(size_t) k + 1])) continue;
          std::vector<double> nb; for (int j = k - 40; j <= k + 40; ++j) if (std::abs (j - k) > 4) nb.push_back (PP[(size_t) j]); std::sort (nb.begin(), nb.end());
          const double ex = 10.0 * std::log10 (PP[(size_t) k] / (nb[nb.size() / 2] + 1e-20)), f = k * bw;
          if (ex > 20 && ! (f < 1500 && (std::abs (f / 50 - std::round (f / 50)) < 0.02 || std::abs (f / 60 - std::round (f / 60)) < 0.02))) out.push_back ({ (float) f, (float) ex });
      }
      std::sort (out.begin(), out.end(), [] (auto& a, auto& c) { return a.second > c.second; }); if (out.size() > 6) out.resize (6);
      std::vector<double> re (4096), im (4096);
      for (auto& w : out)
      {
          int hit = 0, tot = 0;
          for (size_t o = 0; o + 4096 < Lw.size() && tot < 30; o += Lw.size() / 30) { for (int i = 0; i < 4096; ++i) { re[(size_t) i] = Lw[o + (size_t) i] * (0.5 - 0.5 * std::cos (2 * kPi * i / 4096)); im[(size_t) i] = 0; } fft (re.data(), im.data(), 4096);
              const int k = (int) std::lround (w.first / (fs / 4096)); const double p = re[(size_t) k] * re[(size_t) k] + im[(size_t) k] * im[(size_t) k]; double nb = 0; for (int j = k - 12; j <= k + 12; ++j) if (std::abs (j - k) > 2) nb += re[(size_t) j] * re[(size_t) j] + im[(size_t) j] * im[(size_t) j]; nb /= 20; if (p > nb * 20) ++hit; ++tot; }
          if (tot && (double) hit / tot > 0.85) sc.whines.push_back (w);
      }
    }
    sc.secs = (float) ((double) n / fs); sc.ok = true; return sc;
}
// the noise of the quietest 8 percent of the track, as magnitudes at the Repair FFT size (the same N and window the live tool uses)
inline std::vector<float> learnNoise (const Buf& b)
{
    constexpr int N = Repair::kN, H = Repair::kH, hb = N / 2; std::vector<float> noise ((size_t) hb, 0.0f); if (b.size() < (size_t) N * 3) return noise;
    std::vector<double> win ((size_t) N); for (int i = 0; i < N; ++i) win[(size_t) i] = std::sqrt (0.5 - 0.5 * std::cos (2.0 * kPi * i / N));
    const int nfr = (int) ((b.size() - (size_t) N) / (size_t) H) + 1; std::vector<std::pair<double, int>> en;
    for (int f = 0; f < nfr; ++f) { double e = 0; const size_t o = (size_t) f * H; for (int i = 0; i < N; i += 4) e += (double) b.L[o + (size_t) i] * b.L[o + (size_t) i] + (double) b.R[o + (size_t) i] * b.R[o + (size_t) i]; en.push_back ({ e, f }); }
    std::sort (en.begin(), en.end()); const size_t pick = std::max<size_t> (4, (size_t) ((double) nfr * 0.08)); std::vector<double> re ((size_t) N), im ((size_t) N);
    for (size_t pi = 0; pi < std::min (pick, en.size()); ++pi)
    {
        const size_t o = (size_t) en[pi].second * H; for (int i = 0; i < N; ++i) { re[(size_t) i] = (b.L[o + (size_t) i] + b.R[o + (size_t) i]) * 0.5 * win[(size_t) i]; im[(size_t) i] = 0; } fft (re.data(), im.data(), N);
        for (int k = 0; k < hb; ++k) noise[(size_t) k] += (float) (std::hypot (re[(size_t) k], im[(size_t) k]) / (double) std::min (pick, en.size()));
    }
    return noise;
}
struct Finding { std::string key, title, text; bool automatic = true, need = false; };
// writes the tools the scan calls for into rep (switches on only what is needed) and lists what it found
inline std::vector<Finding> repairFromScan (const Scan& d, Repair& rep, bool apply)
{
    std::vector<Finding> F; auto hz = [] (float f) { return f >= 1000 ? std::to_string ((int) std::lround (f)) + " Hz" : std::to_string ((int) std::lround (f)) + " Hz"; };
    const bool noise = d.floorDb > -60 && d.flat > 0.25f;
    F.push_back ({ "dn", "Background noise", noise ? "Hiss or noise at about " + std::to_string ((int) std::lround (d.floorDb)) + " dBFS in the quiet parts. De-noise learns it and lowers it." : "Quiet parts sit at " + std::to_string ((int) std::lround (d.floorDb)) + " dBFS" + (d.flat > 0.25f ? "." : " and sound like music, not noise. Fine."), true, noise });
    const bool hum = d.humDb > 6.0f; F.push_back ({ "hum", "Hum", hum ? std::to_string ((int) std::lround (d.humHz)) + " Hz hum and harmonics stick out by about " + std::to_string ((int) std::lround (d.humDb)) + " dB." : "No clear 50 or 60 Hz hum.", true, hum });
    const bool clk = d.clicks > 3; F.push_back ({ "clk", "Clicks and pops", clk ? std::to_string (d.clicks) + " clicks in the first " + std::to_string ((int) std::lround (d.secs)) + " s." : "No clicks found.", true, clk });
    const bool clip = d.clips > 2; F.push_back ({ "clip", "Clipping", clip ? std::to_string (d.clips) + " flat-topped spots; De-clip rebuilds the peaks." : "No clipping found.", true, clip });
    const bool az = std::abs (d.azLag) >= 2 && d.azGain > 0.05f; F.push_back ({ "az", "Left and right out of time", az ? "The right side is " + std::to_string (std::abs (d.azLag)) + " samples " + (d.azLag > 0 ? "late" : "early") + " (thin, phasey sound). Azimuth lines them up." : "Left and right are in time.", true, az });
    const bool tone = ! d.whines.empty(); { std::string t; for (auto& w : d.whines) t += (t.empty() ? "" : ", ") + hz (w.first); F.push_back ({ "tone", "Steady whines and tones", tone ? "Steady tones at " + t + " through the whole track (screen, charger or gear whine)." : "No steady whines found.", true, tone }); }
    const bool ess = d.sibPct > 8.0f; F.push_back ({ "ess", "Sharp S sounds and hats", ess ? std::to_string ((int) std::lround (d.sibPct)) + "% of the track is heavy at 5 to 10 kHz. De-ess may help; Learn leaves it to your ear." : "Top end looks calm.", false, ess });
    F.push_back ({ "verb", "Too much room or reverb", "Not measured automatically yet. Switch De-reverb on if the track sounds washed out.", false, false });
    F.push_back ({ "plos", "Plosives and wind", "Mainly for vocal recordings; kicks would trip it on a full mix. Switch on by hand.", false, false });
    if (apply)
    {
        rep.dnOn = noise; rep.humOn = hum; if (hum) rep.humF0 = d.humHz; rep.clkOn = clk; rep.clkMode = 0; rep.clipOn = clip; rep.azOn = az; rep.azLag = az ? d.azLag : 0;
        rep.toneOn = tone; for (int i = 0; i < 4; ++i) rep.toneF[i] = i < (int) d.whines.size() ? d.whines[(size_t) i].first : 0.0f;
        rep.on = noise || hum || clk || clip || az || tone || rep.essOn || rep.verbOn || rep.plosOn;
    }
    return F;
}

// ---------------------------------------------------------------- what the person asks for (the assistant page) and what Learn reports back
struct Macros
{
    float lufs = -9, tone = 80, dyn = 50, width = 50, clarity = 30, low = 0, presence = 0, warmth = 20, vocal = 0, strength = 100;
    int style = 1; // 0 cozy, 1 balanced, 2 bright
    bool reb = true, eq = true, res = true, lowEnd = true, mb = true, tr = true, warm = true, wid = true, max = true; // which modules the assistant may set
    bool clipLock = false;
};
struct Report
{
    std::string genre; std::vector<std::string> changed; float mixLufs = 0, mixPlr = 0; bool fitDone = false; float fitBefore = 0, fitAfter = 0;
    bool loudDone = false; float measured = 0; MaxStats stats; float resSpot = 0; float ceil = -1;
};

inline bool hasAny (const std::string& s, std::initializer_list<const char*> words)
{
    std::string l; for (char c : s) l += (char) std::tolower ((unsigned char) c);
    for (const char* w : words) if (l.find (w) != std::string::npos) return true;
    return false;
}

inline float renderLufs (const Engine& e, const Buf& cal) { return integratedLufs (render (e, cal, true)); }

// writes the settings into e; tone and loudness are checked by rendering the loud part through the real engine
inline void apply (Engine& e, const Analysis& a, const Buf& win, const Target& t, const Macros& ma, bool loud, Report& rep)
{
    static const float EQF[8] = { 45, 110, 250, 550, 1200, 2600, 5200, 11000 };
    const float k = ma.strength / 100.0f, ceilAuto = ma.lufs > -14.0f ? -2.0f : -1.0f;
    const float tilt = ma.style == 0 ? -0.5f : ma.style == 2 ? 0.5f : 0.0f, warmAdd = ma.style == 0 ? 20.0f : ma.style == 2 ? -10.0f : 0.0f;
    rep.changed.clear(); rep.mixLufs = a.lufs; rep.mixPlr = a.plr; rep.ceil = ceilAuto;
    auto bandOf = [] (float f) { return clampv ((int) std::lround (6.0 * std::log2 (f / 20.0)), 0, NB - 1); };
    auto presenceAt = [&] (float f) { return ma.presence * (float) std::exp (-std::pow (std::log2 (f / 3000.0f) / 0.8, 2.0)); };
    auto tiltAt = [&] (float f) { return tilt * std::max (0.0f, std::log2 (f / 1000.0f)); };

    if (ma.eq) // tone: the difference to the target, smoothed and limited
    {
        float d[NB], s[NB], want[NB];
        for (int i = 0; i < NB; ++i) d[i] = t.bands[i] - a.bands[i];
        for (int i = 0; i < NB; ++i) { float x = 0; int n = 0; for (int j = i - 3; j <= i + 3; ++j) if (j >= 0 && j < NB) { x += d[j]; ++n; } s[i] = x / n; }
        for (int j = 0; j < NB; ++j) { const float f = bandHz (j); want[j] = clampv (s[bandOf (f)] * ma.tone / 100.0f * k + tiltAt (f) + presenceAt (f), -6.0f, 6.0f); }
        e.eq.on = true;
        for (int i = 0; i < Eq::N; ++i) { auto& b = e.eq.p[i]; b.f = EQF[i]; b.g = 0; b.q = (i == 0 || i == 7) ? 0.7f : 0.9f; b.type = i == 0 ? 1 : i == 7 ? 2 : 0; b.on = true; }
        fitEQ (e.eq, want, 6.0f); rep.changed.push_back ("eq");
    }
    if (ma.lowEnd)
    {
        auto& m = e.low; m.on = true; m.mono = 110; m.bal = ma.low; m.sub = 0;
        m.punch = hasAny (t.genre + " " + t.name, { "hard", "raw", "dub", "big", "dnb", "drum", "psy", "techno", "hands" }) ? 35.0f : 15.0f; rep.changed.push_back ("low");
    }
    if (ma.mb) // dynamics: compare the peak to loudness ratio
    {
        auto& m = e.mb; const float need = clampv ((a.plr - t.plr) / 8.0f, 0.0f, 1.0f) * ma.dyn / 100.0f * k;
        m.on = need > 0.04f; m.x[0] = 120; m.x[1] = 800; m.x[2] = 5000;
        static const float at[4] = { 30, 20, 10, 5 }, re[4] = { 200, 150, 100, 80 };
        for (int i = 0; i < 4; ++i) { auto& b = m.b[i]; b.th = clampv (std::round (a.regLv[i] + (6.0f - 10.0f * need)), -48.0f, 0.0f); b.ra = std::round ((1.3f + 1.7f * need) * 10.0f) / 10.0f; b.at = at[i]; b.re = re[i]; b.g = 0; }
        rep.changed.push_back ("mb");
    }
    if (ma.tr)
    {
        auto& m = e.tr; const float need = clampv ((a.plr - t.plr) / 8.0f, -1.0f, 1.0f);
        m.on = std::abs (need) > 0.2f && ma.dyn > 0; m.punch = need < 0 ? std::round (-need * 40.0f * ma.dyn / 100.0f) : 0.0f; m.sus = 0; m.dry = 0; m.wet = 100;
    }
    if (ma.wid) // width per region; the low end stays mono
    {
        auto& m = e.width; m.on = true; m.x[0] = 120; m.x[1] = 800; m.x[2] = 5000;
        for (int i = 0; i < 4; ++i)
        {
            if (i == 0) { m.w[0] = 0; continue; }
            const float w = std::sqrt ((t.side[i] + 1.0e-4f) / (a.side[i] + 1.0e-4f)), f = 1.0f + (w - 1.0f) * ma.width / 100.0f * k;
            m.w[i] = std::round (clampv (f, 0.7f, 1.4f) * 100.0f);
        }
        rep.changed.push_back ("width");
    }
    if (ma.res) // surgical: find the 1.5 octave area that pokes out most above its own smooth shape and point Softer Paws at it
    {
        float sm[NB], ex[NB];
        for (int i = 0; i < NB; ++i) { float x = 0; int n = 0; for (int j = i - 6; j <= i + 6; ++j) if (j >= 0 && j < NB) { x += a.bands[j]; ++n; } sm[i] = x / n; ex[i] = std::max (0.0f, a.bands[i] - sm[i]); }
        int best = -1; float bv = 0;
        for (int i = 0; i + 8 < NB; ++i)
        {
            if (bandHz (i) < 150 || bandHz (i + 8) > 12000) continue;
            float x = 0; for (int j = i; j < i + 9; ++j) x += ex[j]; x /= 9.0f; if (x > bv) { bv = x; best = i; }
        }
        auto& m = e.res;
        if (best >= 0 && bv > 0.35f) { m.lo = std::round (bandHz (best) / 1.2f); m.hi = std::round (bandHz (best + 8) * 1.2f); rep.resSpot = bv; } else { m.lo = 250; m.hi = 12000; rep.resSpot = 0; }
        m.depth = std::round (clampv (ma.clarity * (0.8f + bv * 0.6f), 0.0f, 100.0f)); m.on = ma.clarity > 2.0f; rep.changed.push_back ("res");
    }
    if (ma.warm) // keep the sub clean, give a dull top more colour when the target is brighter there
    {
        auto& m = e.warm; const float w = clampv (ma.warmth + warmAdd, 0.0f, 100.0f);
        m.on = w > 2.0f; m.mode = 0; m.drive = std::round (w * 0.6f); m.dry = 100.0f - std::round (w * 0.5f); m.wet = std::round (w * 0.5f); m.tone = ma.style == 2 ? 1.0f : ma.style == 0 ? -1.0f : 0.0f;
        float lack = 0; int n = 0; for (int i = 0; i < NB; ++i) { const float f = bandHz (i); if (f >= 5000 && f <= 12000) { lack += t.bands[i] - a.bands[i]; ++n; } } lack /= std::max (1, n);
        m.amt[0] = 40; m.amt[1] = 100; m.amt[2] = 100; m.amt[3] = std::round (clampv (100.0f + lack * 20.0f, 60.0f, 180.0f)); m.foOn = false; rep.changed.push_back ("warm");
    }
    if (ma.reb) { e.reb.on = true; e.reb.g[0] = ma.vocal; rep.changed.push_back ("reb"); }

    if (! loud || win.size() < 8192) return;
    const Buf cal = win.seconds() > 6.5 ? slice (win, (size_t) ((win.seconds() - 6.0) / 2.0 * win.fs), (size_t) (6.0 * win.fs)) : win;

    // tone, second look: render the result, measure it against the target and correct what is still off
    if (ma.eq)
    {
        int rng[NB], nr = 0; for (int i = 0; i < NB; ++i) if (bandHz (i) >= 50 && bandHz (i) <= 10000) rng[nr++] = i;
        auto dev = [&] (const Analysis& b, float* dOut)
        {
            float d[NB], s[NB];
            for (int i = 0; i < NB; ++i) d[i] = t.bands[i] + tiltAt (bandHz (i)) + presenceAt (bandHz (i)) - b.bands[i];
            for (int i = 0; i < NB; ++i) { float x = 0; int n = 0; for (int j = i - 3; j <= i + 3; ++j) if (j >= 0 && j < NB) { x += d[j]; ++n; } s[i] = x / n; }
            float mean = 0; for (int q = 0; q < nr; ++q) mean += s[rng[q]]; mean /= nr;
            float avg = 0; for (int q = 0; q < nr; ++q) avg += std::abs (s[rng[q]] - mean); avg /= nr;
            for (int i = 0; i < NB; ++i) dOut[i] = s[i] - mean;
            return avg;
        };
        float dv[NB]; const Analysis raw = analyze (cal);
        if (raw.ok)
        {
            const float d0 = dev (raw, dv); float d1 = d0; const float amt = ma.tone / 100.0f * k;
            for (int pass = 0; pass < 2; ++pass)
            {
                const Analysis b = analyze (render (e, cal, false)); if (! b.ok) break;
                d1 = dev (b, dv); if (amt < 0.05f || d1 < 0.6f) break;
                float keep[Eq::N], cur[NB], want[NB]; for (int i = 0; i < Eq::N; ++i) keep[i] = e.eq.p[i].g;
                eqCurve (e.eq, cur); for (int j = 0; j < NB; ++j) want[j] = clampv (cur[j] + (pass ? 0.7f : 0.9f) * amt * dv[j], -7.0f, 7.0f);
                fitEQ (e.eq, want, 6.0f);
                float tmp[NB]; const Analysis b2 = analyze (render (e, cal, false)); const float d2 = b2.ok ? dev (b2, tmp) : 99.0f;
                if (d2 < d1) d1 = d2; else { for (int i = 0; i < Eq::N; ++i) e.eq.p[i].g = keep[i]; break; }
            }
            rep.fitDone = true; rep.fitBefore = d0; rep.fitAfter = d1;
        }
    }

    // loudness: the part before the Maximizer is rendered once; the Maximizer is then tried out in plain maths and the result is checked through the real engine
    if (ma.max)
    {
        auto& m = e.max; m.on = true; m.ceil = ceilAuto;
        const Buf pre = render (e, cal, false); std::vector<float> oL, oR;
        struct Best { float c = 0, gn = 0, sc = 0, miss = 0; MaxStats st; bool have = false; } best;
        auto ev = [&] (float c, float gn) { Maximizer x = m; x.clip = c; x.gain = gn; return simMax (pre, x, oL, oR); };
        static const float clips[6] = { 0, 20, 40, 55, 70, 85 };
        for (int ci = 0; ci < (ma.clipLock ? 1 : 6); ++ci)
        {
            const float c = ma.clipLock ? m.clip : clips[ci]; float gn = 24, miss = 0; MaxStats st = ev (c, gn);
            if (st.lufs < ma.lufs) miss = ma.lufs - st.lufs;
            else { float lo = -12, hi = 24; for (int it = 0; it < 9; ++it) { gn = (lo + hi) / 2; st = ev (c, gn); if (st.lufs < ma.lufs) lo = gn; else hi = gn; } gn = hi; st = ev (c, gn); }
            const float sc = st.score + miss * 4.0f;
            if (! best.have || sc < best.sc - 0.05f) { best.c = c; best.gn = gn; best.st = st; best.sc = sc; best.miss = miss; best.have = true; }
        }
        m.clip = best.c; m.gain = std::round (best.gn * 10.0f) / 10.0f;
        float meas = renderLufs (e, cal);
        if (std::abs (meas - ma.lufs) > 0.3f && best.miss <= 0) { m.gain = clampv (std::round ((m.gain + (ma.lufs - meas)) * 10.0f) / 10.0f, -12.0f, 24.0f); meas = renderLufs (e, cal); }
        rep.stats = ev (m.clip, m.gain); rep.measured = meas; rep.loudDone = true; rep.changed.push_back ("max");
    }
}

// Learn my track: listen to the loudest part, guess the genre, set everything
inline void learn (Engine& e, const Buf& track, const Target& t, const Macros& ma, double seconds, Report& rep)
{
    const size_t from = loudestWindow (track, seconds); const Buf win = slice (track, from, (size_t) (seconds * track.fs));
    const Analysis a = analyze (win); rep = Report();
    if (! a.ok) return;
    rep.genre = genres()[(size_t) guessGenre (a)].name;
    apply (e, a, win, t, ma, true, rep);
}
} // namespace as
} // namespace nl
