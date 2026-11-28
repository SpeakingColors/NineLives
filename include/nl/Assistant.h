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
    static const std::vector<double> win = [] { std::vector<double> w ((size_t) N); for (int i = 0; i < N; ++i) w[(size_t) i] = 0.5 - 0.5 * std::cos (2.0 * kPi * i / N); return w; }();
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
