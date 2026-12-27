// The moving pictures of the window: target match, the display of every module, the spectrogram and the meters.
#pragma once
#include "Ui.h"

namespace ninelives
{
struct ModInfo { const char* id; const char* name; const char* desc; juce::uint32 col; };
inline const std::vector<ModInfo>& modInfos()
{
    static const std::vector<ModInfo> m = {
        { "reb", "Rebalance", "turn drums, bass, vocals or the rest up or down, and give each more attack", 0xffFE91E8 }, { "eq", "EQ", "8 band EQ, any band can be dynamic", 0xffFFD100 }, { "res", "Softer Paws", "tames harsh resonances only when they poke out", 0xffFF7BB1 },
        { "low", "Low End", "mono bass, punch and low balance", 0xff6CC9F5 }, { "mb", "MultiPaw", "4 band dynamics (glue and control)", 0xffA43DFF }, { "tr", "ClawShaper", "punch and sustain", 0xff02EBBA },
        { "warm", "Warmth", "tape, tube or transistor colour", 0xffFF9000 }, { "width", "Width", "4 band stereo width", 0xffCD92FE }, { "max", "Maximizer", "loudness with a hard ceiling", 0xffFF1383 } };
    return m;
}
inline int modIndex (const String& id) { for (int i = 0; i < (int) modInfos().size(); ++i) if (id == modInfos()[(size_t) i].id) return i; return -1; }

// ---- what the plugin hears right now, turned into spectra; one for the whole window
struct Listen
{
    NineLivesProcessor& proc; int N = 0; nl::Fft fft; std::vector<double> win, re, im; std::vector<float> b[4], dbIn, dbOut; float inB[nl::as::NB], outB[nl::as::NB]; bool has = false; float side = -1; double fs = 44100;
    explicit Listen (NineLivesProcessor& p) : proc (p) { reset(); }
    void reset() { has = false; side = -1; for (int i = 0; i < nl::as::NB; ++i) inB[i] = outB[i] = -100; std::fill (dbIn.begin(), dbIn.end(), -160.0f); std::fill (dbOut.begin(), dbOut.end(), -160.0f); }
    bool quiet = true;
    void spectrum (const std::vector<float>& l, const std::vector<float>& r, std::vector<float>& out)
    {
        for (int i = 0; i < N; ++i) { re[(size_t) i] = 0.5 * (l[(size_t) i] + r[(size_t) i]) * win[(size_t) i]; im[(size_t) i] = 0; } fft.run (re.data(), im.data());
        for (int k = 0; k < N / 2; ++k) { const float v = (float) (10.0 * std::log10 ((re[(size_t) k] * re[(size_t) k] + im[(size_t) k] * im[(size_t) k]) / ((double) N * N) + 1.0e-20)); float& o = out[(size_t) k]; o += (v - o) * (v > o ? 0.7f : 0.16f); }
    }
    void tick (bool bands)
    {
        fs = std::max (22050.0, proc.getSampleRate()); const int want = fs > 60000 ? 16384 : 8192;
        if (N != want) { N = want; fft.init (N); win.resize ((size_t) N); re.resize ((size_t) N); im.resize ((size_t) N); for (auto& x : b) x.assign ((size_t) N, 0.0f); dbIn.assign ((size_t) N / 2, -160.0f); dbOut = dbIn; for (int i = 0; i < N; ++i) { const double t = 2 * nl::kPi * i / N; win[(size_t) i] = 0.42 - 0.5 * std::cos (t) + 0.08 * std::cos (2 * t); } }
        proc.readScope (N, b[0].data(), b[1].data(), b[2].data(), b[3].data());
        double e = 0; for (int i = 0; i < N; i += 2) e += b[0][(size_t) i] * b[0][(size_t) i] + b[1][(size_t) i] * b[1][(size_t) i]; quiet = 10.0 * std::log10 (e / N + 1.0e-20) < -70.0;
        spectrum (b[0], b[1], dbIn); spectrum (b[2], b[3], dbOut); if (! bands || quiet) return;
        follow (dbIn, inB); follow (dbOut, outB); has = true;
        double mm = 0, ss = 0; for (int i = N - 2048; i < N; ++i) { const double l = b[2][(size_t) i], r = b[3][(size_t) i]; mm += (l + r) * (l + r); ss += (l - r) * (l - r); } if (mm > 1.0e-9) { const float s = (float) (ss / mm); side = side < 0 ? s : side * 0.9f + s * 0.1f; }
    }
    void follow (const std::vector<float>& d, float* a) const
    {
        const double bw = fs / N; for (int i = 0; i < nl::as::NB; ++i)
        {
            const double f = nl::as::bandHz (i), lo = f * std::pow (2.0, -1.0 / 12), hi = f * std::pow (2.0, 1.0 / 12); double s = 0; int c = 0; for (int k = std::max (1, (int) std::ceil (lo / bw)); k <= std::min (N / 2 - 1, (int) std::floor (hi / bw)); ++k) { s += std::pow (10.0, d[(size_t) k] / 10.0); ++c; }
            if (! c) s = std::pow (10.0, d[(size_t) juce::jlimit (1, N / 2 - 1, (int) std::lround (f / bw))] / 10.0) * std::max (1.0, (hi - lo) / bw); const float v = (float) (10.0 * std::log10 (s + 1.0e-20)); a[i] = a[i] < -99.0f ? v : a[i] + (v - a[i]) * 0.02f;
        }
    }
};

inline void dashed (Graphics& g, const juce::Path& p, float w, float on, float gap) { juce::Path o; const float d[2] = { on, gap }; juce::PathStrokeType (w).createDashedStroke (o, p, d, 2); g.fillPath (o); }

// ---- Target match: the zone of the target and your master in it
struct TargetGraph : Widget
{
    NineLivesProcessor& proc; Listen& ear; nl::as::Target t;
    TargetGraph (NineLivesProcessor& p, Listen& l) : proc (p), ear (l) { setTooltip ("The purple zone is the tone balance of the target. The mint line is your master; it turns pink where it leaves the zone. Grey is your mix before the plugin."); }
    static float tol (float f) { return 2.2f + 2.5f * std::pow (std::abs (std::log2 (f / 1000.0f)) / 5.0f, 2.0f); }
    void paint (Graphics& g) override
    {
        const auto& l = look(); const float W = (float) getWidth(), H = (float) getHeight(), x0 = 34, w = W - 46, h = H - 34, top = 12; g.fillAll (l.disp);
        auto x = [&] (float f) { return x0 + std::log (f / 20.0f) / std::log (1000.0f) * w; }; auto y = [&] (float d) { return top + h * 0.5f - d * h / 36.0f; }; const auto m = mono (11.5f);
        for (float f : { 20.f, 50.f, 100.f, 200.f, 500.f, 1000.f, 2000.f, 5000.f, 10000.f, 20000.f }) { g.setColour (l.grid); g.fillRect (x (f), top, 1.0f, h); text (g, m, l.a5, f >= 1000 ? String ((int) f / 1000) + "k" : String ((int) f), x (f) - 20, H - 18, 40, 14, J::centred); }
        for (int d = -15; d <= 15; d += 5) { g.setColour (l.grid); g.fillRect (x0, y ((float) d), w, 1.0f); text (g, m, l.a5, (d > 0 ? "+" : "") + String (d), 0, y ((float) d) - 7, x0 - 5, 14, J::centredRight); }
        t = proc.target(); juce::Path z; for (int i = 0; i < nl::as::NB; ++i) { const float f = nl::as::bandHz (i); const juce::Point<float> p (x (f), y (t.bands[i] + tol (f))); i ? z.lineTo (p) : z.startNewSubPath (p); } for (int i = nl::as::NB; --i >= 0;) { const float f = nl::as::bandHz (i); z.lineTo (x (f), y (t.bands[i] - tol (f))); } z.closeSubPath();
        juce::Graphics::ScopedSaveState ss (g); g.reduceClipRegion (Rectangle<float> (x0, top, w + 1, h + 1).toNearestInt()); g.setColour (l.a3.withAlpha (0.25f)); g.fillPath (z); g.setColour (l.a3); g.strokePath (z, juce::PathStrokeType (1.2f));
        auto line = [&] (const float* a, Colour c, float lw, bool mark) { float n[nl::as::NB]; for (int i = 0; i < nl::as::NB; ++i) { float s = 0; int k = 0; for (int j = i - 1; j <= i + 1; ++j) if (j >= 0 && j < nl::as::NB) { s += a[j]; ++k; } n[i] = s / (float) k; } nl::as::normBands (n);
            for (int part = 0; part < (mark ? 2 : 1); ++part) { juce::Path p; bool pen = false; for (int i = 1; i < nl::as::NB; ++i) { const bool out = mark && std::abs (n[i] - t.bands[i]) > tol (nl::as::bandHz (i)); if (out != (part == 1)) { pen = false; continue; } if (! pen) p.startNewSubPath (x (nl::as::bandHz (i - 1)), y (n[i - 1])); p.lineTo (x (nl::as::bandHz (i)), y (n[i])); pen = true; } g.setColour (part ? l.a2 : c); g.strokePath (p, juce::PathStrokeType (lw, juce::PathStrokeType::curved, juce::PathStrokeType::rounded)); } };
        if (ear.has) { line (ear.inB, Colour (0xff777777), 1.3f, false); line (ear.outB, l.a1, 2.4f, true); }
        else text (g, fnt (16.0f), l.dim, "Play your track to see your master against the target", x0, top + h * 0.5f - 60, w, 22, J::centred);
    }
};

// ---- the display of the open module. The numbers are the ones of the mockup's canvas (2760 x 1180), scaled to the component.
struct ModDisplay : Widget
{
    NineLivesProcessor& proc; Listen& ear; String id { "eq" }; int eqBand = 0, mbBand = 0, eqPop = -1; std::function<void()> picked, popChanged; std::function<float (const String&)> pv;
    float inH[300], outH[300], grH[300]; int hi = 0; float grNow = 0, shaveNow = 0, reb[4] = { -100, -100, -100, -100 }; std::vector<double> har; float hKey = -1;
    static constexpr float W = 2760, H = 1180, pl = 74;
    explicit ModDisplay (NineLivesProcessor& p, Listen& l) : proc (p), ear (l) { pv = [this] (const String& i) { return proc.v (i); }; clearLanes(); }
    void clearLanes() { for (int i = 0; i < 300; ++i) { inH[i] = outH[i] = -100; grH[i] = 0; } }
    static float fx (float f) { return pl + std::log (f / 20.0f) / std::log (1000.0f) * (W - pl - 20); }
    static float fInv (float x) { return 20.0f * std::pow (1000.0f, (x - pl) / (W - pl - 20)); }
    static float yd (float d) { return 20 + (H - 60) * 0.5f - d * ((H - 60) / 30.0f); }
    static juce::Font M (float px = 26.0f) { return mono (px); }
    void tx (Graphics& g, const String& s, float x, float base, Colour c, int j = 0, float px = 26.0f) { text (g, M (px), c, s, j == 0 ? x : j == 1 ? x - 800 : x - 1600, base - px, 1600, px * 1.3f, j == 0 ? J::centredLeft : j == 1 ? J::centred : J::centredRight, false); }
    static void hline (Graphics& g, float x0, float x1, float y, float w = 2.0f) { g.fillRect (x0, y - w * 0.5f, x1 - x0, w); }
    static void vline (Graphics& g, float x, float y0, float y1, float w = 2.0f) { g.fillRect (x - w * 0.5f, y0, w, y1 - y0); }
    void tickMeters (float gr, float shave)
    {
        float pi = 0, po = 0; const int n = (int) ear.b[0].size(), k0 = std::max (0, n - (int) (ear.fs / 25.0)); for (int i = k0; i < n; ++i) for (int c = 0; c < 2; ++c) { pi = std::max (pi, std::abs (ear.b[c][(size_t) i])); po = std::max (po, std::abs (ear.b[c + 2][(size_t) i])); }
        inH[hi] = nl::g2db (pi); outH[hi] = nl::g2db (po); grH[hi] = gr; hi = (hi + 1) % 300; grNow += (gr - grNow) * 0.15f; shaveNow += (shave - shaveNow) * 0.15f;
        static const int part[4] = { 1, 2, 0, 3 }; static const char* gid[4] = { "reb_d", "reb_b", "reb_v", "reb_o" }; // the engine's order is vocals, drums, bass, other
        for (int j = 0; j < 4; ++j) { const float p = nl::g2db (proc.rebLv[part[j]].exchange (0.0f)) + (p2 (gid[j])); reb[j] = std::max (p, reb[j] - 1.5f); }
    }
    float p2 (const char* i) const { return proc.v (i); }
    void axes (Graphics& g, bool dbs)
    {
        const auto& l = look(); for (float f : { 20.f, 50.f, 100.f, 200.f, 500.f, 1000.f, 2000.f, 5000.f, 10000.f, 20000.f }) { g.setColour (l.grid); vline (g, fx (f), 20, H - 40); tx (g, f >= 1000 ? String ((int) f / 1000) + "k" : String ((int) f), f > 15000 ? fx (f) - 12 : fx (f), H - 10, l.a5, 1); }
        if (dbs) for (int d : { -12, -6, 0, 6, 12 }) { g.setColour (l.grid); hline (g, pl, W - 20, yd ((float) d)); tx (g, (d > 0 ? "+" : "") + String (d), pl - 8, yd ((float) d) + 9, l.a4, 2); }
    }
    void spec (Graphics& g, const std::vector<float>& d, Colour c, bool fill)
    {
        if (d.empty()) return; const double bw = ear.fs / ear.N; const int n = (int) d.size(); juce::Path p; std::vector<float> v; std::vector<float> xs;
        for (float x = pl; x < W - 20; x += 6) { const double f0 = fInv (x), f1 = fInv (x + 6); double s; const double k0 = f0 / bw, k1 = f1 / bw; if (k1 - k0 < 1.0) { const int a = juce::jlimit (1, n - 2, (int) k0); const double t = juce::jlimit (0.0, 1.0, k0 - a); s = d[(size_t) a] * (1 - t) + d[(size_t) a + 1] * t; } else { double e = 0; int q = 0; for (int k = std::max (1, (int) k0); k <= std::min (n - 1, (int) k1); ++k) { e += std::pow (10.0, d[(size_t) k] / 10.0); ++q; } s = 10.0 * std::log10 (e / std::max (1, q) + 1.0e-20); }
            xs.push_back (x); v.push_back ((float) (s + 3.0 * std::log2 (f0 / 1000.0))); }
        for (size_t i = 0; i < v.size(); ++i) { const float a = (v[i > 0 ? i - 1 : 0] + 2 * v[i] + v[std::min (v.size() - 1, i + 1)]) * 0.25f, y = 20 + juce::jlimit (0.0f, 1.0f, (-a - 10) / 90.0f) * (H - 60); i ? p.lineTo (xs[i], y) : p.startNewSubPath (xs[i], y); }
        g.setColour (c); if (fill) { p.lineTo (xs.back(), H - 40); p.lineTo (pl, H - 40); p.closeSubPath(); g.fillPath (p); } else g.strokePath (p, juce::PathStrokeType (3.0f));
    }
    void mags (float dyn, const float* live, std::vector<float>& out) const // the EQ curve in dB every 10 canvas units
    {
        const double fs = std::max (44100.0, proc.getSampleRate()); out.clear(); nl::EqBand eb; std::vector<nl::Biquad> qs;
        for (int i = 0; i < 8; ++i) { const String b = "eq" + String (i + 1) + "_"; if (pv (b + "on") < 0.5f) continue; const float k = live != nullptr ? live[i] : dyn, gg = pv (b + "g") + (pv (b + "dyn") > 0.5f ? pv (b + "dr") * k : 0.0f); if (std::abs (gg) < 0.01f) continue; eb.f = pv (b + "f"); eb.q = pv (b + "q"); eb.type = (int) pv (b + "type"); qs.push_back (nl::as::bandBq (eb, gg, fs)); }
        for (float x = pl; x <= W - 20; x += 10) { const double f = std::min ((double) fInv (x), fs * 0.499); double s = 0; for (auto& q : qs) s += nl::as::magDb (q, f, fs); out.push_back ((float) s); }
    }
    static void curve (juce::Path& p, const std::vector<float>& v, bool back = false, bool start = true) { const int n = (int) v.size(); for (int k = 0; k < n; ++k) { const int i = back ? n - 1 - k : k; const juce::Point<float> q (pl + 10.0f * (float) i, juce::jlimit (0.0f, H, yd (v[(size_t) i]))); if (k == 0 && start) p.startNewSubPath (q); else p.lineTo (q); } }

