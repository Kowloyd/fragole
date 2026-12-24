#include "Test.h"
#include <set>
#include <sstream>
#include <thread>
using namespace fx;
static void everything (Rig& r) { for (int e = 0; e < 6; ++e) r.in.setParam (commonIdx (e, Com::on), 1); }
static bool same (const Buf& a, const Buf& b) { return a.l == b.l && a.r == b.r; }
TEST ("params", "IDs are unique, defaults in range, lookup works") { std::set<std::string> s; for (auto& d : paramDefs()) { CHECK (s.insert (d.id).second, "%s", d.id.c_str()); CHECK (d.def >= d.min && d.def <= d.max && d.max > d.min, "%s", d.id.c_str()); CHECK (paramDefs()[(size_t) findParam (d.id)].id == d.id); if (d.kind == Kind::Choice) CHECK ((int) d.choices.size() == (int) d.max + 1, "%s", d.id.c_str()); } CHECK ((int) paramDefs().size() == kNumParams, "%d vs %d", (int) paramDefs().size(), kNumParams); }
TEST ("voices", "output is bit-identical for any host block size")
{
    std::vector<MidiEvent> ev; for (int i = 0; i < 24; ++i) { ev.push_back (on (i * 3701, 40 + i, 0.3f + 0.03f * (float) i)); ev.push_back (off (i * 3701 + 1900, 40 + i)); }
    auto go = [&] (int block) { Rig r (48000, 1024); everything (r); r.in.setParam (Glo::seqRun, 1); for (int t = 0; t < 6; ++t) generatePattern (r.in.patterns(), t, 0, 9, {}); return r.run (2.0, ev, block); };
    const auto a = go (512); for (int b : { 1, 17, 32, 64, 1024, 0 }) CHECK (same (a, go (b)), "block %d differs", b);
}
TEST ("voices", "same seed repeats exactly, a new seed varies") { auto go = [] (float seed) { Rig r; everything (r); r.in.setParam (Glo::seed, seed); return r.run (1.0, { on (0, 60), on (9000, 64) }); }; const auto a = go (1); CHECK (same (a, go (1))); CHECK (! same (a, go (2))); }
TEST ("voices", "audio thread never allocates") { gAllocs = 0; Rig r; everything (r); r.in.setParam (Glo::seqRun, 1); for (int t = 0; t < 6; ++t) generatePattern (r.in.patterns(), t, 0, 4, { .8f, .9f }); std::vector<MidiEvent> ev; for (int i = 0; i < 60; ++i) ev.push_back (on (i * 1500, 30 + i)); r.run (2.0, ev, 0); CHECK (gAllocs == 0, "%d allocations", gAllocs.load()); }
TEST ("voices", "polyphony is capped at 16 (and at the user limit) while stealing")
{ for (int cap : { 16, 5 }) for (int mode : { 0, 1, 2 }) { Rig r; r.only (1); r.set ("glo_polyphony", (float) cap); r.set ("glo_priority", (float) mode); int most = 0; for (int i = 0; i < 40; ++i) { r.run (0.02, { on (0, 36 + i) }); most = std::max (most, r.in.meters.voices.load()); } CHECK (most == cap, "mode %d cap %d saw %d", mode, cap, most); } }
TEST ("voices", "notes start on the exact sample") { for (int at : { 0, 1, 31, 777, 4099 }) { Rig r; r.only (4); r.set ("syn_xphase1", 0.25f); const auto b = r.run (0.2, { on (at, 60) }, 256); int first = 0; while (first < (int) b.l.size() && std::fabs (b.l[(size_t) first]) < 1e-7f) ++first; CHECK (std::abs (first - at - r.in.latency()) <= 2, "at %d first %d", at, first); } }
TEST ("voices", "key zones route notes to the right engines") { Rig r; r.only (0); r.set ("res_on", 1); r.set ("imp_keyHigh", 59); r.set ("res_keyLow", 60); r.run (0.05, { on (0, 50) }); CHECK (r.in.meters.engine[0] > 0.01f && r.in.meters.engine[1] == 0); r.in.reset(); for (auto& m : r.in.meters.engine) m = 0; r.run (0.05, { on (0, 60) }); CHECK (r.in.meters.engine[1] > 0.001f && r.in.meters.engine[0] == 0); }
TEST ("voices", "sustain pedal, mono, unison, bend and glide")
{
    auto sus = [] (bool pedal) { Rig r; r.only (5); r.set ("tex_release", 0.05f); r.set ("tex_attack", 0.0f); std::vector<MidiEvent> e; if (pedal) e.push_back ({ MidiEvent::Sustain, 0, 0, 1 }); e.push_back (on (1, 60)); e.push_back (off (4800, 60)); const auto b = r.run (1.0, e); double t = 0; for (size_t i = 30000; i < 48000; ++i) t += std::fabs (b.l[i]); return t; }; CHECK (sus (true) > 10 * (sus (false) + 1e-6));
    Rig m; m.only (1); m.set ("glo_voiceMode", 1); m.run (0.1, { on (0, 60), on (1000, 64), on (2000, 67) }); CHECK (m.in.meters.voices == 1, "%d", m.in.meters.voices.load());
    Rig u; u.only (4); u.set ("glo_voiceMode", 2); u.set ("glo_uniVoices", 5); u.run (0.05, { on (0, 60) }); CHECK (u.in.meters.voices == 5);
    Rig b; b.only (4); auto x = b.run (0.5, { { MidiEvent::Bend, 0, 0, 1.0f }, on (1, 60) }); const double f = noteToHz (62), g = pitchOf (x.l, 48000, f * .9, f * 1.1, 4000, 12000); CHECK (std::fabs (1200 * std::log2 (g / f)) < 6, "%.2f", g);
    Rig gl; gl.only (4); gl.set ("glo_glide", 0.4f); x = gl.run (2.2, { on (0, 48), on (24000, 60) }); const double late = pitchOf (x.l, 48000, 200, 300, 24000 + 38000, 12000); CHECK (std::fabs (1200 * std::log2 (late / noteToHz (60))) < 12, "%.2f", late);
}
TEST ("voices", "steals and engine switching do not click") // largest sample-to-sample jump vs an undisturbed sine
{ Rig r; r.only (4); r.set ("glo_polyphony", 1); r.set ("syn_xdrive", 0); const auto b = r.run (0.5, { on (0, 48), on (12000, 48) }); float base = 0, st = 0; for (size_t i = 2000; i < 11000; ++i) base = std::max (base, std::fabs (b.l[i] - b.l[i - 1])); for (size_t i = 12000; i < 13000; ++i) st = std::max (st, std::fabs (b.l[i] - b.l[i - 1])); CHECK (st < base * 4, "jump %f vs %f", (double) st, (double) base); }
TEST ("voices", "individual outputs and solo") { Rig r (48000, 4800); everything (r); r.set ("res_output", 1); std::vector<float> d ((size_t) (4800 * 14)); float* o[14]; for (int i = 0; i < 14; ++i) o[i] = d.data() + 4800 * i; const auto e = on (0, 60); r.in.process (&e, 1, o, 4800); float a = 0, b = 0; for (int i = 0; i < 4800; ++i) { a += std::fabs (o[4][i]); b += std::fabs (o[2][i]); } CHECK (a > 0.1f && b == 0); }
TEST ("stability", "random parameter torture stays finite and limited")
{
    Rng q; q.seed (99);
    for (int round = 0; round < 120; ++round)
    {
        Rig r (round % 3 == 0 ? 96000 : 44100); auto shake = [&] { for (int i = 0; i < kNumParams; ++i) { const auto& d = paramDefs()[(size_t) i]; r.in.setParam (i, d.min + q.uni() * (d.max - d.min)); } r.in.setParam (Glo::limiter, 1); r.in.setParam (Glo::master, 0); r.in.setParam (commonIdx (round % 6, Com::on), 1); };
        shake(); for (int k = 0; k < 6; ++k) { std::vector<MidiEvent> ev; for (int i = 0; i < 4; ++i) ev.push_back (on (i * 900, 24 + (int) (q.uni() * 80), q.uni())); const auto b = r.run (0.12, ev, 0); CHECK (b.finite() && b.peak() <= 0.967f, "round %d peak %f", round, (double) b.peak()); if (k == 2) shake(); }
    }
}
TEST ("stability", "GUI thread can edit everything while audio runs") { Rig r; everything (r); r.in.setParam (Glo::seqRun, 1); std::atomic<bool> stop { false }; std::thread t ([&] { Rng q; q.seed (4); int k = 0; while (! stop) { r.in.setParam ((int) (q.uni() * (float) (kNumParams - 1)), q.uni()); r.in.setParam (Glo::seqRun, 1); ++k; generatePattern (r.in.patterns(), k % 6, 0, (uint64_t) k, {}); } }); const auto b = r.run (2.0, { on (0, 60) }, 128); stop = true; t.join(); CHECK (b.finite()); }
TEST ("presets", "state round-trips exactly, including patterns and arrangement")
{
    Rig r; Rng q; q.seed (8); for (int i = 0; i < kNumParams; ++i) { const auto& d = paramDefs()[(size_t) i]; r.in.setParam (i, d.min + q.uni() * (d.max - d.min)); }
    for (int t = 0; t < 6; ++t) for (int p : { 0, 5, 127 }) generatePattern (r.in.patterns(), t, p, (uint64_t) p, { .9f, .8f, .5f, .5f, .3f, .9f, .5f, .2f, .9f }); Section s; s.type = 3; s.bars = 7; s.repeats = 2; s.pattern = { 1, 2, 255, 0, 128, 6 }; r.in.patterns().setSection (4, s);
    const auto a = State::capture (r.in).toText(); State l; const auto rep = l.fromText (a); CHECK (rep.ok && rep.unknown == 0, "%d", rep.unknown); Rig n; l.apply (n.in); CHECK (State::capture (n.in).toText() == a);
}
TEST ("presets", "old, newer and corrupt states are handled")
{ State s; CHECK (! s.fromText ("").ok); CHECK (! s.fromText ("garbage\x01 9").ok); auto r = s.fromText ("FRAGMENTSX 1\np glo_tempo 97\n"); CHECK (r.ok && s.params[Glo::tempo] == 97 && s.params[Glo::master] == 0); r = s.fromText ("FRAGMENTSX 9\np glo_tempo 88\np future_param 3\nz 1 2\np glo_seed nan\ns 4 1 1\n"); CHECK (r.ok && r.unknown >= 3 && s.params[Glo::tempo] == 88, "%d", r.unknown); r = s.fromText ("FRAGMENTSX 1\np glo_tempo 99999\nt 0 0 999 99 -5 77 0 0\n"); CHECK (r.ok && s.params[Glo::tempo] == 300 && s.patterns[0].head.length == 32); }
TEST ("presets", "the bank is mostly fragments, not kicks") { int kicks = 0; const auto& f = factoryPresets(); for (auto& p : f) { const auto s = buildSound (p); kicks += s.params[(size_t) commonIdx (0, Com::on)] > 0.5f && s.params[(size_t) engineIdx (0, Imp::sub)] > 0; } CHECK (kicks * 5 <= (int) f.size(), "%d of %d", kicks, (int) f.size()); }
TEST ("presets", "starter presets are valid, audible and distinct")
{
    std::vector<std::vector<double>> prints;
    for (auto& f : factoryPresets())
    {
        std::istringstream in (f.settings); std::string id; float v; while (in >> id >> v) CHECK (findParam (id) >= 0 || (f.seed > 0 && id == "trim"), "%s: %s", f.name, id.c_str());
        { int want = 0, got = 0; std::istringstream mi (f.mods); while (mi >> id) ++want; for (auto& c : buildSound (f).mods) got += c.used(); CHECK (f.seed > 0 || want == got, "%s: %d of %d modulations understood", f.name, got, want); }
        Rig r; withRhythm (withSound (State::capture (r.in), buildSound (f)), buildRhythm (factoryRhythms()[7])).apply (r.in); const auto k = r.run (2.0, { on (0, 60), off (90000, 60) }); CHECK (k.finite() && k.peak() > 0.05f, "%s keys peak %f", f.name, (double) k.peak());
        r.run (f.seed > 0 ? 12.0 : 40.0, {}); CHECK (r.in.meters.voices == 0, "%s never falls silent", f.name); r.in.setParam (Glo::seqRun, 1); const auto b = r.run (4.0, {}); CHECK (b.rms() > 0.003, "%s sequence rms %f", f.name, b.rms());
        // Fingerprint: level in 6 octave-wide bands over 8 windows that start short, so clicks and long sounds both count.
        std::vector<double> fp; static const double edge[] { 0, .01, .025, .05, .1, .2, .4, .8, 1.6 }, hz[] { 90, 300, 900, 2500, 6000, 12000 }; const size_t start = (size_t) r.in.latency();
        for (double h : hz) { Svf bp; bp.set (h, 1.4f, 48000); std::vector<float> y (k.l.size()); for (size_t i = 0; i < y.size(); ++i) y[i] = bp.band (k.l[i] + k.r[i]); for (int w = 0; w < 8; ++w) { double e = 0; const size_t a = start + (size_t) (edge[w] * 48000), z = start + (size_t) (edge[w + 1] * 48000); for (size_t i = a; i < z; ++i) e += y[i] * y[i]; fp.push_back (10 * std::log10 (e / (double) (z - a) + 1e-7)); } }
        // Tools/Curate.cpp accepts a sound only above 3.05 dB. Noise-based sounds come out slightly different with
        // every compiler, which moves this figure by a few tenths, so the test allows 2.5.
        for (size_t o = 0; o < prints.size(); ++o) { double d = 0; for (size_t i = 0; i < fp.size(); ++i) d += std::fabs (fp[i] - prints[o][i]); d /= (double) fp.size(); CHECK (d > 2.5, "%s resembles %s (%.1f dB)", f.name, factoryPresets()[o].name, d); } prints.push_back (fp);
    }
}
TEST ("presets", "sound, rhythm and channel presets never touch each other")
{
    Rig r; auto now = [&] { return State::capture (r.in); }; withRhythm (withSound (now(), buildSound (factoryPresets()[0])), buildRhythm (factoryRhythms()[0])).apply (r.in); r.set ("glo_master", -7);
    auto only = [] (const State& a, const State& b, std::function<bool (int)> allowed) { int bad = 0, moved = 0; for (int i = 0; i < kNumParams; ++i) if (a.params[(size_t) i] != b.params[(size_t) i]) { ++moved; bad += ! allowed (i); } CHECK (bad == 0, "%d leaked", bad); CHECK (moved > 3, "%d moved", moved); };
    auto pats = [] (State s) { s.contents = State::All; s.mods = {}; /* wiring belongs to the sound */ for (int i = 0; i < kNumParams; ++i) s.params[(size_t) i] = 0; return s.toText(); };
    const auto a = now(); const auto snd = withSound (a, buildSound (factoryPresets()[20])); only (a, snd, [] (int i) { return scopeOf (i) == Scope::Sound; }); CHECK (pats (a) == pats (snd));
    const auto rhy = withRhythm (a, buildRhythm (factoryRhythms()[9])); only (a, rhy, [] (int i) { return scopeOf (i) == Scope::Rhythm; }); CHECK (pats (a) != pats (rhy));
    for (int e = 0; e < 6; ++e) { const auto list = presetsForChannel (e); CHECK (! list.empty(), "engine %d has no channel sounds", e); if (list.empty()) continue; const auto ch = withChannel (a, buildSound (factoryPresets()[(size_t) list.back()]), e); only (a, ch, [e] (int i) { return isChannelSound (i, e) || i == commonIdx (e, Com::on); }); CHECK (pats (a) == pats (ch)); }
    State lk = a; lk.params[(size_t) commonIdx (1, Com::lock)] = 1; const auto held = withSound (lk, buildSound (factoryPresets()[20])); for (int i = 0; i < kNumParams; ++i) if (paramDefs()[(size_t) i].group == 1) CHECK (held.params[(size_t) i] == lk.params[(size_t) i], "%s", paramDefs()[(size_t) i].id.c_str());
    for (auto kind : { State::Sound, State::Rhythm, State::Channel }) { State s = rhy; s.contents = kind; s.channel = 3; State t; const auto rep = t.fromText (s.toText()); CHECK (rep.ok && rep.unknown == 0 && t.contents == kind && t.toText() == s.toText()); }
}
TEST ("presets", "rhythm bank is distinct and never melodic") { std::vector<std::string> seen; for (auto& f : factoryRhythms()) { auto s = buildRhythm (f); for (auto& q : s.patterns) for (auto& st : q.steps) CHECK (st.pitch == 0, "%s", f.name); s.contents = State::Rhythm; const auto t = s.toText(); CHECK (std::find (seen.begin(), seen.end(), t) == seen.end()); seen.push_back (t); } CHECK (seen.size() >= 60, "%d rhythms", (int) seen.size());
    // No two rhythms may share more than 85 % of their hits.
    std::vector<std::vector<bool>> on; for (auto& f : factoryRhythms()) { const auto s = buildRhythm (f); PatternBank b; s.applyPatterns (b); std::vector<bool> v; for (int t = 0; t < 5; ++t) { const auto h = b.header (t, 0); std::vector<bool> g (192); for (int i = 0; i < 32 * 12; ++i) { const double beat = i * divisionBeats (h.division); const int at = (int) std::lround (beat * 24); if (at >= 192) break; if (b.step (t, 0, (i + h.rotation) % h.length).on()) g[(size_t) at] = true; } v.insert (v.end(), g.begin(), g.end()); } on.push_back (v); }
    for (size_t a = 0; a < on.size(); ++a) for (size_t c = 0; c < a; ++c) { int both = 0, any = 0; for (size_t i = 0; i < on[a].size(); ++i) { both += on[a][i] && on[c][i]; any += on[a][i] || on[c][i]; } CHECK (both < 0.85 * any, "%s and %s share %d%%", factoryRhythms()[a].name, factoryRhythms()[c].name, 100 * both / std::max (1, any)); } }
