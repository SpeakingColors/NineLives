// The Nine Lives window: the approved mockup (docs/mockups), drawn natively. Design space 1600 x 918, scaled as one piece.
// Colours, fonts and controls are in Ui.h, the moving displays in Displays.h, your files in Library.h.
#include "PluginEditor.h"
#include "Displays.h"
#include "Library.h"

namespace ninelives
{
static const char* const repKey[9] = { "dn", "hum", "clk", "clip", "az", "tone", "ess", "verb", "plos" };
static const char* const repName[9] = { "De-noise", "De-hum", "De-click", "De-clip", "Azimuth", "Tone remover", "De-ess", "De-reverb", "De-plosive" };
static const char* const repTip[9] = { "Lowers steady background noise (hiss, fans, room tone). It learns the noise from the quietest moments of your track: press Scan my track first.", "Narrow notches on the mains hum and its harmonics.", "Finds short clicks that do not belong to the music and rebuilds the sound under them. Crackle catches many small ones (old vinyl).",
    "Rebuilds the flat tops of clipped peaks with a smooth curve.", "Lines up left and right when one side arrives late (thin, phasey sound). The scan sets this for you.", "Notches steady whines that run through the whole track (screens, chargers, gear). The scan finds up to four.",
    "Softens sharp S sounds and harsh hats only when they spike.", "Lowers the room sound that trails behind the music.", "Tames P and B pops and wind rumble. Meant for vocals and speech." };
static String dot() { return String::fromUTF8 (" \xc2\xb7 "); }

struct NineLivesEditor::Content : juce::Component, juce::FileDragAndDropTarget, private juce::Timer
{
    NineLivesProcessor& proc; NineLivesEditor& ed; Library lib; Listen ear; Tips tips; juce::Image woodL, woodR; std::unique_ptr<juce::Drawable> head;
    juce::ThreadPool pool { juce::ThreadPoolOptions{}.withNumberOfThreads (1).withThreadName ("Nine Lives import") }; std::unique_ptr<juce::FileChooser> chooser; std::unique_ptr<Dialog> dlg;
    int view = 0, tick = 0, rematchIn = 0; String mod { "eq" }, shownOrder, shownTarget, copied; bool power = true, dropping = false;   // view: 0 Assistant, 1 Modules, 2 Repair

    // header and chain
    juce::OwnedArray<Btn> hdr; Btn *bPreset = nullptr, *bA = nullptr, *bB = nullptr, *bCopy = nullptr, *bRef = nullptr, *bUndo = nullptr, *bRedo = nullptr, *vBtn[3] {};
    struct Card; juce::OwnedArray<Card> cards;
    // pages
    juce::Component pA, pR, pM; juce::OwnedArray<Btn> ba, br, bm; Btn *tab[3] {}, *bLearn = nullptr, *bSecs = nullptr, *bUp = nullptr, *bDn = nullptr, *bListen = nullptr, *bScan = nullptr, *bModPre = nullptr, *bDelta = nullptr;
    int tTab = 0, tPage = 0; Field search { "Search name, genre or tag", 40 }; struct TRow; juce::OwnedArray<TRow> rows; TargetGraph graph; struct Chips; juce::OwnedArray<Btn> chips; juce::OwnedArray<juce::Component> macros; struct Chg; juce::OwnedArray<Chg> chg;
    SpecView spec; struct Tool; juce::OwnedArray<Tool> tools; struct Find; juce::OwnedArray<Find> finds; Meters meters; Btn bLoud { "Reset loudness", "Reset the integrated loudness and the true peak reading." };
    ModDisplay disp; Led mLed; juce::OwnedArray<juce::Component> ctl; std::vector<std::pair<String, float>> groups; juce::OwnedArray<juce::ParameterAttachment> watchers; struct EqPop; std::unique_ptr<EqPop> pop;
    static inline const Rectangle<int> rTgt { 34, 110, 318, 800 }, rCen { 360, 110, 668, 800 }, rMac { 1036, 110, 352, 800 }, rRepA { 34, 110, 318, 800 }, rRepC { 360, 110, 720, 800 }, rRepS { 1088, 110, 300, 800 }, rDisp { 34, 144, 1354, 590 }, rCtl { 34, 742, 1354, 168 };

    // ------------------------------------------------------------------------------------------------ small parts that need the window
    struct Card : Widget
    {
        Content& c; int k; float dx = 0; bool drag = false; int glow = 0; Card (Content& x, int i) : c (x), k (i) { const auto& m = modInfos()[(size_t) i]; setTooltip (String (m.name) + ": " + m.desc + ". Click to open. Drag to change the order" + (String (m.id) == "max" ? " (the Maximizer always stays last)" : "") + ". The light turns it on or off."); }
        String id() const { return modInfos()[(size_t) k].id; }
        float activity() const
        {
            auto v = [this] (const char* i) { return c.proc.v (i); }; if (v ((id() + "_on").toRawUTF8()) < 0.5f) return 0; const String i = id(); auto sum = [&] (std::initializer_list<const char*> l) { float s = 0; for (auto* p : l) s += std::abs (v (p)); return s; };
            if (i == "reb") return std::min (1.0f, sum ({ "reb_v", "reb_d", "reb_b", "reb_o" }) / 12 + sum ({ "reb_pv", "reb_pd", "reb_pb", "reb_po" }) / 400); if (i == "eq") { float s = 0; for (int b = 1; b <= 8; ++b) if (c.proc.v ("eq" + String (b) + "_on") > 0.5f) s += std::abs (c.proc.v ("eq" + String (b) + "_g")); return std::min (1.0f, s / 12); }
            if (i == "res") return v ("res_depth") / 100; if (i == "low") return std::min (1.0f, v ("low_punch") / 100 + std::abs (v ("low_bal")) / 6 + std::abs (v ("low_sub")) / 6 + 0.2f); if (i == "mb") return std::min (1.0f, (v ("mb2_ra") - 1) / 3 * juce::jlimit (0.0f, 1.0f, -v ("mb2_th") / 30));
            if (i == "tr") return (v ("tr_punch") + v ("tr_sus")) / 200; if (i == "warm") return std::min (1.0f, v ("warm_drive") / 100 * v ("warm_wet") / 100 * 1.5f); if (i == "width") { float s = 0; for (int b = 1; b <= 4; ++b) s += std::abs (c.proc.v ("width_w" + String (b)) - 100); return std::min (1.0f, s / 120); } return juce::jlimit (0.0f, 1.0f, v ("max_gain") / 12);
        }
        void paint (Graphics& g) override
        {
            const auto& l = look(); const auto r = getLocalBounds().toFloat(); const bool on = c.proc.v (id() + "_on") > 0.5f, sel = c.view == 1 && c.mod == id(); box (g, r, 7, sel ? l.selbg : l.panel, sel || over() ? l.selbd : l.line); drawLed (g, { 7, 13.5f, 13, 13 }, on);
            const auto f = fnt (14.0f); text (g, f, on ? l.text : l.dim, modInfos()[(size_t) k].name, 26, 0, 72, r.getHeight()); if (! on) g.fillRect (26.0f, r.getCentreY() + 1, std::min (72.0f, widthOf (f, modInfos()[(size_t) k].name)), 1.0f);
            const float a = activity(); for (int i = 0; i < 5; ++i) { const float h = 4 + 2.6f * (float) i; g.setColour (a > ((float) i + 0.5f) / 5.5f ? Colour (modInfos()[(size_t) k].col) : juce::Colours::white.withAlpha (0.08f)); g.fillRect (99.0f + (float) i * 4.4f, 27 - h, 3.2f, h); }
            const float gr = ! on ? 0 : id() == "max" ? c.disp.grNow : id() == "low" ? c.proc.lowGr.load() : id() == "mb" ? std::max ({ c.proc.mbGr[0].load(), c.proc.mbGr[1].load(), c.proc.mbGr[2].load(), c.proc.mbGr[3].load() }) : 0; if (gr > 0.3f) { g.setColour (l.a2); g.fillRect (99.0f, 30.0f, 21 * std::min (1.0f, gr / 12), 2.0f); }
            if (glow > 0) { g.setColour (l.a4.withAlpha ((float) glow / 36.0f)); g.drawRoundedRectangle (r.reduced (1), 7, 2.5f); }
        }
        void mouseDrag (const juce::MouseEvent& e) override { if (id() == "max") return; const int d = e.getDistanceFromDragStartX(); if (! drag && std::abs (d) < 8) return; if (! drag) { drag = true; dx = (float) e.getMouseDownX(); toFront (false); setAlpha (0.85f); } setTopLeftPosition (juce::jlimit (240, 1357, (int) (e.getEventRelativeTo (&c).position.x - dx)), 54); }
        void mouseUp (const juce::MouseEvent& e) override
        {
            if (drag) { drag = false; setAlpha (1); c.dropCard (id(), getBounds().getCentreX()); return; } if (! getLocalBounds().contains (e.getPosition())) return;
            if (e.x < 24) { c.proc.push (String (modInfos()[(size_t) k].name) + " on/off"); c.flip (id() + "_on"); repaint(); } else { c.mod = id(); c.setView (1); }
        }
    };
    struct TRow : Widget
    {
        Content& c; juce::var u; int genre = -1; nl::as::Target t; bool fav = false, sel = false; String id, name, note; explicit TRow (Content& x) : c (x) {}
        void paint (Graphics& g) override
        {
            const auto& l = look(); const auto r = getLocalBounds().toFloat(); if (sel) box (g, r, 6, l.selbg, l.selbd); else if (over()) { g.setColour (l.panel2); g.fillRoundedRectangle (r, 6); } drawIcon (g, iStar, { 7, 11, 16, 16 }, fav ? l.a4 : l.dim);
            text (g, med (16.0f), l.text, name, 29, 3, 190, 18); text (g, fnt (12.5f), l.a5, note, 29, 20, 190, 14); juce::Path p; for (int i = 0; i < nl::as::NB; ++i) { const float x = r.getRight() - 72 + (float) i / (nl::as::NB - 1) * 64, y = juce::jlimit (6.0f, 32.0f, 19 - t.bands[i] * 0.55f); i ? p.lineTo (x, y) : p.startNewSubPath (x, y); } g.setColour (l.a3); g.strokePath (p, juce::PathStrokeType (1.3f));
        }
        void mouseUp (const juce::MouseEvent& e) override { if (! getLocalBounds().contains (e.getPosition())) return; if (e.x < 26) { c.lib.load(); if (fav) c.lib.stars.removeString (id); else c.lib.stars.addIfNotAlreadyThere (id); c.lib.saveTargets(); c.fillTargets(); } else c.pickTarget (genre, u); }
        void mouseDoubleClick (const juce::MouseEvent& e) override { if (genre < 0 && e.x >= 26) c.editTarget(); }
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override { if (w.deltaY != 0) { c.tPage += w.deltaY > 0 ? -1 : 1; c.fillTargets(); } }
    };
    struct Macro : Widget
    {
        Content& c; Bar bar; int kind; juce::OwnedArray<Btn> b; // kind 0 plain, 1 loudness, 2 dynamics, 3 width
        Macro (Content& x, const String& id, const String& name, int k) : c (x), bar (x.proc, id, name), kind (k)
        {
            setTooltip (bar.d.tip); addAndMakeVisible (bar); bar.moved = [this] { repaint (0, 0, getWidth(), 24); if (kind == 1) c.meters.repaint(); }; if (k != 1) return;
            static const std::pair<const char*, float> q[4] = { { "Stream -14", -14.0f }, { "Radio -10", -10.0f }, { "Club -8", -8.0f }, { "Hard dance -6", -6.0f } }; for (auto& i : q) { const float v = i.second; auto* n = b.add (new Btn (i.first, "Set the loudness to " + whole (v) + " LUFS.", [this, v] { c.proc.push ("Loudness"); bar.setTo (v); })); n->px = 13; }
            auto* n = b.add (new Btn ("Lock", "Keep this loudness when you pick another target.", [this] { c.proc.apvts.state.setProperty ("lockLoud", ! c.locked(), nullptr); })); n->px = 13; n->state = [this] { return c.locked(); }; n->poll(); for (auto* i : b) addAndMakeVisible (i);
        }
        void resized() override { bar.setBounds (12, 27, getWidth() - 24, 22); int x = 12; for (auto* i : b) { const int w = (int) Btn::need (i->label, 13) - 1; i->setBounds (x, 53, w, 22); x += w + 4; } }
        void paint (Graphics& g) override
        {
            const auto& l = look(); g.setColour (l.line); g.fillRect (0, 0, getWidth(), 1); text (g, med (16.0f), l.text, bar.name, 12, 5, 170, 20); text (g, mono (14.0f), l.a4, bar.shown(), (float) getWidth() - 172, 5, 160, 20, J::centredRight); if (kind < 2) return;
            const auto t = c.graph.t.lufs < 0 ? c.graph.t : c.proc.target(); const bool dyn = kind == 2; const float i = c.proc.lufsI.load(), tp = nl::g2db (c.proc.truePk.load()), now = dyn ? (i > -69 ? tp - i : -1) : c.ear.side, want = dyn ? t.plr : (t.side[1] + t.side[2] + t.side[3]) / 3; const Rectangle<float> r (36, 51, 230, 8);
            text (g, fnt (12.5f), l.dim, dyn ? "PLR" : "Side", 12, 47, 24, 15); box (g, r, 4, l.disp, l.line); auto sc = [dyn, r] (float v) { return r.getX() + juce::jlimit (0.0f, 1.0f, dyn ? (v - 4) / 14 : v / 0.8f) * r.getWidth(); }; g.setColour (l.a4); g.fillRect (sc (want) - 1, r.getY() - 2, 2.0f, 12.0f); if (now >= 0) { g.setColour (l.a1); g.fillRect (sc (now) - 1.5f, r.getY() - 1, 3.0f, 10.0f); }
            text (g, mono (11.5f), l.dim, (now >= 0 ? String (now, dyn ? 1 : 2) : String ("-")) + " / " + String (want, dyn ? 1 : 2), 268, 47, 72, 15, J::centredRight, false);
        }
    };
    struct Chg : Widget { Content& c; int k; explicit Chg (Content& x, int i) : c (x), k (i) { setTooltip (i < 0 ? String ("Open the Repair page.") : "Open " + String (modInfos()[(size_t) i].name) + " to fine tune it."); }
        void paint (Graphics& g) override { const auto& l = look(); const auto r = getLocalBounds().toFloat(); const bool on = k < 0 || c.proc.v (String (modInfos()[(size_t) k].id) + "_on") > 0.5f; g.setColour (over() ? l.selbg : l.panel2); g.fillRoundedRectangle (r, 5); const String n = k < 0 ? "Repair" : modInfos()[(size_t) k].name; const float a = on ? 1.0f : 0.5f, w = widthOf (med (14.0f), n); text (g, med (14.0f), l.title.withMultipliedAlpha (a), n, 6, 0, w + 6, r.getHeight()); text (g, fnt (14.0f), l.a4.withMultipliedAlpha (a), c.changeText (k), 12 + w, 0, r.getWidth() - w - 18, r.getHeight()); }
        void mouseUp (const juce::MouseEvent& e) override { if (! getLocalBounds().contains (e.getPosition())) return; if (k < 0) c.setView (2); else { c.mod = modInfos()[(size_t) k].id; c.setView (1); } } };
    struct Tool : Widget
    {
        Content& c; int k; Led led; juce::OwnedArray<juce::Component> parts; int w = 0;
        Tool (Content& x, int i) : c (x), k (i)
        {
            setTooltip (repTip[i]); const String b = String ("rep_") + repKey[i] + "_"; led.setTooltip (repTip[i]); led.state = [this] { return on(); }; led.click = [this] { c.flipTool (k); repaint(); }; led.setBounds (6, 4, 20, 20); addAndMakeVisible (led); int xx = 8;
            auto kn = [&] (const char* id, const char* n) { auto* q = new Knob (c.proc, b + id, n, true); parts.add (q); q->setBounds (xx, 28, Knob::SW, Knob::SH); if (q->d.unit == "dB") q->show = [] (float v) { return whole (v) + " dB"; }; addAndMakeVisible (q); xx += Knob::SW + 10; return q; };
            auto two = [&] (const char* id, const char* a, float va, const char* ta, const char* d, float vd, const char* td) { const float vs[2] = { va, vd }; const char* t[2] = { a, d }; const char* tt[2] = { ta, td }; for (int j = 0; j < 2; ++j) { const float v = vs[j]; const String pid = b + id; auto* q = new Btn (t[j], tt[j], [this, pid, v] { c.proc.push (repName[k]); c.setNow (pid, v); }); q->px = 13; q->state = [this, pid, v] { return std::abs (c.proc.v (pid) - v) < (v > 10 ? 1.0f : 0.1f); }; q->poll(); parts.add (q); q->setBounds (xx, 30 + j * 30, 52, 26); addAndMakeVisible (q); } xx += 60; };
            const String t = repKey[i]; if (t == "dn") { kn ("amt", "Reduce"); kn ("sens", "Sense"); } else if (t == "hum") { kn ("harm", "Harm."); kn ("depth", "Depth"); kn ("f0", "Hum"); two ("f0", "50 Hz", 50, "Mains hum in Europe and most other places.", "60 Hz", 60, "Mains hum in North America."); } else if (t == "clk") { kn ("sens", "Sense"); two ("mode", "Click", 0, "Single clicks and pops.", "Crackle", 1, "Many small crackles, like old vinyl."); }
            else if (t == "az") kn ("lag", "Shift"); else if (t == "tone") { kn ("depth", "Depth"); for (int j = 1; j <= 4; ++j) kn (("f" + String (j)).toRawUTF8(), ("Whine " + String (j)).toRawUTF8()); } else if (t == "ess") { kn ("amt", "Amount"); kn ("freq", "From"); } else if (t == "verb") { kn ("amt", "Amount"); kn ("rt", "Room"); } else if (t == "plos") kn ("amt", "Amount");
            w = std::max (xx - 2, 40 + (int) widthOf (med (16.0f), repName[i]));
        }
        bool on() const { return c.proc.v ("rep_on") > 0.5f && c.proc.v (String ("rep_") + repKey[k] + "_on") > 0.5f; } bool was = false;
        void poll() { led.poll(); const bool o = on(); if (o != was || parts.isEmpty()) { was = o; for (auto* p : parts) p->setAlpha (o ? 1.0f : 0.55f); repaint(); } for (auto* p : parts) if (auto* q = dynamic_cast<Btn*> (p)) q->poll(); }
        void paint (Graphics& g) override { const auto& l = look(); box (g, getLocalBounds().toFloat(), 8, l.panel2, was ? l.selbd.withAlpha (0.6f) : l.line); text (g, med (16.0f), was ? l.title : l.title.withMultipliedAlpha (0.6f), repName[k], 29, 3, 120, 22); if (String (repKey[k]) == "clip") text (g, fnt (12.5f), l.dim, "no settings", 8, 40, (float) getWidth() - 16, 16, J::centred); }
    };
    struct Find : Widget { Content& c; nl::as::Finding f; Btn b; int k = 0; Find (Content& x, const nl::as::Finding& fi) : c (x), f (fi) { for (int i = 0; i < 9; ++i) if (f.key == repKey[i]) k = i; b.px = 13; b.click = [this] { c.flipTool (k); }; addAndMakeVisible (b); setTooltip (String (f.automatic ? "Learn switches this on by itself when it is found." : "Learn never switches this on by itself.") + " Click On or Off to change it."); poll(); }
        void poll() { const bool o = c.proc.v ("rep_on") > 0.5f && c.proc.v (String ("rep_") + repKey[k] + "_on") > 0.5f; b.set (o ? "On" : "Off", o); } void resized() override { b.setBounds (getWidth() - 46, 6, 36, 24); }
        void paint (Graphics& g) override { const auto& l = look(); g.setColour (l.line); g.fillRect (0, 0, getWidth(), 1); g.setColour (f.need ? l.a2 : f.automatic ? l.a1 : l.a4); g.fillEllipse (10, 10, 12, 12); text (g, med (15.0f), l.text, String (f.title), 30, 5, 230, 18); Dialog::attr (String (f.text), 13.0f, l.dim).draw (g, { 30, 24, (float) getWidth() - 84, (float) getHeight() - 26 }); } };

