// The Nine Lives window, ported from the approved mockup (docs/mockups). Design space 1600 x 940, scaled as one piece.
// Ported so far: frame, header, module strip, Modules page (Rebalance, EQ, Softer Paws, Low End, MultiPaw, ClawShaper, Warmth, Width, Maximizer), meters.
// Not ported yet: presets, cat logo, colour looks, band window and EQ popup.
#include "PluginEditor.h"
#include "BinaryData.h"

namespace ninelives
{
using juce::Colour; using juce::Rectangle; using juce::String;
namespace col
{
    const Colour bg { 0xff0e0f14 }, panel { 0xff15161d }, line { 0xff2a2c38 }, disp { 0xff05060a }, grid { 0xff1c1f2b }, text { 0xffe8e6e1 }, dim { 0xff9a9690 },
                 mint { 0xff02ebba }, pink { 0xffff1383 }, orchid { 0xffa43dff }, yel { 0xffffd23f }, sky { 0xff6cc9f5 }, peri { 0xff774bf9 }, ocean { 0xff398bc4 }, title { 0xffe1cbf4 };
}
static juce::Font fnt (float h, bool bold = false) { return juce::Font (juce::FontOptions (h, bold ? juce::Font::bold : juce::Font::plain)); }
static juce::Font mono (float h) { return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), h, juce::Font::plain)); }
static const PD* findPD (const String& id) { for (const auto& d : params()) if (d.id == id) return &d; return nullptr; }

struct NLLook : juce::LookAndFeel_V4
{
    NLLook()
    {
        setColour (juce::ComboBox::backgroundColourId, col::panel); setColour (juce::ComboBox::outlineColourId, col::line); setColour (juce::ComboBox::textColourId, col::text); setColour (juce::ComboBox::arrowColourId, col::dim);
        setColour (juce::PopupMenu::backgroundColourId, col::panel); setColour (juce::PopupMenu::textColourId, col::text); setColour (juce::PopupMenu::highlightedBackgroundColourId, col::orchid.withAlpha (0.4f));
        setColour (juce::TooltipWindow::backgroundColourId, Colour (0xff1c1c2a)); setColour (juce::TooltipWindow::textColourId, col::text); setColour (juce::TooltipWindow::outlineColourId, col::orchid);
    }
    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s) override
    {
        const auto b = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (4.0f); const float r = std::min (b.getWidth(), b.getHeight()) * 0.5f, cx = b.getCentreX(), cy = b.getCentreY(), a = a0 + pos * (a1 - a0);
        const Colour c = s.findColour (juce::Slider::rotarySliderFillColourId);
        g.setColour (Colour (0xff0b0c11)); g.fillEllipse (cx - r, cy - r, 2 * r, 2 * r);
        juce::Path track; track.addCentredArc (cx, cy, r - 1.5f, r - 1.5f, 0, a0, a1, true); g.setColour (col::line); g.strokePath (track, juce::PathStrokeType (3.0f));
        const bool bip = s.getMinimum() < 0 && s.getMaximum() > 0; const float mid = bip ? a0 + (float) s.valueToProportionOfLength (0.0) * (a1 - a0) : a0;
        juce::Path val; val.addCentredArc (cx, cy, r - 1.5f, r - 1.5f, 0, std::min (mid, a), std::max (mid, a), true); g.setColour (c); g.strokePath (val, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (col::text); g.drawLine (cx + std::sin (a) * r * 0.35f, cy - std::cos (a) * r * 0.35f, cx + std::sin (a) * r * 0.82f, cy - std::cos (a) * r * 0.82f, 2.5f);
    }
    void drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float, juce::Slider::SliderStyle, juce::Slider& s) override
    {
        const float cy = (float) y + (float) h * 0.5f; const Colour c = s.findColour (juce::Slider::trackColourId);
        g.setColour (col::line); g.fillRoundedRectangle ((float) x, cy - 3.0f, (float) w, 6.0f, 3.0f);
        const bool bip = s.getMinimum() < 0 && s.getMaximum() > 0; const float z = bip ? (float) x + (float) s.valueToProportionOfLength (0.0) * (float) w : (float) x;
        g.setColour (c); g.fillRoundedRectangle (std::min (z, pos), cy - 3.0f, std::abs (pos - z), 6.0f, 3.0f);
        g.setColour (col::text); g.fillEllipse (pos - 8.0f, cy - 8.0f, 16.0f, 16.0f); g.setColour (Colour (0xff0b0c11)); g.drawEllipse (pos - 8.0f, cy - 8.0f, 16.0f, 16.0f, 1.5f);
    }
    void drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool over, bool) override
    {
        const auto r = b.getLocalBounds().toFloat().reduced (1.0f); const bool on = b.getToggleState();
        g.setColour (on ? col::orchid.withAlpha (0.28f) : col::panel); g.fillRoundedRectangle (r, 6.0f);
        g.setColour (on ? col::orchid.brighter (0.5f) : (over ? col::dim : col::line)); g.drawRoundedRectangle (r, 6.0f, 1.2f);
        g.setColour (col::text); g.setFont (fnt (15.0f)); g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (4, 0), juce::Justification::centred, 1);
    }
    juce::Font getComboBoxFont (juce::ComboBox&) override { return fnt (15.0f); }
    juce::Font getPopupMenuFont() override { return fnt (15.0f); }
};

// a knob with its name under it and its value under that
struct Knob : juce::Component
{
    juce::Slider s; String label; std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
    Knob (juce::AudioProcessorValueTreeState& st, const PD& d, const String& shortName)
    {
        label = shortName; s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag); s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        s.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
        s.setColour (juce::Slider::rotarySliderFillColourId, Colour::fromString ("ff" + d.col)); s.setTooltip (d.tip); s.setDoubleClickReturnValue (true, d.def);
        addAndMakeVisible (s); att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (st, d.id, s); s.onValueChange = [this] { repaint(); };
    }
    void resized() override { s.setBounds (getLocalBounds().removeFromTop (getHeight() - 34).withSizeKeepingCentre (48, 48)); }
    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().removeFromBottom (34);
        g.setColour (col::text); g.setFont (fnt (15.0f)); g.drawFittedText (label, b.removeFromTop (17), juce::Justification::centred, 1);
        g.setColour (col::yel); g.setFont (mono (13.0f)); g.drawFittedText (s.getTextFromValue (s.getValue()), b, juce::Justification::centred, 1);
    }
};

// a macro slider of the Assistant page: name on the left, value on the right, the slider under them
struct MacroSlider : juce::Component
{
    juce::Slider s; String label; std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
    MacroSlider (juce::AudioProcessorValueTreeState& st, const PD& d)
    {
        label = d.name; s.setSliderStyle (juce::Slider::LinearHorizontal); s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        s.setColour (juce::Slider::trackColourId, Colour::fromString ("ff" + d.col)); s.setTooltip (d.tip); s.setDoubleClickReturnValue (true, d.def); addAndMakeVisible (s);
        att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (st, d.id, s); s.onValueChange = [this] { repaint(); };
    }
    void resized() override { s.setBounds (getLocalBounds().withTrimmedTop (24)); }
    void paint (juce::Graphics& g) override
    {
        g.setColour (col::text); g.setFont (fnt (16.0f)); g.drawText (label, 0, 0, getWidth() - 150, 24, juce::Justification::centredLeft);
        g.setColour (col::yel); g.setFont (mono (14.0f)); g.drawText (s.getTextFromValue (s.getValue()), getWidth() - 150, 0, 150, 24, juce::Justification::centredRight);
    }
};

static double biquadMagDb (const nl::Biquad& q, double w)
{
    const double c1 = std::cos (w), s1 = std::sin (w), c2 = std::cos (2 * w), s2 = std::sin (2 * w);
    const double nr = q.b0 + q.b1 * c1 + q.b2 * c2, ni = -(q.b1 * s1 + q.b2 * s2), dr = 1 + q.a1 * c1 + q.a2 * c2, di = -(q.a1 * s1 + q.a2 * s2);
    return 10.0 * std::log10 ((nr * nr + ni * ni) / (dr * dr + di * di) + 1.0e-20);
}

struct NineLivesEditor::Content : juce::Component, private juce::Timer
{
    NineLivesProcessor& proc; NineLivesEditor& ed; juce::Image woodL, woodR;
    struct Mod { const char* id; const char* name; const char* desc; const char* onId; };
    static constexpr int NM = 10;
    static inline const Mod mods[NM] = { { "rep", "Repair", "fix noise, hum, clicks, clipping, whines and timing before anything else", "rep_on" }, { "reb", "Rebalance", "turn drums, bass, vocals or the rest up or down, and give each more attack", "reb_on" }, { "eq", "EQ", "8 band EQ, any band can be dynamic", "eq_on" }, { "res", "Softer Paws", "tames harsh resonances only when they poke out", "res_on" },
                                        { "low", "Low End", "mono lows, balance and sub weight", "low_on" }, { "mb", "MultiPaw", "4-band compressor", "mb_on" }, { "tr", "ClawShaper", "punch and sustain", "tr_on" },
                                        { "warm", "Warmth", "tape, tube or transistor colour, per band or focused", "warm_on" }, { "width", "Width", "stereo width per band", "width_on" }, { "max", "Maximizer", "clipper and lookahead limiter", "max_on" } };
    int sel = 2, repTool = 0, eqBand = 3, mbBand = 0, rebDrag = -1; float rebG0 = 0, rebY0 = 0;
    int view = 0; // 0 Assistant, 1 Modules
    juce::TextButton viewBtn[2] { juce::TextButton ("Assistant"), juce::TextButton ("Modules") };
    juce::OwnedArray<MacroSlider> macros; juce::OwnedArray<juce::ToggleButton> incBtn, styleBtn; juce::OwnedArray<juce::TextButton> loudBtn; std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>> incAtt;
    juce::TextButton scanBtn { "Scan my track" }, scanUndo { "Undo scan" };
    juce::TextButton learnBtn { "Learn my track" }, undoBtn { "Undo learn" }, pgPrev { "<" }, pgNext { ">" }; juce::ToggleButton lockLoud { "Lock loudness" };
    std::vector<nl::as::Target> tgts; int tPage = 0, rematchIn = 0; static constexpr int perPage = 10;
    static inline const char* const incIds[10] = { "rep", "reb", "eq", "res", "low", "mb", "tr", "warm", "width", "max" };
    juce::OwnedArray<juce::Component> ctl; std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>> batt; std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>> catt;
    struct TabBtn : juce::TextButton { using juce::TextButton::TextButton; std::function<void()> onLed; void mouseUp (const juce::MouseEvent& e) override { if (e.x < 30 && getLocalBounds().contains (e.getPosition()) && ! e.mouseWasDraggedSinceMouseDown()) { setState (juce::Button::buttonNormal); if (onLed) onLed(); return; } juce::TextButton::mouseUp (e); } };
    juce::OwnedArray<TabBtn> tabs; juce::TextButton resetLoud { "Reset loudness" };
    // meters
    float mIn[2] = { -100, -100 }, mOut[2] = { -100, -100 }, hold[4] = { -100, -100, -100, -100 }; int holdT[4] = {}; float grHist[300] = {}, inHist[300] = {}, outHist[300] = {}; int hi = 0; float grNow = 0, shaveNow = 0;
    int dragBand = -1; juce::Point<float> dragStart; float dragF = 0, dragG = 0; bool dragMoved = false;

