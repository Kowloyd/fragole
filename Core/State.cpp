#include "State.h"
#include "Designer.h"
#include <cstdio>
#include <cstdlib>
#include <sstream>
#include <locale>
namespace fx
{
State::State() { for (auto& d : paramDefs()) params.push_back (d.def); }
State State::capture (const Instrument& in)
{
    State s; for (int i = 0; i < kNumParams; ++i) s.params[(size_t) i] = in.param (i);
    const auto& b = in.patterns();
    for (int t = 0; t < 6; ++t) for (int p = 0; p < kPatterns; ++p) if (! b.isDefault (t, p)) { Pat q { t, p, b.header (t, p), {} }; for (int i = 0; i < kSteps; ++i) q.steps[(size_t) i] = b.step (t, p, i); s.patterns.push_back (q); }
    for (int i = 0; i < kSections; ++i) s.sections[(size_t) i] = b.section (i);
    for (int i = 0; i < kConnections; ++i) s.mods[(size_t) i] = in.connection (i);
    for (int i = 0; i < 4; ++i) s.scenes[(size_t) i] = in.scene (i);
    return s;
}
std::string State::toText() const
{
    std::ostringstream o; o.imbue (std::locale::classic()); o.precision (9); o << "FRAGMENTSX " << kStateVersion << "\n";
    static const char* kinds[] { "all", "sound", "rhythm", "channel" }; if (contents != All) { o << "k " << kinds[contents]; if (contents == Channel) o << ' ' << channel; o << "\n"; }
    auto has = [this] (int i) { return contents == All || (contents == Sound && scopeOf (i) == Scope::Sound) || (contents == Rhythm && scopeOf (i) == Scope::Rhythm) || (contents == Channel && isChannelSound (i, channel)); };
    for (size_t i = 0; i < params.size(); ++i) if (has ((int) i)) o << "p " << paramDefs()[i].id << ' ' << params[i] << "\n";
    if (contents == All || contents == Sound) for (int i = 0; i < kConnections; ++i) { const auto& m = mods[(size_t) i]; if (m.used()) o << "x " << i << ' ' << (int) m.source << ' ' << (int) m.via << ' ' << (int) m.flags << ' ' << paramDefs()[m.dest].id << "\n"; }
    if (contents == All) for (size_t k = 0; k < 4; ++k) if (! scenes[k].empty()) { o << "scene " << k << "\n"; for (size_t i = 0; i < scenes[k].size(); ++i) if (scopeOf ((int) i) != Scope::Session && scenes[k][i] != paramDefs()[i].def) o << "sp " << k << ' ' << paramDefs()[i].id << ' ' << scenes[k][i] << "\n"; }
    if (contents == Sound || contents == Channel) return o.str();
    for (auto& q : patterns)
    {
        o << "t " << q.track << ' ' << q.pattern << ' ' << (int) q.head.length << ' ' << (int) q.head.division << ' ' << (int) q.head.swing << ' ' << (int) q.head.direction << ' ' << (int) q.head.rotation << ' ' << (int) q.head.gate << ' ' << (int) q.head.resetBars << "\n";
        for (int i = 0; i < kSteps; ++i) { const auto& s = q.steps[(size_t) i]; if (! (s == Step {})) o << "s " << i << ' ' << (int) s.flags << ' ' << (int) s.velocity << ' ' << (int) s.probability << ' ' << s.ratchet() << ' ' << s.condition() << ' ' << (int) s.pitch << ' ' << (int) s.pan << ' ' << (int) s.micro << ' ' << (int) s.decay << "\n"; }
    }
    for (int i = 0; i < kSections; ++i) { const auto& s = sections[(size_t) i]; if (s.bars > 0) { o << "a " << i << ' ' << (int) s.type << ' ' << (int) s.bars << ' ' << (int) s.repeats << ' ' << (int) s.evolve; for (auto p : s.pattern) o << ' ' << (int) p; o << "\n"; } }
    return o.str();
}
LoadReport State::fromText (std::string_view text)
{
    LoadReport r; std::istringstream in { std::string (text) }; std::string line, tag; State fresh;
    if (! std::getline (in, line)) { r.error = "empty"; return r; }
    { std::istringstream h (line); h >> tag >> r.version; if (tag != "FRAGMENTSX" || r.version < 1) { r.error = "not a FRAGMENTS X state"; return r; } }
    // Newer versions load too: the format is append-only, so what we know still applies.
    while (std::getline (in, line))
    {
        std::istringstream l (line); l.imbue (std::locale::classic()); if (! (l >> tag)) continue;
        if (tag == "p") { std::string id; float v; if (! (l >> id >> v)) { ++r.unknown; continue; } const int i = findParam (id); if (i < 0) ++r.unknown; else fresh.params[(size_t) i] = paramDefs()[(size_t) i].sanitise (v); }
        else if (tag == "x") { int i, a, v, f; std::string id; if (! (l >> i >> a >> v >> f >> id) || i < 0 || i >= kConnections) { ++r.unknown; continue; } const int d = findParam (id); if (d < 0 || ! isModDestination (d) || a < 0 || a >= Src::count || v < 0 || v >= Src::count) { ++r.unknown; continue; } Connection c; c.source = (uint8_t) a; c.via = (uint8_t) v; c.flags = (uint8_t) (f & 1); c.dest = (uint16_t) d; fresh.mods[(size_t) i] = c; }
        else if (tag == "scene") { int k = -1; if (l >> k && k >= 0 && k < 4) { auto& q = fresh.scenes[(size_t) k]; q.clear(); for (auto& d : paramDefs()) q.push_back (d.def); } else ++r.unknown; }
        else if (tag == "sp") { int k = -1; std::string id; float v; if (! (l >> k >> id >> v) || k < 0 || k > 3 || fresh.scenes[(size_t) k].empty()) { ++r.unknown; continue; } const int i = findParam (id); if (i < 0) ++r.unknown; else fresh.scenes[(size_t) k][(size_t) i] = paramDefs()[(size_t) i].sanitise (v); }
        else if (tag == "k") { std::string k; l >> k; fresh.contents = k == "sound" ? Sound : k == "rhythm" ? Rhythm : k == "channel" ? Channel : All; if (fresh.contents == Channel) { l >> fresh.channel; fresh.channel = clamp (fresh.channel, 0, 5); } }
        else if (tag == "t")
        {
            int t, p, len, d, sw, dir, rot, g; if (! (l >> t >> p >> len >> d >> sw >> dir >> rot >> g) || t < 0 || t > 5 || p < 0 || p >= kPatterns) { ++r.unknown; continue; }
            TrackHeader h; h.length = (uint8_t) clamp (len, 1, kSteps); h.division = (uint8_t) clamp (d, 0, kDivisions - 1); h.swing = (uint8_t) clamp (sw, 0, 100); h.direction = (uint8_t) clamp (dir, 0, 3); h.rotation = (uint8_t) clamp (rot, 0, 31); h.gate = (uint8_t) clamp (g, 1, 131);
            int rb = 0; if (l >> rb) h.resetBars = (uint8_t) clamp (rb, 0, 16);
            fresh.patterns.push_back ({ t, p, h, {} });
        }
        else if (tag == "s")
        {
            int i, f, v, pr, ra, co, pi, pa, mi, de; if (! (l >> i >> f >> v >> pr >> ra >> co >> pi >> pa >> mi >> de) || i < 0 || i >= kSteps || fresh.patterns.empty()) { ++r.unknown; continue; }
            Step s; s.flags = (uint8_t) (f & 7); s.velocity = (uint8_t) clamp (v, 0, 127); s.probability = (uint8_t) clamp (pr, 0, 100); s.setRatchet (ra); s.setCondition (co); s.pitch = (int8_t) clamp (pi, -48, 48); s.pan = (int8_t) clamp (pa, -100, 100); s.micro = (int8_t) clamp (mi, -50, 50); s.decay = (int8_t) clamp (de, -100, 100);
            fresh.patterns.back().steps[(size_t) i] = s;
        }
        else if (tag == "a") { int i, ty, b, rp, ev; if (! (l >> i >> ty >> b >> rp >> ev) || i < 0 || i >= kSections) { ++r.unknown; continue; } Section s; s.type = (uint8_t) clamp (ty, 0, 5); s.bars = (uint8_t) clamp (b, 0, 64); s.repeats = (uint8_t) clamp (rp, 1, 16); s.evolve = (uint8_t) clamp (ev, 0, 100); for (auto& p : s.pattern) { int q = 0; l >> q; p = (uint8_t) (q == 255 ? 255 : clamp (q, 0, kPatterns)); } fresh.sections[(size_t) i] = s; }
        else ++r.unknown;
    }
    *this = std::move (fresh); r.ok = true; return r;
}
void State::applyPatterns (PatternBank& b) const
{
    b.clear(); for (auto& q : patterns) { b.setHeader (q.track, q.pattern, q.head); for (int i = 0; i < kSteps; ++i) b.setStep (q.track, q.pattern, i, q.steps[(size_t) i]); }
    for (int i = 0; i < kSections; ++i) b.setSection (i, sections[(size_t) i]);
}
void State::apply (Instrument& in) const { for (int i = 0; i < kNumParams; ++i) in.setParam (i, params[(size_t) i]); applyPatterns (in.patterns()); applyModulation (in); }
void State::applyModulation (Instrument& in) const { for (int i = 0; i < kConnections; ++i) in.setConnection (i, mods[(size_t) i]); for (int i = 0; i < 4; ++i) if (scenes[(size_t) i].empty()) in.clearScene (i); else in.storeScene (i, scenes[(size_t) i]); }

static GenSettings genFrom (const float* p) { return { p[Glo::genComplex], p[Glo::genDensity], p[Glo::genGroove], p[Glo::genRandom], p[Glo::genStable], p[Glo::genVary], p[Glo::genSync], p[Glo::genRepeat], p[Glo::genHuman], p[Glo::genPoly], p[Glo::genTrip], meterFromIndex ((int) p[Glo::meter]) }; }
GenSettings genSettings (const Instrument& in) { float p[Glo::count]; for (int i = 0; i < Glo::count; ++i) p[i] = in.param (i); auto g = genFrom (p); g.meter = in.meter(); return g; }
static State parse (const char* settings) { State s; std::istringstream in (settings); in.imbue (std::locale::classic()); std::string id; float v; while (in >> id >> v) { const int i = findParam (id); if (i >= 0) s.params[(size_t) i] = paramDefs()[(size_t) i].sanitise (v); } return s; }
State buildSound (const FactoryPreset& f) { State s;
    if (f.seed > 0)
    {
        // Recipe: everything follows from characters, engines and seed. Settings are corrections on top.
        DesignSettings d; d.characters = f.characters; d.engines = f.engines & 63; d.kick = (f.engines & 64) != 0; d.seed = f.seed; Rng r; r.seed (hashOf (f.seed, 4400)); d.random = 0.45f + 0.5f * r.uni(); d.complexity = 0.25f + 0.65f * r.uni(); d.brightness = 0.3f + 0.6f * r.uni(); d.resonance = 0.15f + 0.4f * r.uni(); d.density = 0.2f + 0.7f * r.uni(); d.decay = 0.15f + 0.6f * r.uni();
        s = designSound (State {}, d); std::istringstream in (f.settings); in.imbue (std::locale::classic()); std::string id; float v; while (in >> id >> v)
        {
            if (id == "trim") { for (int e = 0; e < 6; ++e) { const auto k = (size_t) commonIdx (e, Com::volume); s.params[k] = paramDefs()[k].sanitise (s.params[k] + v); } continue; } // loudness match, in dB
            const int i = findParam (id); if (i >= 0) s.params[(size_t) i] = paramDefs()[(size_t) i].sanitise (v);
        }
        s.contents = State::Sound; return s;
    }
    s = parse (("imp_on 0 " + std::string (f.settings)).c_str()); s.contents = State::Sound;
    std::istringstream in (f.mods); in.imbue (std::locale::classic()); std::string item; int n = 0;
    while (in >> item && n < kConnections) { const auto a = item.find (','), b = item.rfind (','); if (a == std::string::npos || a == b) continue; const int src = std::atoi (item.c_str()), d = findParam (item.substr (a + 1, b - a - 1)); if (d < 0 || ! isModDestination (d) || src <= 0 || src >= Src::count) continue; Connection c; c.source = (uint8_t) src; c.dest = (uint16_t) d; s.mods[(size_t) n] = c; s.params[(size_t) modIdx (Mod::amt1 + n)] = clamp ((float) std::atof (item.c_str() + b + 1), -1.0f, 1.0f); ++n; }
    return s; }
// Writes pattern 1 from the grid text, and patterns 2-4 as variations that keep its accents.
static void writeGrid (PatternBank& b, const FactoryRhythm& f, const GenSettings& g)
{
    std::istringstream in (f.grid); std::string row;
    for (int t = 0; t < 6; ++t)
    {
        if (t < 5) std::getline (in, row, '|'); else { row = std::string ((size_t) std::max (1, kSteps / g.meter.steps()) * (size_t) g.meter.steps(), '.'); row[0] = 'o'; } const int len = std::min<int> (kSteps, (int) row.size()); const bool twelve = g.meter == Meter {} && (len == 12 || len == 24);
        for (int p = 0; p < 4; ++p)
        {
            Rng r; r.seed (hashOf (f.seed, 60 + t, p)); TrackHeader h; h.length = (uint8_t) len; h.division = twelve ? 10 : 12; h.swing = twelve ? 0 : (uint8_t) (g.groove * 55); h.gate = t == 5 ? 119 : t == 1 ? 104 : 60; b.setHeader (t, p, h); const int beat = twelve ? 3 : 4; const bool odd = ! (g.meter == Meter {});
            for (int s = 0; s < kSteps; ++s)
            {
                char c = s < len ? row[(size_t) s] : '.';
                if (p > 0 && s < len && (odd ? metricStrength (s, g.meter) < 0.7f : s % beat != 0)) // vary only the weak steps: soften, drop, or move one step on
                {
                    const float x = r.uni(), amount = 0.10f + 0.07f * (float) p;
                    if (c != '.' && c != 'X' && x < amount) c = x < amount * 0.5f ? '.' : '-';
                    else if (c == '.' && x < amount * 0.8f && s > 0 && row[(size_t) s - 1] == '.' && row[(size_t) ((s + 1) % len)] == '.') c = x < amount * 0.3f ? 'x' : 'o';
                    else if (c == 'x' && x > 1 - amount * 0.4f) c = '2';
                }
                Step st; if (c == '.') { b.setStep (t, p, s, st); continue; }
                st.flags = Step::On; int v = 96; if (c == 'X') v = 120; else if (c == 'o') v = 72; else if (c == '-') { v = 84; st.flags |= Step::Ghost; } else if (c == '?') { v = 80; st.probability = 55; } else if (c >= '2' && c <= '4') { v = 88; st.setRatchet (c - '0'); }
                st.velocity = (uint8_t) clamp (v + (int) (8 * r.bi()), 1, 127); if (t > 0) st.pan = (int8_t) (r.bi() * 40); if (t >= 2 && t <= 4) st.decay = (int8_t) (r.bi() * 35); st.micro = s == 0 ? (int8_t) 0 : (int8_t) (g.humanize * 9 * r.bi()); b.setStep (t, p, s, st);
            }
        }
    }
}
State buildRhythm (const FactoryRhythm& f)
{
    State s = parse (f.settings); s.contents = State::Rhythm; PatternBank b; const auto g = genFrom (s.params.data());
    for (int t = 0; t < 6; ++t) for (int p = 0; p < 4; ++p) generatePattern (b, t, p, hashOf (f.seed, p), g);
    if (f.grid != nullptr) writeGrid (b, f, g);
    // A six-part arrangement built from the four generated patterns. 255 = silent.
    static const uint8_t arr[6][9] { { 0, 2, 1, 255, 1, 1, 255, 255, 1 }, { 1, 4, 1, 1, 1, 1, 1, 1, 1 }, { 2, 4, 1, 2, 2, 2, 2, 2, 1 }, { 3, 2, 1, 255, 3, 3, 255, 3, 2 }, { 4, 1, 1, 4, 255, 4, 4, 4, 255 }, { 5, 2, 1, 1, 1, 1, 255, 255, 1 } };
    for (int i = 0; i < 6; ++i) { Section q; q.type = arr[i][0]; q.bars = arr[i][1]; q.repeats = arr[i][2]; for (size_t t = 0; t < 6; ++t) q.pattern[t] = arr[i][3 + t]; q.evolve = i == 2 ? 30 : 0; b.setSection (i, q); }
    for (int t = 0; t < 6; ++t) for (int p = 0; p < 4; ++p) { State::Pat q { t, p, b.header (t, p), {} }; for (int i = 0; i < kSteps; ++i) q.steps[(size_t) i] = b.step (t, p, i); s.patterns.push_back (q); }
    for (int i = 0; i < kSections; ++i) s.sections[(size_t) i] = b.section (i);
    return s;
}
State withSound (const State& c, const State& in)
{
    State r = c; r.contents = State::All;
    for (int i = 0; i < kNumParams; ++i) { const int g = paramDefs()[(size_t) i].group; if (scopeOf (i) != Scope::Sound || (g >= 0 && g < 6 && c.params[(size_t) commonIdx (g, Com::lock)] > 0.5f)) continue; r.params[(size_t) i] = in.params[(size_t) i]; }
    r.mods = in.mods; return r;
}
State withRhythm (const State& c, const State& in) { State r = c; r.contents = State::All; for (int i = 0; i < kNumParams; ++i) if (scopeOf (i) == Scope::Rhythm) r.params[(size_t) i] = in.params[(size_t) i]; r.patterns = in.patterns; r.sections = in.sections; return r; }
State withChannel (const State& c, const State& in, int e) { State r = c; r.contents = State::All; for (int i = 0; i < kNumParams; ++i) if (isChannelSound (i, e)) r.params[(size_t) i] = in.params[(size_t) i]; r.params[(size_t) commonIdx (e, Com::on)] = 1; return r; }
std::vector<int> presetsForChannel (int e)
{
    static const auto lists = [] { std::array<std::vector<int>, 6> v; const auto& f = factoryPresets(); for (size_t i = 0; i < f.size(); ++i) { const auto s = buildSound (f[i]); for (int k = 0; k < 6; ++k) if (s.params[(size_t) commonIdx (k, Com::on)] > 0.5f) v[(size_t) k].push_back ((int) i); } return v; }();
    return lists[(size_t) clamp (e, 0, 5)];
}
}