    bool locked() const { return (bool) proc.apvts.state.getProperty ("lockLoud", false); }
    float pv (const String& id) const { return proc.v (id); }
    void setNow (const String& id, float v) { if (auto* p = proc.apvts.getParameter (id)) { p->beginChangeGesture(); p->setValueNotifyingHost (p->convertTo0to1 (v)); p->endChangeGesture(); } }
    void flip (const String& id) { setNow (id, pv (id) > 0.5f ? 0.0f : 1.0f); }
    void flipTool (int k) // the Repair stage itself is on as long as one tool is on
    {
        proc.push ("Repair tool"); const String id = String ("rep_") + repKey[k] + "_on"; const bool to = ! (pv ("rep_on") > 0.5f && pv (id) > 0.5f); if (pv ("rep_on") < 0.5f) for (auto* o : repKey) if (pv (String ("rep_") + o + "_on") > 0.5f) setNow (String ("rep_") + o + "_on", 0); setNow (id, to ? 1.0f : 0.0f); bool any = false; for (auto* o : repKey) any = any || pv (String ("rep_") + o + "_on") > 0.5f; setNow ("rep_on", any ? 1.0f : 0.0f); pollRepair();
    }

    // ------------------------------------------------------------------------------------------------ building the window
    Content (NineLivesProcessor& p, NineLivesEditor& e) : proc (p), ed (e), ear (p), tips (&e), graph (p, ear), spec (p, ear), meters (p), disp (p, ear)
    {
        lib.load(); tips.on = lib.setting ("tips", true); power = lib.setting ("power", true); setSize (designW, designH); setOpaque (true);
        woodL = juce::ImageCache::getFromMemory (BinaryData::woodleft_jpg, BinaryData::woodleft_jpgSize); woodR = juce::ImageCache::getFromMemory (BinaryData::woodright_jpg, BinaryData::woodright_jpgSize); if (auto x = juce::parseXML (String::fromUTF8 (BinaryData::cathead_svg, BinaryData::cathead_svgSize))) head = juce::Drawable::createFromSVG (*x);
        // header
        auto h = [this] (int x, int w, const String& t, int icon, const String& tip, std::function<void()> f) { auto* b = hdr.add (new Btn (t, tip, std::move (f))); b->icon = icon; b->setBounds (x, 9, w, 28); addAndMakeVisible (b); return b; };
        h (260, 36, {}, iLeft, "Previous preset.", [this] { stepPreset (-1); }); bPreset = h (304, 190, proc.presetName(), iMenu, "Preset browser: factory presets and your own. Here you can also rename, delete, import and export.", [this] { browser(); }); bPreset->left = true; h (502, 36, {}, iRight, "Next preset.", [this] { stepPreset (1); }); h (546, 47, "Save", iNone, "Save every module, the order of the chain and the assistant settings as a preset. Asks before overwriting.", [this] { savePreset(); });
        bA = h (614, 29, "A", iNone, "Compare slot A. Your changes go to the active slot.", [this] { proc.setSlot (0); refresh(); }); bB = h (650, 29, "B", iNone, "Compare slot B. Switch between A and B to compare two versions.", [this] { proc.setSlot (1); refresh(); }); bCopy = h (687, 50, "AB", iArrow, "Copy the active slot into the other slot.", [this] { proc.slot[1 - proc.slotNow] = proc.snap(); say (String ("Copied slot ") + (proc.slotNow ? "B into A." : "A into B.")); });
        bUndo = h (758, 35, {}, iUndo, "Undo your last move.", [this] { proc.undo(); refresh(); }); bRedo = h (801, 35, {}, iRedo, "Redo.", [this] { proc.redo(); refresh(); }); h (843, 59, "History", iNone, "History of your moves. Click any step to go back to it.", [this] { history(); });
        for (int i = 0; i < 2; ++i) { auto* t = new Toggle (proc, i ? "io_byp" : "io_gm", i ? "Bypass" : "Gain Match"); t->click = [t] { t->att->setValueAsCompleteGesture (t->on ? 0.0f : 1.0f); }; hdr.add (t); t->setBounds (i ? 1278 : 1191, 9, i ? 59 : 79, 28); addAndMakeVisible (t); }
        bRef = h (1345, 67, "Hear Ref", iNone, "Listen to the reference track you imported for this target, at the loudness of your master. Works for tracks imported since the plugin was opened. The export is not affected.", [this] { hearRef(); }); h (1433, 28, "?", iNone, "Quick guide.", [this] { guide(); }); h (1469, 35, {}, iGear, "Settings: info bubbles, colour look, power saving.", [this] { settings(); }); h (1512, 52, "About", iNone, "About and support.", [this] { about(); });
        static const char* vn[3] = { "Repair", "Assistant", "Modules" }; static const char* vt[3] = { "Repair page: noise, hum, clicks, clipping and harsh S sounds, cleaned before mastering.", "Assistant page: targets, loudness and big macro controls.", "Modules page: every module in detail." }; static const int vx[3] = { 37, 93, 164 }, vw[3] = { 56, 71, 65 }, vv[3] = { 2, 0, 1 };
        for (int i = 0; i < 3; ++i) { const int v = vv[i]; auto* b = hdr.add (new Btn (vn[i], vt[i], [this, v] { setView (v); })); b->flat = true; b->px = 16; b->setBounds (vx[i], 57, vw[i], 34); addAndMakeVisible (b); vBtn[v] = b; }
        for (int i = 0; i < (int) modInfos().size(); ++i) addAndMakeVisible (cards.add (new Card (*this, i))); placeCards();
        for (auto* c : { &pA, &pR, &pM }) { c->setBounds (getLocalBounds()); c->setInterceptsMouseClicks (false, true); addChildComponent (c); }
        meters.setBounds (1405, 130, 164, 434); addAndMakeVisible (meters); bLoud.px = 13; bLoud.setBounds (1405, 690, 161, 24); bLoud.click = [this] { proc.resetLoudness = true; }; addAndMakeVisible (bLoud);
        buildAssistant(); buildRepair(); buildModules(); setView ((int) proc.apvts.state.getProperty ("page", 0)); refresh(); startTimerHz (30);
    }
    ~Content() override { stopTimer(); proc.watch = -2; proc.deltaOf = -1; dlg.reset(); pop.reset(); pool.removeAllJobs (true, 20000); }
    Btn* mk (juce::OwnedArray<Btn>& own, juce::Component& in, Rectangle<int> r, const String& t, const String& tip, std::function<void()> f, float px = 13.0f) { auto* b = own.add (new Btn (t, tip, std::move (f))); b->px = px; b->setBounds (r); in.addAndMakeVisible (b); return b; }
    void say (const String& m) { proc.say (m); msgWas = "\n"; }

