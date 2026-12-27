// Renders the real plugin window to PNG files without a host (run under xvfb on Linux). Usage: NineLivesSnapshot <outDir>
#include "../src/PluginProcessor.h"
#include "../src/PluginEditor.h"
#include "../src/Library.h"
#include <random>
static void save (juce::AudioProcessorEditor& ed, const juce::File& f, float scale = 1.0f)
{
    juce::MessageManager::getInstance()->runDispatchLoopUntil (300);
    const auto img = ed.createComponentSnapshot (ed.getLocalBounds(), true, scale); f.deleteFile(); juce::FileOutputStream os (f); juce::PNGImageFormat png; png.writeImageToStream (img, os);
}
int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui; const juce::File dir (argc > 1 ? juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]) : juce::File::getCurrentWorkingDirectory()); dir.createDirectory();
    ninelives::NineLivesEditor::alwaysAnimate = true; ninelives::Library::folderOverride() = juce::File::createTempFile ("nl"); // never the real user folder
    ninelives::NineLivesProcessor proc; proc.setPlayConfigDetails (2, 2, 44100.0, 512); proc.prepareToPlay (44100.0, 512);
    {   // old saves keep loading: a state written before low_punch, the ma_* group and the rep_* group existed must load, keep its values and give the new parameters their defaults
        ninelives::NineLivesProcessor a; a.setPlayConfigDetails (2, 2, 44100.0, 512); a.prepareToPlay (44100.0, 512);
        if (auto* q = a.apvts.getParameter ("max_gain")) q->setValueNotifyingHost (q->convertTo0to1 (9.0f));
        if (auto* q = a.apvts.getParameter ("eq1_g")) q->setValueNotifyingHost (q->convertTo0to1 (-3.5f));
        juce::MemoryBlock mb; a.getStateInformation (mb);
        auto xml = juce::AudioProcessor::getXmlFromBinary (mb.getData(), (int) mb.getSize()); bool ok = xml != nullptr;
        if (ok) { for (int i = xml->getNumChildElements() - 1; i >= 0; --i) { auto* c = xml->getChildElement (i); const auto id = c->getStringAttribute ("id"); if (id.startsWith ("ma_") || id.startsWith ("rep_") || id == "low_punch") xml->removeChildElement (c, true); } xml->removeAttribute ("noise"); }
        juce::MemoryBlock old; if (ok) juce::AudioProcessor::copyXmlToBinary (*xml, old);
        ninelives::NineLivesProcessor b; b.setPlayConfigDetails (2, 2, 44100.0, 512); b.prepareToPlay (44100.0, 512); b.setStateInformation (old.getData(), (int) old.getSize());
        auto val = [&] (const char* id) { return b.apvts.getRawParameterValue (id)->load(); };
        bool same = std::abs (val ("max_gain") - 9.0f) < 0.05f && std::abs (val ("eq1_g") + 3.5f) < 0.05f && val ("rep_on") < 0.5f && val ("ma_inc_rep") > 0.5f && std::abs (val ("rep_hum_f0") - 60.0f) < 0.5f;
        juce::AudioBuffer<float> buf (2, 512); buf.clear(); juce::MidiBuffer midi; for (int i = 0; i < 20; ++i) b.processBlock (buf, midi);
        std::printf ("old-state fixture: %s\n", ok && same ? "PASS" : "FAIL"); if (! (ok && same)) return 3;
    }
    auto set = [&] (const char* id, float v) { if (auto* p = proc.apvts.getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (v)); };
    set ("eq3_g", -3.0f); set ("eq6_g", 4.0f); set ("eq6_dyn", 1.0f); set ("eq6_dr", -6.0f); set ("eq8_g", 3.0f); set ("max_gain", 10.0f); set ("max_clip", 60.0f);
    set ("reb_v", 3.0f); set ("reb_d", -2.0f); set ("reb_b", 2.0f); set ("reb_pd", 40.0f); set ("res_on", 1.0f); set ("res_depth", 70.0f); set ("tr_on", 1.0f); set ("tr_punch", 45.0f); set ("tr_sus", 25.0f);
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor()); auto& nl = dynamic_cast<ninelives::NineLivesEditor&> (*ed); ed->setSize (1600, 918);
    // a test signal with a kick-like pulse, a bass note, a noisy top and a ringing 3 kHz tone, so every display has something to show
    juce::AudioBuffer<float> buf (2, 512); juce::MidiBuffer midi; std::mt19937 rng (3); std::uniform_real_distribution<float> u (-1, 1); double ph = 0, ph2 = 0; long n = 0; float lp = 0, sd = 0, pk[2][3] = {};
    auto play = [&] (int blocks)
    {
        for (int b = 0; b < blocks; ++b)
        {
            for (int i = 0; i < 512; ++i, ++n)
            {
                const double t = (double) (n % 22050) / 44100.0, kick = std::exp (-t * 14.0) * std::sin (2 * 3.14159265 * (55.0 + 90.0 * std::exp (-t * 30.0)) * t), hat = std::exp (-std::fmod (t + 0.25, 0.25) * 40.0);
                const float noise = u (rng); lp += (noise - lp) * 0.5f; sd += (u (rng) - sd) * 0.6f; double ch = 0; for (double f : { 220.0, 261.6, 329.6, 440.0, 523.3 }) for (int h = 1; h < 12; ++h) ch += std::sin (2 * 3.14159265 * f * h * (double) n / 44100.0) / h;
                float pn[2]; for (int c = 0; c < 2; ++c) { const float w = u (rng); pk[c][0] = 0.99765f * pk[c][0] + w * 0.0990460f; pk[c][1] = 0.96300f * pk[c][1] + w * 0.2965164f; pk[c][2] = 0.57000f * pk[c][2] + w * 1.0526913f; pn[c] = 0.045f * (pk[c][0] + pk[c][1] + pk[c][2] + w * 0.1848f) * (0.55f + 0.45f * (float) std::min (1.0, t * 5.0)); } // a full, music-like spectrum
                const float x = 0.35f * (pn[0] + pn[1]) + 0.5f * (float) kick + 0.07f * (float) std::sin (ph) + 0.03f * lp * (0.3f + (float) hat * 3.0f) + 0.012f * (float) ch * (float) std::min (1.0, t * 6.0) + 0.012f * (float) std::sin (ph2) * (float) (0.7 + 0.3 * std::sin (n / 9000.0));
                ph += 2 * 3.14159265 * 110.0 / 44100.0; ph2 += 2 * 3.14159265 * 3000.0 / 44100.0; const float side = 0.35f * (pn[0] - pn[1]) + 0.006f * sd + 0.006f * (float) ch * (float) std::sin (n / 700.0); buf.setSample (0, i, x + side); buf.setSample (1, i, x - side);
            }
            proc.processBlock (buf, midi); if ((b & 3) == 0) juce::MessageManager::getInstance()->runDispatchLoopUntil (34);
        }
    };
    auto wait = [&] { for (int i = 0; i < 12000 && (proc.learnBusy() || proc.learnReady()); ++i) juce::MessageManager::getInstance()->runDispatchLoopUntil (10); };
    if (argc > 2 && juce::String (argv[2]) == "empty") { ninelives::NineLivesProcessor fresh; fresh.setPlayConfigDetails (2, 2, 44100.0, 512); fresh.prepareToPlay (44100.0, 512); std::unique_ptr<juce::AudioProcessorEditor> e2 (fresh.createEditor()); e2->setSize (1600, 918); for (auto* p : { "assistant", "repair", "eq", "presets", "about" }) { dynamic_cast<ninelives::NineLivesEditor&> (*e2).show (p); save (*e2, dir.getChildFile (juce::String ("empty-") + p + ".png")); } return 0; }
    for (auto* pg : { "eq", "reb", "res", "low", "mb", "tr", "warm", "width", "max" }) { nl.show (pg); play (130); save (*ed, dir.getChildFile (juce::String ("editor-") + pg + ".png")); }
    nl.show ("eq"); nl.show ("eqband6"); play (40); save (*ed, dir.getChildFile ("editor-eq-band.png")); nl.show ("eqband0");
    // Assistant page: let the plugin listen to the test signal, press Learn (as the person would), wait for the result and draw the page
    nl.show ("assistant"); set ("ma_target", 5.0f); set ("ma_lufs", -8.0f); proc.learnStart (true); wait(); std::printf ("learn: %s\n", proc.learnMessage().toRawUTF8()); play (200); save (*ed, dir.getChildFile ("editor-assistant.png"));
    if (argc > 3 && juce::File (argv[3]).existsAsFile()) { nl.show ("import " + juce::String (argv[3])); juce::MessageManager::getInstance()->runDispatchLoopUntil (3000); save (*ed, dir.getChildFile ("editor-import.png")); nl.show ("assistant"); play (30); save (*ed, dir.getChildFile ("editor-own-target.png")); }
    nl.show ("repair"); proc.learnUndo(); proc.learnStart (true, true); wait(); std::printf ("scan: %s\n", proc.learnMessage().toRawUTF8()); set ("rep_on", 1.0f); set ("rep_hum_on", 1.0f); set ("rep_ess_on", 1.0f); play (1300); save (*ed, dir.getChildFile ("editor-repair.png"));
    for (auto* pg : { "presets", "save", "history", "guide", "settings", "about" }) { nl.show (pg); save (*ed, dir.getChildFile (juce::String ("dialog-") + pg + ".png")); }
    nl.show ("assistant"); nl.show ("lookA"); play (20); save (*ed, dir.getChildFile ("look-navy.png")); nl.show ("lookC"); play (20); save (*ed, dir.getChildFile ("look-purrone.png")); nl.show ("lookB");
    ed->setSize (1280, 734); play (8); save (*ed, dir.getChildFile ("size-100.png"));
    {   // the parameter list for the manual (docs/tour/params.json)
        juce::Array<juce::var> arr; for (const auto& d : ninelives::params())
        { auto* o = new juce::DynamicObject(); o->setProperty ("id", d.id); o->setProperty ("name", d.name); o->setProperty ("mod", d.mod); o->setProperty ("min", d.mn); o->setProperty ("max", d.mx); o->setProperty ("def", d.def); o->setProperty ("kind", (int) d.kind); o->setProperty ("unit", d.unit);
          juce::Array<juce::var> ch; for (auto& c : d.choices) ch.add (c); o->setProperty ("choices", ch); o->setProperty ("tip", d.tip); arr.add (juce::var (o)); }
        dir.getChildFile ("params.json").replaceWithText (juce::JSON::toString (juce::var (arr), true));
    }
    std::printf ("latency %d samples\n", proc.getLatencySamples());
    return 0;
}