    void paint (Graphics& g) override
    {
        const auto& l = look(); const auto r = getLocalBounds().toFloat(); { juce::Path c; c.addRoundedRectangle (r, 8.0f); g.setColour (l.disp); g.fillPath (c); }
        { juce::Graphics::ScopedSaveState ss (g); g.addTransform (juce::AffineTransform::scale (r.getWidth() / W, r.getHeight() / H));
          if (id == "reb") paintReb (g); else if (id == "tr" || id == "max") paintLanes (g); else if (id == "warm") paintWarm (g); else if (id == "width") paintWidth (g);
          else { axes (g, id == "eq" || id == "low"); if (! ear.quiet || ! ear.dbOut.empty()) { spec (g, ear.dbIn, juce::Colours::white.withAlpha (0.08f), true); spec (g, ear.dbOut, l.a1, false); } if (id == "eq") paintEq (g); else if (id == "res") paintRes (g); else if (id == "low") paintLow (g); else paintMb (g); } }
        g.setColour (l.line); g.drawRoundedRectangle (r.reduced (0.5f), 8.0f, 1.0f);
    }
    void paintReb (Graphics& g)
    {
        const auto& l = look(); const Colour cols[4] = { l.a4, l.a5, l.a2, l.a3 }; static const char* names[4] = { "Drums", "Bass", "Vocals", "Other" }; static const char* k[4] = { "d", "b", "v", "o" }; const float bw = (W - pl - 80) / 4, top = 90, bot = H - 96; auto yv = [&] (float d) { return top + juce::jlimit (0.0f, 1.0f, -d / 60.0f) * (bot - top); };
        for (int d : { 0, -6, -12, -18, -24, -36, -48, -60 }) { g.setColour (l.grid); hline (g, pl, W - 20, yv ((float) d)); tx (g, String (d), pl - 8, yv ((float) d) + 9, Colour (d > -12 ? 0xffCD92FE : 0xff6CC9F5), 2); }
        for (int j = 0; j < 4; ++j)
        {
            const float x0 = pl + 30 + (float) j * bw, ww = bw - 60, lv = reb[j], gd = pv (String ("reb_") + k[j]), at = pv (String ("reb_p") + k[j]), cx = x0 + ww / 2; g.setColour (juce::Colours::white.withAlpha (0.05f)); g.fillRect (x0, top, ww, bot - top); g.setColour (cols[j].withAlpha (0.85f)); g.fillRect (x0, yv (lv), ww, bot - yv (lv));
            text (g, med (34.0f), cols[j], names[j], x0, 42, ww, 40, J::centred); tx (g, (lv > -99 ? String (lv, 1) : String ("-inf")) + " dB", cx, bot + 36, cols[j], 1); tx (g, "level " + fmtDb (gd) + String::fromUTF8 (" \xc2\xb7 attack ") + String (juce::roundToInt (at)) + "%", cx, bot + 70, l.a4, 1);
            const float fxx = x0 + ww + 22; auto fy = [&] (float d) { return top + (12 - d) / 24 * (bot - top); }; g.setColour (juce::Colours::white.withAlpha (0.10f)); g.fillRect (fxx - 4, top, 8.0f, bot - top); g.setColour (l.a5); g.fillRect (fxx - 14, fy (0) - 1, 28.0f, 2.0f); g.setColour (cols[j]); g.fillRect (fxx - 4, std::min (fy (0), fy (gd)), 8.0f, std::abs (fy (gd) - fy (0))); g.fillRoundedRectangle (fxx - 18, fy (gd) - 7, 36, 14, 3);
        }
        tx (g, String::fromUTF8 ("drag a part up or down = level \xc2\xb7 mouse wheel = attack \xc2\xb7 double click = reset"), pl, 32, l.a5);
    }
    void paintEq (Graphics& g)
    {
        const auto& l = look(); bool any = false; for (int i = 1; i <= 8; ++i) { const String b = "eq" + String (i) + "_"; any = any || (pv (b + "on") > 0.5f && pv (b + "dyn") > 0.5f && std::abs (pv (b + "dr")) > 0.01f); } std::vector<float> rest, full, now; mags (0, nullptr, rest);
        if (any)
        {
            mags (1, nullptr, full); juce::Path a; curve (a, rest); curve (a, full, true, false); a.closeSubPath(); g.setColour (l.a2.withAlpha (0.2f)); g.fillPath (a); juce::Path f; curve (f, full); g.setColour (l.a2); dashed (g, f, 2.5f, 12, 9);
            if (! ear.quiet && pv ("eq_on") > 0.5f) { float k[8]; for (int i = 0; i < 8; ++i) k[i] = proc.eqDyn[i].load(); mags (0, k, now); juce::Path n; curve (n, now); g.strokePath (n, juce::PathStrokeType (5.0f)); }
            tx (g, "yellow = EQ at rest", W - 30, 50, l.a4, 2); tx (g, String::fromUTF8 ("pink dashes = fully triggered \xc2\xb7 pink line = right now"), W - 30, 84, l.a2, 2);
        }
        for (int i = 0; i < 8; ++i) { const String b = "eq" + String (i + 1) + "_"; if (pv (b + "on") < 0.5f || pv (b + "dyn") < 0.5f) continue; const float X = fx (pv (b + "f")), gg = pv (b + "g"), dr = pv (b + "dr"), y1 = yd (gg + dr); g.setColour (l.a2); vline (g, X, std::min (yd (gg), y1), std::max (yd (gg), y1), 3); g.setColour (juce::Colours::black); g.fillEllipse (X - 10, y1 - 10, 20, 20); g.setColour (l.a2); g.drawEllipse (X - 10, y1 - 10, 20, 20, 3); if (! ear.quiet) { const float yn = yd (gg + dr * proc.eqDyn[i].load()); g.fillEllipse (X - 8, yn - 8, 16, 16); } }
        juce::Path c; curve (c, rest); g.setColour (l.a4); g.strokePath (c, juce::PathStrokeType (4.0f));
        for (int i = 0; i < 8; ++i)
        {
            const String b = "eq" + String (i + 1) + "_"; const bool on = pv (b + "on") > 0.5f, dyn = pv (b + "dyn") > 0.5f; const float X = fx (pv (b + "f")), Y = yd (on ? pv (b + "g") : 0.0f), rr = i == eqBand ? 19.0f : 15.0f;
            if (i == eqBand) { g.setColour (l.selbd.withAlpha (0.35f)); g.fillEllipse (X - rr - 7, Y - rr - 7, 2 * rr + 14, 2 * rr + 14); } g.setColour (! on ? Colour (0xff555555) : dyn ? l.a2 : l.a4); g.fillEllipse (X - rr, Y - rr, 2 * rr, 2 * rr); text (g, med (24.0f), juce::Colours::black, String (i + 1), X - rr, Y - rr, 2 * rr, 2 * rr, J::centred, false);
            if (i == eqBand) tx (g, fmtHz (pv (b + "f")) + "  " + fmtDb (pv (b + "g")), juce::jlimit (pl + 170, W - 190, X), Y < 90 ? Y + 60 : Y - 34, l.a4, 1);
        }
    }
    void paintRes (Graphics& g)
    {
        const auto& l = look(); const float lo = pv ("res_lo"), hi2 = std::max (pv ("res_hi"), lo * 1.5f), a = fx (lo), b = fx (std::min (20000.0f, hi2)); g.setColour (l.a3.withAlpha (0.16f)); g.fillRect (a, 20.0f, b - a, H - 60); g.setColour (l.a3); vline (g, a, 20, H - 40, 4); vline (g, b, 20, H - 40, 4);
        const float sp = std::log2 (hi2 / lo) / 24.0f; float big = 0; int bk = 0; for (int k = 0; k < 24; ++k) { const float r = proc.resRed[k].load(); if (r > big) { big = r; bk = k; } if (r < 0.05f) continue; const float x0 = fx (std::min (19900.0f, lo * std::pow (2.0f, sp * (float) k))), x1 = fx (std::min (20000.0f, lo * std::pow (2.0f, sp * (float) (k + 1)))); g.setColour (l.a2.withAlpha (0.85f)); g.fillRoundedRectangle (x0 + 3, 20, std::max (3.0f, x1 - x0 - 6), r / 9.0f * (H - 60) * 0.45f, 5); }
        tx (g, "pink bars = cut right now (dB)", pl + 10, H - 56, l.a2); if (big > 0.3f) tx (g, "-" + String (big, 1) + " dB at " + fmtHz (lo * std::pow (2.0f, sp * ((float) bk + 0.5f))), juce::jlimit (pl + 260, W - 280, fx (std::min (20000.0f, lo * std::pow (2.0f, sp * ((float) bk + 0.5f))))), 20 + big / 9.0f * (H - 60) * 0.45f + 40, l.a2, 1);
    }
    void paintLow (Graphics& g) { const auto& l = look(); const float X = fx (pv ("low_mono")); g.setColour (l.a5.withAlpha (0.12f)); g.fillRect (pl, 20.0f, X - pl, H - 60); g.setColour (l.a5); vline (g, X, 20, H - 40, 4); tx (g, "mono below " + fmtHz (pv ("low_mono")), X + 14, 54, l.a5); tx (g, "punch GR " + down (proc.lowGr.load()) + " dB", X + 14, 90, l.a2); }
    void paintMb (Graphics& g)
    {
        const auto& l = look(); float ed[5] = { pl, 0, 0, 0, W - 20 }, xs[3]; for (int i = 0; i < 3; ++i) xs[i] = pv ("mb_x" + String (i + 1)); std::sort (xs, xs + 3); for (int i = 0; i < 3; ++i) ed[i + 1] = fx (xs[i]);
        for (int i = 0; i < 4; ++i)
        {
            const float th = pv ("mb" + String (i + 1) + "_th"), ty = 20 + juce::jlimit (0.0f, 1.0f, -th / 60) * (H - 60), gr = proc.mbGr[i].load(); g.setColour (i == mbBand ? l.a3.withAlpha (0.14f) : juce::Colours::white.withAlpha (0.02f)); g.fillRect (ed[i], 20.0f, ed[i + 1] - ed[i], H - 60);
            g.setColour (l.a2); juce::Path p; p.startNewSubPath (ed[i] + 4, ty); p.lineTo (ed[i + 1] - 4, ty); dashed (g, p, 3, 10, 7); g.fillRect (ed[i] + 10, 20.0f, 26.0f, std::min (gr * 14, H - 60)); tx (g, "GR " + down (gr), ed[i] + 44, 50, l.a4); tx (g, "thr " + whole (th), ed[i] + 44, ty - 10, l.a2);
        }
        for (int i = 0; i < 3; ++i) { g.setColour (l.a5); vline (g, ed[i + 1], 20, H - 40, 4); tx (g, fmtHz (xs[i]), ed[i + 1] + 10, H - 56, l.a5); } tx (g, "threshold scale 0 to -60 dB (top to bottom)", W - 30, H - 92, l.a5, 2);
    }
    void paintLanes (Graphics& g)
    {
        const auto& l = look(); const float top = 20, bot = H - 40; auto yv = [&] (float d) { return top + juce::jlimit (0.0f, 1.0f, -d / 30) * (bot - top); }; for (int d : { 0, -6, -12, -18, -24, -30 }) { g.setColour (l.grid); hline (g, pl, W - 20, yv ((float) d)); tx (g, String (d), pl - 8, juce::jlimit (28.0f, H, yv ((float) d) + 9), l.a4, 2); }
        const float dx = (W - 20 - pl) / 299; auto lane = [&] (const float* a, juce::Path& p) { for (int k = 0; k < 300; ++k) { const juce::Point<float> q (pl + (float) k * dx, yv (a[(hi + k) % 300])); k ? p.lineTo (q) : p.startNewSubPath (q); } };
        { juce::Path p; lane (inH, p); p.lineTo (W - 20, bot); p.lineTo (pl, bot); p.closeSubPath(); g.setColour (juce::Colours::white.withAlpha (0.10f)); g.fillPath (p); } { juce::Path p; lane (outH, p); g.setColour (l.a1); g.strokePath (p, juce::PathStrokeType (3.5f)); }
        tx (g, "peak level over time (dBFS): grey = in, mint = out", W - 30, H - 56, l.a5, 2);
        if (id == "tr") { tx (g, "punch stage " + down (proc.clawGr[0].load()) + String::fromUTF8 (" dB \xc2\xb7 sustain stage ") + down (proc.clawGr[1].load()) + " dB", pl + 10, H - 56, l.a4); return; }
        const float ce = pv ("max_ceil"), cl = pv ("max_clip"), thr = ce - 0.3f, X = 9 * (1 - cl / 100), push = pv ("max_gain"); { juce::Path p; p.startNewSubPath (pl, yv (ce)); p.lineTo (W - 20, yv (ce)); g.setColour (l.a4); dashed (g, p, 3, 12, 8); tx (g, "ceiling " + String (ce, 1) + " dB", pl + 10, yv (ce) + 40, l.a4); }
        { juce::Path p; for (int k = 0; k < 300; ++k) { const juce::Point<float> q (pl + (float) k * dx, top + juce::jlimit (0.0f, 1.0f, grH[(hi + k) % 300] / 12) * (bot - top) * 0.5f); k ? p.lineTo (q) : p.startNewSubPath (q); } g.setColour (l.a2); g.strokePath (p, juce::PathStrokeType (3.5f)); } tx (g, "limiter gain reduction (pink, top, 0 to -12 dB)", pl + 10, H - 56, l.a2);
        const float sc = std::max (shaveNow / 2.5f, grNow / 2.5f); const char* word = sc < 0.6f ? "clean" : sc < 1.4f ? "loud, mostly clean" : sc < 2.4f ? "hot: clipping on the hits" : "very hot: heavy clipping, check it by ear"; const String dot = String::fromUTF8 (" \xc2\xb7 ");
        tx (g, (cl > 0 ? "clipper shaving " + String (shaveNow, 1) + " dB (clips above " + String (thr + X, 1) + " dB)" : String ("clipper off")) + dot + "limiter " + String (grNow, 1) + " dB" + dot + word, W - 30, H - 128, l.a4, 2); tx (g, "lookahead limiter (5 ms)", W - 30, H - 92, l.a5, 2);
        if (cl > 0) { const float y = yv (thr + X - push); juce::Path p; p.startNewSubPath (pl, y); p.lineTo (W - 20, y); g.setColour (l.a2); dashed (g, p, 3, 5, 9); tx (g, "input above this line gets clipped", pl + 10, y > H - 150 ? y - 12 : y + 36, l.a2); }
    }
    void paintWarm (Graphics& g)
    {
        const auto& l = look(); const float cx = W * 0.3f, cy = H / 2 - 10, R = H / 2 - 66; g.setColour (l.grid); g.drawRect (Rectangle<float> (cx - R, cy - R, 2 * R, 2 * R), 2.0f); hline (g, cx - R, cx + R, cy); vline (g, cx, cy - R, cy + R);
        nl::SatStage st; const int mode = (int) pv ("warm_mode"); const float dr = pv ("warm_drive"), wet = pv ("warm_wet") / 100, dry = pv ("warm_dry") / 100; st.set (mode, dr); juce::Path p; for (int i = 0; i <= 256; ++i) { const float x = -1 + 2 * (float) i / 256, y = cy - juce::jlimit (-1.2f, 1.2f, st.tick (x)) * R / 1.2f; i ? p.lineTo (cx + x * R, y) : p.startNewSubPath (cx + x * R, y); } g.setColour (l.a4); g.strokePath (p, juce::PathStrokeType (4.0f));
        tx (g, "input", cx, cy + R + 36, l.a5, 1); { juce::Graphics::ScopedSaveState ss (g); g.addTransform (juce::AffineTransform::rotation (-juce::MathConstants<float>::halfPi, cx - R - 26, cy)); tx (g, "output", cx - R - 26, cy + 8, l.a5, 1); }
        const float key = (float) mode * 1000 + dr * 7.3f + wet * 0.137f + dry * 0.0173f; if (key != hKey)
        {
            hKey = key; constexpr int N = 1024; std::vector<double> a ((size_t) N), b ((size_t) N, 0.0); for (int i = 0; i < N; ++i) { const float x = 0.5f * (float) std::sin (2 * nl::kPi * 8 * i / N); a[(size_t) i] = (st.tick (x) * wet + x * dry) * (0.5 - 0.5 * std::cos (2 * nl::kPi * i / N)); } nl::as::fft (a.data(), b.data(), N);
            har.clear(); double ref = 1; for (int h = 1; h <= 10; ++h) { const double e = a[(size_t) (8 * h)] * a[(size_t) (8 * h)] + b[(size_t) (8 * h)] * b[(size_t) (8 * h)]; if (h == 1) ref = std::max (1.0e-20, e); har.push_back (10 * std::log10 (e / ref + 1.0e-12)); }
        }
        const float hx = W * 0.58f, hw = W * 0.38f; tx (g, "harmonics added by the colour (test tone, dB)", hx, 50, l.a5); static const char* bn[4] = { "low ", "low mid ", "high mid ", "high " }; String t = "bands: "; for (int i = 0; i < 4; ++i) t << (i ? String::fromUTF8 (" \xc2\xb7 ") : String()) << bn[i] << juce::roundToInt (pv ("warm_amt" + String (i + 1))) << "%"; tx (g, t, hx, 88, l.a3.brighter (0.3f)); if (pv ("warm_fo_on") > 0.5f) tx (g, "focus: " + fmtHz (pv ("warm_fo_f")) + ", Q " + String (pv ("warm_fo_q"), 1), hx, 124, l.a2);
        for (int i = 0; i < 10; ++i) { const float bh = juce::jlimit (0.0f, 1.0f, (float) (har[(size_t) i] + 90) / 90) * (H - 260), x = hx + (float) i * hw / 10; g.setColour (i == 0 ? Colour (0xff666666) : l.a4); g.fillRoundedRectangle (x + 8, H - 60 - bh, hw / 10 - 16, bh, 4); tx (g, String (i + 1), x + hw / 20, H - 24, l.a5, 1); tx (g, har[(size_t) i] < -89 ? String ("-") : whole (har[(size_t) i]), x + hw / 20, H - 72 - bh, l.a5, 1); }
    }
    static constexpr float wCx = H / 2 + 30, wR = H / 2 - 56, wBx = H / 2 + 30 + H / 2 - 56 + 90, wBw = W - 30 - (H / 2 + 30 + H / 2 - 56 + 90);
    void paintWidth (Graphics& g)
    {
        const auto& l = look(); const float cx = wCx, cy = H / 2 - 14, R = wR; g.setColour (l.grid); g.drawEllipse (cx - R, cy - R, 2 * R, 2 * R, 2); hline (g, cx - R, cx + R, cy); vline (g, cx, cy - R, cy + R); tx (g, "M", cx, cy - R - 8, l.a5, 1); tx (g, "L", cx - R * 0.75f, cy - R * 0.75f, l.a5, 1); tx (g, "R", cx + R * 0.75f, cy - R * 0.75f, l.a5, 1);
        String corr = "-"; const int n = (int) ear.b[2].size(); if (n >= 2048 && ! ear.quiet) { double sl = 0, sr = 0, x = 0; g.setColour (l.a3.brighter (0.2f).withAlpha (0.65f)); for (int i = n - 2048; i < n; i += 2) { const float a = ear.b[2][(size_t) i], b = ear.b[3][(size_t) i], mm = juce::jlimit (-0.98f, 0.98f, (a + b) * 0.99f), s = juce::jlimit (-0.98f, 0.98f, (a - b) * 0.99f); g.fillRect (cx + s * R - 2, cy - mm * R - 2, 5.0f, 5.0f); sl += a * a; sr += b * b; x += a * b; } corr = String (x / std::sqrt (sl * sr + 1.0e-20), 2); }
        tx (g, "correlation " + corr, cx, H - 14, l.a4, 1); float ed[5] = { 40, 0, 0, 0, 16000 }; for (int i = 0; i < 3; ++i) ed[i + 1] = pv ("width_x" + String (i + 1)); std::sort (ed + 1, ed + 4);
        for (int i = 0; i < 4; ++i) { const float v = pv ("width_w" + String (i + 1)), x0 = wBx + (float) i * wBw / 4 + 10, ww = wBw / 4 - 20, top = 40, hh = H - 150, y0 = top + hh * (1 - v / 200); g.setColour (juce::Colours::white.withAlpha (0.05f)); g.fillRect (x0, top, ww, hh); g.setColour (l.a3); g.fillRect (x0, y0, ww, top + hh - y0); g.setColour (l.a4); hline (g, x0, x0 + ww, top + hh / 2, 3); tx (g, String (juce::roundToInt (v)) + "%", x0 + ww / 2, y0 - 12 < top + 26 ? top + 32 : y0 - 12, l.a4, 1); tx (g, fmtHz (ed[i]) + " to " + fmtHz (ed[i + 1]), x0 + ww / 2, H - 72, l.a5, 1, 24); }
        tx (g, "100% line = unchanged", wBx + 10, H - 26, l.a5);
    }