    void placeCards()
    {
        const auto o = juce::StringArray::fromTokens (proc.moduleOrder(), ",", ""); for (auto* c : cards) { const int i = o.indexOf (c->id()); if (! c->drag) c->setBounds (244 + (int) std::lround ((float) i * 139.15f), 54, 127, 40); }
    }
    void dropCard (const String& id, int cx)
    {
        auto o = juce::StringArray::fromTokens (proc.moduleOrder(), ",", ""); const auto was = o; const int to = juce::jlimit (0, 7, (int) std::floor ((float) (cx - 244 + 6) / 139.15f)); o.removeString (id); o.insert (to, id); if (o != was) { proc.push ("Order of the modules"); proc.setModuleOrder (o.joinIntoString (",")); } shownOrder = {}; placeCards(); refresh();
    }

    // ---- Assistant page
    void buildAssistant()
    {
        static const char* tn[3] = { "Genres", "My targets", "" }; static const char* tt[3] = { "Genre targets: starting points made from formulas (rule of thumb), not measured from songs.", "Your own targets, made from tracks you import.", "Only your starred targets." };
        for (int i = 0; i < 3; ++i) { tab[i] = mk (ba, pA, { 43 + i * 102, 141, 97, 26 }, tn[i], tt[i], [this, i] { tTab = i; tPage = 0; fillTargets(); }, 15); if (i == 2) tab[i]->icon = iStar; }
        search.setBounds (43, 173, 300, 27); search.setTooltip ("Search targets by name, genre or tag."); search.onTextChange = [this] { tPage = 0; fillTargets(); }; search.onReturnKey = search.onEscapeKey = [this] { search.giveAwayKeyboardFocus(); }; pA.addAndMakeVisible (search);
        for (int i = 0; i < 12; ++i) { auto* r = rows.add (new TRow (*this)); r->setBounds (41, 206 + i * 38, 300, 38); pA.addChildComponent (r); }
        bUp = mk (ba, pA, { 144, 817, 29, 24 }, {}, "Page up.", [this] { --tPage; fillTargets(); }); bUp->icon = iUp; bDn = mk (ba, pA, { 213, 817, 29, 24 }, {}, "Page down.", [this] { ++tPage; fillTargets(); }); bDn->icon = iDown;
        mk (ba, pA, { 43, 849, 90, 24 }, "+ Import tracks", "Import one or more of your favourite tracks (wav, aiff, flac, ogg, mp3). Each becomes a target, or average several into one. You can also drop files on the window. They stay on your computer.", [this] { importTracks(); })->go = true;
        mk (ba, pA, { 137, 849, 76, 24 }, "From my mix", "Make a target from what you played through the plugin just now (handy to keep an album consistent).", [this] { targetFromMix(); }); mk (ba, pA, { 217, 849, 33, 24 }, "Edit", "Rename, set genre and tags of the selected target.", [this] { editTarget(); }); mk (ba, pA, { 254, 849, 44, 24 }, "Delete", "Delete the selected target (your own only).", [this] { deleteTarget(); });
        mk (ba, pA, { 302, 849, 45, 24 }, "Export", "Save all your targets to a file.", [this] { saveJson ("ninelives-targets.json", Library::obj ({ { "format", "ninelives-targets" }, { "version", 1 }, { "targets", lib.targets } })); }); mk (ba, pA, { 43, 877, 67, 24 }, "Import list", "Load a target list file (checked before loading).", [this] { importList(); });
        graph.setBounds (361, 141, 666, 352); pA.addAndMakeVisible (graph);
        bLearn = mk (ba, pA, { 371, 526, 133, 36 }, "Learn my track", "Play the loudest part of your track through the plugin, then press this. It listens to what came through, compares it with the target and sets every included module for you. You can undo it.", [this] { ear.reset(); proc.learnStart (true); msgWas = "\n"; }, 18); bLearn->go = true;
        bSecs = mk (ba, pA, { 512, 541, 54, 24 }, "15 s", "How much of the loudest part the assistant listens to.", [this] { juce::PopupMenu m; for (int s : { 5, 10, 15, 30 }) m.addItem (s, String (s) + " s", true, proc.learnSeconds() == s); menu (m, *bSecs, [this] (int r) { if (r > 0) proc.apvts.state.setProperty ("learnSecs", r, nullptr); }); }); bSecs->icon = iMenu; bSecs->left = true;
        mk (ba, pA, { 939, 530, 78, 28 }, "Undo learn", "Undo the last Learn.", [this] { if (proc.learnCanUndo()) proc.learnUndo(); else say ("Nothing to undo yet."); refresh(); }, 15);
        static const std::tuple<const char*, const char*, int> mm[9] = { { "ma_lufs", "Loudness", 1 }, { "ma_tone", "Tone match", 0 }, { "ma_dyn", "Dynamics match", 2 }, { "ma_width", "Width match", 3 }, { "ma_clarity", "Clarity", 0 }, { "ma_warmth", "Warmth", 0 }, { "ma_low", "Low end", 0 }, { "ma_vocal", "Vocals", 0 }, { "ma_presence", "Presence", 0 } };
        static const char* st[3] = { "Cozy", "Balanced", "Bright" }; static const char* sx[3] = { "Warmer: a bit darker top, more saturation.", "Neutral: follows the target.", "More open: a bit more air and sparkle, less saturation." }; for (int i = 0; i < 3; ++i) { auto* t = new Toggle (proc, "ma_style", st[i], sx[i], i); macros.add (t); t->setBounds (1049 + i * 110, 170, 106, 26); pA.addAndMakeVisible (t); }
        int y = 202; for (auto& m : mm) { const int k = std::get<2> (m), hh = k == 1 ? 81 : k > 1 ? 71 : 55; auto* c = new Macro (*this, std::get<0> (m), std::get<1> (m), k); macros.add (c); c->setBounds (1037, y, 350, hh); pA.addAndMakeVisible (c); y += hh; }
        chg.add (new Chg (*this, -1)); for (int i = 0; i < 9; ++i) chg.add (new Chg (*this, i)); for (auto* c : chg) pA.addChildComponent (c);
    }
    String msgWas; int msgH = 24, chipsY = 0, chgY = 0;
    void layoutCentre() // the message can take more lines; what is below it moves down
    {
        const auto m = message(); juce::TextLayout tl; tl.createLayout (Dialog::attr (m, 15.0f, look().a4), 646.0f); msgH = juce::jlimit (24, 118, (int) std::ceil (tl.getHeight()) + 6); chipsY = 572 + msgH; int x = 371, y = chipsY + 24;
        if (shownChips != proc.moduleOrder()) { shownChips = proc.moduleOrder(); chips.clear(); auto ids = juce::StringArray::fromTokens (shownChips, ",", ""); ids.insert (0, "rep"); for (auto& id : ids) { const String n = id == "rep" ? String ("Repair") : String (modInfos()[(size_t) modIndex (id)].name); auto* t = new Toggle (proc, "ma_inc_" + id, n, id == "rep" ? String ("Learn first checks for noise, hum, clicks, clipping and whines, and repairs what it finds. Click to include it or to skip it.") : "The assistant may set " + n + ". Click to leave it alone or to include it again."); t->chip = true; t->px = 14; chips.add (t); pA.addAndMakeVisible (t); } }
        for (auto* b : chips) { b->off = ! b->on; const int w = (int) widthOf (fnt (14.0f), b->label) + 22; if (x + w > 1018) { x = 371; y += 29; } b->setBounds (x, y, w, 24); x += w + 6; } chgY = y + 34; const bool rep = pv ("rep_on") > 0.5f; const auto o = juce::StringArray::fromTokens (proc.moduleOrder(), ",", ""); int row = 0; chg[0]->setVisible (rep); if (rep) { chg[0]->setBounds (371, chgY + 25, 646, 21); row = 1; }
        for (int i = 0; i < 9; ++i) { const int k = o.indexOf (modInfos()[(size_t) i].id); auto* c = chg[i + 1]; const int step = std::min (24, (904 - chgY - 25) / (row + 5)), cy = chgY + 25 + (row + k / 2) * step; c->setBounds (371 + (k % 2) * 328, cy, 318, std::min (21, step - 2)); c->setVisible (true); }
    }
    String shownChips;
    String message() const { const auto m = proc.learnMessage(); return m.isEmpty() ? String ("Play your track, pick a target, then press Learn my track.") : m; }
    void fillTargets()
    {
        const String q = search.getText().trim().toLowerCase(), cur = proc.usesOwnTarget() ? proc.exportTargetId() : String ("g:") + nl::as::genres()[(size_t) pv ("ma_target")].id; struct It { int g; juce::var u; }; std::vector<It> l; auto hit = [&] (const String& s) { return q.isEmpty() || s.toLowerCase().contains (q); };
        if (tTab != 1) for (int i = 0; i < (int) nl::as::genres().size(); ++i) { const auto& g = nl::as::genres()[(size_t) i]; if (hit (String (g.name) + " formula") && (tTab == 0 || lib.stars.contains (String ("g:") + g.id))) l.push_back ({ i, {} }); }
        if (tTab != 0) for (auto& u : lib.targets) { String tags; if (auto* a = u["tags"].getArray()) for (auto& x : *a) tags << " " << x.toString(); if (hit (u["name"].toString() + " " + u["genre"].toString() + tags) && (tTab == 1 || lib.stars.contains (u["id"].toString()))) l.push_back ({ -1, u }); }
        const int pages = std::max (1, ((int) l.size() + 11) / 12); tPage = juce::jlimit (0, pages - 1, tPage); pageText = String (tPage + 1) + "/" + String (pages); bUp->setEnabled (tPage > 0); bDn->setEnabled (tPage < pages - 1); for (int i = 0; i < 3; ++i) { tab[i]->on = i == tTab; tab[i]->repaint(); }
        for (int i = 0; i < 12; ++i)
        {
            auto& r = *rows[i]; const size_t k = (size_t) (tPage * 12 + i); r.setVisible (k < l.size()); if (k >= l.size()) continue; r.genre = l[k].g; r.u = l[k].u;
            if (r.genre >= 0) { r.t = nl::as::genreTarget (r.genre); r.id = String (r.t.id); r.name = String (r.t.name); r.note = "genre" + dot() + (r.t.lufs == std::round (r.t.lufs) ? whole (r.t.lufs) : String (r.t.lufs, 1)) + " LUFS"; r.setTooltip (r.name + ": a starting point made from a formula (rule of thumb), aims for " + String (r.t.lufs, 1) + " LUFS. Your own reference tracks are more exact."); }
            else { r.id = r.u["id"].toString(); r.name = r.u["name"].toString(); String n = r.u["genre"].toString().isEmpty() ? String ("mine") : r.u["genre"].toString(); if (auto* a = r.u["tags"].getArray()) for (auto& x : *a) n << dot() << x.toString(); r.note = n + dot() + String ((double) r.u["lufs"], 1) + " LUFS"; for (int b = 0; b < nl::as::NB; ++b) r.t.bands[b] = (float) r.u["bands"][b]; const int src = r.u["src"]; r.setTooltip (r.name + (src > 1 ? " (average of " + String (src) + " tracks)" : String()) + ". Measured: " + String ((double) r.u["lufs"], 1) + " LUFS, PLR " + String ((double) r.u["plr"], 1) + " dB. Double click to edit." + (proc.findRef (r.id) != nullptr ? " You can hear it with Hear Ref." : "")); }
            r.fav = lib.stars.contains (r.id); r.sel = r.id == cur; r.repaint();
        }
        emptyNote = ! l.empty() ? String() : tTab == 1 && q.isEmpty() ? String ("No targets of your own yet. Press + Import tracks and pick a song that sounds the way you want yours to sound.") : tTab == 2 && q.isEmpty() ? String ("No stars yet. Click the star of a target to keep it here.") : String ("Nothing found."); repaint (rTgt);
    }
    String pageText, emptyNote;
    void pickTarget (int genre, const juce::var& u)
    {
        proc.push ("Target"); if (genre >= 0) { proc.setOwnTarget ({}); setNow ("ma_target", (float) genre); } else proc.setOwnTarget (juce::JSON::toString (u, true)); const auto t = proc.target(); if (! locked()) setNow ("ma_lufs", juce::jlimit (-16.0f, -4.0f, t.lufs)); if (proc.hearingRef()) proc.hearRef (proc.exportTargetId()); refresh();
    }
    String changeText (int k) const
    {
        if (k < 0) { String t; for (int j = 0; j < 9; ++j) if (pv (String ("rep_") + repKey[j] + "_on") > 0.5f) t << (t.isEmpty() ? "" : ", ") << repName[j]; return t; } const String id = modInfos()[(size_t) k].id; if (pv (id + "_on") < 0.5f) return "off"; auto pc = [this] (const char* i) { return String (juce::roundToInt (pv (i))) + "%"; }; String t;
        if (id == "reb") { static const char* ks[4] = { "v", "d", "b", "o" }; static const char* n[4] = { "vocals ", "drums ", "bass ", "other " }; for (int j = 0; j < 4; ++j) { const float g = pv (String ("reb_") + ks[j]), p = pv (String ("reb_p") + ks[j]); if (std::abs (g) >= 0.1f || p > 0.5f) t << (t.isEmpty() ? "" : ", ") << n[j] << fmtDb (g) << (p > 0.5f ? " attack " + String (juce::roundToInt (p)) + "%" : String()); } return t.isEmpty() ? "unchanged" : t; }
        if (id == "eq") { for (int i = 1; i <= 8; ++i) { const String b = "eq" + String (i) + "_"; const float g = pv (b + "g"); if (pv (b + "on") > 0.5f && std::abs (g) >= 0.3f) t << (t.isEmpty() ? "" : ", ") << fmtHz (pv (b + "f")) << " " << (g > 0 ? "+" : "") << String (g, 1); } return t.isEmpty() ? "flat" : t; }
        if (id == "res") return "depth " + pc ("res_depth") + ", aimed at " + fmtHz (pv ("res_lo")) + " to " + fmtHz (pv ("res_hi")); if (id == "low") return "mono below " + fmtHz (pv ("low_mono")) + ", punch " + pc ("low_punch"); if (id == "mb") return "ratio " + String (pv ("mb2_ra"), 1) + ":1, threshold " + String (juce::roundToInt (pv ("mb2_th"))) + " dB"; if (id == "tr") return "punch " + pc ("tr_punch") + ", sustain " + pc ("tr_sus");
        if (id == "warm") { static const char* n[3] = { "tape ", "tube ", "transistor " }; return n[juce::jlimit (0, 2, (int) pv ("warm_mode"))] + pc ("warm_drive") + ", bands " + pc ("warm_amt1") + " / " + pc ("warm_amt2") + " / " + pc ("warm_amt3") + " / " + pc ("warm_amt4"); } if (id == "width") return pc ("width_w1") + " / " + pc ("width_w2") + " / " + pc ("width_w3") + " / " + pc ("width_w4");
        return "push " + fmtDb (pv ("max_gain")) + ", clip " + pc ("max_clip") + ", ceiling " + String (pv ("max_ceil"), 1);
    }

