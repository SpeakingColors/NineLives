// The look of the window (the approved mockup): colours of the three looks, the built-in fonts, buttons, knobs, sliders, dialogs.
#pragma once
#include "PluginProcessor.h"
#include "BinaryData.h"

namespace ninelives
{
using juce::Colour; using juce::Rectangle; using juce::String; using juce::Graphics;
using J = juce::Justification;

struct Look { Colour bg, panel, panel2, line, disp, grid, text, dim, a1, a2, a3, a4, a5, selbg, selbd, title; };
inline Look makeLook (char k)
{
    using C = Colour;
    if (k == 'A') return { C (0xff161638), C (0xff1c1c4a), C (0xff2c2c62), C (0xff33403f), C (0xff05060d), C (0xff1d2347), C (0xffe8e6e1), C (0xff9a9690), C (0xff02ebba), C (0xffff1383), C (0xff6cc9f5), C (0xffffa600), C (0xff6cc9f5), C (0xff2c2c62), C (0xffffa600), C (0xffe1cbf4) };
    if (k == 'C') return { C (0xff111112), C (0xff1b1b1d), C (0xff232326), C (0xff323236), C (0xff08080a), C (0xff1e1e22), C (0xffffffff), C (0xffb8b8bc), C (0xffe9e9ec), C (0xffff1383), C (0xffc9c9cf), C (0xffffd100), C (0xff9ad4f5), C (0xff2b2b30), C (0xffffffff), C (0xffffffff) };
    return { C (0xff0b0b0d), C (0xff15161a), C (0xff1c1d22), C (0xff2b2d34), C (0xff06080a), C (0xff1b2523), C (0xfff4f5f7), C (0xffa9adb8), C (0xff02ebba), C (0xffff1383), C (0xffa43dff), C (0xffffd100), C (0xff6cc9f5), C (0xff241238), C (0xffcd92fe), C (0xffe1cbf4) };
}
inline Look& look() { static Look l = makeLook ('B'); return l; }
enum Tone { cMint, cPink, cPurple, cYellow, cSky };
inline Colour tone (int t) { const auto& l = look(); return t == cPink ? l.a2 : t == cPurple ? l.a3 : t == cYellow ? l.a4 : t == cSky ? l.a5 : l.a1; }

// ---- fonts: built into the plugin (all SIL Open Font License), so the window looks the same in every host and on every system
inline juce::Typeface::Ptr face (int k)
{
    static const juce::Typeface::Ptr f[4] = { juce::Typeface::createSystemTypefaceFor (BinaryData::BarlowCondensedRegular_ttf, BinaryData::BarlowCondensedRegular_ttfSize), juce::Typeface::createSystemTypefaceFor (BinaryData::BarlowCondensedMedium_ttf, BinaryData::BarlowCondensedMedium_ttfSize),
                                              juce::Typeface::createSystemTypefaceFor (BinaryData::JetBrainsMonoRegular_ttf, BinaryData::JetBrainsMonoRegular_ttfSize), juce::Typeface::createSystemTypefaceFor (BinaryData::AntonRegular_ttf, BinaryData::AntonRegular_ttfSize) };
    return f[k];
}
inline juce::Font ff (int k, float px) { return juce::Font (juce::FontOptions (face (k)).withPointHeight (px)); } // px: the same number as in the mockup's CSS
inline juce::Font fnt (float px) { return ff (0, px); }
inline juce::Font med (float px) { return ff (1, px); }
inline juce::Font mono (float px) { return ff (2, px); }
inline float widthOf (const juce::Font& f, const String& t) { return juce::GlyphArrangement::getStringWidth (f, t); }
inline void text (Graphics& g, const juce::Font& f, Colour c, const String& t, float x, float y, float w, float h, J j = J::centredLeft, bool dots = true) { g.setFont (f); g.setColour (c); g.drawText (t, Rectangle<float> (x, y, w, h), j, dots); }
inline String fmtHz (float f) { if (f < 1000.0f) return String (juce::roundToInt (f)) + " Hz"; auto t = String (f / 1000.0f, f >= 10000.0f ? 1 : 2); while (t.endsWithChar ('0')) t = t.dropLastCharacters (1); return t.trimCharactersAtEnd (".") + " kHz"; }
inline String whole (double v) { return String (juce::roundToInt (v)); }
inline String down (float x) { return x < 0.05f ? String ("0.0") : "-" + String (x, 1); } // a gain reduction
inline String fmtDb (float d, int n = 1) { if (std::abs (d) < 0.05f) d = 0.0f; return (d > 0.04f ? "+" : "") + String (d, n) + " dB"; }

inline const PD* findPD (const String& id) { static const std::map<String, const PD*> m = [] { std::map<String, const PD*> x; for (const auto& d : params()) x[d.id] = &d; return x; }(); const auto it = m.find (id); return it == m.end() ? nullptr : it->second; }

// ---- small drawn signs, so no sign depends on a font
enum Icon { iNone, iLeft, iRight, iUp, iDown, iMenu, iUndo, iRedo, iGear, iStar, iClose, iArrow };
inline void drawIcon (Graphics& g, int k, Rectangle<float> r, Colour c)
{
    g.setColour (c); juce::Path p; const float x = r.getX(), y = r.getY(), w = r.getWidth(), h = r.getHeight(), cx = r.getCentreX(), cy = r.getCentreY(); const juce::PathStrokeType st (std::max (1.3f, w * 0.12f), juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
    if (k == iLeft) p.addTriangle (x + w, y, x + w, y + h, x, cy); else if (k == iRight) p.addTriangle (x, y, x, y + h, x + w, cy);
    else if (k == iUp) p.addTriangle (x, y + h * 0.9f, x + w, y + h * 0.9f, cx, y + h * 0.1f); else if (k == iDown) p.addTriangle (x, y + h * 0.1f, x + w, y + h * 0.1f, cx, y + h * 0.9f);
    else if (k == iMenu) p.addTriangle (cx - w * 0.38f, cy - h * 0.2f, cx + w * 0.38f, cy - h * 0.2f, cx, cy + h * 0.3f);
    else if (k == iStar) p.addStar (r.getCentre(), 5, w * 0.22f, w * 0.52f);
    else if (k == iClose) { p.startNewSubPath (x, y); p.lineTo (x + w, y + h); p.startNewSubPath (x + w, y); p.lineTo (x, y + h); g.strokePath (p, st); return; }
    else if (k == iArrow) { p.startNewSubPath (x, cy); p.lineTo (x + w, cy); p.startNewSubPath (x + w * 0.62f, cy - h * 0.28f); p.lineTo (x + w, cy); p.lineTo (x + w * 0.62f, cy + h * 0.28f); g.strokePath (p, st); return; }
    else if (k == iUndo || k == iRedo)
    {
        p.startNewSubPath (x + w * 0.05f, y + h * 0.38f); p.lineTo (x + w * 0.62f, y + h * 0.38f); p.cubicTo (x + w * 1.1f, y + h * 0.38f, x + w * 1.1f, y + h * 0.95f, x + w * 0.62f, y + h * 0.95f); p.lineTo (x + w * 0.35f, y + h * 0.95f);
        p.startNewSubPath (x + w * 0.35f, y + h * 0.08f); p.lineTo (x + w * 0.05f, y + h * 0.38f); p.lineTo (x + w * 0.35f, y + h * 0.68f); if (k == iRedo) p.applyTransform (juce::AffineTransform::scale (-1.0f, 1.0f, cx, cy)); g.strokePath (p, st); return;
    }
    else if (k == iGear)
    {
        const float R = w * 0.5f; for (int i = 0; i < 8; ++i) { juce::Path t; t.addRoundedRectangle (cx - R * 0.17f, cy - R, R * 0.34f, R * 0.5f, 1.0f); t.applyTransform (juce::AffineTransform::rotation ((float) i * juce::MathConstants<float>::pi / 4.0f, cx, cy)); p.addPath (t); }
        g.fillPath (p); juce::Path ring; ring.addEllipse (cx - R * 0.55f, cy - R * 0.55f, R * 1.1f, R * 1.1f); g.strokePath (ring, juce::PathStrokeType (R * 0.34f)); return;
    }
    g.fillPath (p);
}
inline void drawLed (Graphics& g, Rectangle<float> r, bool on)
{
    if (on) { juce::ColourGradient gl (look().a1.withAlpha (0.55f), r.getCentreX(), r.getCentreY(), look().a1.withAlpha (0.0f), r.getCentreX() + r.getWidth(), r.getCentreY(), true); g.setGradientFill (gl); g.fillEllipse (r.expanded (r.getWidth() * 0.5f)); }
    g.setColour (on ? look().a1 : Colour (0xff333333)); g.fillEllipse (r); g.setColour (juce::Colours::black); g.drawEllipse (r, 1.0f);
}
inline void box (Graphics& g, Rectangle<float> r, float rad, Colour fill, Colour edge, float w = 1.0f) { g.setColour (fill); g.fillRoundedRectangle (r, rad); g.setColour (edge); g.drawRoundedRectangle (r.reduced (w * 0.5f), rad, w); }

struct NLLook : juce::LookAndFeel_V4
{
    NLLook() { refresh(); setDefaultSansSerifTypeface (face (0)); }
    void refresh()
    {
        const auto& l = look();
        setColour (juce::PopupMenu::backgroundColourId, l.panel); setColour (juce::PopupMenu::textColourId, l.text); setColour (juce::PopupMenu::headerTextColourId, l.a5); setColour (juce::PopupMenu::highlightedBackgroundColourId, l.selbg); setColour (juce::PopupMenu::highlightedTextColourId, l.title);
        setColour (juce::TextEditor::backgroundColourId, l.disp); setColour (juce::TextEditor::textColourId, l.text); setColour (juce::TextEditor::outlineColourId, l.line); setColour (juce::TextEditor::focusedOutlineColourId, l.selbd); setColour (juce::TextEditor::highlightColourId, l.a3.withAlpha (0.5f));
        setColour (juce::TextEditor::highlightedTextColourId, l.text); setColour (juce::CaretComponent::caretColourId, l.a1);
    }
    juce::Font getPopupMenuFont() override { return fnt (15.0f); }
    void drawPopupMenuBackgroundWithOptions (Graphics& g, int w, int h, const juce::PopupMenu::Options&) override { g.fillAll (look().panel); g.setColour (look().selbd); g.drawRect (0, 0, w, h, 1); }
    int getPopupMenuBorderSize() override { return 4; }
    static juce::TextLayout tipLayout (const String& t) { juce::AttributedString s; s.setLineSpacing (1.5f); s.append (t, fnt (14.5f), look().text); s.setWordWrap (juce::AttributedString::byWord); juce::TextLayout l; l.createLayout (s, 290.0f); return l; }
    Rectangle<int> getTooltipBounds (const String& t, juce::Point<int> p, Rectangle<int> area) override { const auto l = tipLayout (t); const int w = (int) l.getWidth() + 20, h = (int) l.getHeight() + 14; return Rectangle<int> (p.x > area.getCentreX() ? p.x - w - 10 : p.x + 14, p.y > area.getCentreY() ? p.y - h - 8 : p.y + 16, w, h).constrainedWithin (area); }
    void drawTooltip (Graphics& g, const String& t, int w, int h) override { g.fillAll (Colour (0xff0d0d12)); g.setColour (look().selbd); g.drawRect (0, 0, w, h, 1); tipLayout (t).draw (g, Rectangle<float> (10.0f, 7.0f, (float) w - 18.0f, (float) h - 12.0f)); }
};

struct Tips : juce::TooltipWindow { bool on = true; Tips (juce::Component* c) : juce::TooltipWindow (c, 900) {} String getTipFor (juce::Component& c) override { return on ? juce::TooltipWindow::getTipFor (c) : String(); } };

struct Widget : juce::Component, juce::SettableTooltipClient { bool over() const { return isMouseOver (true); } void mouseEnter (const juce::MouseEvent&) override { repaint(); } void mouseExit (const juce::MouseEvent&) override { repaint(); } Widget() { setWantsKeyboardFocus (false); setMouseClickGrabsKeyboardFocus (false); } };

struct Btn : Widget
{
    String label; int icon = iNone; bool on = false, go = false, chip = false, off = false, flat = false, left = false; float px = 15.0f; std::function<void()> click, down, up; std::function<bool()> state;
    Btn (const String& t = {}, const String& tip = {}, std::function<void()> f = {}) : label (t), click (std::move (f)) { setTooltip (tip); }
    void set (const String& t, bool lit) { if (t != label || lit != on) { label = t; on = lit; repaint(); } }
    void poll() { if (state) { const bool s = state(); if (s != on) { on = s; repaint(); } } }
    static float need (const String& t, float px) { return widthOf (fnt (px), t) + (px < 14.0f ? 16.0f : 22.0f); }
    void paint (Graphics& g) override
    {
        const auto& l = look(); const auto r = getLocalBounds().toFloat(); const float rad = chip ? r.getHeight() * 0.5f : 6.0f; const bool lit = on && ! off; g.setOpacity (isEnabled() ? 1.0f : 0.4f);
        if (! flat || lit) { g.setColour (lit ? l.selbg : l.panel2); if (go) g.setGradientFill (juce::ColourGradient (l.selbg.interpolatedWith (l.selbd, 0.16f), 0, 0, l.selbg, 0, r.getBottom(), false)); if (flat) g.fillRect (r); else g.fillRoundedRectangle (r, rad); }
        if (! flat) { g.setColour (over() || lit || go ? l.selbd : l.line); g.drawRoundedRectangle (r.reduced (0.5f), rad, 1.0f); }
        const Colour c = (off ? l.dim : lit ? l.title : go ? juce::Colours::white : l.text).withMultipliedAlpha (isEnabled() ? 1.0f : 0.45f); const auto f = fnt (px);
        if (icon == iArrow && label.length() == 2) { text (g, f, c, label.substring (0, 1), 0, 0, 20, r.getHeight(), J::centredRight); text (g, f, c, label.substring (1), 32, 0, 18, r.getHeight()); drawIcon (g, iArrow, Rectangle<float> (21.5f, r.getCentreY() - 4, 9, 8), c); return; }
        if (icon != iNone && label.isEmpty()) { const float s = icon == iGear ? 15.0f : 11.0f; drawIcon (g, icon, r.withSizeKeepingCentre (s, icon == iUndo || icon == iRedo ? 11.0f : s), c); return; }
        auto t = r.reduced (px < 14.0f ? 6.0f : 9.0f, 0); if (icon == iMenu) drawIcon (g, iMenu, t.removeFromRight (13.0f).withSizeKeepingCentre (13.0f, 13.0f), l.dim);
        text (g, f, c, label, t.getX(), t.getY(), t.getWidth(), t.getHeight(), left ? J::centredLeft : J::centred);
        if (off) { const float w = std::min (t.getWidth(), widthOf (f, label)); g.drawLine (r.getCentreX() - w * 0.5f, r.getCentreY() + 1.0f, r.getCentreX() + w * 0.5f, r.getCentreY() + 1.0f, 1.0f); }
    }
    void mouseDown (const juce::MouseEvent&) override { if (isEnabled() && down) down(); }
    void mouseUp (const juce::MouseEvent& e) override { if (up) up(); if (isEnabled() && click && getLocalBounds().contains (e.getPosition())) { juce::Component::SafePointer<Btn> safe (this); auto f = click; f(); if (safe != nullptr) repaint(); } }
};

// ---- a control tied to one plugin parameter
struct ParamCtl : Widget
{
    NineLivesProcessor& proc; const PD& d; juce::RangedAudioParameter& p; String name; int colour = cMint; float val = 0; std::unique_ptr<juce::ParameterAttachment> att; bool dragging = false; float n0 = 0, at0 = 0; std::function<String (float)> show; std::function<void()> moved;
    ParamCtl (NineLivesProcessor& pr, const String& id, const String& label) : proc (pr), d (*findPD (id)), p (*pr.apvts.getParameter (id)), name (label)
    {
        setTooltip (d.tip); const String c = d.col; colour = c == "ff1383" ? cPink : c == "a43dff" ? cPurple : c == "ffd23f" ? cYellow : c == "6cc9f5" ? cSky : cMint;
        att = std::make_unique<juce::ParameterAttachment> (p, [this] (float v) { if (v != val) { val = v; repaint(); if (moved) moved(); } }); val = p.convertFrom0to1 (p.getValue());
    }
    float norm (float v) const { return p.convertTo0to1 (v); }
    String shown() const { return show ? show (val) : d.unit == "Hz" && val >= 1.0f ? fmtHz (val) : p.getText (p.getValue(), 40); }
    void put (float n) { att->setValueAsPartOfGesture (p.convertFrom0to1 (juce::jlimit (0.0f, 1.0f, n))); }
    void setTo (float v) { att->setValueAsCompleteGesture (v); }
    void begin() { if (! dragging) { dragging = true; proc.push (name); att->beginGesture(); } }
    void mouseUp (const juce::MouseEvent&) override { if (dragging) { dragging = false; att->endGesture(); } repaint(); }
    void mouseDoubleClick (const juce::MouseEvent&) override { proc.push (name); setTo (d.def); }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override { if (w.deltaY == 0.0f) return; proc.push (name); const float s = (w.deltaY > 0) == ! w.isReversed ? 1.0f : -1.0f; setTo (p.convertFrom0to1 (juce::jlimit (0.0f, 1.0f, norm (val) + s * (e.mods.isShiftDown() ? 0.005f : 0.025f)))); }
};
struct Knob : ParamCtl
{
    bool small = false; Knob (NineLivesProcessor& pr, const String& id, const String& label, bool sm = false) : ParamCtl (pr, id, label), small (sm) {}
    static constexpr int W = 66, H = 96, SW = 58, SH = 72;
    void paint (Graphics& g) override
    {
        const auto& l = look(); const float s = small ? 40.0f : 52.0f, k = s / 52.0f, cx = (float) getWidth() * 0.5f, cy = s * 0.5f, r = 19.0f * k, pi = juce::MathConstants<float>::pi, a0 = -0.75f * pi, a1 = 0.75f * pi, n = norm (val), a = a0 + n * (a1 - a0);
        g.setColour (l.panel2); g.fillEllipse (cx - 20 * k, cy - 20 * k, 40 * k, 40 * k); g.setColour (l.line); g.drawEllipse (cx - 20 * k, cy - 20 * k, 40 * k, 40 * k, 2 * k);
        const juce::PathStrokeType st (4.0f * k, juce::PathStrokeType::curved, juce::PathStrokeType::rounded); juce::Path t; t.addCentredArc (cx, cy, r, r, 0, a0, a1, true); g.setColour (l.disp); g.strokePath (t, st);
        const bool bip = d.mn < 0 && d.mx > 0; const float z = bip ? a0 + norm (0.0f) * (a1 - a0) : a0; if (std::abs (a - z) > 0.012f) { juce::Path v; v.addCentredArc (cx, cy, r, r, 0, std::min (z, a), std::max (z, a), true); g.setColour (tone (colour)); g.strokePath (v, st); }
        juce::Path pt; pt.startNewSubPath (cx, cy); pt.lineTo (cx + std::sin (a) * 14 * k, cy - std::cos (a) * 14 * k); g.setColour (l.text); g.strokePath (pt, juce::PathStrokeType (2.5f * k, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        const float fs = small ? 13.0f : 14.0f; const auto f = fnt (fs); float y = s - 2.0f; const float w = (float) getWidth();
        if (widthOf (f, name) > w + 1.0f && name.containsChar (' ')) { int c = name.lastIndexOfChar (' '); if (name.contains ("/ ")) c = name.indexOf ("/ ") + 1; text (g, f, l.text, name.substring (0, c), -4, y, w + 8, fs * 1.05f, J::centred); y += fs * 1.02f; text (g, f, l.text, name.substring (c + 1), -4, y, w + 8, fs * 1.05f, J::centred); }
        else text (g, f, l.text, name, -4, y, w + 8, fs * 1.1f, J::centred);
        text (g, mono (12.0f), l.a4, shown(), -6, y + fs * 1.05f, w + 12, 15.0f, J::centred, false);
    }
    void mouseDown (const juce::MouseEvent& e) override { n0 = norm (val); at0 = e.position.y; }
    void mouseDrag (const juce::MouseEvent& e) override { if (! dragging && std::abs (e.position.y - at0) < 1.5f) return; begin(); put (n0 + (at0 - e.position.y) / (e.mods.isShiftDown() ? 900.0f : 220.0f)); }
};
struct Bar : ParamCtl // the big slider of a macro
{
    Bar (NineLivesProcessor& pr, const String& id, const String& label) : ParamCtl (pr, id, label) { colour = cPurple; }
    void paint (Graphics& g) override
    {
        const auto& l = look(); const float w = (float) getWidth(), n = norm (val), x = 8.0f + n * (w - 16.0f); g.setColour (l.disp); g.fillRoundedRectangle (0, 9, w, 5, 2.5f); g.setColour (l.line); g.drawRoundedRectangle (0.5f, 9.5f, w - 1, 4, 2, 1);
        const bool bip = d.mn < 0 && d.mx > 0; const float z = bip ? 8.0f + norm (0.0f) * (w - 16.0f) : 0.0f; g.setColour (l.a3); g.fillRoundedRectangle (std::min (x, z), 9, std::abs (x - z), 4, 2);
        g.setColour (l.title); g.fillEllipse (x - 8, 3, 16, 16); g.setColour (l.a3); g.drawEllipse (x - 7, 4, 14, 14, 2);
    }
    void at (const juce::MouseEvent& e) { put ((e.position.x - 8.0f) / ((float) getWidth() - 16.0f)); }
    void mouseDown (const juce::MouseEvent& e) override { begin(); at (e); }
    void mouseDrag (const juce::MouseEvent& e) override { begin(); at (e); }
    void mouseDoubleClick (const juce::MouseEvent&) override { if (dragging) { dragging = false; att->endGesture(); } setTo (d.def); }
};
struct Toggle : Btn // a button that shows and switches an on/off parameter, or one item of a choice
{
    NineLivesProcessor& proc; juce::RangedAudioParameter& p; int item; std::unique_ptr<juce::ParameterAttachment> att; String onText, offText; std::function<void()> changed;
    Toggle (NineLivesProcessor& pr, const String& id, const String& t, const String& tip = {}, int choice = -1) : Btn (t, tip.isEmpty() ? findPD (id)->tip : tip), proc (pr), p (*pr.apvts.getParameter (id)), item (choice)
    {
        att = std::make_unique<juce::ParameterAttachment> (p, [this] (float v) { show (v); if (changed) changed(); }); show (p.convertFrom0to1 (p.getValue()));
        click = [this] { proc.push (findPD (p.getParameterID())->name); att->setValueAsCompleteGesture (item >= 0 ? (float) item : on ? 0.0f : 1.0f); };
    }
    void show (float v) { on = item >= 0 ? juce::roundToInt (v) == item : v > 0.5f; if (onText.isNotEmpty()) label = on ? onText : offText; repaint(); }
    void words (const String& a, const String& b) { onText = a; offText = b; label = on ? a : b; repaint(); }
};
struct Led : Widget { std::function<bool()> state; std::function<void()> click; bool was = false; void poll() { if (state && state() != was) repaint(); } void paint (Graphics& g) override { was = state && state(); drawLed (g, getLocalBounds().toFloat().withSizeKeepingCentre (13, 13), was); } void mouseUp (const juce::MouseEvent& e) override { if (click && getLocalBounds().contains (e.getPosition())) click(); } };

struct Field : juce::TextEditor
{
    Field (const String& hint, int most) { setFont (fnt (16.0f)); setTextToShowWhenEmpty (hint, look().dim); setInputRestrictions (most); setIndents (8, 4); setSelectAllWhenFocused (true); applyColours(); }
    void applyColours() { for (int id : { (int) backgroundColourId, (int) outlineColourId, (int) focusedOutlineColourId, (int) textColourId }) removeColour (id); applyFontToAllText (fnt (16.0f)); }
};

// ---- dialogs are drawn inside the window: a title, then lines of things from top to bottom
struct Dialog : juce::Component
{
    struct Line { std::vector<std::pair<juce::Component*, int>> items; String text; int kind = 0, h = 30; }; // kind 0 widgets, 1 text, 2 buttons at the right
    String title; int W = 520; std::vector<Line> lines; juce::OwnedArray<juce::Component> owned; Rectangle<int> boxR; std::function<void()> close; std::function<void (int)> wheel; Field* first = nullptr;
    Dialog (const String& t, int w = 520) : title (t), W (w) {}
    static juce::AttributedString attr (const String& t, float px, Colour c) { juce::AttributedString a; a.setWordWrap (juce::AttributedString::byWord); a.setLineSpacing (1.0f); a.append (t, fnt (px), c); return a; }
    int textH (const String& t) const { juce::TextLayout l; l.createLayout (attr (t, 15.5f, look().dim), (float) W - 32.0f); return (int) std::ceil (l.getHeight()) + 8; }
    void say (const String& t) { lines.push_back ({ {}, t, 1, textH (t) }); }
    Field* field (const String& label, const String& hint, const String& value, int most) { auto* l = owned.add (new juce::Label ({}, label)); static_cast<juce::Label*> (l)->setFont (fnt (16.0f)); auto* f = new Field (hint, most); owned.add (f); f->setText (value, false); Line n; if (label.isNotEmpty()) n.items.push_back ({ l, 66 }); n.items.push_back ({ f, 0 }); n.h = 34; lines.push_back (n); if (first == nullptr) first = f; return f; }
    Btn* button (const String& t, std::function<void()> f, bool go = false, const String& tip = {}) { auto* b = new Btn (t, tip, std::move (f)); owned.add (b); b->go = go; if (lines.empty() || lines.back().kind != 2) lines.push_back ({ {}, {}, 2, 42 }); lines.back().items.push_back ({ b, (int) Btn::need (t, 15.0f) + 4 }); return b; }
    void row (juce::Component* c, int h) { owned.add (c); lines.push_back ({ { { c, 0 } }, {}, 0, h }); }
    void pair (Btn* b, const String& t) { owned.add (b); auto* l = new juce::Label ({}, t); l->setFont (fnt (15.0f)); l->setColour (juce::Label::textColourId, look().dim); owned.add (l); lines.push_back ({ { { b, 150 }, { l, 0 } }, {}, 0, 34 }); }
    void build()
    {
        int h = 50; for (auto& l : lines) h += l.h + 4; h += 12; boxR = Rectangle<int> (0, 0, W, h).withCentre (getLocalBounds().getCentre()); int y = boxR.getY() + 48;
        for (auto& l : lines)
        {
            if (l.kind == 2) { int x = boxR.getRight() - 16; for (auto it = l.items.rbegin(); it != l.items.rend(); ++it) { x -= it->second; it->first->setBounds (x, y + 10, it->second, 30); x -= 8; addAndMakeVisible (it->first); } }
            else { int x = boxR.getX() + 16; for (auto& i : l.items) { const int w = i.second > 0 ? i.second : boxR.getRight() - 16 - x; i.first->setBounds (x, y, w, l.h - 2); x += w + 8; addAndMakeVisible (i.first); } }
            y += l.h + 4;
        }
        if (first != nullptr) first->grabKeyboardFocus(); repaint();
    }
    void paint (Graphics& g) override
    {
        g.fillAll (juce::Colours::black.withAlpha (0.55f)); box (g, boxR.toFloat(), 10.0f, look().panel, look().selbd); text (g, med (21.0f), look().title, title, (float) boxR.getX() + 16, (float) boxR.getY() + 10, (float) W - 32, 32);
        int y = boxR.getY() + 48; for (auto& l : lines) { if (l.kind == 1) attr (l.text, 15.5f, look().dim).draw (g, Rectangle<int> (boxR.getX() + 16, y, W - 32, l.h).toFloat()); y += l.h + 4; }
    }
    void mouseDown (const juce::MouseEvent& e) override { if (! boxR.contains (e.getPosition()) && close) { auto c = close; juce::MessageManager::callAsync ([c] { c(); }); } }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override { if (wheel && w.deltaY != 0) wheel (w.deltaY > 0 ? -1 : 1); }
};
struct ListRow : Widget // one line of a list in a dialog: name, a small note, up to two buttons at the right
{
    String name, note; std::function<void()> click; std::vector<Btn*> side; juce::OwnedArray<Btn> own; bool sel = false;
    ListRow (const String& n, const String& t, std::function<void()> f) : name (n), note (t), click (std::move (f)) {}
    void add (const String& t, std::function<void()> f) { auto* b = own.add (new Btn (t, {}, std::move (f))); b->px = 13.0f; addAndMakeVisible (b); }
    void resized() override { int x = getWidth() - 4; for (int i = own.size(); --i >= 0;) { const int w = (int) Btn::need (own[i]->label, 13.0f); x -= w; own[i]->setBounds (x, (getHeight() - 24) / 2, w, 24); x -= 5; } }
    void paint (Graphics& g) override { const auto r = getLocalBounds().toFloat(); if (sel) box (g, r, 6, look().selbg, look().selbd); else if (over()) { g.setColour (look().panel2); g.fillRoundedRectangle (r, 6); } if (note.isEmpty()) { text (g, med (16.0f), look().text, name, 8, 0, r.getWidth() - 16, r.getHeight()); return; } text (g, med (16.0f), look().text, name, 8, 3, r.getWidth() - 130, 18); text (g, fnt (12.5f), look().a5, note, 8, 20, r.getWidth() - 130, 14); }
    void mouseUp (const juce::MouseEvent& e) override { if (click && getLocalBounds().contains (e.getPosition())) { auto f = click; f(); } }
};
} // namespace ninelives
