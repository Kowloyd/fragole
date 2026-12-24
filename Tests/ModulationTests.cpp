#include "Test.h"
using namespace fx;
static double diff (const Buf& a, const Buf& b) { double d = 0, n = 1e-12; for (size_t i = 0; i < a.l.size(); ++i) { d += std::pow (a.l[i] - b.l[i], 2.0) + std::pow (a.r[i] - b.r[i], 2.0); n += a.l[i] * a.l[i] + a.r[i] * a.r[i]; } return std::sqrt (d / n); }
static void wire (Rig& r, int slot, int src, int dest, float amount, int via = 0, bool uni = false) { Connection c; c.source = (uint8_t) src; c.via = (uint8_t) via; c.flags = uni; c.dest = (uint16_t) dest; r.in.setConnection (slot, c); r.in.setParam (modIdx (Mod::amt1 + slot), amount); }
static std::vector<MidiEvent> notes() { return { { MidiEvent::Wheel, 0, 0, 0.8f }, { MidiEvent::Pressure, 0, 0, 0.7f }, on (1, 67, 0.6f), on (20000, 55, 0.9f), off (30000, 55) }; }
TEST ("modulation", "every source reaches a voice target and a channel target")
{
    for (int s = 1; s < Src::count; ++s) for (int dest : { commonIdx (4, Com::tune), commonIdx (4, Com::loCut) })
    { auto go = [&] (float amt) { Rig r; r.only (4); r.set ("syn_xnoise", 0.4f); r.set ("syn_loCut", 500); for (int i = 1; i <= 16; ++i) r.in.setParam (modIdx (Mod::s1 + i - 1), i & 1 ? 0.8f : -0.5f); wire (r, 3, s, dest, amt); return r.run (1.2, notes()); }; const double d = diff (go (0), go (0.5f)); CHECK (d > 0.01, "%s to %s: %.4f", sourceName (s), paramDefs()[(size_t) dest].id.c_str(), d); }
}
TEST ("modulation", "every modulation control changes its source")
{
    struct Set { int first, last, src; }; std::vector<Set> sets; for (int k = 0; k < 4; ++k) sets.push_back ({ Mod::shape1 + 4 * k, Mod::shape1 + 4 * k + 3, Src::Lfo1 + k }); for (int k = 0; k < 6; ++k) { sets.push_back ({ Mod::a1 + 4 * k, Mod::a1 + 4 * k + 3, Src::Adsr1 + k }); sets.push_back ({ Mod::d1 + 2 * k, Mod::d1 + 2 * k + 1, Src::Decay1 + k }); } for (int k = 0; k < 4; ++k) sets.push_back ({ Mod::rrate1 + 2 * k, Mod::rrate1 + 2 * k + 1, Src::Random1 + k });
    sets.push_back ({ Mod::shRate, Mod::shRate, Src::SampleHold }); sets.push_back ({ Mod::stepRate, Mod::s16, Src::Steps }); sets.push_back ({ Mod::folSrc, Mod::folRel, Src::Follower }); sets.push_back ({ Mod::clkRate, Mod::clkWidth, Src::Clock }); sets.push_back ({ Mod::genRate, Mod::genChange, Src::Generative }); sets.push_back ({ Mod::c1, Mod::c16, Src::Lfo1 });
    for (auto& s : sets) for (int p = s.first; p <= s.last; ++p)
    {
        auto go = [&] (int which) { Rig r; r.only (4); r.set ("syn_xtime1", 15); const auto& d = paramDefs()[(size_t) modIdx (p)]; if (p >= Mod::shape1 && p <= Mod::phase4 && (p - Mod::shape1) % 4 == 2) r.in.setParam (modIdx (p - 1), 0); if (p >= Mod::c1 && p <= Mod::c16) { r.in.setParam (modIdx (Mod::shape1), 8); r.in.setParam (modIdx (Mod::lsync1), 7); } if (p == Mod::stepLen || p == Mod::stepRate) for (int i = 0; i < 16; ++i) r.in.setParam (modIdx (Mod::s1 + i), (float) (i % 5) * 0.3f - 0.6f); if ((p >= Mod::a1 && p <= Mod::r6 && (p - Mod::a1) % 4 == 3)) r.in.setParam (modIdx (p - 1), 0.9f); if (which) r.in.setParam (modIdx (p), which == 1 ? d.min + 0.93f * (d.max - d.min) : d.min + 0.07f * (d.max - d.min)); r.in.setParam (Glo::seqRun, 1); wire (r, 0, s.src, commonIdx (4, Com::tune), 0.4f); return r.run (p == Mod::genChange ? 6.0 : 2.4, { on (0, 60), off (15000, 60), on (60000, 62) }); };
        const auto b = go (0); const double d = std::max (diff (b, go (1)), diff (b, go (2))); CHECK (d > 0.005, "%s changes nothing (%.4f)", paramDefs()[(size_t) modIdx (p)].id.c_str(), d);
    }
}
TEST ("modulation", "amount sign, via and unipolar behave") { auto pitch = [] (float amt, int via, bool uni, float wheel) { Rig r; r.only (4); r.set ("syn_xpm1", 0); wire (r, 0, Src::VoiceRandom, commonIdx (4, Com::fine), 0); wire (r, 1, Src::Velocity, commonIdx (4, Com::tune), amt, via, uni); const auto b = r.run (0.5, { { MidiEvent::Wheel, 0, 0, wheel }, on (1, 60, 1.0f) }); return 12 * std::log2 (pitchOf (b.l, 48000, 60, 1100, 6000, 8000) / noteToHz (60)); }; CHECK (std::fabs (pitch (0.125f, 0, false, 0) - 12) < 0.3); CHECK (std::fabs (pitch (-0.125f, 0, false, 0) + 12) < 0.3); CHECK (std::fabs (pitch (0.125f, Src::Wheel, false, 0)) < 0.3); CHECK (std::fabs (pitch (0.125f, Src::Wheel, false, 1) - 12) < 0.3); }
TEST ("modulation", "synced LFO follows the song position") { auto at = [] (double ppq) { Rig r; r.only (4); r.in.setParam (modIdx (Mod::shape1), 2); r.in.setParam (modIdx (Mod::lsync1), 4); wire (r, 0, Src::Lfo1, commonIdx (4, Com::tune), 0.1f); r.run (0.001, {}, 48, { true, true, ppq, 120 }); return r.in.meters.source[Src::Lfo1].load(); }; for (double b : { 0.0, 1.0, 2.0, 3.0, 9.0 }) CHECK (std::fabs (at (b) - (2 * std::fmod (b / 4, 1.0) - 1)) < 0.01, "beat %.0f: %.3f", b, (double) at (b)); }
TEST ("modulation", "32 connections at once: no allocation, block-size independent")
{
    // Different random wirings, because a block-size fault may need one particular source and target.
    for (int seed = 1; seed <= 60; ++seed)
    {
        auto go = [seed] (int block)
        {
            Rig r (48000, 1024); Rng q; q.seed ((uint64_t) seed); std::vector<int> d;
            for (int e = 0; e < 6; ++e) r.in.setParam (commonIdx (e, Com::on), 1);
            for (int i = 0; i < kNumParams; ++i) if (isModDestination (i)) d.push_back (i);
            for (int i = 0; i < 32; ++i) { const int dest = d[(size_t) (q.uni() * (float) d.size())]; const float amount = q.bi() * 0.6f; wire (r, i, 1 + i % (Src::count - 1), dest, amount, i % 5 == 0 ? Src::Lfo1 + 1 : 0); }
            for (int e = 0; e < 6; ++e) { r.in.setParam (commonIdx (e, Com::ins1Type), (float) (1 + (e + seed) % 13)); r.in.setParam (commonIdx (e, Com::ins2Type), (float) (1 + (e + 7 + seed) % 13)); r.in.setParam (commonIdx (e, Com::sendRev), 0.3f); generatePattern (r.in.patterns(), e, 0, 3, {}); }
            r.in.setParam (Glo::seqRun, 1); gAllocs = 0; auto b = r.run (seed == 1 ? 1.5 : 0.6, notes(), block); CHECK (gAllocs == 0, "%d allocations", gAllocs.load()); return b;
        };
        const auto a = go (512); CHECK (a.finite());
        for (int b : { 1, 37, 0 }) { if (seed > 1 && b == 37) continue; const auto c = go (b); size_t at = 0; while (at < a.l.size() && a.l[at] == c.l[at] && a.r[at] == c.r[at]) ++at; CHECK (at == a.l.size(), "wiring %d, block %d differs from sample %d", seed, b, (int) at); }
    }
}
TEST ("modulation", "inserts: every type and control works and stays bounded")
{
    for (int t = 1; t < 14; ++t) for (int e : { 0, 4 })
    {
        auto go = [&] (int type, float a, float b, float mix) { Rig r; r.only (e); r.set ("syn_xnoise", 0.3f); r.in.setParam (commonIdx (e, Com::ins1Type), (float) type); r.in.setParam (commonIdx (e, Com::ins1A), a); r.in.setParam (commonIdx (e, Com::ins1B), b); r.in.setParam (commonIdx (e, Com::ins1Mix), mix); return r.run (1.5, { on (0, 60, 0.9f), on (24000, 60, 0.9f) }); };
        const auto dry = go (0, 0, 0, 1), mid = go (t, 0.7f, 0.6f, 1); const char* n = insertLabel (t, 0); CHECK (mid.finite() && mid.peak() < 4 && mid.rms() > dry.rms() * 0.1, "type %d (%s): peak %.2f rms %.3f of %.3f", t, n, (double) mid.peak(), mid.rms(), dry.rms()); CHECK (diff (dry, mid) > 0.05, "type %d does nothing", t); CHECK (diff (mid, go (t, 0.15f, 0.6f, 1)) > 0.01 && diff (mid, go (t, 0.7f, 0.05f, 1)) > 0.01, "type %d: a control does nothing", t); CHECK (diff (dry, go (t, 0.7f, 0.6f, 0)) < 1e-6);
    }
}
static std::vector<float> sceneOf (const char* name) { for (auto& f : factoryPresets()) if (std::string (f.name) == name) return buildSound (f).params; return {}; }
TEST ("morph", "corners equal their scenes, the middle differs, amount 0 is untouched")
{
    auto go = [] (float amt, float x, float y, const char* live = "Colossus Impact") { Rig r; const auto p = sceneOf (live); for (int i = 0; i < kNumParams; ++i) if (scopeOf (i) == Scope::Sound) r.in.setParam (i, p[(size_t) i]); r.in.setParam (Glo::variation, 0); r.in.storeScene (0, sceneOf ("Bone Clicks")); r.in.storeScene (1, sceneOf ("Micro Shards")); r.in.storeScene (2, sceneOf ("Broken Relay")); r.in.storeScene (3, sceneOf ("Zipper Run")); r.in.setParam (morphIdx (Mor::amount), amt); r.in.setParam (morphIdx (Mor::x), x); r.in.setParam (morphIdx (Mor::y), y); return r.run (0.8, { on (0, 60) }); };
    const char* corner[] { "Bone Clicks", "Micro Shards", "Broken Relay", "Zipper Run" }; const float px[] { 0, 1, 1, 0 }, py[] { 0, 0, 1, 1 };
    for (int c = 0; c < 4; ++c) { const double d = diff (go (0, 0, 0, corner[c]), go (1, px[c], py[c])); CHECK (d < 0.25, "corner %d differs by %.3f", c, d); } // voice variation is part of the scenes
    CHECK (diff (go (1, 0, 0), go (1, 0.5f, 0)) > 0.1); CHECK (diff (go (0, 0, 0), go (0, 1, 1)) == 0);
}
TEST ("morph", "sweeping the pad while playing never clicks or jumps") { Rig r; r.in.storeScene (0, sceneOf ("Frictional Skin")); r.in.storeScene (2, sceneOf ("Submerged Engine")); r.in.setParam (morphIdx (Mor::amount), 1); r.in.setParam (Glo::seqRun, 1); for (int e = 0; e < 6; ++e) generatePattern (r.in.patterns(), e, 0, 8, {}); float pk = 0; bool ok = true; for (int i = 0; i < 400; ++i) { const float t = 0.5f + 0.5f * std::sin ((float) i * 0.05f); r.in.setParam (morphIdx (Mor::x), t); r.in.setParam (morphIdx (Mor::y), t); const auto b = r.run (0.01, {}); ok &= b.finite(); pk = std::max (pk, b.peak()); } CHECK (ok && pk <= 0.967f && pk > 0.02f, "peak %.3f", (double) pk); }
TEST ("morph", "scenes and connections survive save and reload; sounds keep scenes") { Rig r; wire (r, 7, Src::Lfo1 + 2, commonIdx (2, Com::cutoff), -0.4f, Src::Wheel, true); r.in.storeScene (1, sceneOf ("Dust Motes")); const auto a = State::capture (r.in).toText(); State s; const auto rep = s.fromText (a); CHECK (rep.ok && rep.unknown == 0, "%d unknown", rep.unknown); Rig n; s.apply (n.in); CHECK (State::capture (n.in).toText() == a); CHECK (n.in.sceneFilled (1) && ! n.in.sceneFilled (0)); const auto snd = withSound (State::capture (n.in), buildSound (factoryPresets()[3])); CHECK (! snd.scenes[1].empty()); }