    // ---- Repair page
    void buildRepair()
    {
        bScan = mk (br, pR, { 45, 143, 97, 28 }, "Scan my track", "Play your track through the plugin first (the whole song is best, quiet parts help it hear the noise). The scan looks for noise, hum, clicks, clipping, whines and left/right timing, and switches on the tools it needs.", [this] { proc.learnStart (true, true); msgWas = "\n"; }, 15); bScan->go = true;
        mk (br, pR, { 148, 143, 106, 28 }, "Back to original", "Turn every repair off.", [this] { proc.push ("Repair off"); for (auto* k : repKey) setNow (String ("rep_") + k + "_on", 0); setNow ("rep_on", 0); say ("Every repair is off."); pollRepair(); }, 15); bListen = mk (br, pR, { 958, 115, 112, 24 }, "Listening: repaired", "Listen to the original or the repaired track. The rest of the chain follows either way. An export always uses the repaired track.", [this] { proc.hearOriginal = ! proc.hearOriginal.load(); pollRepair(); });
        spec.setBounds (361, 145, 718, 360); pR.addAndMakeVisible (spec); int x = 369, y = 548; for (int i = 0; i < 9; ++i) { auto* t = tools.add (new Tool (*this, i)); if (x + t->w > 1072) { x = 369; y += 114; } t->setBounds (x, y, t->w, 108); pR.addAndMakeVisible (t); x += t->w + 6; }
    }
    void pollRepair()
    {
        for (auto* t : tools) t->poll(); for (auto* f : finds) f->poll(); const bool any = pv ("rep_on") > 0.5f; bListen->set (any && ! proc.hearOriginal.load() ? "Listening: repaired" : "Listening: original", any && ! proc.hearOriginal.load());
        const auto f = proc.repFindings(); String key; for (auto& i : f) key << String (i.key) << String (i.text); if (key != findKey) { findKey = key; finds.clear(); int y = 186; for (auto& i : f) { auto* q = finds.add (new Find (*this, i)); juce::TextLayout tl; tl.createLayout (Dialog::attr (String (i.text), 13.0f, look().dim), 232.0f); const int hh = 30 + std::max (16, (int) std::ceil (tl.getHeight())); q->setBounds (35, y, 316, hh); pR.addAndMakeVisible (q); y += hh; } findEnd = y; }
    }
    String findKey; int findEnd = 186;
    String toolState (int k) const
    {
        const String b = String ("rep_") + repKey[k] + "_"; auto db = [&] (const char* i) { return String (juce::roundToInt (pv (b + i))) + " dB"; };
        switch (k) { case 0: return db ("amt") + " down at most, sense " + String (juce::roundToInt (pv (b + "sens"))) + "%" + (proc.hasNoiseProfile() ? "" : ". The noise is not learned yet: press Scan my track"); case 1: return fmtHz (pv (b + "f0")) + " and " + String (juce::roundToInt (pv (b + "harm")) - 1) + " harmonics, " + db ("depth") + " deep"; case 2: return String (pv (b + "mode") > 0.5f ? "crackle" : "clicks") + ", sense " + String (juce::roundToInt (pv (b + "sens"))) + "%"; case 3: return "rebuilds flat tops";
            case 4: return "shift " + String (juce::roundToInt (pv (b + "lag"))) + " samples"; case 5: { String t; for (int i = 1; i <= 4; ++i) if (pv (b + "f" + String (i)) >= 20) t << (t.isEmpty() ? "" : ", ") << fmtHz (pv (b + "f" + String (i))); return t.isEmpty() ? "no whine set yet" : t + ", " + db ("depth") + " deep"; } case 6: return "up to " + db ("amt") + " from " + fmtHz (pv (b + "freq")); case 7: return String (juce::roundToInt (pv (b + "amt"))) + "% of a " + String (pv (b + "rt"), 1) + " s room"; default: return "up to " + db ("amt"); }
    }

    // ---- Modules page
    void buildModules()
    {
        disp.setBounds (rDisp); disp.picked = [this] { rebuild(); }; disp.popChanged = [this] { eqPopup(); }; pM.addAndMakeVisible (disp); mLed.setBounds (31, 114, 19, 19); mLed.setTooltip ("Turn this module on or off."); mLed.state = [this] { return pv (mod + "_on") > 0.5f; }; mLed.click = [this] { proc.push (String (info().name) + " on/off"); flip (mod + "_on"); }; pM.addAndMakeVisible (mLed);
        bModPre = mk (bm, pM, { 1076, 111, 180, 24 }, {}, "Presets for this module only: starting points to try, plus your own. Save current keeps your settings for this module.", [this] { modPresetMenu(); }); bModPre->icon = iMenu; bModPre->left = true;
        bDelta = mk (bm, pM, { 1264, 111, 39, 24 }, "Delta", "Delta: hold to hear only what this module changes (the difference). The export is not affected.", {}); bDelta->down = [this] { proc.deltaOf = modIndex (mod); bDelta->on = true; bDelta->repaint(); }; bDelta->up = [this] { proc.deltaOf = -1; bDelta->on = false; bDelta->repaint(); };
        mk (bm, pM, { 1311, 111, 77, 24 }, "Reset module", "Put this module back to its defaults.", [this] { proc.push (String ("Reset ") + info().name); for (auto& d : params()) if (d.mod == mod && std::abs (pv (d.id) - d.def) > 1.0e-5f) setNow (d.id, d.def); disp.eqPop = -1; eqPopup(); rebuild(); });
    }
    const ModInfo& info() const { return modInfos()[(size_t) std::max (0, modIndex (mod))]; }
    float cx = 0; static constexpr int cy = 772;
    void grp (const String& t) { groups.push_back ({ t, cx }); }
    void kn (const String& id, const String& n, int colour = -1, std::function<String (float)> show = {}, const String& tip = {}) { auto* k = new Knob (proc, id, n); if (colour >= 0) k->colour = colour; k->show = std::move (show); if (tip.isNotEmpty()) k->setTooltip (tip); k->setBounds ((int) cx, cy, Knob::W, Knob::H); ctl.add (k); pM.addAndMakeVisible (k); cx += Knob::W + 10; }
    Btn* bt (Btn* b, float px = 15.0f, int h = 26) { b->px = px; const int w = std::max (30, (int) Btn::need (b->label, px)); b->setBounds ((int) cx, cy, w, h); ctl.add (b); pM.addAndMakeVisible (b); cx += (float) w + 4; return b; }
    void gap() { cx += 4; }
    void rebuild()
    {
        watchers.clear(); ctl.clear(); groups.clear(); cx = 45; const String m = mod; disp.id = m; bModPre->set (String (info().name) + " presets", false); static const char* bn[4] = { "Low", "Low mid", "High mid", "High" }; static const char* xn[3] = { "Low / Low mid", "Low mid / High mid", "High mid / High" };
        auto choice = [this] (const String& id, std::initializer_list<const char*> tip) { int i = 0; for (auto* t : tip) { bt (new Toggle (proc, id, findPD (id)->choices[i], t, i)); ++i; } gap(); gap(); }; auto again = [this] (const String& id) { auto* a = watchers.add (new juce::ParameterAttachment (*proc.apvts.getParameter (id), [this, last = pv (id)] (float v) mutable { if (std::abs (v - last) > 0.4f) { last = v; juce::Component::SafePointer<Content> s (this); juce::MessageManager::callAsync ([s] { if (s != nullptr) s->rebuild(); }); } })); juce::ignoreUnused (a); };
        if (m == "reb") { static const char* k[4] = { "d", "b", "v", "o" }; static const char* n[4] = { "Drums", "Bass", "Vocals", "Other" }; static const int col[4] = { cYellow, cSky, cPink, cPurple }; const float bw = (ModDisplay::W - ModDisplay::pl - 80) / 4 * 1354.0f / ModDisplay::W; for (int j = 0; j < 4; ++j) { cx = 34 + (ModDisplay::pl * 1354 / ModDisplay::W) + bw * ((float) j + 0.5f) - 74; groups.push_back ({ n[j], -(cx + 71) }); kn (String ("reb_") + k[j], "Level", col[j], {}, "Turn only the " + String (n[j]).toLowerCase() + " up or down inside the finished mix."); kn (String ("reb_p") + k[j], "Attack", col[j], {}, "More attack and snap on the " + String (n[j]).toLowerCase() + " only (the sustain is tucked under the hits)."); } }
        else if (m == "eq")
        {
            const int s = disp.eqBand; const String b = "eq" + String (s + 1) + "_"; static const char* ty[3] = { " bell", " low shelf", " high shelf" }; grp ("Band"); for (int i = 0; i < 8; ++i) { auto* q = bt (new Btn (String (i + 1), "Band " + String (i + 1) + ". You can also drag its dot in the display.", [this, i] { disp.eqBand = i; juce::Component::SafePointer<Content> sp (this); juce::MessageManager::callAsync ([sp] { if (sp != nullptr) sp->rebuild(); }); })); q->on = i == s; } cx = 327;
            grp ("Band " + String (s + 1) + ty[juce::jlimit (0, 2, (int) pv (b + "type"))]); again (b + "type"); again (b + "dyn"); kn (b + "f", "Freq"); kn (b + "g", "Gain", cYellow); kn (b + "q", "Q"); gap(); grp ("Shape"); choice (b + "type", { "Bell: only the area around the frequency.", "Low shelf: everything below the frequency.", "High shelf: everything above the frequency." });
            grp ("Band options"); { auto* t = new Toggle (proc, b + "on", "Band on", "Turn this band on or off (double click its dot does the same)."); t->words ("Band on", "Band off"); bt (t); auto* d = new Toggle (proc, b + "dyn", "Dynamic: off", "Dynamic band: the boost or cut only happens when this band gets louder than the threshold (great for a harsh lead or a boomy kick)."); d->words ("Dynamic: on", "Dynamic: off"); bt (d); gap(); }
            if (pv (b + "dyn") > 0.5f) { kn (b + "dr", "Range", cPink, {}, "What the dynamic band adds or removes on top of Gain once the band gets louder than the threshold. Negative = it cuts when loud, positive = it boosts when loud. The full amount is reached 10 dB above the threshold."); kn (b + "th", "Threshold", cPink); } gap(); grp ("Clean up"); kn ("eq_hp", "Low cut", -1, [] (float v) { return v <= 16.0f ? String ("off") : fmtHz (v); });
        }
        else if (m == "res") { grp ("Calming"); kn ("res_depth", "Depth", cPink); kn ("res_sharp", "Sharpness"); kn ("res_att", "Attack"); kn ("res_rel", "Release"); gap(); grp ("Focus range (drag the edges in the display)"); kn ("res_lo", "Low edge", cMint); kn ("res_hi", "High edge", cMint); }
        else if (m == "low") { grp ("Low end"); kn ("low_mono", "Mono below", cSky, {}, "Everything below this frequency becomes mono, so kick and bass stay solid in clubs and on phones. Drag the line in the display."); kn ("low_punch", "Punch", cMint); kn ("low_bal", "Balance"); kn ("low_sub", "Sub"); }
        else if (m == "mb")
        {
            const int s = disp.mbBand; const String b = "mb" + String (s + 1) + "_"; grp ("Band"); for (int i = 0; i < 4; ++i) { auto* q = bt (new Btn (bn[i], String (bn[i]) + " band. You can also click it in the display.", [this, i] { disp.mbBand = i; juce::Component::SafePointer<Content> sp (this); juce::MessageManager::callAsync ([sp] { if (sp != nullptr) sp->rebuild(); }); })); q->on = i == s; } gap(); gap(); grp (String ("Band ") + bn[s]);
            kn (b + "th", "Threshold", cPink, {}, "Level where this band starts to be compressed. Drag the line in the display."); kn (b + "ra", "Ratio"); kn (b + "at", "Attack"); kn (b + "re", "Release"); kn (b + "g", "Gain", cYellow); gap(); grp ("Crossovers (drag the lines in the display)"); for (int i = 0; i < 3; ++i) kn ("mb_x" + String (i + 1), xn[i], cSky);
        }
        else if (m == "tr") { grp ("Shape"); kn ("tr_punch", "Punch", cMint); kn ("tr_sus", "Sustain", cMint); gap(); grp ("Mix"); kn ("tr_dry", "Dry"); kn ("tr_wet", "Wet"); }
        else if (m == "warm")
        {
            again ("warm_fo_on"); grp ("Colour"); choice ("warm_mode", { "Tape: soft and round, glues the mix.", "Tube: warm even harmonics, a little thicker.", "Transistor: firmer edge, more bite." }); grp ("Drive"); kn ("warm_drive", "Drive"); kn ("warm_tone", "Tone"); gap(); grp ("Mix"); kn ("warm_dry", "Dry"); kn ("warm_wet", "Wet"); gap(); grp ("Colour per band"); for (int i = 0; i < 4; ++i) kn ("warm_amt" + String (i + 1), bn[i]); gap();
            grp ("Focus (surgical)"); auto* f = new Toggle (proc, "warm_fo_on", "Focus: off", "Focus: colours one narrow area only (for example a dull lead around 3 kHz) and leaves everything else alone."); f->words ("Focus: on", "Focus: off"); bt (f); auto* t = bt (new Btn (findPD ("warm_fo_mode")->choices[(int) pv ("warm_fo_mode")], "Colour type of the focus band. Click to step through Tape, Tube and Transistor.")); t->setSize (74, 26); cx = (float) t->getRight() + 8; t->click = [this, t] { proc.push ("Focus colour"); const int n = ((int) pv ("warm_fo_mode") + 1) % 3; setNow ("warm_fo_mode", (float) n); t->set (findPD ("warm_fo_mode")->choices[n], false); };
            if (pv ("warm_fo_on") > 0.5f) { kn ("warm_fo_f", "Freq"); kn ("warm_fo_q", "Width", -1, [] (float v) { return "Q " + String (v, 1); }); kn ("warm_fo_drive", "Drive"); kn ("warm_fo_mix", "Amount"); }
        }
        else if (m == "width") { grp ("Width per band (drag the bars in the display)"); for (int i = 0; i < 4; ++i) kn ("width_w" + String (i + 1), bn[i]); gap(); grp ("Crossovers"); for (int i = 0; i < 3; ++i) kn ("width_x" + String (i + 1), xn[i], cSky); }
        else { grp ("Character"); choice ("max_mode", { "Clean: transparent, keeps the hits.", "Punch: slower grab, keeps more transient.", "Loud: faster, more clipping, maximum level.", "Warm: soft knee clip, rounder." }); grp ("Loudness"); kn ("max_gain", "Push"); kn ("max_clip", "Clip"); kn ("max_ceil", "Ceiling"); kn ("max_char", "Release"); }
        repaint (0, 104, 1390, 814);
    }
    struct EqPop : Widget // a small window next to an EQ dot: everything about that band in one place
    {
        Content& c; int i; juce::OwnedArray<juce::Component> own; String b; EqPop (Content& x, int band) : c (x), i (band), b ("eq" + String (band + 1) + "_")
        {
            const bool dyn = c.pv (b + "dyn") > 0.5f; setSize (400, dyn ? 236 : 200); auto put = [this] (juce::Component* p, int px, int py, int w, int h) { own.add (p); p->setBounds (px, py, w, h); addAndMakeVisible (p); }; auto later = [this] (int to) { juce::Component::SafePointer<Content> s (&c); juce::MessageManager::callAsync ([s, to] { if (s != nullptr) { s->disp.eqPop = to; s->eqPopup(); s->disp.repaint(); } }); };
            auto* cl = new Btn ({}, "Close this window.", [later] { later (-1); }); cl->icon = iClose; put (cl, 366, 8, 26, 24); static const char* ty[3] = { "Bell", "Low shelf", "High shelf" }; int px = 10; for (int k = 0; k < 3; ++k) { auto* t = new Toggle (c.proc, b + "type", ty[k], "Shape of this band: " + String (ty[k]).toLowerCase() + ".", k); t->px = 13; const int w = (int) Btn::need (ty[k], 13); put (t, px, 38, w, 24); px += w + 6; }
            px = 10; for (auto& k : std::initializer_list<std::pair<const char*, const char*>> { { "f", "Freq" }, { "g", "Gain" }, { "q", "Q" }, { "dr", "Range" }, { "th", "Threshold" } }) { if (! dyn && (String (k.first) == "dr" || String (k.first) == "th")) continue; put (new Knob (c.proc, b + k.first, k.second), px, 68, Knob::W, Knob::H); px += Knob::W + 8; }
            auto* o = new Toggle (c.proc, b + "on", "Band on", "Turn this band on or off."); o->words ("Band on", "Band off"); o->px = 13; put (o, 10, 166, 60, 24); auto* d = new Toggle (c.proc, b + "dyn", "Dynamic: off", "Dynamic band: the boost or cut only happens when this band gets louder than the threshold."); d->words ("Dynamic: on", "Dynamic: off"); d->px = 13; put (d, 76, 166, 86, 24); const int me = i; d->changed = [later, me] { later (me); };
            auto* r = new Btn ("Reset", "Put this band back to 0 dB, its default frequency, Q and shape.", [this] { c.proc.push ("Band reset"); for (auto* k : { "f", "g", "q", "type", "dyn", "dr", "th" }) c.setNow (b + k, findPD (b + k)->def); }); r->px = 13; put (r, 168, 166, 48, 24);
        }
        void paint (Graphics& g) override
        {
            const auto& l = look(); box (g, getLocalBounds().toFloat(), 10, l.panel, l.a3); text (g, med (16.0f), l.text, "Band " + String (i + 1) + dot() + fmtHz (c.pv (b + "f")) + dot() + fmtDb (c.pv (b + "g")), 12, 8, 340, 24); if (getHeight() < 220) return;
            const float lv = c.ear.quiet ? -100.0f : c.proc.eqLv[i].load(), th = c.pv (b + "th"); const Rectangle<float> r (10, 200, 230, 14); auto X = [r] (float d) { return r.getX() + juce::jlimit (0.0f, 1.0f, (d + 60) / 60) * r.getWidth(); }; box (g, r, 4, l.disp, l.line); if (lv > -60) { g.setColour (lv > th ? l.a2 : l.a5); g.fillRect (r.getX() + 1, r.getY() + 2, X (lv) - r.getX() - 1, r.getHeight() - 4); } g.setColour (l.a4); g.fillRect (X (th) - 1, r.getY() - 2, 2.0f, r.getHeight() + 4);
            text (g, fnt (13.0f), l.dim, lv > -60 ? whole (lv) + " dB now, moves " + fmtDb (c.pv (b + "dr") * c.proc.eqDyn[i].load()) : String ("play to see it work"), 248, 197, 146, 20); text (g, mono (9.5f), l.a5, "-60", 10, 216, 30, 12); text (g, mono (9.5f), l.a5, "0 dB", 210, 216, 30, 12, J::centredRight);
        }
        void mouseDown (const juce::MouseEvent&) override {}
    };
    void eqPopup()
    {
        pop.reset(); if (mod != "eq" || disp.eqPop < 0 || view != 1) return; pop = std::make_unique<EqPop> (*this, disp.eqPop); const String b = "eq" + String (disp.eqPop + 1) + "_"; const float k = 1354 / ModDisplay::W; const int dx = rDisp.getX() + (int) (ModDisplay::fx (pv (b + "f")) * k), dy = rDisp.getY() + (int) (ModDisplay::yd (pv (b + "on") > 0.5f ? pv (b + "g") : 0) * k);
        int x = dx + 18; if (x + pop->getWidth() > 1382) x = dx - 18 - pop->getWidth(); pop->setTopLeftPosition (juce::jlimit (38, 1382 - pop->getWidth(), x), juce::jlimit (148, 730 - pop->getHeight(), dy - pop->getHeight() / 2)); pM.addAndMakeVisible (*pop);
    }