    static inline const Rectangle<int> rHeader { 26, 0, 1548, 46 }, rStrip { 26, 50, 1548, 62 }, rHead { 44, 118, 1352, 30 }, rDisp { 44, 152, 1352, 588 }, rCtl { 44, 748, 1352, 150 }, rMeter { 1408, 118, 160, 780 }, rFoot { 26, 908, 1548, 28 };

    Content (NineLivesProcessor& p, NineLivesEditor& e) : proc (p), ed (e)
    {
        setSize (designW, designH); setOpaque (true); for (auto& v : inHist) v = -100.0f; for (auto& v : outHist) v = -100.0f;
        woodL = juce::ImageCache::getFromMemory (BinaryData::woodleft_jpg, BinaryData::woodleft_jpgSize); woodR = juce::ImageCache::getFromMemory (BinaryData::woodright_jpg, BinaryData::woodright_jpgSize);
        for (int i = 0; i < NM; ++i)
        {
            auto* b = tabs.add (new TabBtn (mods[i].name)); b->setClickingTogglesState (false); b->onLed = [this, i] { toggleParam (mods[i].onId); repaint(); }; b->setTooltip (String (mods[i].name) + ": " + mods[i].desc + ". Click to open; click the light to turn it on or off.");
            b->onClick = [this, i] { sel = i; enterView (1); }; b->setColour (juce::TextButton::buttonColourId, col::panel); b->setColour (juce::TextButton::textColourOffId, col::text);
            b->setBounds (rStrip.getX() + 232 + i * 131, rStrip.getY() + 8, 126, 46); addAndMakeVisible (b);
        }
        resetLoud.setBounds (rMeter.getX() + 6, rMeter.getBottom() - 34, rMeter.getWidth() - 12, 26); resetLoud.setColour (juce::TextButton::buttonColourId, col::panel); resetLoud.setTooltip ("Start the Integrated loudness and True peak readings again.");
        resetLoud.onClick = [this] { proc.resetLoudness = true; }; addAndMakeVisible (resetLoud);
        for (int i = 0; i < 2; ++i) { auto& b = viewBtn[i]; b.setBounds (rStrip.getX() + 8 + i * 110, rStrip.getY() + 8, 104, 46); b.setColour (juce::TextButton::buttonColourId, col::panel); b.setColour (juce::TextButton::textColourOffId, col::text); b.setTooltip (i == 0 ? "Assistant: pick a target, press Learn and the modules are set for your track." : "Modules: every module with its own controls."); b.onClick = [this, i] { enterView (i); }; addAndMakeVisible (b); }
        scanBtn.setBounds (rDisp.getX() + 20, rDisp.getY() + 16, 240, 44); scanBtn.setColour (juce::TextButton::buttonColourId, col::orchid.withAlpha (0.55f)); scanBtn.setColour (juce::TextButton::textColourOffId, col::text);
        scanBtn.setTooltip ("Play your song through the plugin (the whole song is best, quiet parts help it hear the noise), then press this. It looks for noise, hum, clicks, clipping, whines and left/right timing, learns the noise and switches on only the tools that are needed. Nothing is sent anywhere."); scanBtn.onClick = [this] { proc.learnStart (true, true); }; addChildComponent (scanBtn);
        scanUndo.setBounds (rDisp.getX() + 270, rDisp.getY() + 16, 130, 44); scanUndo.setColour (juce::TextButton::buttonColourId, col::panel); scanUndo.setTooltip ("Put the Repair settings back as they were before the scan."); scanUndo.onClick = [this] { proc.learnUndo(); }; addChildComponent (scanUndo);
        buildAssistant(); enterView (0); startTimerHz (30);
    }
    static String fmtHz (float f) { return f >= 1000.0f ? String (f / 1000.0f, f >= 10000.0f ? 1 : 2) + " kHz" : String (juce::roundToInt (f)) + " Hz"; }
    static inline const Rectangle<int> rPage { 44, 154, 1352, 744 };
    Rectangle<int> targetRow (int k) const { return { rPage.getX() + 10, rPage.getY() + 44 + k * 60, 410, 54 }; }
    void buildAssistant()
    {
        for (int i = 0; i < (int) nl::as::genres().size(); ++i) tgts.push_back (nl::as::genreTarget (i));
        static const char* const macroIds[9] = { "ma_lufs", "ma_tone", "ma_dyn", "ma_width", "ma_clarity", "ma_warmth", "ma_low", "ma_vocal", "ma_presence" };
        int y = rPage.getY() + 102; const int mx = rPage.getX() + 456, mw = 440;
        for (int i = 0; i < 9; ++i)
        {
            if (auto* d = findPD (macroIds[i])) { auto* m = macros.add (new MacroSlider (proc.apvts, *d)); m->setBounds (mx, y, mw, 56); addAndMakeVisible (m); }
            y += 58;
            if (i == 0)
            {
                static const char* const ln[4] = { "Stream -14", "Radio -10", "Club -8", "Hard -6" }; static const float lv[4] = { -14, -10, -8, -6 };
                for (int k = 0; k < 4; ++k) { auto* b = loudBtn.add (new juce::TextButton (ln[k])); b->setBounds (mx + k * 88, y, 84, 28); b->setColour (juce::TextButton::buttonColourId, col::panel); b->setTooltip (String ("Set the loudness to ") + String (lv[k], 0) + " LUFS."); b->onClick = [this, v = lv[k]] { setParam ("ma_lufs", v); }; addAndMakeVisible (b); }
                lockLoud.setBounds (mx + 356, y, 84, 28); lockLoud.setButtonText ("Lock"); lockLoud.setTooltip ("Lock loudness: keep this loudness when you pick another target."); addAndMakeVisible (lockLoud); y += 34;
            }
        }
        static const char* const sn[3] = { "Cozy", "Balanced", "Bright" };
        for (int i = 0; i < 3; ++i) { auto* b = styleBtn.add (new juce::ToggleButton (sn[i])); b->setClickingTogglesState (false); b->setBounds (mx + i * 146, rPage.getY() + 52, 140, 34); if (auto* d = findPD ("ma_style")) b->setTooltip (d->tip); b->onClick = [this, i] { setParam ("ma_style", (float) i); }; addAndMakeVisible (b); }
        for (int i = 0; i < 10; ++i)
        {
            auto* b = incBtn.add (new juce::ToggleButton (nameOfMod (incIds[i]))); b->setBounds (rPage.getX() + 916 + (i % 3) * 144, rPage.getY() + 50 + (i / 3) * 34, 138, 30);
            if (auto* d = findPD (String ("ma_inc_") + incIds[i])) { b->setTooltip (d->tip); incAtt.push_back (std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, d->id, *b)); } addAndMakeVisible (b);
        }
        learnBtn.setBounds (rPage.getX() + 916, rPage.getY() + 190, 428, 54); learnBtn.setColour (juce::TextButton::buttonColourId, col::orchid.withAlpha (0.55f)); learnBtn.setColour (juce::TextButton::textColourOffId, col::text);
        learnBtn.setTooltip ("Play the loudest part of your song, then press this. The plugin listens to what came through, compares it with the target and sets every module you let it set."); learnBtn.onClick = [this] { proc.learnStart (true); }; addAndMakeVisible (learnBtn);
        undoBtn.setBounds (rPage.getX() + 916, rPage.getY() + 250, 200, 32); undoBtn.setColour (juce::TextButton::buttonColourId, col::panel); undoBtn.setTooltip ("Put every module back as it was before Learn."); undoBtn.onClick = [this] { proc.learnUndo(); }; addAndMakeVisible (undoBtn);
        pgPrev.setBounds (rPage.getX() + 10, rPage.getY() + 656, 60, 32); pgNext.setBounds (rPage.getX() + 360, rPage.getY() + 656, 60, 32);
        for (auto* b : { &pgPrev, &pgNext }) { b->setColour (juce::TextButton::buttonColourId, col::panel); addAndMakeVisible (b); }
        pgPrev.onClick = [this] { tPage = std::max (0, tPage - 1); repaint(); }; pgNext.onClick = [this] { tPage = std::min (((int) tgts.size() - 1) / perPage, tPage + 1); repaint(); };
    }
    static String nameOfMod (const char* id) { for (const auto& m : mods) if (String (m.id) == id) return m.name; return id; }
    void enterView (int v)
    {
        view = v; for (auto& b : viewBtn) b.setToggleState (false, juce::dontSendNotification);
        const bool a = (v == 0);
        for (auto* c : macros) c->setVisible (a); for (auto* c : incBtn) c->setVisible (a); for (auto* c : styleBtn) c->setVisible (a); for (auto* c : loudBtn) c->setVisible (a);
        for (auto* c : { (juce::Component*) &learnBtn, (juce::Component*) &undoBtn, (juce::Component*) &pgPrev, (juce::Component*) &pgNext, (juce::Component*) &lockLoud }) c->setVisible (a);
        if (a) { batt.clear(); catt.clear(); ctl.clear(); } else rebuild();
        const bool rv = (v == 1 && String (mods[sel].id) == "rep"); scanBtn.setVisible (rv); scanUndo.setVisible (rv);
        repaint();
    }
    void selectTarget (int idx)
    {
        setParam ("ma_target", (float) idx); if (! lockLoud.getToggleState()) setParam ("ma_lufs", juce::jlimit (-16.0f, -4.0f, tgts[(size_t) idx].lufs));
    }
    String changeText (const String& id) const
    {
        if (pv (id + "_on") < 0.5f) return "off";
        if (id == "rep") { String t; static const char* k[9] = { "dn", "hum", "clk", "clip", "ess", "az", "tone", "verb", "plos" }; static const char* n[9] = { "noise", "hum", "clicks", "clipping", "de-ess", "azimuth", "whines", "reverb", "plosives" }; for (int j = 0; j < 9; ++j) if (pv (String ("rep_") + k[j] + "_on") > 0.5f) t += (t.isEmpty() ? "" : ", ") + String (n[j]); return t.isEmpty() ? "no tool on" : t; }
        if (id == "reb") { String t; for (int j = 0; j < 4; ++j) { const float g = pv (String ("reb_") + rebId[j]), p = pv (String ("reb_p") + rebId[j]); if (std::abs (g) >= 0.1f || p > 0) t += (t.isEmpty() ? "" : ", ") + String (rebName[j]).toLowerCase() + " " + String (g, 1) + " dB"; } return t.isEmpty() ? "unchanged" : t; }
        if (id == "eq") { String t; for (int i = 0; i < 8; ++i) { const String b = "eq" + String (i + 1) + "_"; if (pv (b + "on") > 0.5f && std::abs (pv (b + "g")) >= 0.3f) t += (t.isEmpty() ? "" : ", ") + fmtHz (pv (b + "f")) + " " + (pv (b + "g") > 0 ? "+" : "") + String (pv (b + "g"), 1); } return t.isEmpty() ? "flat" : t; }
        if (id == "res") return "depth " + String (juce::roundToInt (pv ("res_depth"))) + "%, aimed at " + fmtHz (pv ("res_lo")) + " to " + fmtHz (pv ("res_hi"));
        if (id == "low") return "mono < " + fmtHz (pv ("low_mono")) + ", punch " + String (juce::roundToInt (pv ("low_punch"))) + "%";
        if (id == "mb") return "ratio " + String (pv ("mb2_ra"), 1) + ":1, threshold " + String (juce::roundToInt (pv ("mb2_th"))) + " dB";
        if (id == "tr") return "punch " + String (juce::roundToInt (pv ("tr_punch"))) + "%, sustain " + String (juce::roundToInt (pv ("tr_sus"))) + "%";
        if (id == "warm") { static const char* mn[3] = { "tape", "tube", "transistor" }; return String (mn[juce::jlimit (0, 2, (int) pv ("warm_mode"))]) + " " + String (juce::roundToInt (pv ("warm_drive"))) + "%, top " + String (juce::roundToInt (pv ("warm_amt4"))) + "%"; }
        if (id == "width") return String (juce::roundToInt (pv ("width_w1"))) + "% / " + String (juce::roundToInt (pv ("width_w2"))) + "% / " + String (juce::roundToInt (pv ("width_w3"))) + "% / " + String (juce::roundToInt (pv ("width_w4"))) + "%";
        return "push " + String (pv ("max_gain") > 0 ? "+" : "") + String (pv ("max_gain"), 1) + " dB, clip " + String (juce::roundToInt (pv ("max_clip"))) + "%, ceiling " + String (pv ("max_ceil"), 1);
    }
    void paintAssistant (juce::Graphics& g)
    {
        auto panel = [&] (Rectangle<int> r, const char* title) { g.setColour (col::panel); g.fillRoundedRectangle (r.toFloat(), 8.0f); g.setColour (col::line); g.drawRoundedRectangle (r.toFloat(), 8.0f, 1.0f); g.setColour (col::sky); g.setFont (fnt (17.0f)); g.drawText (title, r.getX() + 14, r.getY() + 8, r.getWidth() - 28, 30, juce::Justification::centredLeft); };
        panel ({ rPage.getX(), rPage.getY(), 430, 744 }, "Target"); panel ({ rPage.getX() + 446, rPage.getY(), 454, 744 }, "How it should sound"); panel ({ rPage.getX() + 910, rPage.getY(), 442, 744 }, "Assistant may set");
        // targets
        const int cur = (int) pv ("ma_target");
        for (int k = 0; k < perPage; ++k)
        {
            const int idx = tPage * perPage + k; if (idx >= (int) tgts.size()) break; const auto r = targetRow (k); const auto& t = tgts[(size_t) idx];
            g.setColour (idx == cur ? col::orchid.withAlpha (0.28f) : col::bg); g.fillRoundedRectangle (r.toFloat(), 6.0f); g.setColour (idx == cur ? col::orchid.brighter (0.5f) : col::line); g.drawRoundedRectangle (r.toFloat(), 6.0f, 1.2f);
            g.setColour (col::text); g.setFont (fnt (18.0f, true)); g.drawText (t.name, r.getX() + 12, r.getY() + 6, 250, 24, juce::Justification::centredLeft);
            g.setColour (col::dim); g.setFont (fnt (13.0f)); g.drawText ("genre target (formula) | " + String (t.lufs, 1) + " LUFS", r.getX() + 12, r.getY() + 32, 270, 20, juce::Justification::centredLeft);
            juce::Path p; for (int i = 0; i < nl::as::NB; ++i) { const float x = (float) r.getRight() - 132.0f + (float) i / (nl::as::NB - 1) * 120.0f, y = juce::jlimit ((float) r.getY() + 4.0f, (float) r.getBottom() - 4.0f, (float) r.getCentreY() - t.bands[i] * 1.6f); if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y); }
            g.setColour (col::mint); g.strokePath (p, juce::PathStrokeType (2.0f));
        }
        g.setColour (col::dim); g.setFont (mono (13.0f)); g.drawText (String (tPage + 1) + " / " + String (((int) tgts.size() - 1) / perPage + 1), rPage.getX() + 80, rPage.getY() + 656, 270, 32, juce::Justification::centred);
        g.setColour (col::dim); g.setFont (fnt (13.0f)); g.drawFittedText ("Genre targets are a starting point made from a formula, not a measurement. Reference tracks of your own come later.", rPage.getX() + 14, rPage.getY() + 696, 400, 38, juce::Justification::topLeft, 2);
        // right: status and what changed
        const bool busy = proc.learnBusy(); learnBtn.setEnabled (! busy); learnBtn.setButtonText (busy ? "Listening..." : (proc.learnedOnce() ? "Learn again" : "Learn my track"));
        g.setColour (col::dim); g.setFont (fnt (14.0f)); g.drawText ("Heard " + String (proc.capturedSeconds(), 1) + " s of your track", rPage.getX() + 1130, rPage.getY() + 250, 210, 32, juce::Justification::centredRight);
        g.setColour (col::text); g.setFont (fnt (14.0f)); const String m = proc.learnMessage();
        g.drawFittedText (m.isEmpty() ? String ("Play the loudest part of your song through the plugin, then press Learn. The plugin listens to what comes in, guesses the genre, compares the tone, punch, width and loudness with the target and sets the modules you left switched on. Nothing is sent anywhere.") : m, Rectangle<int> (rPage.getX() + 922, rPage.getY() + 288, 420, 144), juce::Justification::topLeft, 10, 1.0f);
        for (int i = 0; i < 10; ++i)
        {
            const auto r = Rectangle<int> (rPage.getX() + 922 + (i % 2) * 212, rPage.getY() + 436 + (i / 2) * 60, 206, 54); const String id = incIds[i];
            g.setColour (pv (id + "_on") > 0.5f ? col::bg : col::bg.darker()); g.fillRoundedRectangle (r.toFloat(), 6.0f); g.setColour (col::line); g.drawRoundedRectangle (r.toFloat(), 6.0f, 1.0f);
            g.setColour (pv (id + "_on") > 0.5f ? col::mint : col::dim); g.setFont (fnt (14.0f, true)); g.drawText (nameOfMod (incIds[i]), r.getX() + 8, r.getY() + 3, r.getWidth() - 16, 18, juce::Justification::centredLeft);
            g.setColour (col::dim); g.setFont (fnt (12.0f)); g.drawFittedText (changeText (id), r.getX() + 8, r.getY() + 21, r.getWidth() - 16, 28, juce::Justification::topLeft, 2);
        }
    }
    void assistantClick (const juce::MouseEvent& e)
    {
        for (int k = 0; k < perPage; ++k) { const int idx = tPage * perPage + k; if (idx < (int) tgts.size() && targetRow (k).contains (e.getPosition())) { selectTarget (idx); repaint(); return; } }
    }
    ~Content() override { stopTimer(); }

    // ---------- controls of the open module (rebuilt when the module or the selected band changes)
    void addKnob (const String& id, const String& name, int& x) { if (auto* d = findPD (id)) { auto* k = new Knob (proc.apvts, *d, name); k->setBounds (x, rCtl.getY() + 30, 84, 84); ctl.add (k); addAndMakeVisible (k); x += 86; } }
    void addToggle (const String& id, const String& name, int& x, int w = 110)
    {
        if (auto* d = findPD (id)) { auto* b = new juce::ToggleButton (name); b->setTooltip (d->tip); b->setBounds (x, rCtl.getY() + 44, w, 30); ctl.add (b); addAndMakeVisible (b); batt.push_back (std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, id, *b)); x += w + 8; }
    }
    void addChoice (const String& id, int& x, int w = 130)
    {
        if (auto* d = findPD (id)) { auto* c = new juce::ComboBox(); c->addItemList (d->choices, 1); c->setTooltip (d->tip); c->setBounds (x, rCtl.getY() + 44, w, 30); ctl.add (c); addAndMakeVisible (c); catt.push_back (std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, id, *c)); x += w + 10; }
    }
    void addGroup (const String& title, int x) { auto* l = new juce::Label ({}, title); l->setFont (fnt (15.0f)); l->setColour (juce::Label::textColourId, col::sky); l->setBounds (x - 4, rCtl.getY() + 6, 400, 20); l->setInterceptsMouseClicks (false, false); ctl.add (l); addAndMakeVisible (l); }
    void addBandPick (int n, int cur, std::function<void (int)> pick, const char* const* names, int& x)
    {
        for (int i = 0; i < n; ++i) { auto* b = new juce::ToggleButton (names ? String (names[i]) : String (i + 1)); b->setToggleState (i == cur, juce::dontSendNotification); b->setClickingTogglesState (false); const int w = names ? 84 : 30; b->setBounds (x, rCtl.getY() + 44, w, 30); b->onClick = [pick, i] { pick (i); }; b->setTooltip (names ? String (names[i]) + " band" : "Band " + String (i + 1) + ". You can also click its dot in the display."); ctl.add (b); addAndMakeVisible (b); x += w + 4; }
        x += 14;
    }
    static inline const char* rebId[4] = { "d", "b", "v", "o" }; static inline const char* rebName[4] = { "Drums", "Bass", "Vocals", "Other" }; // display order of the columns
    static int colCentre (int j) { return rDisp.getX() + 70 + (int) ((rDisp.getWidth() - 150) * (j + 0.5f) / 4.0f); }
    int rebCol (juce::Point<float> p) const { if (! rDisp.contains (p.toInt())) return -1; const int j = (int) std::floor ((p.x - (float) rDisp.getX() - 70.0f) / ((float) (rDisp.getWidth() - 150) / 4.0f)); return j >= 0 && j < 4 && p.y > rDisp.getY() + 40 && p.y < rDisp.getBottom() - 20 ? j : -1; }
    static inline const char* const repName[9] = { "De-noise", "De-hum", "De-click", "De-clip", "De-ess", "Azimuth", "Whines", "De-reverb", "Plosives" };
    static inline const char* const repKey[9] = { "dn", "hum", "clk", "clip", "ess", "az", "tone", "verb", "plos" };
    static inline const char* const repDesc[9] = { "Lowers steady hiss and room noise. Learns the noise of your track first.", "Narrow notches at 50 or 60 Hz mains hum and its harmonics.", "Finds pops and crackle and rebuilds the audio under them.", "Rebuilds the flat tops of clipped peaks.", "Turns down sharp S sounds and hats.", "Lines the left and right channels up in time.", "Notches steady whines from screens, chargers and gear.", "Turns down the trailing room tail.", "Tames low thumps from P and B sounds or wind (voice)." };
    Rectangle<int> repCard (int k) const { return { rDisp.getX() + 20 + (k % 3) * 444, rDisp.getY() + 76 + (k / 3) * 168, 424, 156 }; }
    String repState (int k) const
    {
        const String b = String ("rep_") + repKey[k] + "_";
        switch (k)
        {
            case 0: return String (pv (b + "amt"), 0) + " dB down, sensitivity " + String (juce::roundToInt (pv (b + "sens"))) + "%" + (proc.hasNoiseProfile() ? "" : " (noise not learned yet)");
            case 1: return fmtHz (pv (b + "f0")) + ", " + String (juce::roundToInt (pv (b + "harm"))) + " harmonics, " + String (pv (b + "depth"), 0) + " dB deep";
            case 2: return String (pv (b + "mode") > 0.5f ? "crackle" : "click") + ", sensitivity " + String (juce::roundToInt (pv (b + "sens"))) + "%";
            case 3: return "rebuilds flat tops";
            case 4: return "up to " + String (pv (b + "amt"), 0) + " dB from " + fmtHz (pv (b + "freq"));
            case 5: return String (juce::roundToInt (pv (b + "lag"))) + " samples";
            case 6: { String t; for (int i = 1; i <= 4; ++i) if (pv (b + "f" + String (i)) >= 20.0f) t += (t.isEmpty() ? "" : ", ") + fmtHz (pv (b + "f" + String (i))); return t.isEmpty() ? "no frequency set" : t + ", " + String (pv (b + "depth"), 0) + " dB deep"; }
            case 7: return String (juce::roundToInt (pv (b + "amt"))) + "% of a " + String (pv (b + "rt"), 1) + " s room";
            default: return String (pv (b + "amt"), 0) + " dB off the thump";
        }
    }
    void paintRep (juce::Graphics& g)
    {
        g.setColour (col::dim); g.setFont (fnt (14.0f)); g.drawFittedText ("Click a tool to open its controls; click its light to switch it on or off. Repair runs first and always adds " + String (nl::Repair::latency()) + " samples (" + String (nl::Repair::latency() * 1000.0 / std::max (44100.0, proc.getSampleRate()), 0) + " ms) of delay, so switching tools never changes the latency. Nothing here was checked by ear: listen before you trust it.", Rectangle<int> (rDisp.getX() + 420, rDisp.getY() + 10, 910, 56), juce::Justification::centredLeft, 3);
        const auto fnd = proc.repFindings(); const String note = proc.learnMessage();
        for (int k = 0; k < 9; ++k)
        {
            const auto r = repCard (k); const bool on = pv (String ("rep_") + repKey[k] + "_on") > 0.5f;
            g.setColour (k == repTool ? col::orchid.withAlpha (0.25f) : col::bg); g.fillRoundedRectangle (r.toFloat(), 8.0f); g.setColour (k == repTool ? col::orchid.brighter (0.5f) : col::line); g.drawRoundedRectangle (r.toFloat(), 8.0f, 1.3f);
            g.setColour (on ? col::mint : Colour (0xff444444)); g.fillEllipse ((float) r.getX() + 12.0f, (float) r.getY() + 12.0f, 14.0f, 14.0f);
            g.setColour (col::text); g.setFont (fnt (19.0f, true)); g.drawText (repName[k], r.getX() + 36, r.getY() + 6, r.getWidth() - 48, 26, juce::Justification::centredLeft);
            g.setColour (col::dim); g.setFont (fnt (13.0f)); g.drawFittedText (repDesc[k], r.getX() + 14, r.getY() + 38, r.getWidth() - 28, 36, juce::Justification::topLeft, 2);
            g.setColour (col::yel); g.setFont (mono (12.0f)); g.drawFittedText (repState (k), r.getX() + 14, r.getY() + 78, r.getWidth() - 28, 32, juce::Justification::topLeft, 2);
            for (const auto& f : fnd) if (f.key == repKey[k]) { g.setColour (f.need ? col::pink : col::sky); g.setFont (fnt (13.0f)); g.drawFittedText ((f.need ? "Scan: " : "Scan: ") + String (f.text), r.getX() + 14, r.getY() + 112, r.getWidth() - 28, 40, juce::Justification::topLeft, 2); break; }
        }
        juce::ignoreUnused (note);
    }
    void repClick (juce::Point<int> p)
    {
        for (int k = 0; k < 9; ++k) if (repCard (k).contains (p))
        {
            if (p.x < repCard (k).getX() + 34 && p.y < repCard (k).getY() + 34) toggleParam ((String ("rep_") + repKey[k] + "_on").toRawUTF8());
            else { repTool = k; rebuild(); }
            repaint(); return;
        }
    }
    void rebuild()
    {
        batt.clear(); catt.clear(); ctl.clear(); int x = rCtl.getX() + 14; const String m = mods[sel].id;
        static const char* bn[4] = { "Low", "Low mid", "High mid", "High" };
        if (m == "rep")
        {
            static const char* k[9] = { "dn", "hum", "clk", "clip", "ess", "az", "tone", "verb", "plos" }; const String t = k[repTool], b = "rep_" + t + "_";
            addGroup (repName[repTool], x); addToggle (b + "on", "On", x, 64);
            if (t == "dn") { addKnob (b + "amt", "Reduce", x); addKnob (b + "sens", "Sensitivity", x); }
            else if (t == "hum") { addKnob (b + "f0", "Hum Hz", x); addKnob (b + "harm", "Harmonics", x); addKnob (b + "depth", "Depth", x); }
            else if (t == "clk") { addChoice (b + "mode", x, 110); addKnob (b + "sens", "Sensitivity", x); }
            else if (t == "ess") { addKnob (b + "amt", "Reduce", x); addKnob (b + "freq", "Start at", x); }
            else if (t == "az") addKnob (b + "lag", "Offset", x);
            else if (t == "tone") { addKnob (b + "depth", "Depth", x); for (int i = 1; i <= 4; ++i) addKnob (b + "f" + String (i), "Whine " + String (i), x); }
            else if (t == "verb") { addKnob (b + "amt", "Reduce", x); addKnob (b + "rt", "Room time", x); }
            else if (t == "plos") addKnob (b + "amt", "Reduce", x);
        }
        else if (m == "eq")
        {
            const String b = "eq" + String (eqBand + 1) + "_";
            addGroup ("Band", x); addBandPick (8, eqBand, [this] (int i) { eqBand = i; rebuild(); repaint(); }, nullptr, x);
            addGroup ("Band " + String (eqBand + 1), x); addKnob (b + "f", "Freq", x); addKnob (b + "g", "Gain", x); addKnob (b + "q", "Q", x); x += 8; addChoice (b + "type", x, 120); addToggle (b + "on", "Band on", x, 90); addToggle (b + "dyn", "Dynamic", x, 90);
            addGroup ("Dynamic", x); addKnob (b + "dr", "Range", x); addKnob (b + "th", "Threshold", x); x += 14; addGroup ("Clean up", x); addKnob ("eq_hp", "Low cut", x);
        }
        else if (m == "reb")
        {
            for (int j = 0; j < 4; ++j) { int xx = colCentre (j) - 86; addGroup (rebName[j], xx); addKnob (String ("reb_") + rebId[j], "Level", xx); addKnob (String ("reb_p") + rebId[j], "Punch", xx); }
        }
        else if (m == "res") { addGroup ("Amount", x); addKnob ("res_depth", "Depth", x); addKnob ("res_sharp", "Sharpness", x); x += 14; addGroup ("Where it looks", x); addKnob ("res_lo", "Focus low", x); addKnob ("res_hi", "Focus high", x); x += 14; addGroup ("Speed", x); addKnob ("res_att", "Attack", x); addKnob ("res_rel", "Release", x); }
        else if (m == "tr") { addGroup ("Shape", x); addKnob ("tr_punch", "Punch", x); addKnob ("tr_sus", "Sustain", x); x += 14; addGroup ("Mix", x); addKnob ("tr_dry", "Dry", x); addKnob ("tr_wet", "Wet", x); }
        else if (m == "low") { addGroup ("Low end", x); addKnob ("low_mono", "Mono below", x); addKnob ("low_bal", "Balance", x); addKnob ("low_sub", "Sub", x); addKnob ("low_punch", "Punch", x); }
        else if (m == "mb")
        {
            const String b = "mb" + String (mbBand + 1) + "_";
            addGroup ("Band", x); addBandPick (4, mbBand, [this] (int i) { mbBand = i; rebuild(); repaint(); }, bn, x);
            addGroup (String ("Band ") + bn[mbBand], x); addKnob (b + "th", "Threshold", x); addKnob (b + "ra", "Ratio", x); addKnob (b + "at", "Attack", x); addKnob (b + "re", "Release", x); addKnob (b + "g", "Gain", x); x += 14;
            addGroup ("Crossovers", x); addKnob ("mb_x1", "Low / Lo mid", x); addKnob ("mb_x2", "Lo mid / Hi mid", x); addKnob ("mb_x3", "Hi mid / High", x);
        }
        else if (m == "warm")
        {
            addGroup ("Colour", x); addChoice ("warm_mode", x, 120); addGroup ("Drive", x); addKnob ("warm_drive", "Drive", x); addKnob ("warm_tone", "Tone", x); x += 8;
            addGroup ("Mix", x); addKnob ("warm_dry", "Dry", x); addKnob ("warm_wet", "Wet", x); x += 8;
            addGroup ("Colour per band", x); for (int i = 0; i < 4; ++i) addKnob ("warm_amt" + String (i + 1), bn[i], x); x += 8;
            addGroup ("Focus (surgical)", x); addToggle ("warm_fo_on", "Focus", x, 76); addChoice ("warm_fo_mode", x, 110); addKnob ("warm_fo_f", "Freq", x); addKnob ("warm_fo_q", "Width", x); addKnob ("warm_fo_drive", "Drive", x); addKnob ("warm_fo_mix", "Amount", x);
        }
        else if (m == "width")
        {
            addGroup ("Width per band", x); for (int i = 0; i < 4; ++i) addKnob ("width_w" + String (i + 1), bn[i], x); x += 14;
            addGroup ("Crossovers", x); addKnob ("width_x1", "Low / Lo mid", x); addKnob ("width_x2", "Lo mid / Hi mid", x); addKnob ("width_x3", "Hi mid / High", x);
        }
        else { addGroup ("Character", x); addChoice ("max_mode", x, 120); x += 8; addGroup ("Loudness", x); addKnob ("max_gain", "Push", x); addKnob ("max_clip", "Clip", x); addKnob ("max_ceil", "Ceiling", x); addKnob ("max_char", "Release", x); }
    }

    // ---------- drawing
    static float fx (float f, Rectangle<int> r) { return (float) r.getX() + 36.0f + std::log (f / 20.0f) / std::log (1000.0f) * ((float) r.getWidth() - 50.0f); }
    static float fInv (float x, Rectangle<int> r) { return 20.0f * std::pow (1000.0f, (x - (float) r.getX() - 36.0f) / ((float) r.getWidth() - 50.0f)); }
    static float yDb (float d, Rectangle<int> r) { return (float) r.getCentreY() - 10.0f - d * ((float) r.getHeight() - 60.0f) / 30.0f; }
    float pv (const String& id) const { return proc.v (id); }
    double eqCurve (float f, float dynK) const
    {
        double s = 0; const double fs = std::max (44100.0, proc.getSampleRate()), w = 2 * nl::kPi * f / fs;
        for (int i = 0; i < 8; ++i)
        {
            const String b = "eq" + String (i + 1) + "_"; if (pv (b + "on") < 0.5f) continue;
            const float g = pv (b + "g") + (pv (b + "dyn") > 0.5f ? pv (b + "dr") * dynK : 0.0f); if (std::abs (g) < 0.01f) continue;
            nl::Biquad q; const int ty = (int) pv (b + "type"); if (ty == 1) q.lowshelf (fs, pv (b + "f"), g); else if (ty == 2) q.highshelf (fs, pv (b + "f"), g); else q.peaking (fs, pv (b + "f"), pv (b + "q"), g);
            s += biquadMagDb (q, w);
        }
        return s;
    }
    void paintFrame (juce::Graphics& g)
    {
        g.fillAll (col::bg);
        g.drawImage (woodL, Rectangle<float> (0, 0, 26, (float) designH)); g.drawImage (woodR, Rectangle<float> ((float) designW - 26, 0, 26, (float) designH));
        g.setColour (juce::Colours::black.withAlpha (0.6f)); g.drawRect (0, 0, 26, designH); g.drawRect (designW - 26, 0, 26, designH);
        // header: wordmark in the Rave Nine colours
        { juce::ColourGradient gr (col::mint, 70, 0, col::pink, 300, 0, false); gr.addColour (0.5, col::orchid); g.setGradientFill (gr); g.setFont (juce::Font (juce::FontOptions (34.0f, juce::Font::bold | juce::Font::italic))); g.drawText ("NINE LIVES", 70, 4, 260, 40, juce::Justification::centredLeft);
          g.setColour (col::sky); g.setFont (fnt (16.0f)); g.drawText ("Studio 87", 268, 12, 100, 26, juce::Justification::centredLeft);
          g.setColour (col::dim); g.setFont (fnt (14.0f)); g.drawText ("development build " + String (JucePlugin_VersionString) + "  |  Assistant, Repair and Modules pages; presets are not ported yet", 380, 12, 1180, 26, juce::Justification::centredRight); }
        g.setColour (col::line); g.drawLine (26.0f, 47.0f, (float) designW - 26.0f, 47.0f);
        if (view == 1)
        {
        // module title
        g.setColour (pv (mods[sel].onId) > 0.5f ? col::mint : Colour (0xff444444)); g.fillEllipse ((float) rHead.getX() + 2.0f, (float) rHead.getY() + 8.0f, 14.0f, 14.0f);
        g.setColour (col::title); g.setFont (fnt (24.0f)); g.drawText (mods[sel].name, rHead.getX() + 24, rHead.getY(), 200, 30, juce::Justification::centredLeft);
        g.setColour (col::sky); g.setFont (fnt (15.0f)); g.drawText (mods[sel].desc, rHead.getX() + 30 + juce::roundToInt (juce::GlyphArrangement::getStringWidth (fnt (24.0f), mods[sel].name)), rHead.getY() + 2, 700, 30, juce::Justification::centredLeft);
        g.setColour (col::disp); g.fillRoundedRectangle (rDisp.toFloat(), 8.0f); g.setColour (col::line); g.drawRoundedRectangle (rDisp.toFloat(), 8.0f, 1.0f);
        g.setColour (col::panel); g.fillRoundedRectangle (rCtl.toFloat(), 8.0f); g.setColour (col::line); g.drawRoundedRectangle (rCtl.toFloat(), 8.0f, 1.0f);
        }
        else { g.setColour (col::title); g.setFont (fnt (24.0f)); g.drawText ("Assistant", rHead.getX() + 6, rHead.getY(), 200, 30, juce::Justification::centredLeft); g.setColour (col::sky); g.setFont (fnt (15.0f)); g.drawText ("pick a target, press Learn, and every module is set for your track", rHead.getX() + 150, rHead.getY() + 2, 800, 30, juce::Justification::centredLeft); }
        g.setColour (col::dim); g.setFont (fnt (14.0f)); g.drawText ("Studio 87 | Nine Lives", rFoot.getX() + 20, rFoot.getY(), 400, rFoot.getHeight(), juce::Justification::centredLeft);
        g.drawText (String (juce::roundToInt (100.0 * ed.getWidth() / (double) defaultW)) + "%  |  double click a wood cheek for 100%", rFoot.getRight() - 520, rFoot.getY(), 500, rFoot.getHeight(), juce::Justification::centredRight);
    }
    void freqAxis (juce::Graphics& g, bool dbs)
    {
        g.setFont (mono (12.0f));
        for (float f : { 20.f, 50.f, 100.f, 200.f, 500.f, 1000.f, 2000.f, 5000.f, 10000.f, 20000.f }) { const float x = fx (f, rDisp); g.setColour (col::grid); g.drawVerticalLine ((int) x, (float) rDisp.getY() + 10.0f, (float) rDisp.getBottom() - 24.0f); g.setColour (col::sky); g.drawText (f >= 1000 ? String ((int) (f / 1000)) + "k" : String ((int) f), (int) x - 20, rDisp.getBottom() - 22, 40, 16, juce::Justification::centred); }
        if (dbs) for (int d : { -12, -6, 0, 6, 12 }) { const float y = yDb ((float) d, rDisp); g.setColour (col::grid); g.drawHorizontalLine ((int) y, (float) rDisp.getX() + 36.0f, (float) rDisp.getRight() - 14.0f); g.setColour (col::yel); g.drawText ((d > 0 ? "+" : "") + String (d), rDisp.getX() + 2, (int) y - 8, 30, 16, juce::Justification::centredRight); }
    }
    void paintEq (juce::Graphics& g)
    {
        freqAxis (g, true); const float x0 = (float) rDisp.getX() + 36.0f, x1 = (float) rDisp.getRight() - 14.0f; bool anyDyn = false; for (int i = 0; i < 8; ++i) anyDyn = anyDyn || (pv ("eq" + String (i + 1) + "_dyn") > 0.5f && pv ("eq" + String (i + 1) + "_on") > 0.5f);
        auto curve = [&] (float k) { juce::Path p; for (float x = x0; x <= x1; x += 3.0f) { const float y = yDb ((float) eqCurve (fInv (x, rDisp), k), rDisp); if (x == x0) p.startNewSubPath (x, y); else p.lineTo (x, y); } return p; };
        if (anyDyn)
        {
            juce::Path area = curve (0); for (float x = x1; x >= x0; x -= 3.0f) area.lineTo (x, yDb ((float) eqCurve (fInv (x, rDisp), 1.0f), rDisp)); area.closeSubPath(); g.setColour (col::pink.withAlpha (0.2f)); g.fillPath (area);
            juce::Path full = curve (1.0f), dashed; const float dl[2] = { 6.0f, 5.0f }; juce::PathStrokeType (1.5f).createDashedStroke (dashed, full, dl, 2); g.setColour (col::pink); g.fillPath (dashed);
            g.setFont (mono (12.0f)); g.setColour (col::yel); g.drawText ("yellow = EQ at rest", rDisp.getRight() - 420, rDisp.getY() + 8, 400, 16, juce::Justification::centredRight); g.setColour (col::pink); g.drawText ("pink dashes = fully triggered (Range), shaded = where it can move", rDisp.getRight() - 520, rDisp.getY() + 26, 500, 16, juce::Justification::centredRight);
        }
        g.setColour (col::yel); g.strokePath (curve (0), juce::PathStrokeType (2.0f));
        for (int i = 0; i < 8; ++i)
        {
            const String b = "eq" + String (i + 1) + "_"; const bool on = pv (b + "on") > 0.5f, dyn = pv (b + "dyn") > 0.5f; const float X = fx (pv (b + "f"), rDisp), Y = yDb (on ? pv (b + "g") : 0.0f, rDisp);
            if (on && dyn) { const float Y1 = yDb (pv (b + "g") + pv (b + "dr"), rDisp); g.setColour (col::pink); g.drawLine (X, Y, X, Y1, 1.5f); g.drawEllipse (X - 5, Y1 - 5, 10, 10, 1.5f); }
            const float rr = i == eqBand ? 9.0f : 7.0f; g.setColour (on ? (dyn ? col::pink : col::yel) : Colour (0xff555555)); g.fillEllipse (X - rr, Y - rr, 2 * rr, 2 * rr); g.setColour (juce::Colours::black); g.setFont (fnt (11.0f, true)); g.drawText (String (i + 1), (int) (X - rr), (int) (Y - rr), (int) (2 * rr), (int) (2 * rr), juce::Justification::centred);
            if (i == eqBand) { g.setColour (col::yel); g.setFont (mono (12.0f)); g.drawText (proc.apvts.getParameter (b + "f")->getCurrentValueAsText() + "  " + proc.apvts.getParameter (b + "g")->getCurrentValueAsText(), (int) X - 100, (int) Y - 30, 200, 16, juce::Justification::centred); }
        }
        g.setColour (col::sky); g.setFont (mono (12.0f)); g.drawText ("drag a dot = frequency and gain | click a dot = select the band | mouse wheel on a dot = Q", rDisp.getX() + 40, rDisp.getY() + 8, 700, 16, juce::Justification::centredLeft);
    }
    void paintScope (juce::Graphics& g, bool isMax)
    {
        const float top = (float) rDisp.getY() + 14.0f, bot = (float) rDisp.getBottom() - 26.0f, x0 = (float) rDisp.getX() + 40.0f, x1 = (float) rDisp.getRight() - 14.0f; auto yv = [&] (float d) { return top + juce::jlimit (0.0f, 1.0f, -d / 30.0f) * (bot - top); };
        g.setFont (mono (12.0f)); for (int d : { 0, -6, -12, -18, -24, -30 }) { g.setColour (col::grid); g.drawHorizontalLine ((int) yv ((float) d), x0, x1); g.setColour (col::yel); g.drawText (String (d), rDisp.getX() + 2, (int) yv ((float) d) - 8, 34, 16, juce::Justification::centredRight); }
        auto lane = [&] (const float* a, Colour c, bool fill) { juce::Path p; float xs = x1; bool pen = false; for (int k = 0; k < 300; ++k) { const float v = a[(hi + k) % 300]; if (v <= -99.0f) continue; const float X = x0 + (x1 - x0) * (float) k / 299.0f, Y = yv (v); if (! pen) { p.startNewSubPath (X, Y); xs = X; pen = true; } else p.lineTo (X, Y); } if (! pen) return; if (fill) { p.lineTo (x1, bot); p.lineTo (xs, bot); p.closeSubPath(); g.setColour (c); g.fillPath (p); } else { g.setColour (c); g.strokePath (p, juce::PathStrokeType (1.6f)); } };
        lane (inHist, juce::Colours::white.withAlpha (0.10f), true); lane (outHist, col::mint, false);
        g.setColour (col::sky); g.drawText ("peak level over time (dBFS): grey = in, mint = out", (int) x1 - 500, (int) bot - 18, 496, 16, juce::Justification::centredRight);
        if (! isMax) return;
        const float ceil = pv ("max_ceil"), clip = pv ("max_clip"), thrDb = ceil - 0.3f, X = 9.0f * (1.0f - clip / 100.0f);
        g.setColour (col::yel); juce::Path cl; cl.startNewSubPath (x0, yv (ceil)); cl.lineTo (x1, yv (ceil)); juce::Path dsh; const float dl[2] = { 7.0f, 5.0f }; juce::PathStrokeType (1.2f).createDashedStroke (dsh, cl, dl, 2); g.fillPath (dsh); g.drawText ("ceiling " + String (ceil, 1) + " dB", (int) x0 + 6, (int) yv (ceil) - 18, 200, 16, juce::Justification::centredLeft);
        { juce::Path p; for (int k = 0; k < 300; ++k) { const float Xx = x0 + (x1 - x0) * (float) k / 299.0f, Y = top + juce::jlimit (0.0f, 1.0f, grHist[(hi + k) % 300] / 12.0f) * (bot - top) * 0.5f; if (k == 0) p.startNewSubPath (Xx, Y); else p.lineTo (Xx, Y); } g.setColour (col::pink); g.strokePath (p, juce::PathStrokeType (1.6f)); g.drawText ("limiter gain reduction (pink, top, 0 to -12 dB)", (int) x0 + 6, (int) bot - 18, 420, 16, juce::Justification::centredLeft); }
        const float sc = std::max (shaveNow / 2.5f, grNow / 2.5f); const String word = sc < 0.6f ? "clean" : sc < 1.4f ? "loud, mostly clean" : sc < 2.4f ? "hot: clipping on the hits" : "very hot: heavy clipping, check it by ear";
        g.setColour (col::yel); g.drawText ((clip > 0 ? "clipper shaving " + String (shaveNow, 1) + " dB (clips above " + String (thrDb + X, 1) + " dB)" : String ("clipper off")) + " | limiter " + String (grNow, 1) + " dB | " + word, (int) x1 - 800, (int) bot - 54, 796, 16, juce::Justification::centredRight);
        g.setColour (col::sky); g.drawText ("lookahead limiter (5 ms, latency reported to the host)", (int) x1 - 500, (int) bot - 36, 496, 16, juce::Justification::centredRight);
    }
    float rebShow[4] = { -100, -100, -100, -100 };
    void paintReb (juce::Graphics& g)
    {
        const float top = (float) rDisp.getY() + 70.0f, bot = (float) rDisp.getBottom() - 56.0f, cw = (float) (rDisp.getWidth() - 150) / 4.0f; auto yG = [&] (float d) { return top + (12.0f - juce::jlimit (-12.0f, 12.0f, d)) / 24.0f * (bot - top); };
        auto yL = [&] (float d) { return top + juce::jlimit (0.0f, 1.0f, -d / 60.0f) * (bot - top); };
        juce::ColourGradient grd (col::pink, 0, top, col::ocean, 0, bot, false); grd.addColour (0.15, col::orchid); grd.addColour (0.45, col::peri); grd.addColour (0.7, col::sky);
        g.setFont (mono (12.0f)); g.setColour (col::sky); g.drawText ("live level of each part (bars, dBFS) | pink handle = how much it is turned up or down | drag a column, double click to reset, mouse wheel = punch", rDisp.getX() + 40, rDisp.getY() + 8, 1280, 16, juce::Justification::centredLeft);
        for (int j = 0; j < 4; ++j)
        {
            const String id = rebId[j]; const float gdb = pv ("reb_" + id), pun = pv ("reb_p" + id), cx = (float) colCentre (j), x0 = cx - cw * 0.5f + 14.0f;
            g.setColour (Colour (0xff0b0c11)); g.fillRoundedRectangle (x0, top - 6, cw - 28.0f, bot - top + 12.0f, 8.0f); g.setColour (col::line); g.drawRoundedRectangle (x0, top - 6, cw - 28.0f, bot - top + 12.0f, 8.0f, 1.0f);
            const float lv = rebShow[j]; const Rectangle<float> bar (cx - 88.0f, top, 54.0f, bot - top);
            g.setColour (col::disp); g.fillRoundedRectangle (bar, 4.0f);
            if (lv > -60.0f) { juce::Graphics::ScopedSaveState ss (g); juce::Path cp; cp.addRoundedRectangle (bar, 4.0f); g.reduceClipRegion (cp); g.setGradientFill (grd); g.fillRect (bar.withTop (yL (lv))); }
            g.setFont (mono (11.0f)); g.setColour (col::sky); for (int d : { 0, -12, -24, -36, -48 }) g.drawText (String (d), (int) bar.getX() - 36, (int) yL ((float) d) - 7, 32, 14, juce::Justification::centredRight);
            const float tx = cx + 34.0f; g.setColour (col::line); g.drawLine (tx, yG (12), tx, yG (-12), 3.0f); g.setColour (col::dim); g.drawLine (tx - 12, yG (0), tx + 12, yG (0), 1.5f);
            g.setColour (col::yel); g.setFont (mono (11.0f)); for (int d : { 12, 6, 0, -6, -12 }) g.drawText ((d > 0 ? "+" : "") + String (d), (int) tx + 16, (int) yG ((float) d) - 7, 34, 14, juce::Justification::centredLeft);
            g.setColour (gdb == 0.0f ? col::dim : col::pink); g.fillEllipse (tx - 9, yG (gdb) - 9, 18, 18); g.setColour (juce::Colours::black); g.drawEllipse (tx - 9, yG (gdb) - 9, 18, 18, 1.5f);
            g.setColour (col::title); g.setFont (fnt (20.0f, true)); g.drawText (rebName[j], (int) (cx - cw * 0.5f + 18), (int) top - 40, (int) cw - 36, 28, juce::Justification::centred);
            g.setColour (col::yel); g.setFont (mono (14.0f)); g.drawText (String (gdb > 0.04f ? "+" : "") + String (gdb, 1) + " dB" + (pun > 0.5f ? "  punch " + String (juce::roundToInt (pun)) + "%" : String()), (int) (cx - cw * 0.5f + 18), (int) bot + 12, (int) cw - 36, 18, juce::Justification::centred);
        }
        g.setColour (col::dim); g.setFont (fnt (13.0f)); g.drawText ("Simple split for now: bass under 150 Hz, vocals = the centre between 250 Hz and 5 kHz, drums = the top end. A stem model will replace it.", rDisp.getX() + 40, rDisp.getBottom() - 20, 1200, 16, juce::Justification::centredLeft);
    }
    void paintRes (juce::Graphics& g)
    {
        const float x0 = (float) rDisp.getX() + 50.0f, x1 = (float) rDisp.getRight() - 24.0f, top = (float) rDisp.getY() + 56.0f, bot = (float) rDisp.getBottom() - 40.0f, bw = (x1 - x0) / 24.0f;
        const float lo = pv ("res_lo"), hi = std::max (pv ("res_hi"), lo * 1.5f), sp = std::log2 (hi / lo) / 24.0f; float mx = -200; for (int k = 0; k < 24; ++k) mx = std::max (mx, proc.resLv[k].load());
        g.setFont (mono (12.0f)); g.setColour (col::sky); g.drawText ("blue = how loud each area is right now | pink = how far Softer Paws pulls it down (up to 9 dB) | only what pokes out above its neighbours is touched", rDisp.getX() + 40, rDisp.getY() + 8, 1300, 16, juce::Justification::centredLeft);
        g.setColour (col::grid); for (int d : { 0, 3, 6, 9 }) { const float y = top + (float) d / 9.0f * (bot - top) * 0.45f; g.drawHorizontalLine ((int) y, x0, x1); g.setColour (col::pink); g.drawText (d == 0 ? String ("0") : "-" + String (d), rDisp.getX() + 4, (int) y - 8, 40, 16, juce::Justification::centredRight); g.setColour (col::grid); }
        float bigR = 0; int bigK = 0;
        for (int k = 0; k < 24; ++k)
        {
            const float lv = proc.resLv[k].load(), red = proc.resRed[k].load(), h = juce::jlimit (0.0f, 1.0f, (lv - (mx - 45.0f)) / 45.0f) * (bot - (top + (bot - top) * 0.5f)), X = x0 + bw * (float) k;
            g.setColour (col::sky.withAlpha (0.55f)); g.fillRoundedRectangle (X + 2, bot - h, bw - 4, h, 3.0f);
            const float rh = juce::jlimit (0.0f, 1.0f, red / 9.0f) * (bot - top) * 0.45f; if (rh > 0.5f) { g.setColour (col::pink); g.fillRoundedRectangle (X + 2, top, bw - 4, rh, 3.0f); }
            if (red > bigR) { bigR = red; bigK = k; }
            if (k % 4 == 0) { const float f = lo * std::pow (2.0f, sp * ((float) k + 0.5f)); g.setColour (col::sky); g.setFont (mono (12.0f)); g.drawText (f >= 1000.0f ? String (f / 1000.0f, 1) + "k" : String (juce::roundToInt (f)), (int) X - 10, (int) bot + 6, (int) bw + 20, 16, juce::Justification::centred); }
        }
        if (bigR > 0.3f) { g.setColour (col::pink); g.setFont (mono (14.0f)); const float X = x0 + bw * ((float) bigK + 0.5f), f = lo * std::pow (2.0f, sp * ((float) bigK + 0.5f)); g.drawText ("-" + String (bigR, 1) + " dB at " + (f >= 1000.0f ? String (f / 1000.0f, 2) + " kHz" : String (juce::roundToInt (f)) + " Hz"), (int) X - 90, (int) (top + (bot - top) * 0.45f) + 6, 180, 18, juce::Justification::centred); }
        else { g.setColour (col::dim); g.setFont (fnt (14.0f)); g.drawText (pv ("res_on") > 0.5f ? "nothing pokes out right now, so nothing is cut" : "Softer Paws is off", (int) x0, (int) (top + (bot - top) * 0.45f) + 6, (int) (x1 - x0), 18, juce::Justification::centred); }
    }
    void paintMeters (juce::Graphics& g)
    {
        const auto r = rMeter; g.setColour (col::title); g.setFont (fnt (15.0f)); g.drawText ("IN", r.getX() + 6, r.getY(), 60, 20, juce::Justification::centredLeft); g.drawText ("OUT", r.getRight() - 66, r.getY(), 60, 20, juce::Justification::centredRight);
        const float top = (float) r.getY() + 26.0f, bot = (float) r.getY() + 470.0f; auto y = [&] (float d) { return top + juce::jlimit (0.0f, 1.0f, -d / 60.0f) * (bot - top); }; auto at = [&] (float d) { return (double) ((y (d) - top) / (bot - top)); };
        juce::ColourGradient grd (col::pink, 0, top, col::ocean, 0, bot, false); grd.addColour (at (-1), col::pink); grd.addColour (at (-8), col::orchid); grd.addColour (at (-22), col::peri); grd.addColour (at (-34), col::sky);
        const int xs[4] = { r.getX() + 8, r.getX() + 32, r.getX() + 98, r.getX() + 122 }; const float lv[4] = { mIn[0], mIn[1], mOut[0], mOut[1] };
        for (int i = 0; i < 4; ++i)
        {
            const Rectangle<float> b ((float) xs[i], top, 20.0f, bot - top); g.setColour (col::disp); g.fillRoundedRectangle (b, 4.0f); g.setColour (juce::Colours::white.withAlpha (0.06f)); g.fillRoundedRectangle (b, 4.0f);
            if (lv[i] > -60.0f) { juce::Graphics::ScopedSaveState ss (g); juce::Path clipP; clipP.addRoundedRectangle (b, 4.0f); g.reduceClipRegion (clipP); g.setGradientFill (grd); g.fillRect (b.withTop (y (lv[i]))); juce::ColourGradient sh (juce::Colours::white.withAlpha (0.28f), b.getX(), 0, juce::Colours::black.withAlpha (0.25f), b.getRight(), 0, false); sh.addColour (0.35, juce::Colours::transparentWhite); g.setGradientFill (sh); g.fillRect (b.withTop (y (lv[i]))); }
            if (hold[i] > -60.0f) { const Colour c = hold[i] >= -1 ? col::pink : hold[i] > -12 ? col::orchid : col::sky; g.setColour (c); g.fillRoundedRectangle (b.getX(), y (hold[i]) - 1.5f, 20.0f, 3.5f, 1.5f); }
            g.setColour (hold[i] >= -1 ? col::pink : hold[i] > -12 ? Colour (0xffcd92fe) : col::sky); g.setFont (mono (10.0f)); if (i % 2 == 0) { const float hm = std::max (hold[i], hold[i + 1]); g.drawText (hm > -60.0f ? String (hm, 1) : String ("-inf"), xs[i] - 4, (int) bot + 2, 52, 12, juce::Justification::centred); }
        }
        g.setFont (mono (11.0f)); for (int d : { 0, -3, -6, -9, -12, -18, -24, -30, -40, -50, -60 }) { g.setColour (d >= 0 ? col::pink : d > -12 ? Colour (0xffcd92fe) : col::sky); g.drawText (String (d), r.getX() + 56, (int) y ((float) d) - 7, 40, 14, juce::Justification::centred); }
        { const float cy = y (pv ("max_ceil")); g.setColour (col::yel); for (float xx = (float) xs[2] - 3.0f; xx < (float) xs[3] + 23.0f; xx += 8.0f) g.fillRect (xx, cy - 1.0f, 5.0f, 2.0f); }
        const char* names[5] = { "Momentary", "Short", "Integrated", "True peak", "Limiter" }; const float tp = nl::g2db (proc.truePk.load()); const float vals[5] = { proc.lufsM.load(), proc.lufsS.load(), proc.lufsI.load(), tp, -grNow };
        for (int i = 0; i < 5; ++i) { const int yy = (int) bot + 26 + i * 22; g.setColour (col::sky); g.setFont (mono (14.0f)); g.drawText (names[i], r.getX() + 6, yy, 100, 20, juce::Justification::centredLeft); g.setColour (i == 3 ? col::yel : col::text); g.drawText (vals[i] > -100.0f ? String (vals[i], 1) : String ("-inf"), r.getRight() - 70, yy, 64, 20, juce::Justification::centredRight); }
        g.setColour (col::dim); g.setFont (fnt (12.0f)); g.drawText ("LUFS | dBTP | dB", r.getX() + 6, (int) bot + 26 + 5 * 22, 150, 16, juce::Justification::centredLeft);
    }
    void paintOverChildren (juce::Graphics& g) override
    {
        { const auto vb = viewBtn[view].getBounds(); g.setColour (col::mint); g.drawRoundedRectangle (vb.toFloat().expanded (2.0f), 8.0f, 2.0f); }
        for (int i = 0; i < NM; ++i) { const auto b = tabs[i]->getBounds(); const bool on = pv (mods[i].onId) > 0.5f; if (i == sel && view == 1) { g.setColour (col::orchid); g.drawRoundedRectangle (b.toFloat().expanded (2.0f), 8.0f, 2.0f); } g.setColour (on ? col::mint : Colour (0xff444444)); g.fillEllipse ((float) b.getX() + 12.0f, (float) b.getCentreY() - 6.0f, 12.0f, 12.0f); }
    }
    void paint (juce::Graphics& g) override
    {
        paintFrame (g); const String m = mods[sel].id;
        if (view == 0) { paintAssistant (g); paintMeters (g); return; }
        if (m == "rep") paintRep (g); else if (m == "eq") paintEq (g); else if (m == "reb") paintReb (g); else if (m == "res") paintRes (g); else paintScope (g, m == "max");
        if (m == "tr") { g.setColour (col::yel); g.setFont (mono (13.0f)); g.drawText ("punch stage pulling " + String (proc.clawGr[0].load(), 1) + " dB | sustain stage pulling " + String (proc.clawGr[1].load(), 1) + " dB", rDisp.getX() + 46, rDisp.getBottom() - 46, 700, 16, juce::Justification::centredLeft); }
        paintMeters (g);
    }

    // ---------- mouse: EQ dots (a quick click only selects; dragging starts after a few pixels) and the wood cheeks
    void toggleParam (const char* id) { if (auto* prm = proc.apvts.getParameter (id)) { prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->getValue() > 0.5f ? 0.0f : 1.0f); prm->endChangeGesture(); } }
    void setParam (const String& id, float v) { if (auto* p = proc.apvts.getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (v)); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        dragBand = -1; rebDrag = -1; if (view == 0) { assistantClick (e); return; }
        if (String (mods[sel].id) == "rep") { repClick (e.getPosition()); return; }
        if (String (mods[sel].id) == "reb") { const int j = rebCol (e.position); if (j >= 0) { rebDrag = j; rebG0 = pv (String ("reb_") + rebId[j]); rebY0 = e.position.y; if (auto* p = proc.apvts.getParameter (String ("reb_") + rebId[j])) p->beginChangeGesture(); } return; }
        if (String (mods[sel].id) != "eq" || ! rDisp.contains (e.getPosition())) return;
        float best = 22.0f; for (int i = 0; i < 8; ++i) { const String b = "eq" + String (i + 1) + "_"; const float d = e.position.getDistanceFrom ({ fx (pv (b + "f"), rDisp), yDb (pv (b + "on") > 0.5f ? pv (b + "g") : 0.0f, rDisp) }); if (d < best) { best = d; dragBand = i; } }
        if (dragBand >= 0) { const String b = "eq" + String (dragBand + 1) + "_"; dragStart = e.position; dragF = pv (b + "f"); dragG = pv (b + "g"); dragMoved = false; if (eqBand != dragBand) { eqBand = dragBand; rebuild(); repaint(); } }
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (rebDrag >= 0) { setParam (String ("reb_") + rebId[rebDrag], juce::jlimit (-12.0f, 12.0f, rebG0 - (e.position.y - rebY0) / (((float) rDisp.getHeight() - 76.0f) / 24.0f))); return; }
        if (dragBand < 0) return; const String b = "eq" + String (dragBand + 1) + "_";
        if (! dragMoved) { if (e.position.getDistanceFrom (dragStart) < 5.0f) return; dragMoved = true; for (const char* s : { "f", "g" }) if (auto* p = proc.apvts.getParameter (b + s)) p->beginChangeGesture(); }
        setParam (b + "f", juce::jlimit (20.0f, 20000.0f, dragF * fInv (e.position.x, rDisp) / fInv (dragStart.x, rDisp))); setParam (b + "g", juce::jlimit (-12.0f, 12.0f, dragG - (e.position.y - dragStart.y) / (((float) rDisp.getHeight() - 60.0f) / 30.0f)));
    }
    void mouseUp (const juce::MouseEvent&) override { if (rebDrag >= 0) { if (auto* p = proc.apvts.getParameter (String ("reb_") + rebId[rebDrag])) p->endChangeGesture(); rebDrag = -1; } if (dragBand >= 0 && dragMoved) { const String b = "eq" + String (dragBand + 1) + "_"; for (const char* s : { "f", "g" }) if (auto* p = proc.apvts.getParameter (b + s)) p->endChangeGesture(); } dragBand = -1; }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        if (view == 0) return;
        if (String (mods[sel].id) == "reb") { const int j = rebCol (e.position); if (j >= 0) { const String id = String ("reb_p") + rebId[j]; setParam (id, juce::jlimit (0.0f, 100.0f, pv (id) + (w.deltaY > 0 ? 5.0f : -5.0f))); } return; }
        if (String (mods[sel].id) == "eq" && rDisp.contains (e.getPosition())) { const String id = "eq" + String (eqBand + 1) + "_q"; setParam (id, juce::jlimit (0.3f, 6.0f, pv (id) * (w.deltaY > 0 ? 1.1f : 0.9f))); }
    }
    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        if (e.x < 26 || e.x > designW - 26) { ed.setSize (defaultW, defaultH); return; }
        if (view == 0) return;
        if (String (mods[sel].id) == "reb") { const int j = rebCol (e.position); if (j >= 0) { setParam (String ("reb_") + rebId[j], 0.0f); setParam (String ("reb_p") + rebId[j], 0.0f); } return; }
        if (rHead.contains (e.getPosition()) && e.x < rHead.getX() + 24) return;
    }
    void mouseMove (const juce::MouseEvent&) override {}
    void clickLed (juce::Point<int> p)
    {
        auto toggle = [this] (const char* id) { toggleParam (id); };
        if (view == 1 && Rectangle<int> (rHead.getX() - 4, rHead.getY() + 2, 26, 26).contains (p)) toggle (mods[sel].onId);
    }
    void timerCallback() override
    {
        if (! isShowing() && ! NineLivesEditor::alwaysAnimate) return; // pause the meters while the window is hidden
        if (proc.learnReady()) proc.learnFinish();
        if (proc.maDirty.load() && proc.learnedOnce() && ! proc.learnBusy()) { proc.maDirty = false; rematchIn = 20; } // a control moved after Learn: match again once it rests for a moment
        if (rematchIn > 0 && --rematchIn == 0) proc.learnStart (false);
        for (int i = 0; i < 3; ++i) styleBtn[i]->setToggleState ((int) pv ("ma_style") == i, juce::dontSendNotification);
        for (int c = 0; c < 2; ++c) { const float i = nl::g2db (proc.inPk[c].exchange (0.0f)), o = nl::g2db (proc.outPk[c].exchange (0.0f)); mIn[c] = std::max (i, mIn[c] - 1.5f); mOut[c] = std::max (o, mOut[c] - 1.5f); }
        const float lv[4] = { mIn[0], mIn[1], mOut[0], mOut[1] }; for (int i = 0; i < 4; ++i) { if (lv[i] >= hold[i]) { hold[i] = lv[i]; holdT[i] = 45; } else if (--holdT[i] < 0) hold[i] = std::max (-100.0f, hold[i] - 1.0f); }
        const float gr = -nl::g2db (proc.limGr.exchange (1.0f)), sh = nl::g2db (proc.clipShave.exchange (1.0f)); grNow += (gr - grNow) * 0.2f; shaveNow += (sh - shaveNow) * 0.2f;
        inHist[hi] = std::max (mIn[0], mIn[1]); outHist[hi] = std::max (mOut[0], mOut[1]); grHist[hi] = gr; hi = (hi + 1) % 300;
        { static const int part[4] = { 1, 2, 0, 3 }; /* engine order is vocals, drums, bass, other; the columns are drums, bass, vocals, other */ for (int j = 0; j < 4; ++j) { const float l = nl::g2db (proc.rebLv[part[j]].exchange (0.0f)); rebShow[j] = std::max (l, rebShow[j] - 1.5f); } }
        repaint();
    }
};

