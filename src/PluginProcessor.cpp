#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace ninelives
{
static constexpr int stateVersion = 1;

struct NineLivesProcessor::MaListener : juce::AudioProcessorValueTreeState::Listener
{
    explicit MaListener (NineLivesProcessor& p) : proc (p) {}
    void parameterChanged (const juce::String&, float) override { proc.maDirty = true; }
    NineLivesProcessor& proc;
};

NineLivesProcessor::NineLivesProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true).withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "NineLives", makeLayout())
{
    for (const auto& d : params()) { raw.push_back (apvts.getRawParameterValue (d.id)); if (d.mod != "ma") ++engineCount; }
    maListener = std::make_unique<MaListener> (*this);
    for (const auto& d : params()) if (d.mod == "ma") apvts.addParameterListener (d.id, maListener.get());
}
NineLivesProcessor::~NineLivesProcessor()
{
    if (worker && worker->joinable()) worker->join();
    for (const auto& d : params()) if (d.mod == "ma") apvts.removeParameterListener (d.id, maListener.get());
}

bool NineLivesProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainInputChannelSet() == juce::AudioChannelSet::stereo() && l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void NineLivesProcessor::prepareToPlay (double sr, int)
{
    sampleRate = sr; capL.assign ((size_t) (40.0 * sr), 0.0f); capR.assign (capL.size(), 0.0f); capPos = 0; capFill = 0;
    engine.prepare (sr); pull(); engine.reb.prepare (sr); for (auto& v : resLv) v = -120.0f; for (auto& v : resRed) v = 0.0f; engine.max.sg = nl::db2g (engine.max.on ? engine.max.gain : 0.0f);
    setLatencySamples (engine.latency());
}

// one list of the engine settings in parameter-table order; the same list reads the parameters, collects values and is used by Learn
struct Reader { const std::vector<std::atomic<float>*>& raw; size_t i = 0;
    void num (float& v) { v = raw[i++]->load (std::memory_order_relaxed); } void flag (bool& v) { v = raw[i++]->load (std::memory_order_relaxed) > 0.5f; } void choice (int& v) { v = (int) raw[i++]->load (std::memory_order_relaxed); } };
struct Collector { std::vector<float>& out;
    void num (float& v) { out.push_back (v); } void flag (bool& v) { out.push_back (v ? 1.0f : 0.0f); } void choice (int& v) { out.push_back ((float) v); } };
template <class V> static void walk (nl::Engine& e, V& v)
{
    v.flag (e.eq.on); v.num (e.eq.hp);
    for (auto& p : e.eq.p) { v.num (p.f); v.num (p.g); v.num (p.q); v.choice (p.type); v.flag (p.on); v.flag (p.dyn); v.num (p.th); v.num (p.dr); }
    v.flag (e.low.on); v.num (e.low.mono); v.num (e.low.bal); v.num (e.low.sub);
    v.flag (e.mb.on); for (auto& x : e.mb.x) v.num (x);
    for (auto& p : e.mb.b) { v.num (p.th); v.num (p.ra); v.num (p.at); v.num (p.re); v.num (p.g); }
    v.flag (e.warm.on); v.choice (e.warm.mode); v.num (e.warm.drive); v.num (e.warm.tone); v.num (e.warm.dry); v.num (e.warm.wet); for (auto& a : e.warm.amt) v.num (a);
    v.flag (e.warm.foOn); v.choice (e.warm.foMode); v.num (e.warm.foF); v.num (e.warm.foQ); v.num (e.warm.foDrive); v.num (e.warm.foMix);
    v.flag (e.width.on); for (auto& w : e.width.w) v.num (w); for (auto& x : e.width.x) v.num (x);
    v.flag (e.max.on); v.choice (e.max.mode); v.num (e.max.gain); v.num (e.max.clip); v.num (e.max.ceil); v.num (e.max.chr);
    v.flag (e.reb.on); for (auto& g : e.reb.g) v.num (g); for (auto& g : e.reb.pc) v.num (g);
    v.flag (e.res.on); v.num (e.res.depth); v.num (e.res.sharp); v.num (e.res.lo); v.num (e.res.hi); v.num (e.res.att); v.num (e.res.rel);
    v.flag (e.tr.on); v.num (e.tr.punch); v.num (e.tr.sus); v.num (e.tr.dry); v.num (e.tr.wet);
    v.num (e.low.punch);
}