    // ------------------------------------------------------------------------------------------------ drawing
    static void panel (Graphics& g, Rectangle<int> r, const String& t, const String& small = {}) { const auto& l = look(); box (g, r.toFloat(), 8, l.panel, l.line); const float x = (float) r.getX() + 11, w = widthOf (med (17.0f), t); text (g, med (17.0f), l.title, t, x, (float) r.getY() + 5, w + 6, 24); text (g, fnt (13.5f), l.a5, small, x + w + 9, (float) r.getY() + 6, (float) r.getWidth() - w - 26, 24); }
    void paint (Graphics& g) override
    {
        const auto& l = look(); g.fillAll (l.bg); g.drawImage (woodL, { 0, 0, 26, (float) designH }); g.drawImage (woodR, { (float) designW - 26, 0, 26, (float) designH }); g.setColour (juce::Colours::black.withAlpha (0.6f)); g.drawRect (0, 0, 26, designH); g.drawRect (designW - 26, 0, 26, designH);
        g.setColour (l.panel); g.fillRect (26, 0, 1548, 46); g.setColour (l.panel2); g.fillRect (26, 47, 1548, 55); g.setColour (l.line); g.fillRect (26, 46, 1548, 1); g.fillRect (26, 102, 1548, 1); for (int x : { 249, 603, 747, 1422 }) g.fillRect (x, 10, 1, 26);
        if (head != nullptr) head->drawWithin (g, { 35, 5, 36, 36 }, juce::RectanglePlacement::centred, 1.0f);
        { const auto f = ff (3, 26.0f).withExtraKerningFactor (0.02f); juce::GlyphArrangement ga; ga.addLineOfText (f, "NINE LIVES", 0, 0); juce::Path p; ga.createPath (p); p.applyTransform (juce::AffineTransform::shear (-0.32f, 0).translated (82, 33)); g.setColour (Colour (0xff2C2C62)); g.fillPath (p, juce::AffineTransform::translation (2, 2)); juce::ColourGradient gr (Colour (0xff02EBBA), 82, 0, Colour (0xffFF1383), 186, 0, false); gr.addColour (0.55, Colour (0xffA43DFF)); g.setGradientFill (gr); g.fillPath (p); }
        text (g, fnt (13.0f), l.a5, "Studio 87", 200, 17, 48, 18);
        box (g, { 36, 56, 194, 36 }, 7, l.panel2, l.line); for (int i = 0; i < 8; ++i) { g.setColour (l.dim); juce::Path p; const float x = 244 + (float) (i + 1) * 139.15f - 6.2f; p.startNewSubPath (x - 1.5f, 71); p.lineTo (x + 1.5f, 74); p.lineTo (x - 1.5f, 77); g.strokePath (p, juce::PathStrokeType (1.2f)); }
        g.setColour (l.panel); g.fillRect (1396, 103, 178, designH - 103); g.setColour (l.line); g.fillRect (1396, 103, 1, designH - 103); text (g, fnt (14.0f), l.title, "IN", 1405, 110, 40, 17); text (g, fnt (14.0f), l.title, "OUT", 1526, 110, 40, 17, J::centredRight);
        { const float lt = pv ("ma_lufs"), tp = nl::g2db (proc.truePk.load()), li = proc.lufsI.load(), sh = proc.lufsS.load(), vals[6] = { proc.lufsM.load(), sh, li, lt, tp, li > -69 ? tp - li : -200 }; static const char* n[6] = { "Momentary", "Short", "Integrated", "Target", "True peak", "PLR" }; const Colour cols[6] = { l.text, std::abs (sh - lt) < 1 ? l.a1 : l.text, l.text, l.a4, tp > pv ("max_ceil") + 0.05f ? l.a2 : l.text, l.text };
          for (int i = 0; i < 6; ++i) { const float y = 569 + 19 * (float) i; text (g, mono (13.0f), l.a5, n[i], 1405, y, 92, 18); text (g, mono (13.0f), cols[i], vals[i] > -69 ? String (vals[i], 1) : i == 5 ? String ("-") : String ("-inf"), 1490, y, 76, 18, J::centredRight); } }
        if (view == 0) paintAssistant (g); else if (view == 2) paintRepair (g); else paintModules (g);
    }
    void paintAssistant (Graphics& g)
    {
        const auto& l = look(); panel (g, rTgt, "Targets", "the sound you aim for"); text (g, mono (12.5f), l.dim, pageText, 173, 817, 40, 24, J::centred); if (emptyNote.isNotEmpty()) Dialog::attr (emptyNote, 15.0f, l.dim).draw (g, { 50, 216, 284, 120 });
        panel (g, rCen, "Target match", String (graph.t.name)); { static const std::pair<const char*, int> it[4] = { { "target zone", 0 }, { "your master", 1 }, { "your mix (before)", 2 }, { "outside the zone", 3 } }; const Colour c[4] = { l.a3, l.a1, Colour (0xff777777), l.a2 }; float x = 371; for (auto& i : it) { g.setColour (c[i.second]); g.fillRoundedRectangle (x, 502, 18, 4, 2); const float w = widthOf (fnt (14.0f), i.first); text (g, fnt (14.0f), l.dim, i.first, x + 23, 495, w + 6, 18); x += w + 40; } }
        g.setColour (l.line); g.fillRect (361, 516, 666, 1); text (g, fnt (14.0f), l.a5, "Listen time", 512, 521, 60, 18);
        { const Rectangle<float> r (574, 539, 357, 10); box (g, r, 5, l.disp, l.line); const float k = proc.learnBusy() ? barNow : juce::jlimit (0.0f, 1.0f, proc.capturedSeconds() / (float) proc.learnSeconds()); if (k > 0.01f) { g.setGradientFill (juce::ColourGradient (l.a3, r.getX(), 0, l.a1, r.getRight(), 0, false)); g.setOpacity (proc.learnBusy() ? 1.0f : 0.45f); g.fillRoundedRectangle (r.reduced (1).withWidth (std::max (6.0f, (r.getWidth() - 2) * k)), 4); g.setOpacity (1); }
          text (g, fnt (12.5f), l.dim, proc.learnBusy() ? String ("working") : proc.capturedSeconds() < 1 ? String ("nothing heard yet: press play in your DAW") : "heard " + String (juce::roundToInt (proc.capturedSeconds())) + " s of your track", 574, 550, 357, 15); }
        Dialog::attr (message(), 15.0f, l.a4).draw (g, { 371, 572, 646, (float) msgH + 6 }); text (g, fnt (14.0f), l.a5, "Modules the assistant may set (click to leave one alone)", 371, (float) chipsY + 2, 640, 18); text (g, fnt (14.0f), l.a5, "What the assistant set (click a line to open that module)", 371, (float) chgY + 2, 640, 18);
        panel (g, rMac, "Make it yours", "big moves, linked to the modules"); g.setColour (l.line); g.fillRect (1037, 141, 350, 1); text (g, med (16.0f), l.text, "Style", 1049, 146, 80, 20); text (g, fnt (14.0f), l.a5, "flavour on top of the target", 1130, 146, 245, 20, J::centredRight);
    }
    void paintRepair (Graphics& g)
    {
        const auto& l = look(); panel (g, rRepA, "Repair assistant", "finds problems for you"); if (finds.isEmpty()) Dialog::attr ("Not scanned yet. Play your track, then press Scan my track. Learn my track scans and repairs on its own too.", 15.0f, l.dim).draw (g, { 45, 188, 296, 70 }); Dialog::attr ("Every change is heard right away. Your file is never changed.", 14.0f, l.a5).draw (g, { 45, (float) (finds.isEmpty() ? 256 : findEnd + 10), 296, 40 });
        panel (g, rRepC, "Spectrogram", "top: original" + dot() + "bottom: repaired"); g.setColour (l.line); g.fillRect (361, 505, 718, 1); const auto m = proc.learnMessage(); text (g, fnt (15.0f), l.a4, m.isEmpty() ? String ("Press Scan my track, or switch tools on below.") : m, 371, 509, 698, 32); g.setColour (l.line); g.fillRect (361, 541, 718, 1);
        panel (g, rRepS, "Repair log", "what is being done"); float y = 146; bool any = false; if (pv ("rep_on") > 0.5f) for (int k = 0; k < 9; ++k) if (pv (String ("rep_") + repKey[k] + "_on") > 0.5f) { any = true; text (g, med (15.0f), l.title, repName[k], 1100, y, 270, 18); const auto a = Dialog::attr (toolState (k), 15.0f, l.a4); juce::TextLayout tl; tl.createLayout (a, 276); a.draw (g, { 1100, y + 18, 276, tl.getHeight() + 6 }); y += 26 + tl.getHeight(); } if (! any) { text (g, fnt (15.0f), l.dim, "Nothing is being repaired.", 1100, 150, 270, 20); y = 176; }
        Dialog::attr ("Repair runs first and always adds the same " + String (juce::roundToInt (nl::Repair::latency() * 1000.0 / std::max (44100.0, proc.getSampleRate()))) + " ms of delay (your DAW evens it out), so switching tools never moves the track.", 13.0f, l.dim).draw (g, { 1100, std::max (y + 10, 838.0f), 276, 64 });
    }
    void paintModules (Graphics& g)
    {
        const auto& l = look(); const float w = widthOf (med (22.0f), info().name); text (g, med (22.0f), l.title, info().name, 55, 110, w + 8, 26); text (g, fnt (14.0f), l.a5, info().desc, 64 + w, 112, 700, 22); box (g, rCtl.toFloat(), 8, l.panel, l.line); for (auto& i : groups) { if (i.second < 0) text (g, fnt (14.0f), l.a5, i.first, -i.second - 60, 750, 120, 18, J::centred); else text (g, fnt (14.0f), l.a5, i.first, i.second, 750, 330, 18); }
        if (mod == "reb") text (g, fnt (14.0f), l.dim, "Simple split for now: bass is under 150 Hz, vocals are the centre from 250 Hz to 5 kHz, drums are the top end, other is the rest. A trained stem model will replace it.", 63, 880, 1290, 20);
    }
    void paintOverChildren (Graphics& g) override
    {
        if (dropping) { g.fillAll (juce::Colours::black.withAlpha (0.5f)); text (g, med (30.0f), look().a1, "Drop your reference tracks here to make targets", 0, 400, (float) designW, 50, J::centred); }
    }
    void mouseDoubleClick (const juce::MouseEvent& e) override { if (e.x < 26 || e.x >= designW - 26) ed.setSize (defaultW, defaultH); }

