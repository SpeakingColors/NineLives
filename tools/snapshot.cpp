// Renders the real plugin window to PNG files without a host (run under xvfb on Linux). Usage: NineLivesSnapshot <outDir>
#include "../src/PluginProcessor.h"
#include "../src/PluginEditor.h"
#include <random>
static void clickTab (juce::AudioProcessorEditor& ed, const juce::String& name)
{
    for (auto* c : ed.getChildren()) for (auto* cc : c->getChildren()) if (auto* tb = dynamic_cast<juce::TextButton*> (cc)) if (tb->getButtonText() == name) tb->triggerClick();
    juce::MessageManager::getInstance()->runDispatchLoopUntil (200);
}
int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui; const juce::File dir (argc > 1 ? juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]) : juce::File::getCurrentWorkingDirectory()); dir.createDirectory();
    ninelives::NineLivesEditor::alwaysAnimate = true;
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
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor()); ed->setSize (1600, 940);
    // a test signal with a kick-like pulse, a bass note, a noisy top and a ringing 3 kHz tone, so every display has something to show
    juce::AudioBuffer<float> buf (2, 512); juce::MidiBuffer midi; std::mt19937 rng (3); std::uniform_real_distribution<float> u (-1, 1); double ph = 0, ph2 = 0; long n = 0; float lp = 0;
    struct Page { const char* tab; const char* file; } pages[] = { { "EQ", "editor-eq.png" }, { "Rebalance", "editor-rebalance.png" }, { "Softer Paws", "editor-softer-paws.png" }, { "ClawShaper", "editor-clawshaper.png" }, { "Maximizer", "editor-maximizer.png" } };
    for (const auto& pg : pages)
    {
        clickTab (*ed, pg.tab);
        for (int b = 0; b < 160; ++b)
        {
            for (int i = 0; i < 512; ++i, ++n)
            {
                const double t = (double) (n % 22050) / 44100.0, kick = std::exp (-t * 14.0) * std::sin (2 * 3.14159265 * (55.0 + 90.0 * std::exp (-t * 30.0)) * t);
                const float noise = u (rng); lp += (noise - lp) * 0.5f;
                const float x = 0.5f * (float) kick + 0.12f * (float) std::sin (ph) + 0.03f * lp + 0.04f * (float) std::sin (ph2) * (float) (0.7 + 0.3 * std::sin (n / 9000.0));
                ph += 2 * 3.14159265 * 110.0 / 44100.0; ph2 += 2 * 3.14159265 * 3000.0 / 44100.0; buf.setSample (0, i, x); buf.setSample (1, i, x * 0.9f);
            }
            proc.processBlock (buf, midi);
            if ((b & 7) == 0) juce::MessageManager::getInstance()->runDispatchLoopUntil (5);
        }
        const auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        juce::File f = dir.getChildFile (pg.file); f.deleteFile(); juce::FileOutputStream os (f); juce::PNGImageFormat png; png.writeImageToStream (img, os);
    }
    // Assistant page: let the plugin listen to the test signal, press Learn (as the person would), wait for the result and draw the page
    {
        proc.learnStart (true);
        for (int i = 0; i < 12000 && (proc.learnBusy() || proc.learnReady()); ++i) juce::MessageManager::getInstance()->runDispatchLoopUntil (10); // the editor timer copies the result in
        std::printf ("learn: %s\n", proc.learnMessage().toRawUTF8());
        clickTab (*ed, "Assistant"); juce::MessageManager::getInstance()->runDispatchLoopUntil (300);
        const auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        juce::File f = dir.getChildFile ("editor-assistant.png"); f.deleteFile(); juce::FileOutputStream os (f); juce::PNGImageFormat png; png.writeImageToStream (img, os);
    }
    // Repair page after Learn has scanned the test signal
    {
        clickTab (*ed, "Repair"); juce::MessageManager::getInstance()->runDispatchLoopUntil (300);
        const auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        juce::File f = dir.getChildFile ("editor-repair.png"); f.deleteFile(); juce::FileOutputStream os (f); juce::PNGImageFormat png; png.writeImageToStream (img, os);
        proc.learnUndo(); proc.learnStart (true, true);
        for (int i = 0; i < 12000 && (proc.learnBusy() || proc.learnReady()); ++i) juce::MessageManager::getInstance()->runDispatchLoopUntil (10);
        std::printf ("scan: %s\n", proc.learnMessage().toRawUTF8());
    }
    {   // the parameter list for the manual (docs/tour/params.json)
        juce::Array<juce::var> arr; for (const auto& d : ninelives::params())
        { auto* o = new juce::DynamicObject(); o->setProperty ("id", d.id); o->setProperty ("name", d.name); o->setProperty ("mod", d.mod); o->setProperty ("min", d.mn); o->setProperty ("max", d.mx); o->setProperty ("def", d.def); o->setProperty ("kind", (int) d.kind); o->setProperty ("unit", d.unit);
          juce::Array<juce::var> ch; for (auto& c : d.choices) ch.add (c); o->setProperty ("choices", ch); o->setProperty ("tip", d.tip); arr.add (juce::var (o)); }
        dir.getChildFile ("params.json").replaceWithText (juce::JSON::toString (juce::var (arr), true));
    }
    std::printf ("latency %d samples\n", proc.getLatencySamples());
    return 0;
}