// copies the parameter values into the engine (order follows the table in Parameters.h)
void NineLivesProcessor::pull()
{
    Reader r { raw }; walk (engine, r);
    std::sort (engine.mb.x, engine.mb.x + 3); std::sort (engine.width.x, engine.width.x + 3);
    jassert (r.i == engineCount);
}

void NineLivesProcessor::processBlock (juce::AudioBuffer<float>& buf, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals nd;
    if (buf.getNumChannels() < 2) return;
    pull();
    { // keep the last 40 seconds of what comes in (before the engine) for the assistant
        const int n = buf.getNumSamples(), len = (int) capL.size();
        if (len > 0) { int pos = capPos.load (std::memory_order_relaxed); const float* l = buf.getReadPointer (0); const float* r = buf.getReadPointer (1);
            for (int i = 0; i < n; ++i) { capL[(size_t) pos] = l[i]; capR[(size_t) pos] = r[i]; if (++pos >= len) pos = 0; }
            capPos.store (pos, std::memory_order_relaxed); capFill.store (std::min (len, capFill.load (std::memory_order_relaxed) + n), std::memory_order_relaxed); }
    }
    if (resetLoudness.exchange (false)) { engine.loud.reset(); engine.tp.peak = 0; }
    engine.inPk[0] = engine.inPk[1] = engine.outPk[0] = engine.outPk[1] = 0; engine.max.lim.minG = 1; engine.max.shave = 1; for (auto& v : engine.reb.pk) v = 0;
    engine.process (buf.getWritePointer (0), buf.getWritePointer (1), buf.getNumSamples());
    for (int c = 0; c < 2; ++c) { inPk[c] = std::max (inPk[c].load(), engine.inPk[c]); outPk[c] = std::max (outPk[c].load(), engine.outPk[c]); }
    lufsM = engine.loud.mom; lufsS = engine.loud.shortT; lufsI = engine.loud.integ; truePk = engine.tp.peak;
    for (int i = 0; i < 4; ++i) rebLv[i] = std::max (rebLv[i].load(), engine.reb.pk[i]);
    for (int k = 0; k < nl::SofterPaws::N; ++k) { resLv[k] = engine.res.lv[k]; resRed[k] = engine.res.red[k]; }
    clawGr[0] = engine.tr.c1.gr; clawGr[1] = engine.tr.c2.gr;
    limGr = std::min (limGr.load(), engine.max.lim.minG); clipShave = std::max (clipShave.load(), engine.max.shave);
}


// ---------------------------------------------------------------- assistant
void NineLivesProcessor::setParamIndex (size_t i, float value)
{
    if (auto* p = apvts.getParameter (params()[i].id)) { p->beginChangeGesture(); p->setValueNotifyingHost (p->convertTo0to1 (value)); p->endChangeGesture(); }
}