    // ------------------------------------------------------------------------------------------------ dialogs
    void openDialog (std::unique_ptr<Dialog> d) { auto old = std::move (dlg); if (old != nullptr) { old->setVisible (false); trash.push_back (std::move (old)); } dlg = std::move (d); dlg->close = [this] { closeDialog(); }; dlg->setBounds (getLocalBounds()); addAndMakeVisible (*dlg); dlg->build(); juce::Component::SafePointer<Content> s (this); juce::MessageManager::callAsync ([s] { if (s != nullptr) s->trash.clear(); }); }
    std::vector<std::unique_ptr<Dialog>> trash; // a dialog is taken away after the click that closed it is over
    void closeDialog() { if (dlg == nullptr) return; dlg->setVisible (false); trash.push_back (std::move (dlg)); juce::Component::SafePointer<Content> s (this); juce::MessageManager::callAsync ([s] { if (s != nullptr) s->trash.clear(); }); }
    void ask (const String& title, const String& t, const String& ok, std::function<void()> f) { auto d = std::make_unique<Dialog> (title); d->say (t); d->button ("Cancel", [this] { closeDialog(); }); d->button (ok, [this, f] { closeDialog(); f(); }, true); openDialog (std::move (d)); }
    void menu (juce::PopupMenu& m, juce::Component& at, std::function<void (int)> f) { m.setLookAndFeel (&getLookAndFeel()); juce::Component::SafePointer<Content> s (this); m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (at).withParentComponent (this).withMinimumWidth (at.getWidth()).withStandardItemHeight (26), [s, f] (int r) { if (s != nullptr) f (r); }); }
    struct Pages { String q; int page = 0; };
    void listDialog (Dialog& d, int total, int per, int& page, std::function<void (int)> go) { const int pages = std::max (1, (total + per - 1) / per); page = juce::jlimit (0, pages - 1, page); if (pages < 2) return; auto* bar = new juce::Component(); d.row (bar, 28); d.wheel = go; const int mid = (d.W - 32) / 2; for (int k = 0; k < 2; ++k) { auto* b = new Btn ({}, k ? "Next page." : "Previous page.", [go, k] { go (k ? 1 : -1); }); b->icon = k ? iDown : iUp; b->setBounds (mid + (k ? 30 : -58), 1, 28, 24); d.owned.add (b); bar->addAndMakeVisible (b); } auto* l = new juce::Label ({}, String (page + 1) + "/" + String (pages)); l->setFont (mono (12.5f)); l->setJustificationType (J::centred); l->setColour (juce::Label::textColourId, look().dim); l->setBounds (mid - 30, 1, 60, 24); d.owned.add (l); bar->addAndMakeVisible (l); }

    // ---- presets
    struct P { String name; int f = -1, u = -1; }; std::vector<P> presetList() const { std::vector<P> l; for (int i = 0; i < (int) factoryPresets().size(); ++i) l.push_back ({ factoryPresets()[(size_t) i].name, i, -1 }); for (int i = 0; i < lib.presets.size(); ++i) l.push_back ({ lib.presets[i]["name"].toString(), -1, i }); return l; }
    void loadPreset (const P& p) { proc.push ("Preset " + p.name); if (p.f >= 0) proc.loadPresetData (Library::obj ({ { "vals", valsFromText (factoryPresets()[(size_t) p.f].vals) } })); else if (p.u < lib.presets.size()) proc.loadPresetData (lib.presets[p.u]); proc.setPresetName (p.name); disp.eqPop = -1; refresh(); if (view == 1) rebuild(); }
    void stepPreset (int d) { lib.load(); const auto l = presetList(); int i = d > 0 ? -1 : 0; for (int k = 0; k < (int) l.size(); ++k) if (l[(size_t) k].name == proc.presetName()) i = k; loadPreset (l[(size_t) ((i + d + (int) l.size()) % (int) l.size())]); }
    void browser (String q = {}, int page = 0)
    {
        lib.load(); auto d = std::make_unique<Dialog> ("Presets"); std::vector<P> l; for (auto& p : presetList()) if (q.isEmpty() || p.name.containsIgnoreCase (q)) l.push_back (p); auto* f = d->field ({}, "Search presets", q, 40); f->onReturnKey = [this, f] { browser (f->getText().trim()); }; f->setTooltip ("Type a part of a name and press Enter."); const int per = 9; page = juce::jlimit (0, std::max (0, ((int) l.size() - 1) / per), page);
        for (int i = page * per; i < std::min ((int) l.size(), (page + 1) * per); ++i) { const P p = l[(size_t) i]; auto* r = new ListRow (p.name, p.f >= 0 ? "factory" : "mine", [this, p] { closeDialog(); loadPreset (p); }); r->sel = p.name == proc.presetName(); if (p.u >= 0) { r->add ("Rename", [this, p] { renamePreset (p.name); }); r->add ("Delete", [this, p] { ask ("Delete preset", "Delete \"" + p.name + "\"? This cannot be undone.", "Delete", [this, p] { lib.load(); const int k = lib.findPreset (p.name); if (k >= 0) { lib.presets.remove (k); lib.savePresets(); } browser(); }); }); } d->row (r, 38); }
        if (l.empty()) d->say ("Nothing found."); listDialog (*d, (int) l.size(), per, page, [this, q, page] (int n) { browser (q, page + n); });
        d->button ("Import", [this] { importPresets(); }, false, "Load a Nine Lives preset file (checked before loading)."); d->button ("Export mine", [this] { closeDialog(); saveJson ("ninelives-presets.json", Library::obj ({ { "format", "ninelives-presets" }, { "version", 1 }, { "presets", lib.presets } })); }); d->button ("Close", [this] { closeDialog(); }); openDialog (std::move (d));
    }
    void renamePreset (const String& was) { auto d = std::make_unique<Dialog> ("Rename preset"); auto* f = d->field ("Name", {}, was, 60); d->button ("Cancel", [this] { browser(); }); auto ok = [this, f, was] { const String n = f->getText().trim(); lib.load(); const int i = lib.findPreset (was); if (n.isEmpty() || i < 0) return; if (n != was && taken (n)) { say ("That name is already used."); return; } lib.presets.getReference (i).getDynamicObject()->setProperty ("name", n); lib.savePresets(); if (proc.presetName() == was) proc.setPresetName (n); browser(); }; f->onReturnKey = ok; d->button ("Rename", ok, true); openDialog (std::move (d)); }
    bool taken (const String& n) const { if (lib.findPreset (n) >= 0) return true; for (auto& f : factoryPresets()) if (n == f.name) return true; return false; }
    void savePreset (const String& note = {})
    {
        lib.load(); auto d = std::make_unique<Dialog> ("Save preset"); auto* f = d->field ("Name", "Preset name", lib.findPreset (proc.presetName()) >= 0 ? proc.presetName() : String(), 60); d->say (note.isEmpty() ? String ("Saves every module, the order of the chain and the assistant settings. Repair stays with this track.") : note); d->button ("Cancel", [this] { closeDialog(); });
        auto ok = [this, f] { const String n = f->getText().trim(); if (n.isEmpty()) return; for (auto& p : factoryPresets()) if (n == p.name) { savePreset ("That is a factory name. Pick another name to save your own copy."); return; } lib.load(); if (lib.findPreset (n) < 0) { store (n); closeDialog(); return; }
            auto o = std::make_unique<Dialog> ("Overwrite?"); o->say ("A preset called \"" + n + "\" exists."); o->button ("Cancel", [this] { closeDialog(); }); o->button ("Save as new", [this, n] { int k = 2; while (taken (n + " " + String (k))) ++k; store (n + " " + String (k)); closeDialog(); }); o->button ("Overwrite", [this, n] { store (n); closeDialog(); }, true); openDialog (std::move (o)); };
        f->onReturnKey = ok; d->button ("Save", ok, true); openDialog (std::move (d));
    }
    void store (const String& n) { auto v = proc.presetData(); v.getDynamicObject()->setProperty ("name", n); const int i = lib.findPreset (n); if (i >= 0) lib.presets.set (i, v); else lib.presets.add (v); if (lib.savePresets()) { proc.setPresetName (n); say ("Saved \"" + n + "\"."); } else say ("The preset could not be saved in " + Library::folder().getFullPathName() + "."); refresh(); }
    void importPresets() { pickFile ("Nine Lives presets", "*.json", [this] (const juce::File& f) { const auto j = juce::JSON::parse (f.loadFileAsString()); const auto* a = j["presets"].getArray(); if (j["format"].toString() != "ninelives-presets" || a == nullptr) { closeDialog(); say ("That file is not a Nine Lives preset file."); return; } lib.load(); int n = 0; for (auto& p : *a) if (Library::validPreset (p) && n < 500) { auto c = Library::cleanPreset (p); String nm = c["name"].toString(); const String base = nm; int k = 2; while (taken (nm)) nm = base + " " + String (k++); c.getDynamicObject()->setProperty ("name", nm); lib.presets.add (c); ++n; } lib.savePresets(); browser(); }); }

