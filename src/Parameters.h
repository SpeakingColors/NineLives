// Every plugin parameter in one table. Ids are stable: never rename or reuse one (old projects must keep loading).
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <vector>
#include "nl/Assistant.h"

namespace ninelives
{
enum Kind { Lin, Log, Bool, Choice };
struct PD { juce::String id, name, mod; float mn, mx, def; Kind kind; juce::String unit; juce::StringArray choices; juce::String tip; juce::String col; };

inline const std::vector<PD>& params();
inline size_t repStart() { static const size_t i = [] { size_t k = 0; for (const auto& d : params()) { if (d.id == "rep_on") return k; ++k; } return (size_t) 0; }(); return i; }
inline const std::vector<PD>& params()
{
    static const std::vector<PD> v = []
    {
        std::vector<PD> p;
        const char* pink = "ff1383", *mint = "02ebba", *yel = "ffd23f", *sky = "6cc9f5", *orchid = "a43dff";
        // EQ
        p.push_back ({ "eq_on", "EQ on", "eq", 0, 1, 1, Bool, "", {}, "Turn the EQ on or off.", mint });
        p.push_back ({ "eq_hp", "Low cut", "eq", 15, 60, 15, Lin, "Hz", {}, "Steep low cut (24 dB/oct) to remove rumble you cannot hear. Off at the far left.", mint });
        static const float f0[8] = { 45, 110, 250, 550, 1200, 2600, 5200, 11000 };
        for (int i = 0; i < 8; ++i)
        {
            const juce::String b = "eq" + juce::String (i + 1) + "_", n = "Band " + juce::String (i + 1) + " ";
            p.push_back ({ b + "f", n + "freq", "eq", 20, 20000, f0[i], Log, "Hz", {}, "Centre frequency of this band.", mint });
            p.push_back ({ b + "g", n + "gain", "eq", -12, 12, 0, Lin, "dB", {}, "Boost or cut in dB (the band at rest).", yel });
            p.push_back ({ b + "q", n + "Q", "eq", 0.3f, 6, i == 0 || i == 7 ? 0.7f : 0.9f, Log, "", {}, "Width of the band: low Q is wide, high Q is narrow.", mint });
            p.push_back ({ b + "type", n + "shape", "eq", 0, 2, i == 0 ? 1.0f : i == 7 ? 2.0f : 0.0f, Choice, "", { "Bell", "Low shelf", "High shelf" }, "Shape of this band.", mint });
            p.push_back ({ b + "on", n + "on", "eq", 0, 1, 1, Bool, "", {}, "Turn this band on or off.", mint });
            p.push_back ({ b + "dyn", n + "dynamic", "eq", 0, 1, 0, Bool, "", {}, "Dynamic band: the Range is added only when this band gets louder than the Threshold.", pink });
            p.push_back ({ b + "th", n + "threshold", "eq", -60, 0, -24, Lin, "dB", {}, "Band level (dBFS) above which the dynamic band starts to act. The full Range is reached 10 dB above it.", pink });
            p.push_back ({ b + "dr", n + "range", "eq", -12, 12, -4, Lin, "dB", {}, "What the dynamic band adds or removes on top of Gain once the band is louder than the Threshold.", pink });
        }
        // Low End
        p.push_back ({ "low_on", "Low End on", "low", 0, 1, 1, Bool, "", {}, "Turn Low End on or off.", mint });
        p.push_back ({ "low_mono", "Mono below", "low", 20, 300, 110, Log, "Hz", {}, "Everything below this frequency becomes mono, so kick and bass stay solid in clubs and on phones.", sky });
        p.push_back ({ "low_bal", "Balance", "low", -6, 6, 0, Lin, "dB", {}, "More or less low end below the mono frequency.", yel });
        p.push_back ({ "low_sub", "Sub", "low", -6, 6, 0, Lin, "dB", {}, "Deep sub weight around 48 Hz.", yel });
        // MultiPaw
        p.push_back ({ "mb_on", "MultiPaw on", "mb", 0, 1, 0, Bool, "", {}, "Turn the 4-band compressor on or off.", mint });
        static const float xd[3] = { 120, 800, 5000 }; static const char* xn[3] = { "Low / Low mid", "Low mid / High mid", "High mid / High" };
        for (int i = 0; i < 3; ++i) p.push_back ({ "mb_x" + juce::String (i + 1), xn[i], "mb", 40, 16000, xd[i], Log, "Hz", {}, "Split point between two bands. Linkwitz-Riley 24 dB/oct, the bands add up flat.", sky });
        static const char* bn[4] = { "Low", "Low mid", "High mid", "High" }; static const float at[4] = { 30, 20, 10, 5 }, re[4] = { 200, 150, 100, 80 };
        for (int i = 0; i < 4; ++i)
        {
            const juce::String b = "mb" + juce::String (i + 1) + "_", n = juce::String (bn[i]) + " ";
            p.push_back ({ b + "th", n + "threshold", "mb", -60, 0, -24, Lin, "dB", {}, "Level where this band starts to be compressed.", pink });
            p.push_back ({ b + "ra", n + "ratio", "mb", 1, 10, 2, Log, ":1", {}, "How hard it compresses above the threshold.", mint });
            p.push_back ({ b + "at", n + "attack", "mb", 0.5f, 100, at[i], Log, "ms", {}, "How fast it grabs. Slower lets the hits through.", mint });
            p.push_back ({ b + "re", n + "release", "mb", 20, 1000, re[i], Log, "ms", {}, "How fast it lets go.", mint });
            p.push_back ({ b + "g", n + "gain", "mb", -12, 12, 0, Lin, "dB", {}, "Level of this band after compression.", yel });
        }
        // Warmth
        p.push_back ({ "warm_on", "Warmth on", "warm", 0, 1, 0, Bool, "", {}, "Turn Warmth on or off.", mint });
        p.push_back ({ "warm_mode", "Colour", "warm", 0, 2, 0, Choice, "", { "Tape", "Tube", "Transistor" }, "Tape: soft and round. Tube: warm even harmonics. Transistor: firmer edge.", yel });
        p.push_back ({ "warm_drive", "Drive", "warm", 0, 100, 15, Lin, "%", {}, "How hard the colour stage is driven. Level is matched, so it does not just get louder.", yel });
        p.push_back ({ "warm_tone", "Tone", "warm", -6, 6, 0, Lin, "dB", {}, "Darker or brighter top after the colour.", mint });
        p.push_back ({ "warm_dry", "Dry", "warm", 0, 100, 50, Lin, "%", {}, "Level of the clean signal.", sky });
        p.push_back ({ "warm_wet", "Wet", "warm", 0, 100, 50, Lin, "%", {}, "Level of the coloured signal.", mint });
        for (int i = 0; i < 4; ++i) p.push_back ({ "warm_amt" + juce::String (i + 1), juce::String (bn[i]) + " colour", "warm", 0, 200, 100, Lin, "%", {}, "How much colour this band gets, as a percent of Drive. 0% leaves the band clean (often best for the sub). Bands split at 120 Hz, 800 Hz and 5 kHz.", orchid });
        p.push_back ({ "warm_fo_on", "Focus", "warm", 0, 1, 0, Bool, "", {}, "Focus: colours one narrow area only and leaves everything else alone.", pink });
        p.push_back ({ "warm_fo_mode", "Focus colour", "warm", 0, 2, 1, Choice, "", { "Tape", "Tube", "Transistor" }, "Colour type of the focus band.", yel });
        p.push_back ({ "warm_fo_f", "Focus freq", "warm", 40, 16000, 3000, Log, "Hz", {}, "Centre of the area that gets coloured.", mint });
        p.push_back ({ "warm_fo_q", "Focus width", "warm", 0.5f, 12, 3, Log, "Q", {}, "How narrow the area is: high Q = very narrow and precise.", mint });
        p.push_back ({ "warm_fo_drive", "Focus drive", "warm", 0, 100, 40, Lin, "%", {}, "How hard this area is driven.", yel });
        p.push_back ({ "warm_fo_mix", "Focus amount", "warm", 0, 100, 50, Lin, "%", {}, "How much of the added colour is mixed in.", mint });
        // Width
        p.push_back ({ "width_on", "Width on", "width", 0, 1, 1, Bool, "", {}, "Turn Width on or off.", mint });
        for (int i = 0; i < 4; ++i) p.push_back ({ "width_w" + juce::String (i + 1), juce::String (bn[i]) + " width", "width", 0, 200, i ? 100.0f : 0.0f, Lin, "%", {}, "0% = mono, 100% = unchanged, 200% = twice as wide. Keep the low band mono for clubs.", orchid });
        for (int i = 0; i < 3; ++i) p.push_back ({ "width_x" + juce::String (i + 1), xn[i], "width", 40, 16000, xd[i], Log, "Hz", {}, "Split point between two width bands.", sky });
        // Maximizer
        p.push_back ({ "max_on", "Maximizer on", "max", 0, 1, 1, Bool, "", {}, "Turn the Maximizer on or off.", mint });
        p.push_back ({ "max_mode", "Character", "max", 0, 3, 0, Choice, "", { "Clean", "Punch", "Loud", "Warm" }, "Clean: transparent. Punch: keeps more transient. Loud: fastest, maximum level. Warm: soft knee clip, rounder.", yel });
        p.push_back ({ "max_gain", "Push", "max", -12, 24, 0, Lin, "dB", {}, "How hard the track is pushed into the clipper and the lookahead limiter.", pink });
        p.push_back ({ "max_clip", "Clip", "max", 0, 100, 0, Lin, "%", {}, "Clipper before the limiter. 0% = off: only the lookahead limiter works (cleanest). Higher = the tops of the hits are shaved off so the limiter has less to do: louder and punchier, but more crunch.", pink });
        p.push_back ({ "max_ceil", "Ceiling", "max", -3, 0, -1, Lin, "dB", {}, "Highest level the output may reach. -1.0 dB is safe for streaming conversions.", yel });
        p.push_back ({ "max_char", "Release", "max", 0, 100, 50, Lin, "%", {}, "Fast release = louder and more aggressive; slow = smoother.", mint });
        // Rebalance (stand-in split, order: vocals, drums, bass, other)
        p.push_back ({ "reb_on", "Rebalance on", "reb", 0, 1, 1, Bool, "", {}, "Turn Rebalance on or off.", mint });
        static const char* rn[4] = { "Vocals", "Drums", "Bass", "Other" }; static const char* rid[4] = { "v", "d", "b", "o" };
        for (int i = 0; i < 4; ++i) p.push_back ({ "reb_" + juce::String (rid[i]), juce::String (rn[i]), "reb", -12, 12, 0, Lin, "dB", {}, "Turn this part up or down. Bass is under 150 Hz, vocals are the centre between 250 Hz and 5 kHz, drums are the top end, other is the rest. This is a simple split until the stem model is in.", yel });
        for (int i = 0; i < 4; ++i) p.push_back ({ "reb_p" + juce::String (rid[i]), juce::String (rn[i]) + " punch", "reb", 0, 100, 0, Lin, "%", {}, "More attack on this part: a slow compressor lets the hit through and lifts it.", pink });
        // Softer Paws
        p.push_back ({ "res_on", "Softer Paws on", "res", 0, 1, 0, Bool, "", {}, "Turn Softer Paws on or off.", mint });
        p.push_back ({ "res_depth", "Depth", "res", 0, 100, 30, Lin, "%", {}, "How much of a harsh resonance is pulled down (at most 9 dB). Only what pokes out is touched.", pink });
        p.push_back ({ "res_sharp", "Sharpness", "res", 0, 100, 50, Lin, "%", {}, "Higher = narrower cuts that leave the neighbours alone; lower = wider, gentler cuts.", mint });
        p.push_back ({ "res_lo", "Focus low", "res", 40, 8000, 250, Log, "Hz", {}, "Lowest frequency Softer Paws looks at.", sky });
        p.push_back ({ "res_hi", "Focus high", "res", 200, 20000, 12000, Log, "Hz", {}, "Highest frequency Softer Paws looks at.", sky });
        p.push_back ({ "res_att", "Attack", "res", 5, 200, 20, Log, "ms", {}, "How fast a cut grows when a peak appears.", mint });
        p.push_back ({ "res_rel", "Release", "res", 30, 1000, 150, Log, "ms", {}, "How fast a cut lets go when the peak is gone.", mint });
        // ClawShaper
        p.push_back ({ "tr_on", "ClawShaper on", "tr", 0, 1, 0, Bool, "", {}, "Turn ClawShaper on or off.", mint });
        p.push_back ({ "tr_punch", "Punch", "tr", 0, 100, 0, Lin, "%", {}, "More attack on hits (kick, snare, plucks).", pink });
        p.push_back ({ "tr_sus", "Sustain", "tr", 0, 100, 0, Lin, "%", {}, "More body and tail between hits.", pink });
        p.push_back ({ "tr_dry", "Dry", "tr", 0, 100, 0, Lin, "%", {}, "Level of the untouched signal mixed back in.", sky });
        p.push_back ({ "tr_wet", "Wet", "tr", 0, 100, 100, Lin, "%", {}, "Level of the shaped signal.", mint });
        p.push_back ({ "low_punch", "Punch", "low", 0, 100, 0, Lin, "%", {}, "Tightens and punches the mono lows: a gentle compressor on everything below the mono frequency. 0 leaves the lows alone.", pink }); // added after the first release: appended so old saves keep loading
        // Assistant (group "ma"): what the person asks for. Not read by the sound engine; appended after the engine parameters so old saves keep loading.
        { juce::StringArray g; for (const auto& x : nl::as::genres()) g.add (x.name);
          p.push_back ({ "ma_target", "Target", "ma", 0, (float) g.size() - 1.0f, 0, Choice, "", g, "The sound to aim for. The genre targets are a starting point made from a formula (a rule of thumb), not a measurement.", mint }); }
        p.push_back ({ "ma_lufs", "Loudness", "ma", -16, -4, -9, Lin, "LUFS", {}, "How loud the master will be (integrated LUFS). Streaming apps turn loud songs down to about -14; clubs and hard dance often sit between -8 and -5. Moves the Maximizer.", pink });
        p.push_back ({ "ma_tone", "Tone match", "ma", 0, 100, 80, Lin, "%", {}, "How closely the EQ follows the target tone balance. 0 = leave the tone alone.", mint });
        p.push_back ({ "ma_dyn", "Dynamics match", "ma", 0, 100, 50, Lin, "%", {}, "How closely MultiPaw matches the punch and density of the target (peak to loudness ratio).", mint });
        p.push_back ({ "ma_width", "Width match", "ma", 0, 100, 50, Lin, "%", {}, "How closely the Width module matches the stereo width of the target, per band. The low end stays mono.", mint });
        p.push_back ({ "ma_clarity", "Clarity", "ma", 0, 100, 30, Lin, "%", {}, "Softer Paws depth: calms harsh, ringing frequencies only when they poke out.", mint });
        p.push_back ({ "ma_warmth", "Warmth", "ma", 0, 100, 20, Lin, "%", {}, "Gentle saturation for weight and glue.", yel });
        p.push_back ({ "ma_low", "Low end", "ma", -6, 6, 0, Lin, "dB", {}, "More or less bass weight, on top of the match.", yel });
        p.push_back ({ "ma_vocal", "Vocals", "ma", -6, 6, 0, Lin, "dB", {}, "Push only the vocal forward or tuck it back (Rebalance). Fine tune it on the Rebalance page.", yel });
        p.push_back ({ "ma_presence", "Presence", "ma", -6, 6, 0, Lin, "dB", {}, "Brings vocals and leads forward (around 3 kHz) or tucks them back.", yel });
        p.push_back ({ "ma_strength", "Strength", "ma", 0, 100, 100, Lin, "%", {}, "Overall strength of every match move.", mint });
        p.push_back ({ "ma_style", "Style", "ma", 0, 2, 1, Choice, "", { "Cozy", "Balanced", "Bright" }, "Cozy: warmer, a bit darker top, more saturation. Balanced: follows the target. Bright: more air and sparkle, less saturation.", sky });
        for (const char* m : { "reb", "eq", "res", "low", "mb", "tr", "warm", "width", "max" })
            p.push_back ({ juce::String ("ma_inc_") + m, juce::String ("Assistant may set ") + m, "ma", 0, 1, 1, Bool, "", {}, "Let the assistant set this module. Switch it off to leave the module exactly as you set it.", mint });
        // Repair (group "rep"): appended after the assistant group so old saves keep loading; read by the engine walker after the engine parameters
        p.push_back ({ "rep_on", "Repair on", "rep", 0, 1, 0, Bool, "", {}, "Turn the whole Repair stage on or off. It runs first, before everything else, and always adds the same small delay, so switching tools never changes the latency.", mint });
        p.push_back ({ "rep_dn_on", "De-noise on", "rep", 0, 1, 0, Bool, "", {}, "Lowers steady background noise (hiss, fans, room tone). It learns the noise of your track first: press Scan my track.", mint });
        p.push_back ({ "rep_dn_amt", "Reduce", "rep", 0, 30, 12, Lin, "dB", {}, "How far the noise is turned down. Small values sound natural; large ones can sound watery.", pink });
        p.push_back ({ "rep_dn_sens", "Sensitivity", "rep", 0, 100, 50, Lin, "%", {}, "Higher takes out more noise but may dull quiet detail.", mint });
        p.push_back ({ "rep_hum_on", "De-hum on", "rep", 0, 1, 0, Bool, "", {}, "Narrow notches at the mains hum and its harmonics.", mint });
        p.push_back ({ "rep_hum_f0", "Hum frequency", "rep", 30, 130, 60, Lin, "Hz", {}, "Base frequency of the hum: 50 Hz (Europe) or 60 Hz (North America).", sky });
        p.push_back ({ "rep_hum_harm", "Harmonics", "rep", 1, 8, 6, Lin, "int", {}, "How many multiples of the base frequency are notched.", mint });
        p.push_back ({ "rep_hum_depth", "Depth", "rep", 0, 40, 30, Lin, "dB", {}, "How deep the notches are.", pink });
        p.push_back ({ "rep_clk_on", "De-click on", "rep", 0, 1, 0, Bool, "", {}, "Finds clicks and pops and rebuilds the audio under them.", mint });
        p.push_back ({ "rep_clk_mode", "Mode", "rep", 0, 1, 0, Choice, "", { "Click", "Crackle" }, "Click: loud single pops. Crackle: dense small ticks (vinyl, bad cables).", sky });
        p.push_back ({ "rep_clk_sens", "Sensitivity", "rep", 0, 100, 50, Lin, "%", {}, "Higher catches smaller clicks but may touch real transients.", mint });
        p.push_back ({ "rep_clip_on", "De-clip on", "rep", 0, 1, 0, Bool, "", {}, "Rebuilds the flat tops of clipped peaks. It reshapes the peak, so check by ear.", mint });
        p.push_back ({ "rep_ess_on", "De-ess on", "rep", 0, 1, 0, Bool, "", {}, "Turns harsh S and hat sounds down when the top end gets too strong.", mint });
        p.push_back ({ "rep_ess_amt", "Reduce", "rep", 0, 12, 6, Lin, "dB", {}, "Most the de-esser takes off.", pink });
        p.push_back ({ "rep_ess_freq", "Start at", "rep", 3000, 12000, 6000, Log, "Hz", {}, "Where the sharp range starts.", sky });
        p.push_back ({ "rep_az_on", "Azimuth on", "rep", 0, 1, 0, Bool, "", {}, "Lines the left and right channels up in time (old tape, bad recordings).", mint });
        p.push_back ({ "rep_az_lag", "Offset", "rep", -60, 60, 0, Lin, "smp", {}, "Samples the right side is late (plus) or early (minus). The scan measures it.", sky });
        p.push_back ({ "rep_tone_on", "Whines on", "rep", 0, 1, 0, Bool, "", {}, "Narrow notches at steady whines (screens, chargers, gear). Set up to four frequencies; 0 = off.", mint });
        p.push_back ({ "rep_tone_depth", "Depth", "rep", 0, 40, 30, Lin, "dB", {}, "How deep the whine notches are.", pink });
        for (int i = 1; i <= 4; ++i) p.push_back ({ "rep_tone_f" + juce::String (i), "Whine " + juce::String (i), "rep", 0, 20000, 0, Lin, "Hz", {}, "Frequency of a steady whine. 0 = not used.", sky });
        p.push_back ({ "rep_verb_on", "De-reverb on", "rep", 0, 1, 0, Bool, "", {}, "Turns down the room tail that trails behind sounds.", mint });
        p.push_back ({ "rep_verb_amt", "Reduce", "rep", 0, 100, 40, Lin, "%", {}, "How much of the room tail is removed.", pink });
        p.push_back ({ "rep_verb_rt", "Room time", "rep", 0.2f, 3.0f, 1.2f, Lin, "s", {}, "About how long the room rings (time to fall by 60 dB).", sky });
        p.push_back ({ "rep_plos_on", "Plosives on", "rep", 0, 1, 0, Bool, "", {}, "Tames low thumps from P and B sounds or wind. Meant for voice recordings.", mint });
        p.push_back ({ "rep_plos_amt", "Reduce", "rep", 0, 20, 12, Lin, "dB", {}, "How much the thump is turned down.", pink });
        p.push_back ({ "ma_inc_rep", "Assistant may set Repair", "ma", 0, 1, 1, Bool, "", {}, "Let Learn scan your track and set the Repair tools it finds a need for (noise, hum, clicks, clipping, whines, timing). Switch off to keep Repair as you set it.", mint });
        // Header buttons (group "io"): appended last, not part of presets, history or Learn
        p.push_back ({ "io_byp", "Bypass", "io", 0, 1, 0, Bool, "", {}, "Bypass the whole chain (hear your mix as it comes in, with the same delay).", mint });
        p.push_back ({ "io_gm", "Gain Match", "io", 0, 1, 0, Bool, "", {}, "Gain Match: plays the master at the same loudness as your mix, so you judge the sound and not the volume. The export is not affected.", mint });
        return p;
    }();
    return v;
}

inline juce::AudioProcessorValueTreeState::ParameterLayout makeLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    for (const auto& d : params())
    {
        const juce::ParameterID pid { d.id, 1 };
        if (d.kind == Bool) l.add (std::make_unique<juce::AudioParameterBool> (pid, d.name, d.def > 0.5f));
        else if (d.kind == Choice) l.add (std::make_unique<juce::AudioParameterChoice> (pid, d.name, d.choices, (int) d.def));
        else
        {
            juce::NormalisableRange<float> r (d.mn, d.mx); if (d.unit == "int" || d.unit == "smp") r = juce::NormalisableRange<float> (d.mn, d.mx, 1.0f);
            if (d.kind == Log) r.setSkewForCentre (std::sqrt (d.mn * d.mx));
            const juce::String unit = d.unit;
            l.add (std::make_unique<juce::AudioParameterFloat> (pid, d.name, r, d.def, juce::AudioParameterFloatAttributes()
                .withLabel (unit)
                .withStringFromValueFunction ([unit] (float v, int) {
                    if (unit == "Hz" && v < 1.0f) return juce::String ("off");
                    if (unit == "int") return juce::String (juce::roundToInt (v));
                    if (unit == "smp") return juce::String (juce::roundToInt (v)) + " smp";
                    if (unit == "s") return juce::String (v, 1) + " s";
                    if (unit == "Hz") return v >= 1000.0f ? juce::String (v / 1000.0f, v >= 10000.0f ? 1 : 2) + " kHz" : juce::String (juce::roundToInt (v)) + " Hz";
                    if (unit == "dB") return (v > 0.04f ? "+" : "") + juce::String (v, 1) + " dB";
                    if (unit == "%") return juce::String (juce::roundToInt (v)) + "%";
                    if (unit == "LUFS") return juce::String (v, 1) + " LUFS";
                    if (unit == "ms") return (v < 10.0f ? juce::String (v, 1) : juce::String (juce::roundToInt (v))) + " ms";
                    if (unit == ":1") return juce::String (v, 1) + ":1";
                    return juce::String (v, 2); })));
        }
    }
    return l;
}
} // namespace ninelives
