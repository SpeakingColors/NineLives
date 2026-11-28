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
    for (const auto& d : params()) { raw.push_back (apvts.getRawParameterValue (d.id)); if (d.mod == "rep") ++repCount; else if (d.mod != "ma") ++engineCount; }
    for (auto& b : noiseBuf) b.assign ((size_t) nl::Repair::kN / 2, 0.0f);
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
struct Reader { const std::vector<std::atomic<float>*>& raw; size_t i = 0; void at (size_t k) { i = k; }
    void num (float& v) { v = raw[i++]->load (std::memory_order_relaxed); } void flag (bool& v) { v = raw[i++]->load (std::memory_order_relaxed) > 0.5f; } void choice (int& v) { v = (int) raw[i++]->load (std::memory_order_relaxed); } };
struct Collector { std::vector<float>& out; void at (size_t) {}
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
    v.at (repStart()); auto& r = e.rep;
    v.flag (r.on); v.flag (r.dnOn); v.num (r.dnAmt); v.num (r.dnSens); v.flag (r.humOn); v.num (r.humF0); v.choice (r.humHarm); v.num (r.humDepth); v.flag (r.clkOn); v.choice (r.clkMode); v.num (r.clkSens); v.flag (r.clipOn);
    v.flag (r.essOn); v.num (r.essAmt); v.num (r.essFreq); v.flag (r.azOn); v.choice (r.azLag); v.flag (r.toneOn); v.num (r.toneDepth); for (auto& f : r.toneF) v.num (f); v.flag (r.verbOn); v.num (r.verbAmt); v.num (r.verbRt); v.flag (r.plosOn); v.num (r.plosAmt);
}