    // ---- module presets
    void modPresetMenu()
    {
        lib.load(); juce::PopupMenu m; const auto& f = modulePresets (mod); for (int i = 0; i < (int) f.size(); ++i) m.addItem (1 + i, f[(size_t) i].name); auto mine = lib.modPresets[juce::Identifier (mod)]; auto* a = mine.getArray(); if (a != nullptr && ! a->isEmpty()) { m.addSectionHeader ("Mine"); for (int i = 0; i < a->size(); ++i) m.addItem (200 + i, (*a)[i]["name"].toString()); } m.addSeparator(); m.addItem (900, "Save current as..."); if (a != nullptr && ! a->isEmpty()) m.addItem (901, "Remove one of mine...");
        menu (m, *bModPre, [this, mine] (int r) { if (r >= 1 && r < 200) loadMod (valsFromText (modulePresets (mod)[(size_t) (r - 1)].vals)); else if (r >= 200 && r < 900) loadMod (mine[r - 200]["vals"]); else if (r == 900) saveMod(); else if (r == 901) removeMod(); });
    }
    void loadMod (const juce::var& vals) { proc.push (String (info().name) + " preset"); for (auto& d : params()) if (d.mod == mod && d.id != mod + "_on" && d.id != "max_gain") { const auto x = vals[juce::Identifier (d.id)]; const float to = x.isDouble() || x.isInt() ? juce::jlimit (d.mn, d.mx, (float) x) : d.def; if (std::abs (pv (d.id) - to) > 1.0e-5f) setNow (d.id, to); } if (vals.hasProperty ("max_gain")) setNow ("max_gain", (float) vals["max_gain"]); disp.eqPop = -1; eqPopup(); rebuild(); }
    void saveMod() { auto d = std::make_unique<Dialog> (String ("Save ") + info().name + " preset"); auto* f = d->field ("Name", "My preset", {}, 40); d->say ("It is kept for this module only."); d->button ("Cancel", [this] { closeDialog(); }); const String id = mod; auto ok = [this, f, id] { String n = f->getText().trim(); if (n.isEmpty()) n = "My preset"; auto* v = new juce::DynamicObject(); for (auto& q : params()) if (q.mod == id && q.id != id + "_on" && std::abs (pv (q.id) - q.def) > 1.0e-4f) v->setProperty (q.id, pv (q.id)); lib.load(); juce::Array<juce::var> a; if (auto* o = lib.modPresets[juce::Identifier (id)].getArray()) a = *o; for (int i = a.size(); --i >= 0;) if (a[i]["name"].toString() == n) a.remove (i); a.add (Library::obj ({ { "name", n }, { "vals", juce::var (v) } })); lib.modPresets.getDynamicObject()->setProperty (id, a); lib.savePresets(); closeDialog(); }; f->onReturnKey = ok; d->button ("Save", ok, true); openDialog (std::move (d)); }
    void removeMod() { lib.load(); auto d = std::make_unique<Dialog> ("Remove a preset"); const String id = mod; if (auto* a = lib.modPresets[juce::Identifier (id)].getArray()) for (int i = 0; i < std::min (12, a->size()); ++i) { const String n = (*a)[i]["name"].toString(); auto* r = new ListRow (n, {}, {}); r->add ("Remove", [this, id, n] { lib.load(); if (auto* q = lib.modPresets[juce::Identifier (id)].getArray()) { for (int k = q->size(); --k >= 0;) if ((*q)[k]["name"].toString() == n) q->remove (k); } lib.savePresets(); closeDialog(); }); d->row (r, 32); } d->button ("Close", [this] { closeDialog(); }); openDialog (std::move (d)); }

    // ---- history, guide, settings, about
    void history (int page = 0) { auto d = std::make_unique<Dialog> ("History"); d->say ("Click a step to go back to how it was before that move."); const int n = (int) proc.undoList.size(), per = 10; page = juce::jlimit (0, std::max (0, (n - 1) / per), page); if (n == 0) d->say ("No moves yet."); for (int i = page * per; i < std::min (n, (page + 1) * per); ++i) { const int k = n - 1 - i; d->row (new ListRow (String (k + 1) + ". " + proc.undoList[(size_t) k].label, {}, [this, k] { closeDialog(); proc.goBackTo (k); refresh(); if (view == 1) rebuild(); }), 30); } listDialog (*d, n, per, page, [this, page] (int s) { history (page + s); }); d->button ("Close", [this] { closeDialog(); }); openDialog (std::move (d)); }
    void guide() { auto d = std::make_unique<Dialog> ("Quick guide", 600); for (auto* t : { "1. Put Nine Lives last on your master bus and play your track.", "2. Pick a target on the left: a genre, or import tracks you love (+ Import tracks, or drop them on the window). Several tracks can be averaged into one target.", "3. Set the loudness you want, then press Learn my track. It listens to the loudest part you played and sets every included module.", "4. Shape it with the big sliders on the right, or open any module on the Modules page. Gain Match keeps the volume fair while you compare.", "Repair first if the track has noise, hum, clicks or clipping: the Repair page scans it and cleans it before mastering.", "Double click any knob or slider to reset it, hold Shift for fine moves, use the mouse wheel for small steps. Drag the module cards at the top to change their order. Double click a wood side to put the window back to 100%." }) d->say (t); d->button ("Got it", [this] { closeDialog(); }, true); openDialog (std::move (d)); }
    void settings()
    {
        auto d = std::make_unique<Dialog> ("Settings"); auto* t = new Btn (String ("Info bubbles: ") + (tips.on ? "on" : "off")); t->on = tips.on; t->click = [this, t] { tips.on = ! tips.on; lib.set ("tips", tips.on); t->set (String ("Info bubbles: ") + (tips.on ? "on" : "off"), tips.on); }; d->pair (t, "explain a control when the mouse rests on it");
        auto* p = new Btn (String ("Power saving: ") + (power ? "on" : "off")); p->on = power; p->click = [this, p] { power = ! power; lib.set ("power", power); p->set (String ("Power saving: ") + (power ? "on" : "off"), power); }; d->pair (p, "pause meters and displays while the window is hidden");
        static const std::pair<const char*, const char*> lk[3] = { { "B", "Purple Soda Pop" }, { "A", "Neon Navy" }, { "C", "PurrOne" } }; const String now = lib.text ("look", "B"); d->say ("Colour look (Purple Soda Pop is the default):"); auto* row = new juce::Component(); d->row (row, 34); for (int i = 0; i < 3; ++i) { const String id = lk[i].first; auto* b = new Btn (lk[i].second, {}, [this, id] { lib.set ("look", id); applyLook(); settings(); }); b->on = id == now; b->setBounds (i * 164, 0, 158, 28); d->owned.add (b); row->addAndMakeVisible (b); }
        d->button ("Close", [this] { closeDialog(); }, true); openDialog (std::move (d));
    }
    void applyLook() { look() = makeLook (lib.text ("look", "B").toRawUTF8()[0]); if (auto* n = dynamic_cast<NLLook*> (&getLookAndFeel())) n->refresh(); search.applyColours(); search.setTextToShowWhenEmpty ("Search name, genre or tag", look().dim); sendLookAndFeelChange(); std::function<void (juce::Component&)> all = [&] (juce::Component& c) { c.repaint(); for (auto* k : c.getChildren()) all (*k); }; all (*this); }
    void about()
    {
        auto d = std::make_unique<Dialog> ("Nine Lives", 600); d->say (String ("Repair and mastering suite with a listening assistant. Studio 87. Version ") + JucePlugin_VersionString + "."); d->say ("Free and open source, licence AGPL-3.0-or-later. It collects nothing and never goes online by itself."); d->say ("Your presets, targets and settings are in " + Library::folder().getFullPathName() + ". The uninstaller asks before deleting them."); d->say ("Fonts: Barlow Condensed, JetBrains Mono and Anton (SIL Open Font License).");
        d->button ("Studio 87 Gear Updater", [] { web ("https://github.com/SpeakingColors/gearupdater"); }, false, "Opens the page of the updater that installs and updates every Studio 87 plugin."); d->button ("Open on GitHub", [] { web ("https://github.com/SpeakingColors/NineLives"); }, false, "Opens the home page of this plugin in your browser."); d->button ("Ko-fi", [] { web ("https://ko-fi.com/studio87"); }, true, "Opens the Studio 87 tip jar in your browser."); d->button ("Close", [this] { closeDialog(); }); openDialog (std::move (d));
    }

