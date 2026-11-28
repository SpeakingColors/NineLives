// Renders the real plugin window to PNG files without a host (run under xvfb on Linux). Usage: NineLivesSnapshot <outDir>
#include "../src/PluginProcessor.h"
#include "../src/PluginEditor.h"
int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui; const juce::File dir (argc > 1 ? juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]) : juce::File::getCurrentWorkingDirectory()); dir.createDirectory();
    ninelives::NineLivesEditor::alwaysAnimate = true;
    ninelives::NineLivesProcessor proc; proc.setPlayConfigDetails (2, 2, 44100.0, 512); proc.prepareToPlay (44100.0, 512);
    // play a test tone through it so the meters and scopes show something
    auto set = [&] (const char* id, float v) { if (auto* p = proc.apvts.getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (v)); };
    set ("eq3_g", -3.0f); set ("eq6_g", 4.0f); set ("eq6_dyn", 1.0f); set ("eq6_dr", -6.0f); set ("eq8_g", 3.0f); set ("max_gain", 10.0f); set ("max_clip", 60.0f);
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor()); ed->setSize (1600, 940);
    juce::AudioBuffer<float> buf (2, 512); juce::MidiBuffer midi; double ph = 0;
    for (int page = 0; page < 2; ++page)
    {
        for (int b = 0; b < 120; ++b) { for (int i = 0; i < 512; ++i) { const float x = 0.5f * (float) std::sin (ph) * (0.6f + 0.4f * (float) std::sin (ph / 400.0)); ph += 2 * 3.14159265 * 110.0 / 44100.0; buf.setSample (0, i, x); buf.setSample (1, i, x * 0.8f); } proc.processBlock (buf, midi); juce::MessageManager::getInstance()->runDispatchLoopUntil (10); }
        const auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        juce::File f = dir.getChildFile (page == 0 ? "editor-eq.png" : "editor-maximizer.png"); f.deleteFile(); juce::FileOutputStream os (f); juce::PNGImageFormat png; png.writeImageToStream (img, os);
        if (page == 0) { // open the Maximizer page by clicking its tab
            for (auto* c : ed->getChildren()) for (auto* cc : c->getChildren()) if (auto* tb = dynamic_cast<juce::TextButton*> (cc)) if (tb->getButtonText() == "Maximizer") tb->triggerClick();
            juce::MessageManager::getInstance()->runDispatchLoopUntil (200); }
    }
    std::printf ("latency %d samples\n", proc.getLatencySamples());
    return 0;
}