    // ---- mouse: everything drawn can be moved. A quick click on an EQ dot opens its small window.
    enum { nothing, dEq, dReb, dRes, dLow, dMbx, dMbt, dW }; int drag = nothing, di = 0; float x0 = 0, y0 = 0, f0 = 0, g0 = 0; bool movedYet = false; String ids[2];
    juce::RangedAudioParameter* par (const String& i) const { return proc.apvts.getParameter (i); }
    void setv (const String& i, float v) { if (auto* p = par (i)) p->setValueNotifyingHost (p->convertTo0to1 (v)); }
    void one (const String& label, const String& i, float v) { proc.push (label); if (auto* p = par (i)) { p->beginChangeGesture(); p->setValueNotifyingHost (p->convertTo0to1 (v)); p->endChangeGesture(); } }
    juce::Point<float> at (const juce::MouseEvent& e) const { return { e.position.x / (float) getWidth() * W, e.position.y / (float) getHeight() * H }; }
    int rebAt (float X) const { const int j = (int) std::floor ((X - pl) / ((W - pl - 80) / 4)); return j >= 0 && j < 4 ? j : -1; }
    static const char* rk (int j) { static const char* k[4] = { "d", "b", "v", "o" }; return k[j]; }
    int eqAt (juce::Point<float> q, float most) const { int best = -1; for (int i = 0; i < 8; ++i) { const String b = "eq" + String (i + 1) + "_"; const float d = q.getDistanceFrom ({ fx (pv (b + "f")), yd (pv (b + "on") > 0.5f ? pv (b + "g") : 0.0f) }); if (d < most) { most = d; best = i; } } return best; }
    void mouseMove (const juce::MouseEvent& e) override
    {
        const auto q = at (e); auto c = juce::MouseCursor::NormalCursor; if (id == "eq" && eqAt (q, 46) >= 0) c = juce::MouseCursor::PointingHandCursor; else if (id == "reb" && rebAt (q.x) >= 0) c = juce::MouseCursor::UpDownResizeCursor; else if (id == "width" && q.x > wBx) c = juce::MouseCursor::UpDownResizeCursor;
        else if (id == "res" && (std::abs (fx (pv ("res_lo")) - q.x) < 24 || std::abs (fx (pv ("res_hi")) - q.x) < 24)) c = juce::MouseCursor::LeftRightResizeCursor; else if (id == "low" && std::abs (fx (pv ("low_mono")) - q.x) < 24) c = juce::MouseCursor::LeftRightResizeCursor;
        else if (id == "mb") { c = juce::MouseCursor::UpDownResizeCursor; for (int i = 1; i <= 3; ++i) if (std::abs (fx (pv ("mb_x" + String (i))) - q.x) < 22) c = juce::MouseCursor::LeftRightResizeCursor; } setMouseCursor (c);
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        const auto q = at (e); drag = nothing; movedYet = false; x0 = q.x; y0 = q.y; ids[0] = ids[1] = {};
        if (id == "eq") { const int b = eqAt (q, 46); if (b >= 0) { drag = dEq; di = b; ids[0] = "eq" + String (b + 1) + "_f"; ids[1] = "eq" + String (b + 1) + "_g"; f0 = pv (ids[0]); g0 = pv (ids[1]); if (eqBand != b) { eqBand = b; if (picked) picked(); } } else if (eqPop >= 0) { eqPop = -1; if (popChanged) popChanged(); } }
        else if (id == "reb") { const int j = rebAt (q.x); if (j >= 0) { drag = dReb; ids[0] = String ("reb_") + rk (j); g0 = pv (ids[0]); } }
        else if (id == "res") { for (const char* k : { "res_lo", "res_hi" }) if (std::abs (fx (pv (k)) - q.x) < 24) { drag = dRes; ids[0] = k; } }
        else if (id == "low") { if (std::abs (fx (pv ("low_mono")) - q.x) < 28) { drag = dLow; ids[0] = "low_mono"; } }
        else if (id == "mb") { for (int i = 1; i <= 3; ++i) if (std::abs (fx (pv ("mb_x" + String (i))) - q.x) < 22) { drag = dMbx; di = i; ids[0] = "mb_x" + String (i); } if (drag == nothing) { int b = 0; for (int i = 1; i <= 3; ++i) if (q.x > fx (pv ("mb_x" + String (i)))) ++b; drag = dMbt; ids[0] = "mb" + String (b + 1) + "_th"; if (mbBand != b) { mbBand = b; if (picked) picked(); } } }
        else if (id == "width" && q.x > wBx) { drag = dW; ids[0] = "width_w" + String (1 + juce::jlimit (0, 3, (int) ((q.x - wBx) / (wBw / 4)))); }
        repaint();
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (drag == nothing) return; const auto q = at (e);
        if (! movedYet) { if (std::hypot (q.x - x0, q.y - y0) < 10) return; movedYet = true; proc.push (modInfos()[(size_t) modIndex (id)].name); for (auto& i : ids) if (i.isNotEmpty()) par (i)->beginChangeGesture(); if (eqPop >= 0) { eqPop = -1; if (popChanged) popChanged(); } }
        const float f = juce::jlimit (20.0f, 20000.0f, fInv (q.x)); auto r1 = [] (float v) { return std::round (v * 10.0f) / 10.0f; };
        if (drag == dEq) { setv (ids[0], juce::jlimit (20.0f, 20000.0f, f0 * fInv (q.x) / fInv (x0))); setv (ids[1], juce::jlimit (-12.0f, 12.0f, r1 (g0 - (q.y - y0) / ((H - 60) / 30)))); }
        else if (drag == dReb) setv (ids[0], juce::jlimit (-12.0f, 12.0f, r1 (g0 - (q.y - y0) / ((H - 186) / 24)))); else if (drag == dRes || drag == dLow) setv (ids[0], f);
        else if (drag == dMbx) { const float lo = di > 1 ? pv ("mb_x" + String (di - 1)) * 1.2f : 40.0f, up = di < 3 ? pv ("mb_x" + String (di + 1)) / 1.2f : 16000.0f; setv (ids[0], juce::jlimit (lo, std::max (lo, up), f)); }
        else if (drag == dMbt) setv (ids[0], std::round (juce::jlimit (-60.0f, 0.0f, -(q.y - 20) / (H - 60) * 60))); else if (drag == dW) setv (ids[0], std::round (juce::jlimit (0.0f, 200.0f, (1 - (q.y - 40) / (H - 150)) * 200)));
        repaint();
    }
    void mouseUp (const juce::MouseEvent&) override { if (movedYet) { for (auto& i : ids) if (i.isNotEmpty()) par (i)->endChangeGesture(); } else if (drag == dEq) { eqPop = eqPop == di ? -1 : di; if (popChanged) popChanged(); } drag = nothing; movedYet = false; repaint(); }
    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        const auto q = at (e); if (id == "reb") { const int j = rebAt (q.x); if (j >= 0) { proc.push ("Rebalance reset"); for (const char* k : { "reb_", "reb_p" }) if (auto* p = par (String (k) + rk (j))) p->setValueNotifyingHost (p->getDefaultValue()); } return; }
        if (id != "eq" || eqAt (q, 46) < 0) return; if (eqPop >= 0) { eqPop = -1; if (popChanged) popChanged(); } const String i = "eq" + String (eqBand + 1) + "_on"; one ("Band on/off", i, pv (i) > 0.5f ? 0.0f : 1.0f);
    }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        if (w.deltaY == 0) return; const bool up = w.deltaY > 0; const auto q = at (e); if (id == "reb") { const int j = rebAt (q.x); if (j >= 0) { const String i = String ("reb_p") + rk (j); one ("Rebalance attack", i, juce::jlimit (0.0f, 100.0f, pv (i) + (up ? 5.0f : -5.0f))); } }
        else if (id == "eq") { const String i = "eq" + String (eqBand + 1) + "_q"; one ("EQ width", i, juce::jlimit (0.3f, 6.0f, pv (i) * (up ? 1.1f : 0.9f))); }
    }
};