// copies the parameter values into the engine (order follows the table in Parameters.h)
void NineLivesProcessor::pull()
{
    Reader r { raw }; walk (engine, r);
    std::sort (engine.mb.x, engine.mb.x + 3); std::sort (engine.width.x, engine.width.x + 3);
    jassert (r.i == repStart() + repCount);
    { const int n = noiseSize.load(); engine.rep.noise = n > 0 ? noiseBuf[noiseActive.load()].data() : nullptr; engine.rep.noiseBins = n; }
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

void NineLivesProcessor::learnStart (bool fresh, bool repairOnly)
{
    if (learnState.load() == 1) return;
    if (worker) { if (worker->joinable()) worker->join(); worker.reset(); }
    nl::as::Buf track; track.fs = sampleRate;
    if (fresh || ! haveWin.load())
    {
        const int fill = capFill.load(), len = (int) capL.size(), pos = capPos.load();
        if (repairOnly && fill < (int) (sampleRate * 4.0)) { setMessage ("Play your song through the plugin first, then press Scan. It needs at least 4 seconds of sound; the whole song is better, and quiet parts help it hear the noise."); return; }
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
    const bool useFresh = fresh || ! haveWin.load(), doRep = (repairOnly || v ("ma_inc_rep") > 0.5f) && useFresh;
    learnState = 1; setMessage ("Listening to the loudest part...");
    worker = std::make_unique<std::thread> ([this, track = std::move(track), e = std::move (eng), ma, tgt, useFresh, doRep, repairOnly]() mutable
    {
        using namespace nl::as;
        Scan sc; std::vector<Finding> fnd;
        if (doRep) { sc = scanIssues (track); pendNoise = learnNoise (track); }
        if (doRep && repairOnly)
        {
            if (! sc.ok) { setMessage ("The track is too short or too quiet to scan. Play more of it and try again."); learnOut.clear(); learnState = 2; return; }
            fnd = repairFromScan (sc, e->rep, true); { const juce::ScopedLock sl (findLock); findings = fnd; }
            juce::String m = "Scanned " + juce::String (juce::roundToInt (sc.secs)) + " s. "; int n = 0; for (auto& f : fnd) if (f.need) { m << (n++ ? ", " : "Found: ") << juce::String (f.title); }
            if (! n) m << "Nothing that needs repair was found. "; else m << ". Those Repair tools are switched on; check them by ear and turn down anything that bites. ";
            m << "Noise profile learned. Undo brings back the old Repair settings."; learnOut.clear(); Collector c { learnOut }; walk (*e, c); setMessage (m); learnState = 2; return;
        }
        if (useFresh) { const double secs = 10.0; const size_t from = loudestWindow (track, secs); lastWin = slice (track, from, (size_t) (secs * track.fs)); haveWin = false; }
        const Analysis a = analyze (lastWin);
        if (! a.ok) { setMessage ("The track is too quiet to learn from. Play the loud part and try again."); learnOut.clear(); learnState = 2; return; }
        haveWin = true;
        Report rep; rep.genre = genres()[(size_t) guessGenre (a)].name; apply (*e, a, lastWin, tgt, ma, true, rep);
        if (doRep && sc.ok) { fnd = repairFromScan (sc, e->rep, true); const juce::ScopedLock sl (findLock); findings = fnd; }
        learnOut.clear(); Collector c { learnOut }; walk (*e, c);
        juce::String m; if (! rep.loudDone) m << "Done. ";
        if (rep.loudDone)
            m << "Done. Master measures " << juce::String (rep.measured, 1) << " LUFS (target " << juce::String (ma.lufs, 1) << "). Maximizer push " << (e->max.gain > 0 ? "+" : "") << juce::String (e->max.gain, 1)
              << " dB, ceiling " << juce::String (e->max.ceil, 1) << " dB. Clipper " << (e->max.clip > 0 ? juce::String ((int) e->max.clip) + "%, shaving up to " + juce::String (rep.stats.clipPk, 1) + " dB off the hits" : juce::String ("off"))
              << ", limiter pulling down " << juce::String (rep.stats.limAvg, 1) << " dB on average (" << juce::String (rep.stats.limMax, 1) << " dB at most). Estimate: " << rep.stats.word << ". ";
        if (rep.fitDone) m << "Tone balance: " << juce::String (rep.fitBefore, 1) << " dB away from the target before, " << juce::String (rep.fitAfter, 1) << " dB after. ";
        if (doRep && sc.ok) { int n = 0; for (auto& f : fnd) if (f.need) { m << (n++ ? ", " : "Repair found: ") << juce::String (f.title); } m << (n ? ". " : "Repair found nothing to fix. "); }
        m << "Your mix was " << juce::String (a.lufs, 1) << " LUFS, PLR " << juce::String (a.plr, 1) << " dB; it sounds closest to " << rep.genre << " (a guess from the tone balance). Undo learn brings everything back.";
        setMessage (m); learnState = 2;
    });
}

void NineLivesProcessor::learnFinish()
{
    if (learnState.load() != 2) return;
    if (worker && worker->joinable()) worker->join();
    const size_t total = engineCount + repCount; auto pidx = [this] (size_t k) { return k < engineCount ? k : repStart() + (k - engineCount); };
    if (learnOut.size() == total) for (size_t k = 0; k < total; ++k) { const size_t i = pidx (k); if (std::abs (apvts.getRawParameterValue (params()[i].id)->load() - learnOut[k]) > 1.0e-4f) setParamIndex (i, learnOut[k]); }
    if (pendNoise.size() == noiseBuf[0].size())
    {
        const int nx = (noiseActive.load() + 1) % 3; noiseBuf[nx] = pendNoise; noiseActive = nx; noiseSize = (int) pendNoise.size();
        juce::MemoryBlock mb (pendNoise.data(), pendNoise.size() * sizeof (float)); apvts.state.setProperty ("noise", mb.toBase64Encoding(), nullptr); pendNoise.clear();
    }
    learnState = 0;
}

void NineLivesProcessor::learnUndo()
{
    const size_t total = engineCount + repCount; if (learnPrev.size() != total || learnState.load() == 1) return;
    for (size_t k = 0; k < total; ++k) setParamIndex (k < engineCount ? k : repStart() + (k - engineCount), learnPrev[k]);
    learnPrev.clear(); setMessage ("Undone: every module is back as it was before Learn.");
}

void NineLivesProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState(); state.setProperty ("stateVersion", stateVersion, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}
void NineLivesProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size)) if (xml->hasTagName (apvts.state.getType())) { apvts.replaceState (juce::ValueTree::fromXml (*xml)); loadNoise (apvts.state.getProperty ("noise").toString()); }
}
void NineLivesProcessor::loadNoise (const juce::String& b64)
{
    if (b64.isEmpty()) return; juce::MemoryBlock mb; if (! mb.fromBase64Encoding (b64) || mb.getSize() != noiseBuf[0].size() * sizeof (float)) return;
    const int nx = (noiseActive.load() + 1) % 3; std::memcpy (noiseBuf[nx].data(), mb.getData(), mb.getSize()); noiseActive = nx; noiseSize = (int) noiseBuf[0].size();
}
juce::AudioProcessorEditor* NineLivesProcessor::createEditor() { return new NineLivesEditor (*this); }
} // namespace ninelives

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ninelives::NineLivesProcessor(); }
