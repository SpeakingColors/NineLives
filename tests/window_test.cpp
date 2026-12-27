// Linux only: the real plugin window inside a plain X11 window that plays the DAW, used with a real mouse and real keys from the X server
// (XTEST). First the things a person does, then a few thousand random clicks, drags and wheel turns while sound runs. Needs xvfb-run.
#include "../src/PluginEditor.h"
#include "../src/Library.h"
#include "../src/Displays.h"
#include <random>
#define Font XFont
#define Drawable XDrawable
#define Time XTime
#include <X11/Xlib.h>
#include <X11/extensions/XTest.h>
#include <X11/keysym.h>
#undef Font
#undef Drawable
#undef Time
#undef None
#undef Bool
#undef Status
#undef KeyPress
using namespace ninelives;
static int failed = 0; static void check (bool ok, const char* what) { std::printf ("%s  %s\n", ok ? "ok  " : "FAIL", what); std::fflush (stdout); if (! ok) ++failed; }
struct Daw
{
    Display* d = XOpenDisplay (nullptr); Window w = 0; int keys = 0;
    Daw() { w = XCreateSimpleWindow (d, DefaultRootWindow (d), 0, 0, 1600, 1000, 0, 0, 0); XSelectInput (d, w, KeyPressMask | KeyReleaseMask | FocusChangeMask); XMapRaised (d, w); XSync (d, False); spin (200); XSetInputFocus (d, w, RevertToParent, CurrentTime); XSync (d, False); }
    void spin (int ms) { const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms; while (juce::Time::getMillisecondCounter() < end) { juce::MessageManager::getInstance()->runDispatchLoopUntil (5); while (XPending (d)) { XEvent e; XNextEvent (d, &e); if (e.type == 2 && e.xkey.window == w) ++keys; } } }
    void move (int x, int y) { XTestFakeMotionEvent (d, -1, x, y, CurrentTime); XSync (d, False); }
    void button (int b, bool on) { XTestFakeButtonEvent (d, (unsigned) b, on, CurrentTime); XSync (d, False); }
    void click (int x, int y, int wait = 90) { move (x, y); spin (30); button (1, true); spin (40); button (1, false); spin (wait); }
    void drag (int x0, int y0, int x1, int y1) { move (x0, y0); spin (30); button (1, true); spin (30); for (int i = 1; i <= 8; ++i) { move (x0 + (x1 - x0) * i / 8, y0 + (y1 - y0) * i / 8); spin (15); } button (1, false); spin (90); }
    int type (KeySym k) { const int was = keys; const auto c = XKeysymToKeycode (d, k); XTestFakeKeyEvent (d, c, True, CurrentTime); XTestFakeKeyEvent (d, c, False, CurrentTime); XSync (d, False); spin (60); return keys - was; }
};
int main (int argc, char** argv)
{
    XSetErrorHandler ([] (Display*, XErrorEvent*) { return 0; }); juce::ScopedJuceInitialiser_GUI gui; NineLivesEditor::testing = NineLivesEditor::alwaysAnimate = true; Library::folderOverride() = juce::File::createTempFile ("nlw"); const int rounds = argc > 1 ? std::atoi (argv[1]) : 1500;
    Daw daw; NineLivesProcessor proc; proc.setPlayConfigDetails (2, 2, 48000, 480); proc.prepareToPlay (48000, 480);
    std::atomic<bool> run { true }; std::atomic<int> bad { 0 }; std::thread audio ([&] { juce::AudioBuffer<float> b (2, 480); juce::MidiBuffer m; std::mt19937 r (1); std::uniform_real_distribution<float> u (-1, 1); long n = 0; while (run) { for (int i = 0; i < 480; ++i, ++n) { const float t = (float) (n % 24000) / 48000.0f, x = 0.5f * std::exp (-t * 14) * std::sin (400 * t) + 0.05f * u (r) + 0.1f * std::sin ((float) (n % 48000) * 0.0288f); b.setSample (0, i, x); b.setSample (1, i, x * 0.8f + 0.01f * u (r)); } proc.processBlock (b, m); for (int c = 0; c < 2; ++c) for (int i = 0; i < 480; ++i) { const float v = b.getSample (c, i); if (! std::isfinite (v) || std::abs (v) > 40.0f) ++bad; } juce::Thread::sleep (3); } });
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor()); ed->setVisible (true); ed->addToDesktop (0, (void*) daw.w); ed->setTopLeftPosition (0, 0); daw.spin (500); 
    const float k = (float) ed->getWidth() / 1600.0f; auto P = [k] (float v) { return (int) std::lround (v * k); }; auto click = [&] (float x, float y) { daw.click (P (x), P (y)); }; auto drag = [&] (float a, float b, float c, float d) { daw.drag (P (a), P (b), P (c), P (d)); };
    check (ed->getWidth() == 1280 && ed->getHeight() == 734, "opens at 1280 x 734");
    check (daw.type (XK_a) == 1, "the DAW gets the keys"); click (196, 74); check (daw.type (XK_a) == 1 && daw.type (XK_space) == 1, "after a click in the window the DAW still gets the keys");
    // Modules page is open now
    click (440, 74); const float f0 = proc.v ("eq3_f"); const float dx = 34 + ModDisplay::fx (f0) * 1354 / ModDisplay::W, dy = 144 + ModDisplay::yd (0) * 590 / ModDisplay::H; drag (dx, dy, dx + 60, dy - 80); check (proc.v ("eq3_g") > 2 && proc.v ("eq3_f") > f0 * 1.1f, "dragging EQ dot 3 moves its gain and frequency"); check (! proc.undoList.empty(), "the move is in the history"); click (775, 23); check (std::abs (proc.v ("eq3_g")) < 0.05f && std::abs (proc.v ("eq3_f") - f0) < 1, "undo takes it back"); click (818, 23); check (proc.v ("eq3_g") > 2, "redo brings it back");
    drag (390 + 90, 74, 1000, 74); check (proc.moduleOrder() == "reb,res,low,mb,tr,eq,warm,width,max", ("dragging the EQ card changes the order: " + proc.moduleOrder()).toRawUTF8());
    click (665, 23); check (proc.slotNow == 1, "slot B"); click (440, 74); click (74 - 0 + 1275, 123); click (628, 23); check (proc.slotNow == 0 && proc.moduleOrder().startsWith ("reb,res"), "back to slot A with its order");
    click (1308, 23); check (proc.v ("io_byp") > 0.5f, "Bypass"); click (1308, 23); check (proc.v ("io_byp") < 0.5f, "Bypass off again");
    click (570, 23); daw.spin (100); const int stolen = daw.type (XK_m) + daw.type (XK_y); daw.type (XK_Return); daw.spin (100); check (stolen == 0 && proc.presetName() == "my", ("typing a preset name goes to the window: " + proc.presetName()).toRawUTF8()); { Library l; l.load(); check (l.findPreset ("my") >= 0 && l.presets[l.findPreset ("my")]["order"].toString().startsWith ("reb,res"), "the preset is on disk, with the order"); } check (daw.type (XK_a) == 1, "after the dialog the DAW gets the keys again");
    click (520, 23); check (proc.presetName() == "Init (flat)" && std::abs (proc.v ("eq3_g")) < 0.05f && proc.moduleOrder() == NineLivesProcessor::defaultOrder(), "next preset: Init, everything flat"); click (278, 23); check (proc.presetName() == "my" && proc.v ("eq3_g") > 2, "previous preset: mine again");
    click (128, 74); click (180, 263); check (juce::roundToInt (proc.v ("ma_target")) == 1 && std::abs (proc.v ("ma_lufs") + 6.5f) < 0.01f, "clicking Hardstyle sets the target and its loudness"); click (56, 263); { Library l; l.load(); check (l.stars.contains ("g:hardstyle"), "its star is kept"); }
    drag (1200, 321, 1060, 321); check (proc.v ("ma_tone") < 15, "the Tone match slider"); click (65, 74); click (385, 563); check (proc.v ("rep_on") > 0.5f && proc.v ("rep_dn_on") > 0.5f, "the De-noise light switches Repair on"); click (385, 563); check (proc.v ("rep_on") < 0.5f, "and off again");
    { const int w = ed->getWidth(); daw.drag (w - 2, 300, w + 180, 300); check (ed->getWidth() > w + 60 && std::abs (ed->getWidth() * 918.0 / 1600 - ed->getHeight()) < 2, "the right edge resizes, the shape stays"); const int now = ed->getWidth(); daw.click (8, ed->getHeight() / 2, 10); daw.click (8, ed->getHeight() / 2); check (ed->getWidth() == 1280 && now != 1280, "double click on the wood: 100%"); }
    // now anything goes
    std::mt19937 r (7); auto rnd = [&] (int n) { return (int) (r() % (unsigned) n); }; const char* pages[] = { "assistant", "repair", "eq", "reb", "res", "low", "mb", "tr", "warm", "width", "max", "presets", "settings", "history" };
    for (int i = 0; i < rounds; ++i) { if (i % 100 == 0) { std::printf ("      %d\n", i); std::fflush (stdout); } const int w = ed->getWidth(), h = ed->getHeight(); if (i % 40 == 0) dynamic_cast<NineLivesEditor&> (*ed).show (pages[(i / 40) % 14]); daw.move (8 + rnd (w - 16), 8 + rnd (h - 16)); juce::MessageManager::getInstance()->runDispatchLoopUntil (2); const int a = rnd (10); if (a < 5) { daw.button (1, true); daw.button (1, false); } else if (a < 8) { daw.button (1, true); for (int j = 0; j < 3; ++j) { daw.move (8 + rnd (w - 16), 8 + rnd (h - 16)); juce::MessageManager::getInstance()->runDispatchLoopUntil (3); } daw.button (1, false); } else { const int b = 4 + rnd (2); daw.button (b, true); daw.button (b, false); } juce::MessageManager::getInstance()->runDispatchLoopUntil (6); if (i % 97 == 0) { juce::MemoryBlock mb; proc.getStateInformation (mb); proc.setStateInformation (mb.getData(), (int) mb.getSize()); } if (i % 301 == 300) { ed.reset(); daw.spin (30); ed.reset (proc.createEditor()); ed->setVisible (true); ed->addToDesktop (0, (void*) daw.w); ed->setTopLeftPosition (0, 0); daw.spin (60); } }
    std::printf ("ok    %d random clicks, drags and wheel turns\n", rounds); ed.reset(); run = false; audio.join(); check (bad == 0, "the sound stayed sane the whole time"); check (juce::StringArray::fromTokens (proc.moduleOrder(), ",", "").size() == 9 && proc.moduleOrder().endsWith (",max"), "the order is still a full list");
    Library::folder().deleteRecursively(); std::printf (failed ? "%d FAILED\n" : "all right\n", failed); return failed ? 1 : 0;
}
