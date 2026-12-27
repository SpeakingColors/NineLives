// The files Nine Lives keeps in your user folder: your presets, module presets, targets, stars and window settings.
// Every change reads the file again first, so two open windows do not overwrite each other. Nothing is sent anywhere.
#pragma once
#include "PluginProcessor.h"

namespace ninelives
{
struct Library
{
    juce::Array<juce::var> targets, presets; juce::var modPresets; juce::StringArray stars; juce::var settings;
    static juce::File& folderOverride() { static juce::File f; return f; } // tests and the picture tool only
    static juce::File folder()
    {
        if (folderOverride() != juce::File()) return folderOverride();
        auto f = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
       #if JUCE_MAC
        f = f.getChildFile ("Application Support");
       #endif
        return f.getChildFile ("Studio 87").getChildFile ("Nine Lives");
    }
    static juce::var read (const char* name) { return juce::JSON::parse (folder().getChildFile (name).loadFileAsString()); }
    static bool write (const char* name, const juce::var& v) { return folder().createDirectory().wasOk() && folder().getChildFile (name).replaceWithText (juce::JSON::toString (v)); }
    static juce::var obj (std::initializer_list<std::pair<const char*, juce::var>> l) { auto* o = new juce::DynamicObject(); for (auto& p : l) o->setProperty (p.first, p.second); return juce::var (o); }

    // ---- checks: a file from someone else can never bring in anything but plain names and numbers
    static bool validTarget (const juce::var& t)
    {
        const auto* b = t["bands"].getArray(); if (! t["name"].isString() || ! t["id"].isString() || b == nullptr || b->size() != nl::as::NB) return false;
        for (const auto& x : *b) if (! (x.isDouble() || x.isInt()) || ! std::isfinite ((double) x) || std::abs ((double) x) > 200.0) return false;
        const double l = t["lufs"], p = t["plr"]; return std::isfinite (l) && l > -60 && l < 3 && std::isfinite (p) && p >= 0 && p < 60;
    }
    static juce::var cleanTarget (const juce::var& t)
    {
        juce::Array<juce::var> bands, side, tags; for (const auto& x : *t["bands"].getArray()) bands.add ((double) x);
        const auto* s = t["side"].getArray(); for (int i = 0; i < 4; ++i) side.add (s != nullptr && i < s->size() ? juce::jlimit (0.0, 4.0, (double) (*s)[i]) : 0.2);
        if (const auto* g = t["tags"].getArray()) for (const auto& x : *g) if (tags.size() < 12 && x.toString().trim().isNotEmpty()) tags.add (x.toString().trim().substring (0, 24));
        return obj ({ { "id", t["id"].toString().substring (0, 60) }, { "name", t["name"].toString().substring (0, 80) }, { "genre", t["genre"].toString().substring (0, 40) }, { "tags", tags }, { "bands", bands }, { "side", side },
                      { "lufs", (double) t["lufs"] }, { "plr", (double) t["plr"] }, { "src", juce::jlimit (1, 999, (int) t["src"]) } });
    }
    static bool validPreset (const juce::var& p) { return p["name"].isString() && p["name"].toString().trim().isNotEmpty() && p["vals"].getDynamicObject() != nullptr; }
    static juce::var cleanPreset (const juce::var& p)
    {
        auto* v = new juce::DynamicObject(); for (const auto& d : params()) { const auto x = p["vals"][juce::Identifier (d.id)]; if (d.mod != "rep" && d.mod != "io" && (x.isDouble() || x.isInt()) && std::isfinite ((double) x)) v->setProperty (d.id, juce::jlimit ((double) d.mn, (double) d.mx, (double) x)); }
        auto* o = new juce::DynamicObject(); o->setProperty ("name", p["name"].toString().trim().substring (0, 60)); o->setProperty ("vals", juce::var (v)); o->setProperty ("order", p["order"].toString().substring (0, 60));
        const auto t = juce::JSON::parse (p["target"].toString()); if (validTarget (t)) o->setProperty ("target", juce::JSON::toString (cleanTarget (t), true)); return juce::var (o);
    }