// ---- a running spectrogram: the original on top, the repaired sound below
struct SpecView : Widget
{
    NineLivesProcessor& proc; Listen& ear; static constexpr int IW = 684, IH = 150; juce::Image a { juce::Image::RGB, IW, IH, true }, b { juce::Image::RGB, IW, IH, true }; int pos = 0; nl::Fft fft; std::vector<double> re, im, win; bool any = false;
    SpecView (NineLivesProcessor& p, Listen& l) : proc (p), ear (l) { fft.init (2048); re.resize (2048); im.resize (2048); for (int i = 0; i < 2048; ++i) win.push_back (0.5 - 0.5 * std::cos (2 * nl::kPi * i / 2048)); setTooltip ("The last 23 seconds: time runs from left to right, low sounds at the bottom, bright colours are loud. Top: what comes in. Bottom: after the repair tools."); clear(); }
    void clear() { for (auto* i : { &a, &b }) i->clear (i->getBounds(), look().disp); any = false; pos = 0; }
    static Colour heat (float v) { static const juce::uint32 c[6] = { 0xff06080a, 0xff280a5a, 0xffa43dff, 0xffff1383, 0xffffd100, 0xffffffe6 }; const float p = juce::jlimit (0.0f, 1.0f, v) * 5.0f; const int i = std::min (4, (int) p); return Colour (c[i]).interpolatedWith (Colour (c[i + 1]), p - (float) i); }
    void column (juce::Image& img, const std::vector<float>& l, const std::vector<float>& r)
    {
        const size_t o = l.size() - 2048; for (size_t i = 0; i < 2048; ++i) { re[i] = 0.5 * (l[o + i] + r[o + i]) * win[i]; im[i] = 0; } fft.run (re.data(), im.data()); juce::Image::BitmapData d (img, pos, 0, 1, IH, juce::Image::BitmapData::writeOnly);
        for (int y = 0; y < IH; ++y) { const double k = std::min (1022.0, 30.0 * std::pow (20000.0 / 30.0, 1.0 - (double) y / (IH - 1)) / (ear.fs / 2048)); const size_t k0 = (size_t) k; const double t = k - (double) k0, e = (re[k0] * re[k0] + im[k0] * im[k0]) * (1 - t) + (re[k0 + 1] * re[k0 + 1] + im[k0 + 1] * im[k0 + 1]) * t; d.setPixelColour (0, y, heat ((float) ((10 * std::log10 (e + 1.0e-20) - 20 * std::log10 (512.0) + 100) / 90))); }
    }
    void tick() { if (ear.quiet || ear.b[0].size() < 2048) return; column (a, ear.b[0], ear.b[1]); column (b, ear.b[2], ear.b[3]); pos = (pos + 1) % IW; any = true; }
    void paint (Graphics& g) override
    {
        const auto& l = look(); g.fillAll (l.disp); const float W = (float) getWidth(), H = (float) getHeight(), x0 = 40, ph = (H - 30) / 2, w = W - x0 - 6; const bool on = proc.v ("rep_on") > 0.5f; int n = 0;
        for (auto* i : { &a, &b })
        {
            const float y0 = 4 + (float) n * (ph + 4); const auto r = Rectangle<float> (x0, y0, w, ph); if (any && (n == 0 || on)) { juce::Graphics::ScopedSaveState ss (g); g.reduceClipRegion (r.toNearestInt()); const float k = w / (float) IW; g.setImageResamplingQuality (Graphics::mediumResamplingQuality); g.drawImageTransformed (*i, juce::AffineTransform::scale (k, ph / (float) IH).translated (x0 - (float) pos * k, y0)); g.drawImageTransformed (*i, juce::AffineTransform::scale (k, ph / (float) IH).translated (x0 + (float) (IW - pos) * k, y0)); }
            else text (g, fnt (16.0f), l.dim, n == 0 ? "Play your track to see it here" : "The repaired version appears here once a tool is on", x0, y0, w, ph, J::centred);
            for (float f : { 100.f, 1000.f, 10000.f }) text (g, mono (11.0f), l.a5, f >= 1000 ? String ((int) f / 1000) + "k" : String ((int) f), 0, y0 + (1 - std::log (f / 30) / std::log (20000.0f / 30)) * ph - 7, x0 - 5, 14, J::centredRight); text (g, fnt (12.5f), l.a4, n == 0 ? "original" : "repaired", x0 + 6, y0 + 3, 90, 15); ++n;
        }
        for (int i = 0; i <= 4; ++i) text (g, mono (11.0f), l.a5, i == 4 ? String ("now") : "-" + String (juce::roundToInt ((float) (IW * (4 - i)) / 120.0f)) + " s", x0 + w * (float) i / 4 - (i == 0 ? 0 : i == 4 ? 60 : 30), H - 17, 60, 14, i == 0 ? J::centredLeft : i == 4 ? J::centredRight : J::centred);
    }
};