    // ---- files
    static void web (const char* u) { if (! testing) juce::URL (u).launchInDefaultBrowser(); }
    void pickFile (const String& title, const String& pattern, std::function<void (const juce::File&)> f) { if (testing) return; chooser = std::make_unique<juce::FileChooser> (title, juce::File::getSpecialLocation (juce::File::userHomeDirectory), pattern); juce::Component::SafePointer<Content> s (this); chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [s, f] (const juce::FileChooser& c) { if (s != nullptr && c.getResult().existsAsFile() && c.getResult().getSize() < 20 * 1024 * 1024) f (c.getResult()); }); }
    void saveJson (const String& name, const juce::var& v) { if (testing) return; chooser = std::make_unique<juce::FileChooser> ("Save", juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile (name), "*.json"); juce::Component::SafePointer<Content> s (this); chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting, [s, v] (const juce::FileChooser& c) { if (s == nullptr || c.getResult() == juce::File()) return; const auto f = c.getResult().withFileExtension ("json"); s->say (f.replaceWithText (juce::JSON::toString (v)) ? "Saved " + f.getFileName() + "." : "Could not write " + f.getFullPathName() + "."); }); }
    void importList() { pickFile ("Nine Lives target list", "*.json", [this] (const juce::File& f) { const auto j = juce::JSON::parse (f.loadFileAsString()); const auto* a = j["targets"].getArray(); if (j["format"].toString() != "ninelives-targets" || a == nullptr) { say ("That file is not a Nine Lives target list."); return; } lib.load(); int n = 0; for (auto& t : *a) if (Library::validTarget (t) && n < 1000) { auto c = Library::cleanTarget (t); if (lib.findTarget (c["id"].toString()) >= 0) c.getDynamicObject()->setProperty ("id", Library::newId()); lib.targets.add (c); ++n; } lib.saveTargets(); tTab = 1; tPage = 0; fillTargets(); say ("Imported " + String (n) + " target" + (n == 1 ? "" : "s") + (n < a->size() ? ", skipped " + String (a->size() - n) + " broken." : ".")); }); }
    static bool isAudio (const String& f) { return f.endsWithIgnoreCase (".wav") || f.endsWithIgnoreCase (".aif") || f.endsWithIgnoreCase (".aiff") || f.endsWithIgnoreCase (".flac") || f.endsWithIgnoreCase (".ogg") || f.endsWithIgnoreCase (".mp3"); }
    bool isInterestedInFileDrag (const juce::StringArray& f) override { for (auto& i : f) if (isAudio (i)) return true; return false; }
    void fileDragEnter (const juce::StringArray&, int, int) override { dropping = true; repaint(); } void fileDragExit (const juce::StringArray&) override { dropping = false; repaint(); }
    void filesDropped (const juce::StringArray& f, int, int) override { dropping = false; repaint(); juce::Array<juce::File> l; for (auto& i : f) if (isAudio (i)) l.add (juce::File (i)); setView (0); tracks (l); }
    void importTracks() { if (testing) return; chooser = std::make_unique<juce::FileChooser> ("Pick one or more tracks", juce::File::getSpecialLocation (juce::File::userMusicDirectory), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3"); juce::Component::SafePointer<Content> s (this); chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::canSelectMultipleItems, [s] (const juce::FileChooser& c) { if (s != nullptr) s->tracks (c.getResults()); }); }
    void tracks (juce::Array<juce::File> f) { while (f.size() > 30) f.removeLast(); if (f.isEmpty()) return; if (f.size() == 1) { measure (f, false); return; } auto d = std::make_unique<Dialog> (String (f.size()) + " tracks"); d->say ("Make one target per track, or average them into one target (good for the sound of an album or a genre you love)."); d->button ("Cancel", [this] { closeDialog(); }); d->button ("One per track", [this, f] { closeDialog(); measure (f, false); }); d->button ("Average into one", [this, f] { closeDialog(); measure (f, true); }, true); openDialog (std::move (d)); }
    static juce::var asVar (const nl::as::Analysis& a, const String& name, const juce::Array<juce::var>& tags, int src) { juce::Array<juce::var> b, s; for (float x : a.bands) b.add ((double) x); for (float x : a.side) s.add ((double) x); return Library::cleanTarget (Library::obj ({ { "id", Library::newId() }, { "name", name }, { "genre", "" }, { "tags", tags }, { "bands", b }, { "side", s }, { "lufs", (double) a.lufs }, { "plr", juce::jlimit (0.0, 59.0, (double) a.plr) }, { "src", src } })); }
    void measure (const juce::Array<juce::File>& files, bool average)
    {
        say ("Measuring " + String (files.size()) + (files.size() == 1 ? " track" : " tracks") + ". They stay on your computer."); juce::Component::SafePointer<Content> s (this);
        pool.addJob ([s, files, average]
        {
            struct Out { std::vector<juce::var> made; std::vector<std::unique_ptr<NineLivesProcessor::RefTrack>> refs; juce::StringArray bad; }; auto out = std::make_shared<Out>(); nl::as::Analysis sum; int n = 0; juce::AudioFormatManager fm; fm.registerBasicFormats();
            for (auto& f : files)
            {
                if (auto* j = juce::ThreadPoolJob::getCurrentThreadPoolJob(); j != nullptr && j->shouldExit()) return; std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (f)); if (r == nullptr || r->lengthInSamples < 9000 || r->sampleRate < 8000) { out->bad.add (f.getFileName()); continue; }
                const int len = (int) std::min<juce::int64> (r->lengthInSamples, (juce::int64) (r->sampleRate * 900)); juce::AudioBuffer<float> b (2, len); r->read (&b, 0, len, 0, true, true); nl::as::Buf t; t.fs = r->sampleRate; t.L.assign (b.getReadPointer (0), b.getReadPointer (0) + len); t.R.assign (b.getReadPointer (1), b.getReadPointer (1) + len);
                const auto a = nl::as::analyze (t); if (! a.ok) { out->bad.add (f.getFileName()); continue; } if (average) { for (int i = 0; i < nl::as::NB; ++i) sum.bands[i] += a.bands[i]; for (int i = 0; i < 4; ++i) sum.side[i] += a.side[i]; sum.lufs = n ? sum.lufs + a.lufs : a.lufs; sum.plr = n ? sum.plr + a.plr : a.plr; ++n; continue; }
                auto v = asVar (a, f.getFileNameWithoutExtension(), {}, 1); auto ref = std::make_unique<NineLivesProcessor::RefTrack>(); const size_t from = nl::as::loudestWindow (t, 60.0), m = std::min ((size_t) len - from, (size_t) (60.0 * t.fs)); ref->id = v["id"].toString(); ref->fs = t.fs; ref->a.setSize (2, (int) m); for (int c = 0; c < 2; ++c) ref->a.copyFrom (c, 0, b, c, (int) from, (int) m); ref->lufs = nl::as::integratedLufs (nl::as::slice (t, from, m)); out->refs.push_back (std::move (ref)); out->made.push_back (v);
            }
            if (average && n > 0) { for (auto& x : sum.bands) x /= (float) n; for (auto& x : sum.side) x /= (float) n; sum.lufs /= (float) n; sum.plr /= (float) n; nl::as::normBands (sum.bands); out->made.push_back (asVar (sum, String (n) + " track average", {}, n)); }
            juce::MessageManager::callAsync ([s, out] { if (s != nullptr) s->added (out->made, std::move (out->refs), out->bad); });
        });
    }
    void added (std::vector<juce::var>& made, std::vector<std::unique_ptr<NineLivesProcessor::RefTrack>> refs, const juce::StringArray& bad)
    {
        const String b = bad.isEmpty() ? String() : " Could not read " + bad.joinIntoString (", ") + "."; if (made.empty()) { say ("Nothing was added." + b); return; } lib.load(); for (auto& v : made) lib.targets.add (v); const bool ok = lib.saveTargets(); for (auto& r : refs) proc.addRef (std::move (r)); tTab = 1; tPage = 0; pickTarget (-1, made.front());
        say ((ok ? "Added " + String ((int) made.size()) + (made.size() == 1 ? " target." : " targets.") + " Press Learn my track to match it." : String ("The target could not be saved in your user folder, it works until you close the project.")) + b); if (made.size() == 1) editTarget();
    }
    void targetFromMix() { nl::as::Buf t; if (! proc.lastHeard (t)) { say ("Play your track through the plugin first. It needs at least 5 seconds of sound."); return; } const auto a = nl::as::analyze (t); if (! a.ok) { say ("That was too quiet to measure. Play the loud part and try again."); return; } std::vector<juce::var> v { asVar (a, "From my mix", { "my mix" }, 1) }; added (v, {}, {}); }
    void editTarget()
    {
        lib.load(); const int i = proc.usesOwnTarget() ? lib.findTarget (proc.exportTargetId()) : -1; if (i < 0) { say (proc.usesOwnTarget() ? "This target came with the project and is not in your list." : "Genre targets cannot be edited. Import a track to make your own."); return; } const auto t = lib.targets[i]; const String id = t["id"].toString(); auto d = std::make_unique<Dialog> ("Edit target"); String tags; if (auto* a = t["tags"].getArray()) for (auto& x : *a) tags << (tags.isEmpty() ? "" : ", ") << x.toString();
        auto* n = d->field ("Name", {}, t["name"].toString(), 80); auto* g = d->field ("Genre", "for example Hardstyle", t["genre"].toString(), 40); auto* k = d->field ("Tags", "comma separated, for example club, bright, 2026", tags, 200); d->say ("Measured: " + String ((double) t["lufs"], 1) + " LUFS, PLR " + String ((double) t["plr"], 1) + " dB" + ((int) t["src"] > 1 ? ", average of " + String ((int) t["src"]) + " tracks" : String()) + ". The sound itself is not changed by editing."); d->button ("Cancel", [this] { closeDialog(); });
        auto ok = [this, n, g, k, id] { lib.load(); const int q = lib.findTarget (id); if (q >= 0) { auto v = Library::cleanTarget (lib.targets[q]); auto* o = v.getDynamicObject(); if (n->getText().trim().isNotEmpty()) o->setProperty ("name", n->getText().trim()); o->setProperty ("genre", g->getText().trim()); juce::Array<juce::var> tg; for (auto& x : juce::StringArray::fromTokens (k->getText(), ",", "")) tg.add (x.trim()); o->setProperty ("tags", tg); v = Library::cleanTarget (v); lib.targets.set (q, v); lib.saveTargets(); proc.apvts.state.setProperty ("target", juce::JSON::toString (v, true), nullptr); } closeDialog(); refresh(); }; for (auto* f : { n, g, k }) f->onReturnKey = ok; d->button ("Save", ok, true); openDialog (std::move (d));
    }
    void deleteTarget() { const String id = proc.usesOwnTarget() ? proc.exportTargetId() : String(), n (proc.target().name); if (id.isEmpty()) { say ("Only your own targets can be deleted."); return; } ask ("Delete target", "Delete \"" + n + "\"? This cannot be undone.", "Delete", [this, id] { lib.load(); const int i = lib.findTarget (id); if (i >= 0) lib.targets.remove (i); lib.stars.removeString (id); lib.saveTargets(); if (proc.hearingRef()) proc.hearRef ({}); proc.setOwnTarget ({}); refresh(); }); }
    void hearRef() { if (proc.hearingRef()) { proc.hearRef ({}); return; } if (proc.findRef (proc.exportTargetId()) == nullptr) { setView (0); say ("Hear Ref plays the track of the selected target. Import a track with + Import tracks and select it; genre targets have no sound."); return; } proc.hearRef (proc.exportTargetId()); }

    // ------------------------------------------------------------------------------------------------ keeping it all up to date
    void setView (int v) { view = juce::jlimit (0, 2, v); proc.apvts.state.setProperty ("page", view, nullptr); pA.setVisible (view == 0); pM.setVisible (view == 1); pR.setVisible (view == 2); for (int i = 0; i < 3; ++i) { vBtn[i]->on = i == view; vBtn[i]->repaint(); } proc.deltaOf = -1; disp.eqPop = -1; eqPopup(); disp.clearLanes(); ear.quiet = true; for (auto* b : { &ear.dbIn, &ear.dbOut }) std::fill (b->begin(), b->end(), -160.0f); if (view == 1) rebuild(); if (view == 2) pollRepair(); proc.watch = watchNow(); refresh(); }
    int watchNow() const { return view == 0 ? -1 : view == 2 ? 9 : modIndex (mod); }
    void refresh() { shownOrder = proc.moduleOrder(); shownTarget = proc.apvts.state.getProperty ("target").toString() + String (pv ("ma_target")); placeCards(); fillTargets(); graph.t = proc.target(); bUndo->setEnabled (! proc.undoList.empty()); bRedo->setEnabled (! proc.redoList.empty()); bPreset->set (proc.presetName(), false); bA->set ("A", proc.slotNow == 0); bB->set ("B", proc.slotNow == 1); bCopy->set (proc.slotNow ? "BA" : "AB", false); layoutCentre(); msgWas = message(); if (view == 2) pollRepair(); repaint(); }
    float barNow = 0;
    void timerCallback() override
    {
        if (proc.learnReady()) { const std::vector<float> was = proc.snap().v; proc.learnFinish(); const auto now = proc.snap().v; for (auto* c : cards) { c->glow = 0; for (size_t i = 0; i < now.size(); ++i) if (params()[i].mod == c->id() && std::abs (now[i] - was[i]) > 1.0e-4f) c->glow = 36; } barNow = 0; refresh(); if (view == 1) rebuild(); }
        if (proc.maDirty.load() && proc.learnedOnce() && ! proc.learnBusy()) { proc.maDirty = false; rematchIn = 20; } if (rematchIn > 0 && --rematchIn == 0) proc.learnStart (false); // a control moved after Learn: match again once it rests for a moment
        const bool seen = isShowing() || alwaysAnimate; if (! seen && power) { proc.watch = -2; return; } ++tick; proc.watch = watchNow();
        meters.tick(); meters.repaint(); ear.tick (view == 0); const float gr = -nl::g2db (proc.limGr.exchange (1.0f)), sh = nl::g2db (proc.clipShave.exchange (1.0f)); disp.tickMeters (gr, sh);
        if (view == 0) graph.repaint(); else if (view == 1) { disp.repaint(); mLed.poll(); if (pop != nullptr) pop->repaint(); } else { spec.tick(); spec.repaint(); }
        if (proc.learnBusy()) { const float to = proc.learnProgress(); barNow += (std::max (to, std::min (0.96f, barNow + 0.004f)) - barNow) * 0.2f; }
        if (tick % 3 == 0) { repaint (1400, 565, 172, 122); for (auto* c : cards) { if (c->glow > 0) c->glow -= 3; c->repaint(); } for (auto* b : hdr) b->poll(); }
        if (tick % 6 == 0)
        {
            if (shownOrder != proc.moduleOrder() || shownTarget != proc.apvts.state.getProperty ("target").toString() + String (pv ("ma_target"))) refresh(); bPreset->set (proc.presetName(), false); bUndo->setEnabled (! proc.undoList.empty()); bRedo->setEnabled (! proc.redoList.empty()); bUndo->repaint(); bRedo->repaint(); bRef->set ("Hear Ref", proc.hearingRef()); bA->set ("A", proc.slotNow == 0); bB->set ("B", proc.slotNow == 1); bCopy->set (proc.slotNow ? "BA" : "AB", false);
            if (view == 0) { const bool busy = proc.learnBusy(); bLearn->set (busy ? "Listening..." : proc.learnedOnce() ? "Learn again" : "Learn my track", false); bLearn->setEnabled (! busy); bSecs->set (String (proc.learnSeconds()) + " s", false); const String m = message() + String ((int) pv ("rep_on")); if (m != msgWas) { msgWas = m; layoutCentre(); repaint (rCen); } bool ch = false; for (auto* b : chips) if (b->off == b->on) { b->off = ! b->on; ch = true; } if (ch) for (auto* b : chips) b->repaint(); for (auto* c : chg) c->repaint(); for (auto* c : macros) { if (auto* q = dynamic_cast<Macro*> (c)) { if (q->kind > 1) q->repaint(); for (auto* i : q->b) i->poll(); } } repaint (570, 535, 366, 34); }
            else if (view == 2) { pollRepair(); bScan->set (proc.learnBusy() ? "Scanning..." : "Scan my track", false); bScan->setEnabled (! proc.learnBusy()); repaint (rRepS); repaint (361, 505, 718, 40); }
        }
    }
};

NineLivesEditor::NineLivesEditor (NineLivesProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    { Library l; l.load(); look() = makeLook (l.text ("look", "B").toRawUTF8()[0]); }
    lnf = std::make_unique<NLLook>(); setLookAndFeel (lnf.get()); setWantsKeyboardFocus (false); content = std::make_unique<Content> (p, *this); addAndMakeVisible (*content);
    constrainer.setFixedAspectRatio ((double) designW / designH); constrainer.setSizeLimits (800, 459, 3200, 1836); setConstrainer (&constrainer);
    border = std::make_unique<juce::ResizableBorderComponent> (this, &constrainer); border->setBorderThickness (juce::BorderSize<int> (5)); addAndMakeVisible (*border); // every side and corner
    corner = std::make_unique<juce::ResizableCornerComponent> (this, &constrainer); corner->setAlpha (0.0f); addAndMakeVisible (*corner); setResizable (true, false);
    const int w = juce::jlimit (800, 3200, (int) proc.apvts.state.getProperty ("uiWidth", defaultW)); setSize (w, juce::roundToInt (w * (double) designH / designW));
}
NineLivesEditor::~NineLivesEditor() { content.reset(); setLookAndFeel (nullptr); }
void NineLivesEditor::paint (juce::Graphics& g) { g.fillAll (juce::Colours::black); }
void NineLivesEditor::resized()
{
    if (content == nullptr) return; const float s = (float) getWidth() / (float) designW; content->setTransform (juce::AffineTransform::scale (s)); content->setTopLeftPosition (0, 0);
    if (border != nullptr) border->setBounds (getLocalBounds()); if (corner != nullptr) corner->setBounds (getWidth() - 14, getHeight() - 14, 14, 14); proc.apvts.state.setProperty ("uiWidth", getWidth(), nullptr);
}
void NineLivesEditor::show (const juce::String& page)
{
    auto& c = *content; c.closeDialog(); if (page == "assistant") c.setView (0); else if (page == "repair") c.setView (2); else if (modIndex (page) >= 0) { c.mod = page; c.setView (1); } else if (page == "presets") c.browser(); else if (page == "save") c.savePreset(); else if (page == "history") c.history(); else if (page == "guide") c.guide(); else if (page == "settings") c.settings(); else if (page == "about") c.about();
    else if (page.startsWith ("look")) { c.lib.set ("look", page.substring (4)); c.applyLook(); } else if (page.startsWith ("eqband")) { c.disp.eqPop = page.getTrailingIntValue() - 1; c.disp.eqBand = std::max (0, c.disp.eqPop); c.rebuild(); c.eqPopup(); } else if (page.startsWith ("import ")) { juce::Array<juce::File> f; for (auto& x : juce::StringArray::fromTokens (page.substring (7), "|", "")) f.add (juce::File (x)); c.setView (0); c.measure (f, f.size() > 1); }
}
} // namespace ninelives