void NineLivesProcessor::learnStart (bool fresh)
{
    if (learnState.load() == 1) return;
    if (worker) { if (worker->joinable()) worker->join(); worker.reset(); }
    nl::as::Buf track; track.fs = sampleRate;
    if (fresh || ! haveWin.load())
    {
        const int fill = capFill.load(), len = (int) capL.size(), pos = capPos.load();
        if (fill < (int) (sampleRate * 2.0)) { setMessage ("Play your song through the plugin first, then press Learn. It needs at least 2 seconds of sound."); return; }
        track.L.resize ((size_t) fill); track.R.resize ((size_t) fill);
        for (int i = 0; i < fill; ++i) { const int j = (pos - fill + i + 2 * len) % len; track.L[(size_t) i] = capL[(size_t) j]; track.R[(size_t) i] = capR[(size_t) j]; }
    }
    auto eng = std::make_unique<nl::Engine>(); { Reader r { raw }; walk (*eng, r); }
    if (fresh) { learnPrev.clear(); Collector c { learnPrev }; walk (*eng, c); }
    nl::as::Macros ma;
    ma.lufs = v ("ma_lufs"); ma.tone = v ("ma_tone"); ma.dyn = v ("ma_dyn"); ma.width = v ("ma_width"); ma.clarity = v ("ma_clarity"); ma.warmth = v ("ma_warmth");
    ma.low = v ("ma_low"); ma.vocal = v ("ma_vocal"); ma.presence = v ("ma_presence"); ma.strength = v ("ma_strength"); ma.style = (int) v ("ma_style");
    ma.reb = v ("ma_inc_reb") > 0.5f; ma.eq = v ("ma_inc_eq") > 0.5f; ma.res = v ("ma_inc_res") > 0.5f; ma.lowEnd = v ("ma_inc_low") > 0.5f; ma.mb = v ("ma_inc_mb") > 0.5f;
    ma.tr = v ("ma_inc_tr") > 0.5f; ma.warm = v ("ma_inc_warm") > 0.5f; ma.wid = v ("ma_inc_width") > 0.5f; ma.max = v ("ma_inc_max") > 0.5f;
    const nl::as::Target tgt = nl::as::genreTarget ((int) v ("ma_target"));
    const bool useFresh = fresh || ! haveWin.load();
    learnState = 1; setMessage ("Listening to the loudest part...");
    worker = std::make_unique<std::thread> ([this, track = std::move(track), e = std::move (eng), ma, tgt, useFresh]() mutable
    {
        using namespace nl::as;
        if (useFresh) { const double secs = 10.0; const size_t from = loudestWindow (track, secs); lastWin = slice (track, from, (size_t) (secs * track.fs)); haveWin = false; }
        const Analysis a = analyze (lastWin);
        if (! a.ok) { setMessage ("The track is too quiet to learn from. Play the loud part and try again."); learnOut.clear(); learnState = 2; return; }
        haveWin = true;
        Report rep; rep.genre = genres()[(size_t) guessGenre (a)].name; apply (*e, a, lastWin, tgt, ma, true, rep);
        learnOut.clear(); Collector c { learnOut }; walk (*e, c);
        juce::String m; if (! rep.loudDone) m << "Done. ";
        if (rep.loudDone)
            m << "Done. Master measures " << juce::String (rep.measured, 1) << " LUFS (target " << juce::String (ma.lufs, 1) << "). Maximizer push " << (e->max.gain > 0 ? "+" : "") << juce::String (e->max.gain, 1)
              << " dB, ceiling " << juce::String (e->max.ceil, 1) << " dB. Clipper " << (e->max.clip > 0 ? juce::String ((int) e->max.clip) + "%, shaving up to " + juce::String (rep.stats.clipPk, 1) + " dB off the hits" : juce::String ("off"))
              << ", limiter pulling down " << juce::String (rep.stats.limAvg, 1) << " dB on average (" << juce::String (rep.stats.limMax, 1) << " dB at most). Estimate: " << rep.stats.word << ". ";
        if (rep.fitDone) m << "Tone balance: " << juce::String (rep.fitBefore, 1) << " dB away from the target before, " << juce::String (rep.fitAfter, 1) << " dB after. ";
        m << "Your mix was " << juce::String (a.lufs, 1) << " LUFS, PLR " << juce::String (a.plr, 1) << " dB; it sounds closest to " << rep.genre << " (a guess from the tone balance). Undo learn brings everything back.";
        setMessage (m); learnState = 2;
    });
}

void NineLivesProcessor::learnFinish()
{
    if (learnState.load() != 2) return;
    if (worker && worker->joinable()) worker->join();
    if (learnOut.size() == engineCount) for (size_t i = 0; i < engineCount; ++i) if (std::abs (apvts.getRawParameterValue (params()[i].id)->load() - learnOut[i]) > 1.0e-4f) setParamIndex (i, learnOut[i]);
    learnState = 0;
}

void NineLivesProcessor::learnUndo()
{
    if (learnPrev.size() != engineCount || learnState.load() == 1) return;
    for (size_t i = 0; i < engineCount; ++i) setParamIndex (i, learnPrev[i]);
    learnPrev.clear(); setMessage ("Undone: every module is back as it was before Learn.");
}

void NineLivesProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState(); state.setProperty ("stateVersion", stateVersion, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}
void NineLivesProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size)) if (xml->hasTagName (apvts.state.getType())) apvts.replaceState (juce::ValueTree::fromXml (*xml));
}
juce::AudioProcessorEditor* NineLivesProcessor::createEditor() { return new NineLivesEditor (*this); }
} // namespace ninelives

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ninelives::NineLivesProcessor(); }
