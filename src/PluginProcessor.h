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
    juce::AudioProcessorParameter* getBypassParameter() const override { return apvts.getParameter ("io_byp"); }
    // meters for the window (written on the audio thread, read by the editor)
    std::atomic<float> inPk[2] { { 0.0f }, { 0.0f } }, outPk[2] { { 0.0f }, { 0.0f } }, lufsM { -120.0f }, lufsS { -120.0f }, lufsI { -120.0f }, truePk { 0.0f }, limGr { 1.0f }, clipShave { 1.0f };
    std::atomic<float> rebLv[4] {}, resLv[24] {}, resRed[24] {}, clawGr[2] {}, mbGr[4] {}, lowGr { 0.0f }, eqDyn[8] {}, eqLv[8] {}, gainMatchDb { 0.0f };
    std::atomic<bool> resetLoudness { false };
    float v (const juce::String& id) const { return apvts.getRawParameterValue (id)->load(); }

    // ---- assistant: the plugin keeps the last 40 s of what comes in; Learn listens to the loudest part and sets the modules
    ~NineLivesProcessor() override;
    void learnStart (bool fresh, bool repairOnly = false);              // message thread; fresh = listen to the captured audio again, otherwise reuse the last listened part
    void learnFinish();                        // message thread: copies a finished result into the parameters
    void learnUndo();                          // message thread: puts back what Learn changed
    void say (const juce::String& m) { setMessage (m); }
    bool lastHeard (nl::as::Buf&) const; // what was played through the plugin in the last 40 seconds
    float learnProgress() const { return learnProg.load(); }
    int learnSeconds() const { return juce::jlimit (5, 30, (int) apvts.state.getProperty ("learnSecs", 15)); }
    bool learnBusy() const { return learnState.load() == 1; }
    bool learnReady() const { return learnState.load() == 2; }
    bool learnedOnce() const { return haveWin.load(); }
    bool learnCanUndo() const { return ! learnPrev.empty(); }
    float capturedSeconds() const { return sampleRate > 0 ? (float) capFill.load() / (float) sampleRate : 0.0f; }
    juce::String learnMessage() const { const juce::ScopedLock sl (msgLock); return msg; }
    std::vector<nl::as::Finding> repFindings() const { const juce::ScopedLock sl (findLock); return findings; }
    bool hasNoiseProfile() const { return noiseSize.load() > 0; }
    std::atomic<bool> maDirty { false };       // an assistant control moved (set from parameterChanged)

    // ---- what the window looks at: the sound before and after one place, newest samples last (-1 the whole plugin, 0 to 8 a module, 9 Repair, -2 nothing)
    static constexpr int kScope = 32768;
    std::atomic<int> watch { -2 };
    void readScope (int n, float* inL, float* inR, float* outL, float* outR) const;

    // ---- things that are not parameters: the order of the modules, your own target, the undo history, the A and B slots, the preset name
    juce::String moduleOrder() const { return apvts.state.getProperty ("order", defaultOrder()).toString(); }
    static juce::String defaultOrder() { return "reb,eq,res,low,mb,tr,warm,width,max"; }
    bool setModuleOrder (const juce::String&); // false (and nothing changes) when the text is not a full list with the Maximizer last
    nl::as::Target target() const; bool usesOwnTarget() const { return apvts.state.getProperty ("target").toString().isNotEmpty(); }
    void setOwnTarget (const juce::String& json) { if (json.isEmpty()) apvts.state.removeProperty ("target", nullptr); else apvts.state.setProperty ("target", json, nullptr); maDirty = true; }
    struct Snap { std::vector<float> v; juce::String order, target; };
    struct Step { juce::String label; Snap s; };
    Snap snap() const; void restore (const Snap&);
    void push (const juce::String& label); void undo(); void redo(); void goBackTo (int step);
    std::vector<Step> undoList, redoList; Snap slot[2]; int slotNow = 0; juce::uint32 lastPush = 0;
    void setSlot (int);
    juce::String presetName() const { return apvts.state.getProperty ("preset", "Init (flat)").toString(); }
    void setPresetName (const juce::String& n) { apvts.state.setProperty ("preset", n, nullptr); }
    juce::var presetData() const;                 // every module, the order and the assistant settings; Repair stays with the track
    void loadPresetData (const juce::var&);
    // ---- listening helpers; none of them touches an export
    std::atomic<int> deltaOf { -1 }; std::atomic<bool> hearOriginal { false };
    struct RefTrack { juce::String id; juce::AudioBuffer<float> a; double fs = 44100, pos = 0; float lufs = -14; };
    void addRef (std::unique_ptr<RefTrack>); const RefTrack* findRef (const juce::String& id) const; void hearRef (const juce::String& id) { refNow = const_cast<RefTrack*> (findRef (id)); } bool hearingRef() const { return refNow.load() != nullptr; }
    juce::String exportTargetId() const { return juce::JSON::parse (apvts.state.getProperty ("target").toString())["id"].toString(); }

private:
    void syncOrder(); std::atomic<juce::uint64> orderBits { 0 };
    std::unique_ptr<std::atomic<float>[]> scope[4]; std::atomic<juce::uint32> scopePos { 0 }; std::vector<float> tapBuf[4], dryBuf[2], dryOut[2], deltaBuf[2]; std::atomic<float>* pByp = nullptr; std::atomic<float>* pGm = nullptr; std::atomic<float>* pLufs = nullptr; juce::String pushLearn; void process (float*, float*, int); int dryP = 0, tapNow = -2;
    float bypMix = 0, gmGain = 1, refMix = 0, deltaMix = 0, refGain = 1; nl::Loudness loudIn;
    juce::OwnedArray<RefTrack> refs; std::atomic<RefTrack*> refNow { nullptr }; RefTrack* refPlaying = nullptr; std::atomic<float> learnProg { 0.0f };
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