struct LedCatcher : juce::MouseListener { NineLivesEditor::Content& c; explicit LedCatcher (NineLivesEditor::Content& x) : c (x) {} void mouseUp (const juce::MouseEvent& e) override { if (e.eventComponent == &c && ! e.mouseWasDraggedSinceMouseDown()) c.clickLed (e.getPosition()); } };

NineLivesEditor::NineLivesEditor (NineLivesProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    lnf = std::make_unique<NLLook>(); setLookAndFeel (lnf.get()); tips.setLookAndFeel (lnf.get());
    content = std::make_unique<Content> (p, *this); addAndMakeVisible (*content);
    static juce::OwnedArray<LedCatcher> catchers; // one small listener per window; freed with the plugin library
    auto* lc = catchers.add (new LedCatcher (*content)); content->addMouseListener (lc, false);
    constrainer.setFixedAspectRatio ((double) designW / designH); constrainer.setSizeLimits (800, 470, 3200, 1880); setConstrainer (&constrainer); setResizable (true, true);
    const int w = juce::jlimit (800, 3200, (int) proc.apvts.state.getProperty ("uiWidth", defaultW)); setSize (w, juce::roundToInt (w * (double) designH / designW));
}
NineLivesEditor::~NineLivesEditor() { content.reset(); tips.setLookAndFeel (nullptr); setLookAndFeel (nullptr); }
void NineLivesEditor::paint (juce::Graphics& g) { g.fillAll (juce::Colours::black); }
void NineLivesEditor::resized()
{
    if (content == nullptr) return;
    const float s = (float) getWidth() / (float) designW; content->setTransform (juce::AffineTransform::scale (s)); content->setTopLeftPosition (0, 0);
    proc.apvts.state.setProperty ("uiWidth", getWidth(), nullptr);
}
} // namespace ninelives