    void load()
    {
        targets.clear(); presets.clear(); stars.clear();
        const auto t = read ("targets.json"); if (const auto* a = t["targets"].getArray()) for (const auto& x : *a) if (validTarget (x)) targets.add (cleanTarget (x));
        if (const auto* a = t["stars"].getArray()) for (const auto& x : *a) stars.addIfNotAlreadyThere (x.toString());
        const auto p = read ("presets.json"); if (const auto* a = p["presets"].getArray()) for (const auto& x : *a) if (validPreset (x)) presets.add (cleanPreset (x));
        modPresets = p["modules"].getDynamicObject() != nullptr ? p["modules"] : obj ({});
        settings = read ("settings.json"); if (settings.getDynamicObject() == nullptr) settings = obj ({});
    }
    bool saveTargets() { juce::Array<juce::var> s; for (auto& x : stars) s.add (x); return write ("targets.json", obj ({ { "format", "ninelives-targets" }, { "version", 1 }, { "targets", targets }, { "stars", s } })); }
    bool savePresets() { return write ("presets.json", obj ({ { "format", "ninelives-presets" }, { "version", 1 }, { "presets", presets }, { "modules", modPresets } })); }
    bool setting (const char* k, bool def) const { const auto v = settings[k]; return v.isVoid() ? def : (bool) v; }
    juce::String text (const char* k, const char* def) const { const auto v = settings[k]; return v.isVoid() ? juce::String (def) : v.toString(); }
    void set (const char* k, const juce::var& v) { settings = read ("settings.json"); if (settings.getDynamicObject() == nullptr) settings = obj ({}); settings.getDynamicObject()->setProperty (k, v); write ("settings.json", settings); }
    int findTarget (const juce::String& id) const { for (int i = 0; i < targets.size(); ++i) if (targets[i]["id"].toString() == id) return i; return -1; }
    int findPreset (const juce::String& n) const { for (int i = 0; i < presets.size(); ++i) if (presets[i]["name"].toString() == n) return i; return -1; }
    static juce::String newId() { return "u:" + juce::String::toHexString (juce::Random::getSystemRandom().nextInt64()); }
};

// ---- presets that come with the plugin, written as id=value; everything not named is at its default
struct Factory { const char* name; const char* vals; };
inline const std::vector<Factory>& factoryPresets()
{
    static const std::vector<Factory> f = {
        { "Init (flat)", "" },
        { "Hard dance loud", "max_gain=10,max_mode=1,low_punch=35,mb_on=1,mb1_th=-22,mb2_th=-22,mb3_th=-22,mb4_th=-22,width_w2=105,width_w3=115,width_w4=120,ma_target=1,ma_lufs=-6.5" },
        { "Trance open", "max_gain=8,eq8_g=1.5,width_w2=110,width_w3=120,width_w4=125,res_on=1,ma_target=5,ma_lufs=-8,ma_style=2" },
        { "Warm and gentle", "max_gain=5,warm_on=1,warm_drive=40,eq8_g=-1,ma_style=0,ma_lufs=-11" },
        { "Streaming safe -14", "max_gain=3,ma_lufs=-14" } };
    return f;
}
inline const std::vector<Factory>& modulePresets (const juce::String& id)
{
    static const std::map<juce::String, std::vector<Factory>> m = {
        { "reb", { { "Flat", "" }, { "Vocal forward", "reb_v=2" }, { "Vocal up a lot", "reb_v=4" }, { "Vocal down", "reb_v=-4" }, { "Punchy drums", "reb_d=1,reb_pd=40" }, { "Tight bass", "reb_b=1,reb_pb=30" }, { "Drums and bass up", "reb_d=1.5,reb_b=1.5" } } },
        { "eq", { { "Flat", "" }, { "Hard dance", "eq1_g=2,eq3_g=-2,eq6_g=1.5,eq8_g=2" }, { "Smile", "eq1_g=2,eq4_g=-1,eq8_g=2.5" }, { "Clear the mud", "eq3_g=-3,eq3_q=1.2,eq4_g=-1" }, { "Air", "eq7_g=1,eq8_g=3" }, { "Warm", "eq2_g=1.5,eq7_g=-1.5,eq8_g=-1" },
                  { "Tame a harsh lead (dynamic)", "eq6_dyn=1,eq6_th=-30,eq6_q=1.5,eq6_dr=-4" }, { "Tame a boomy kick (dynamic)", "eq2_dyn=1,eq2_th=-26,eq2_q=1.4,eq2_f=90,eq2_dr=-4" } } },
        { "res", { { "Gentle", "res_depth=20,res_att=30,res_rel=200" }, { "Lead tamer", "res_depth=50,res_sharp=60,res_lo=1500,res_hi=8000,res_att=15,res_rel=120" }, { "Hats and air", "res_depth=40,res_lo=5000,res_hi=16000,res_att=10,res_rel=100" },
                   { "Full range, strong", "res_depth=70,res_sharp=40,res_lo=200,res_hi=14000,res_rel=250" }, { "Slow and smooth", "res_depth=35,res_sharp=40,res_att=80,res_rel=500" } } },
        { "low", { { "Club mono", "" }, { "Tight kick", "low_mono=120,low_punch=40" }, { "More weight", "low_punch=15,low_bal=2,low_sub=1.5" }, { "Lean", "low_bal=-2" } } },
        { "mb", { { "Light glue", "mb1_th=-18,mb1_ra=1.5,mb2_th=-18,mb2_ra=1.5,mb3_th=-18,mb3_ra=1.5,mb4_th=-18,mb4_ra=1.5" }, { "Hard dance control", "mb1_th=-20,mb1_ra=3,mb1_re=150,mb2_th=-22,mb3_ra=2.5,mb3_at=8,mb4_th=-26,mb4_at=3" },
                  { "Tame the top", "mb1_th=-6,mb1_ra=1.2,mb2_th=-6,mb2_ra=1.2,mb3_th=-26,mb3_ra=2.5,mb3_at=5,mb3_re=90,mb4_th=-28,mb4_ra=3,mb4_at=2,mb4_re=70" }, { "Solid low end", "mb1_ra=4,mb1_at=40,mb1_re=180,mb1_g=1,mb2_th=-12,mb2_ra=1.3,mb3_th=-12,mb3_ra=1.3,mb4_th=-12,mb4_ra=1.3" } } },
        { "tr", { { "Off", "" }, { "More punch", "tr_punch=40" }, { "More body", "tr_sus=40" }, { "Punch and body", "tr_punch=30,tr_sus=25" }, { "Parallel punch", "tr_punch=70,tr_dry=60,tr_wet=40" } } },
        { "warm", { { "Tape glue", "" }, { "Tube thick", "warm_mode=1,warm_drive=30,warm_tone=-1" }, { "Transistor bite", "warm_mode=2,warm_drive=25,warm_tone=1,warm_dry=60,warm_wet=40" }, { "Just a touch", "warm_drive=8,warm_dry=70,warm_wet=30" },
                    { "Clean sub, coloured mids", "warm_drive=25,warm_amt1=0,warm_amt2=120,warm_amt3=150,warm_amt4=60" }, { "Bass harmonics for small speakers", "warm_mode=1,warm_drive=30,warm_amt1=160,warm_amt2=60,warm_amt3=0,warm_amt4=0" },
                    { "Air and sparkle", "warm_mode=2,warm_drive=20,warm_tone=1,warm_amt1=0,warm_amt2=0,warm_amt3=60,warm_amt4=180" }, { "Lead bite (focus 3 kHz)", "warm_drive=10,warm_dry=60,warm_wet=40,warm_fo_on=1,warm_fo_mode=2,warm_fo_drive=50,warm_fo_mix=60" } } },
        { "width", { { "Safe (mono lows)", "" }, { "Wide tops", "width_w3=120,width_w4=140" }, { "Wider", "width_w2=110,width_w3=130,width_w4=150" }, { "Narrow mids", "width_w2=80,width_w4=120" }, { "Mono check", "width_w2=0,width_w3=0,width_w4=0" } } },
        { "max", { { "Clean limiter only", "" }, { "Punch, light clip", "max_mode=1,max_clip=30" }, { "Hard dance loud", "max_mode=2,max_char=35,max_clip=60" }, { "Warm soft clip", "max_mode=3,max_char=60,max_clip=40" }, { "Clipper does it all", "max_mode=2,max_char=40,max_clip=100" }, { "Streaming safe (-2 dB)", "max_ceil=-2,max_char=55" } } } };
    static const std::vector<Factory> none; const auto it = m.find (id); return it == m.end() ? none : it->second;
}
inline juce::var valsFromText (const char* t) { auto* o = new juce::DynamicObject(); for (const auto& kv : juce::StringArray::fromTokens (t, ",", "")) if (kv.containsChar ('=')) o->setProperty (kv.upToFirstOccurrenceOf ("=", false, false), kv.fromFirstOccurrenceOf ("=", false, false).getDoubleValue()); return juce::var (o); }
} // namespace ninelives
