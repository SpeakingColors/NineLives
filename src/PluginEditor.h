#pragma once
#include "PluginProcessor.h"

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
    static constexpr int designW = 1600, designH = 940, defaultW = 1280, defaultH = 752;
    static inline bool alwaysAnimate = false; // set by the snapshot tool, which draws the window without showing it
private:
    NineLivesProcessor& proc;
    std::unique_ptr<juce::LookAndFeel> lnf;
    std::unique_ptr<Content> content;
    juce::ComponentBoundsConstrainer constrainer;
    juce::TooltipWindow tips { this, 700 };
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NineLivesEditor)
};
} // namespace ninelives