struct Meters : Widget
{
    NineLivesProcessor& proc; float lv[4] = { -100, -100, -100, -100 }, hold[4] = { -100, -100, -100, -100 }; int ht[4] = {};
    explicit Meters (NineLivesProcessor& p) : proc (p) { setTooltip ("Left: your mix as it comes in. Right: the master. Blue is safe, purple is loud, pink is at the top. The yellow dashes are the ceiling of the Maximizer. The small numbers are the highest peaks."); }
    void tick() { const float n[4] = { nl::g2db (proc.inPk[0].exchange (0)), nl::g2db (proc.inPk[1].exchange (0)), nl::g2db (proc.outPk[0].exchange (0)), nl::g2db (proc.outPk[1].exchange (0)) }; for (int i = 0; i < 4; ++i) { lv[i] = std::max (n[i], std::max (-100.0f, lv[i] - 0.8f)); if (n[i] >= hold[i]) { hold[i] = n[i]; ht[i] = 45; } else if (--ht[i] < 0) hold[i] = std::max (-100.0f, hold[i] - 1.2f); } }
    void paint (Graphics& g) override
    {
        const auto& l = look(); const float top = 5, bot = (float) getHeight() - 18; auto y = [&] (float d) { return top + juce::jlimit (0.0f, 1.0f, -d / 60) * (bot - top); }; static const float xs[4] = { 8, 31, 98, 121 }; const float bw = 20;
        juce::ColourGradient gr (Colour (0xffFF1383), 0, top, Colour (0xff398BC4), 0, bot, false); gr.addColour ((y (-0.3f) - top) / (bot - top), Colour (0xffFF1383)); gr.addColour ((y (-3) - top) / (bot - top), Colour (0xffA43DFF)); gr.addColour ((y (-12) - top) / (bot - top), Colour (0xffA43DFF)); gr.addColour ((y (-15) - top) / (bot - top), Colour (0xff6CC9F5)); auto pc = [] (float d) { return Colour (d >= -0.05f ? 0xffFF1383 : d > -12 ? 0xffCD92FE : 0xff6CC9F5); };
        for (int i = 0; i < 4; ++i)
        {
            const Rectangle<float> b (xs[i], top, bw, bot - top); g.setColour (l.disp); g.fillRoundedRectangle (b, 3); juce::ColourGradient tube (juce::Colours::white.withAlpha (0.04f), b.getX(), 0, juce::Colours::white.withAlpha (0.04f), b.getRight(), 0, false); tube.addColour (0.5, juce::Colours::white.withAlpha (0.10f)); g.setGradientFill (tube); g.fillRoundedRectangle (b, 3);
            if (lv[i] > -60) { juce::Graphics::ScopedSaveState ss (g); juce::Path c; c.addRoundedRectangle (b, 3); g.reduceClipRegion (c); const auto f = b.withTop (y (lv[i])); g.setGradientFill (gr); g.fillRect (f); juce::ColourGradient sh (juce::Colours::white.withAlpha (0.28f), b.getX(), 0, juce::Colours::black.withAlpha (0.25f), b.getRight(), 0, false); sh.addColour (0.35, juce::Colours::white.withAlpha (0.0f)); g.setGradientFill (sh); g.fillRect (f); }
            if (hold[i] > -60) { g.setColour (pc (hold[i]).withAlpha (0.35f)); g.fillRoundedRectangle (b.getX() - 1, y (hold[i]) - 3, bw + 2, 6, 3); g.setColour (pc (hold[i])); g.fillRoundedRectangle (b.getX(), y (hold[i]) - 1.2f, bw, 2.6f, 1); }
            text (g, mono (9.0f), pc (hold[i]), hold[i] > -60 ? String (hold[i], 1) : String ("-inf"), xs[i] - 6 + (i % 2 ? 2 : -2), bot + 3, bw + 12, 13, J::centred, false);
        }
        for (int d : { 0, -3, -6, -9, -12, -18, -24, -30, -40, -50, -60 }) for (float x : { 59.0f, 142.0f }) text (g, mono (10.5f), Colour (d >= 0 ? 0xffFF1383 : d > -12 ? 0xffCD92FE : 0xff6CC9F5), String (d), x - 5, y ((float) d) - 7, 30, 14, J::centred, false);
        const float cy = y (proc.v ("max_ceil")); g.setColour (l.a4); for (float x = 95; x < 142; x += 5) g.fillRect (x, cy - 0.6f, 3.2f, 1.3f);
    }
};
} // namespace ninelives
