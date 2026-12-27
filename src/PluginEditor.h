#pragma once
#include "PluginProcessor.h"
#include <juce_gui_extra/juce_gui_extra.h>

namespace ninelives
{
class NineLivesEditor : public juce::AudioProcessorEditor
{
public:
    explicit NineLivesEditor (NineLivesProcessor&);
    ~NineLivesEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    struct Content;
    static constexpr int designW = 1600, designH = 918, defaultW = 1280, defaultH = 734;
    static inline bool alwaysAnimate = false; // set by the snapshot tool, which draws the window without showing it
    static inline bool testing = false;       // tests: no file windows, no web browser
    void show (const juce::String& page);     // the snapshot tool opens every page with this: a module id, "assistant", "repair", "presets", "settings", ...
private:
    NineLivesProcessor& proc;
    std::unique_ptr<juce::LookAndFeel> lnf;
    std::unique_ptr<Content> content;
    juce::ComponentBoundsConstrainer constrainer;
    std::unique_ptr<juce::ResizableBorderComponent> border;
    std::unique_ptr<juce::ResizableCornerComponent> corner;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NineLivesEditor)
};
} // namespace ninelives
