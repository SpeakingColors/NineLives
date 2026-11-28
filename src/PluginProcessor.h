#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "nl/Dsp.h"
#include "Parameters.h"

namespace ninelives
{
class NineLivesProcessor : public juce::AudioProcessor
{
public:
    NineLivesProcessor();
    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Nine Lives"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;
    // meters for the window (written on the audio thread, read by the editor)
    std::atomic<float> inPk[2] { { 0.0f }, { 0.0f } }, outPk[2] { { 0.0f }, { 0.0f } }, lufsM { -120.0f }, lufsS { -120.0f }, lufsI { -120.0f }, truePk { 0.0f }, limGr { 1.0f }, clipShave { 1.0f };
    std::atomic<float> rebLv[4] {}, resLv[24] {}, resRed[24] {}, clawGr[2] {};
    std::atomic<bool> resetLoudness { false };
    float v (const juce::String& id) const { return apvts.getRawParameterValue (id)->load(); }

private:
    void pull();
    nl::Engine engine;
    std::vector<std::atomic<float>*> raw; // same order as params()
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NineLivesProcessor)
};
} // namespace ninelives
