#include "Parameters.h"
#include <unordered_map>
namespace fx
{
static const char* kPrefix[] { "imp", "res", "grn", "gli", "syn", "tex" };
const char* engineName (int e) { static const char* n[] { "Impact", "Resonator", "Granular", "Noise / Glitch", "Synth Percussion", "Texture" }; return n[clamp (e, 0, 5)]; }

float ParamDef::sanitise (float v) const
{
    if (! std::isfinite (v)) return def;
    v = clamp (v, min, max);
    return discrete() ? std::round (v) : v;
}
static ParamDef make (const std::string& prefix, int group, const char* id, const char* name, float lo, float hi, float def, float centre, std::string unit, std::string choices)
{
    ParamDef d { prefix + id, name, lo, hi, def, centre, unit, Kind::Float, {}, group };
    if (unit == "b") d.kind = Kind::Bool; else if (unit == "i") d.kind = Kind::Int; else if (unit == "c") d.kind = Kind::Choice; else if (unit == "n") d.kind = Kind::Note;
    if (d.discrete()) d.unit.clear();
    for (size_t a = 0; ! choices.empty();) { const auto b = choices.find ('|', a); d.choices.push_back (choices.substr (a, b - a)); if (b == std::string::npos) break; a = b + 1; }
    return d;
}
static std::vector<ParamDef> build()
{
    std::vector<ParamDef> v; std::string pre; int grp = -1;
    #define FX_ROW(id, name, lo, hi, def, centre, unit, choices) v.push_back (make (pre, grp, #id, name, (float) lo, (float) hi, (float) def, (float) centre, unit, choices));
    pre = "glo_"; FX_GLOBAL (FX_ROW)
    for (int e = 0; e < kNumEngines; ++e)
    {
        pre = std::string (kPrefix[e]) + "_"; grp = e; FX_COMMON (FX_ROW)
        pre += "x";
        switch (e) { case 0: FX_IMPACT (FX_ROW) break; case 1: FX_RESONATOR (FX_ROW) break; case 2: FX_GRANULAR (FX_ROW) break;
                     case 3: FX_GLITCH (FX_ROW) break; case 4: FX_SYNTH (FX_ROW) break; default: FX_TEXTURE (FX_ROW) break; }
    }
    for (int t = 0; t < kNumEngines; ++t) { pre = "trk" + std::to_string (t + 1) + "_"; grp = kNumEngines + t; FX_TRACK (FX_ROW) }
    pre = "fx_"; grp = 12; FX_EFFECTS (FX_ROW)
    pre = "mod_"; grp = 13; FX_MOD (FX_ROW)
    pre = "mph_"; grp = 14; FX_MORPH (FX_ROW)
    pre = "mst_"; grp = 15; FX_MASTER (FX_ROW)
    // Engine-specific defaults for the shared block.
    auto def = [&] (int e, int c, float x) { v[(size_t) commonIdx (e, c)].def = x; };
    for (int e = 1; e < kNumEngines; ++e) def (e, Com::on, 0);
    def (0, Com::tune, -29); def (0, Com::decay, 6); def (1, Com::decay, 20); def (1, Com::release, 1.5f); def (2, Com::oneShot, 0); def (2, Com::sustain, 0.0f);
    def (3, Com::decay, 6); def (4, Com::decay, 6); def (5, Com::oneShot, 0); def (5, Com::attack, 0.6f); def (5, Com::release, 3); def (5, Com::tune, -12);
    return v;
}
const std::vector<ParamDef>& paramDefs() { static const auto d = build(); return d; }
Scope scopeOf (int i)
{
    const auto& d = paramDefs()[(size_t) i];
    if (d.group == 12 || d.group == 13) return Scope::Sound;
    if (d.group >= 14) return Scope::Session;
    if (d.group >= 6) return i == trackIdx (d.group - 6, Trk::lock) ? Scope::Session : Scope::Rhythm;
    if (d.group >= 0) return i == commonIdx (d.group, Com::lock) ? Scope::Session : Scope::Sound;
    switch (i)
    {
        case Glo::voiceMode: case Glo::uniVoices: case Glo::uniDetune: case Glo::glide: case Glo::variation: return Scope::Sound;
        case Glo::master: case Glo::limiter: case Glo::hostSync: case Glo::seqRun: case Glo::polyphony: case Glo::priority: case Glo::bendRange: case Glo::speed: return Scope::Session;
        default: return Scope::Rhythm;
    }
}
bool isChannelSound (int i, int e)
{
    if (paramDefs()[(size_t) i].group != e) return false;
    for (int c : { (int) Com::on, (int) Com::pan, (int) Com::mute, (int) Com::solo, (int) Com::output, (int) Com::keyLow, (int) Com::keyHigh, (int) Com::sendRev, (int) Com::sendDly, (int) Com::lock, (int) Com::route }) if (i == commonIdx (e, c)) return false;
    return true;
}
int findParam (std::string_view id)
{
    static const auto map = [] { std::unordered_map<std::string, int> m; for (size_t i = 0; i < paramDefs().size(); ++i) m.emplace (paramDefs()[i].id, (int) i); return m; }();
    const auto it = map.find (std::string (id)); return it == map.end() ? -1 : it->second;
}
}
