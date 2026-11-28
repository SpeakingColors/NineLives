#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "nl/Dsp.h"
#include "nl/Assistant.h"
#include <thread>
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

    // ---- assistant: the plugin keeps the last 40 s of what comes in; Learn listens to the loudest part and sets the modules
    ~NineLivesProcessor() override;
    void learnStart (bool fresh, bool repairOnly = false);              // message thread; fresh = listen to the captured audio again, otherwise reuse the last listened part
    void learnFinish();                        // message thread: copies a finished result into the parameters
    void learnUndo();                          // message thread: puts back what Learn changed
    bool learnBusy() const { return learnState.load() == 1; }
    bool learnReady() const { return learnState.load() == 2; }
    bool learnedOnce() const { return haveWin.load(); }
    bool learnCanUndo() const { return ! learnPrev.empty(); }
    float capturedSeconds() const { return sampleRate > 0 ? (float) capFill.load() / (float) sampleRate : 0.0f; }
    juce::String learnMessage() const { const juce::ScopedLock sl (msgLock); return msg; }
    std::vector<nl::as::Finding> repFindings() const { const juce::ScopedLock sl (findLock); return findings; }
    bool hasNoiseProfile() const { return noiseSize.load() > 0; }
    std::atomic<bool> maDirty { false };       // an assistant control moved (set from parameterChanged)

private:
    void pull();
    void setMessage (const juce::String& m) { const juce::ScopedLock sl (msgLock); msg = m; }
    void setParamIndex (size_t i, float value);
    struct MaListener;
    std::unique_ptr<MaListener> maListener;
    std::vector<float> capL, capR; std::atomic<int> capPos { 0 }, capFill { 0 }; double sampleRate = 44100;
    std::atomic<int> learnState { 0 }; std::atomic<bool> haveWin { false }; std::unique_ptr<std::thread> worker;
    std::vector<float> learnOut, learnPrev; nl::as::Buf lastWin; juce::CriticalSection msgLock; juce::String msg; size_t engineCount = 0;
    std::vector<nl::as::Finding> findings; mutable juce::CriticalSection findLock; std::vector<float> noiseBuf[3], pendNoise; std::atomic<int> noiseActive { 0 }, noiseSize { 0 }; size_t repCount = 0; bool pendRepairOnly = false;
    void loadNoise (const juce::String& b64);
    nl::Engine engine;
    std::vector<std::atomic<float>*> raw; // same order as params()
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NineLivesProcessor)
};
} // namespace ninelives
