#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace ninelives
{
static constexpr int stateVersion = 1;

NineLivesProcessor::NineLivesProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true).withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "NineLives", makeLayout())
{
    for (const auto& d : params()) raw.push_back (apvts.getRawParameterValue (d.id));
}

bool NineLivesProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainInputChannelSet() == juce::AudioChannelSet::stereo() && l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void NineLivesProcessor::prepareToPlay (double sr, int)
{
    engine.prepare (sr); pull(); engine.reb.prepare (sr); for (auto& v : resLv) v = -120.0f; for (auto& v : resRed) v = 0.0f; engine.max.sg = nl::db2g (engine.max.on ? engine.max.gain : 0.0f);
    setLatencySamples (engine.latency());
}

// copies the parameter values into the engine (order follows the table in Parameters.h)
void NineLivesProcessor::pull()
{
    size_t i = 0; auto f = [&] { return raw[i++]->load (std::memory_order_relaxed); }; auto b = [&] { return f() > 0.5f; };
    auto& e = engine;
    e.eq.on = b(); e.eq.hp = f();
    for (auto& p : e.eq.p) { p.f = f(); p.g = f(); p.q = f(); p.type = (int) f(); p.on = b(); p.dyn = b(); p.th = f(); p.dr = f(); }
    e.low.on = b(); e.low.mono = f(); e.low.bal = f(); e.low.sub = f();
    e.mb.on = b(); for (auto& x : e.mb.x) x = f(); std::sort (e.mb.x, e.mb.x + 3);
    for (auto& p : e.mb.b) { p.th = f(); p.ra = f(); p.at = f(); p.re = f(); p.g = f(); }
    e.warm.on = b(); e.warm.mode = (int) f(); e.warm.drive = f(); e.warm.tone = f(); e.warm.dry = f(); e.warm.wet = f(); for (auto& a : e.warm.amt) a = f();
    e.warm.foOn = b(); e.warm.foMode = (int) f(); e.warm.foF = f(); e.warm.foQ = f(); e.warm.foDrive = f(); e.warm.foMix = f();
    e.width.on = b(); for (auto& w : e.width.w) w = f(); for (auto& x : e.width.x) x = f(); std::sort (e.width.x, e.width.x + 3);
    e.max.on = b(); e.max.mode = (int) f(); e.max.gain = f(); e.max.clip = f(); e.max.ceil = f(); e.max.chr = f();
    e.reb.on = b(); for (auto& g : e.reb.g) g = f(); for (auto& g : e.reb.pc) g = f();
    e.res.on = b(); e.res.depth = f(); e.res.sharp = f(); e.res.lo = f(); e.res.hi = f(); e.res.att = f(); e.res.rel = f();
    e.tr.on = b(); e.tr.punch = f(); e.tr.sus = f(); e.tr.dry = f(); e.tr.wet = f();
    e.low.punch = f();
    jassert (i == raw.size());
}

void NineLivesProcessor::processBlock (juce::AudioBuffer<float>& buf, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals nd;
    if (buf.getNumChannels() < 2) return;
    pull();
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