TEST ("presets", "syncopated rhythms really are syncopated") { int n = 0; for (auto& f : factoryRhythms()) if (std::string (f.category) == "Syncopated") { ++n; const auto s = buildRhythm (f); int off = 0, all = 0; for (auto& q : s.patterns) if (q.pattern == 0 && q.track < 5) for (int i = 0; i < q.head.length; ++i) if (q.steps[(size_t) i].on()) { ++all; off += i % 4 != 0; } CHECK (off > 0.55 * all, "%s: %d of %d off the beat", f.name, off, all); } CHECK (n >= 15, "%d", n); }
TEST ("presets", "every sound speaks on the beat, not after it")
{
    for (auto& f : factoryPresets())
    {
        double sum = 0; for (int seed = 1; seed <= 6; ++seed)
        {
            Rig r; auto s = buildSound (f); s.params[Glo::seed] = (float) seed; for (int e = 0; e < 6; ++e) s.params[(size_t) commonIdx (e, Com::sendRev)] = s.params[(size_t) commonIdx (e, Com::sendDly)] = 0; s.apply (r.in); const auto b = r.run (0.5, { on (0, 60, 0.9f) });
            std::vector<double> e; for (size_t i = (size_t) r.in.latency(); i < 19000; i += 48) { double a = 0; for (size_t k = 0; k < 144; ++k) a += b.l[i + k] * b.l[i + k] + b.r[i + k] * b.r[i + k]; e.push_back (std::sqrt (a)); } const double mx = *std::max_element (e.begin(), e.end()); size_t t = 0; while (e[t] < 0.5 * mx) ++t; sum += (double) t;
        }
        CHECK (sum / 6 <= 12, "%s speaks %.0f ms late", f.name, sum / 6);
    }
}
