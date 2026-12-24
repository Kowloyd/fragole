#include "Test.h"
#include "../Core/Designer.h"
#include <set>
using namespace fx;
static double band (const std::vector<float>& x, double lo, double hi) { Svf a, b, c, d; a.set (lo, .7f, 48000); b.set (lo, .7f, 48000); c.set (hi, .7f, 48000); d.set (hi, .7f, 48000); double e = 0; for (float v : x) { const float y = d.low (c.low (b.high (a.high (v)))); e += y * y; } return 10 * std::log10 (e + 1e-12); }
static void load (Rig& r, const State& s) { withSound (State::capture (r.in), s).apply (r.in); }
TEST ("routing", "a routed channel is heard only through its target")
{
    Rig r; r.only (4); r.in.setParam (commonIdx (4, Com::route), 6); // synth into texture
    const auto on1 = r.run (0.5, { on (0, 60) }); CHECK (on1.peak() > 0.05f && r.in.meters.engine[5] > 0.01f);
    Rig m; m.only (4); m.in.setParam (commonIdx (4, Com::route), 6); m.in.setParam (commonIdx (5, Com::loCut), 8000); const auto cut = m.run (0.5, { on (0, 60) }); CHECK (cut.rms() < on1.rms() * 0.3, "the target's Lo Cut does not reach it");
    Rig self; self.only (4); self.in.setParam (commonIdx (4, Com::route), 5); CHECK (self.run (0.5, { on (0, 60) }).peak() > 0.05f, "routing into itself must equal Main");
}
TEST ("routing", "loops and full feedback stay bounded, and end")
{
    Rig r; for (int e = 0; e < 6; ++e) { r.in.setParam (commonIdx (e, Com::on), 1); r.in.setParam (commonIdx (e, Com::route), (float) ((e + 1) % 6 + 1)); r.in.setParam (commonIdx (e, Com::fbAmt), 0.95f); r.in.setParam (commonIdx (e, Com::ins1Type), 1); r.in.setParam (commonIdx (e, Com::ins1A), 1); }
    r.in.setParam (commonIdx (5, Com::route), 0); r.in.setParam (Glo::limiter, 0); std::vector<MidiEvent> ev; for (int i = 0; i < 20; ++i) ev.push_back (on (i * 4000, 48 + i)); const auto b = r.run (4, ev); CHECK (b.finite() && b.peak() < 60, "peak %.1f", (double) b.peak());
    Rig f; f.only (4); f.in.setParam (commonIdx (4, Com::fbAmt), 0.9f); f.in.setParam (commonIdx (4, Com::fbTime), 0.05f); const auto a = f.run (6, { on (0, 60) }); double late = 0; for (size_t i = 5 * 48000; i < a.l.size(); ++i) late = std::max (late, (double) std::fabs (a.l[i])); CHECK (a.peak() > 0.05f && late < 0.05, "still %.3f after 5 s", late);
}
TEST ("routing", "routing and feedback do not depend on block size") { auto go = [] (int block) { Rig r (48000, 1024); for (int e = 0; e < 6; ++e) { r.in.setParam (commonIdx (e, Com::on), 1); r.in.setParam (commonIdx (e, Com::fbAmt), 0.4f); } r.in.setParam (commonIdx (4, Com::route), 2); r.in.setParam (commonIdx (0, Com::route), 3); return r.run (1, { on (0, 60), on (9001, 64) }, block); }; const auto a = go (512); for (int b : { 1, 37, 0 }) { const auto c = go (b); CHECK (a.l == c.l && a.r == c.r, "block %d", b); } }
TEST ("master", "neutral settings are transparent, every control works")
{
    auto go = [] (int p, float v) { Rig r; r.only (4); r.set ("syn_xnoise", 1); r.set ("syn_pan", 0.4f); if (p >= 0) r.in.setParam (masterIdx (p), v); if (p == Mst::loFreq) r.in.setParam (masterIdx (Mst::loGain), 9); if (p == Mst::midFreq || p == Mst::midQ) r.in.setParam (masterIdx (Mst::midGain), 9); if (p == Mst::hiFreq) r.in.setParam (masterIdx (Mst::hiGain), 9); return r.run (0.5, { on (0, 60) }); };
    const auto n = go (-1, 0); CHECK (band (go (Mst::loGain, 12).l, 30, 90) > band (n.l, 30, 90) + 6); CHECK (band (go (Mst::hiGain, 12).l, 12000, 18000) > band (n.l, 12000, 18000) + 8); CHECK (band (go (Mst::midGain, -12).l, 1000, 1400) < band (n.l, 1000, 1400) - 6);
    for (int p = 0; p < Mst::count; ++p) { const auto& d = paramDefs()[(size_t) masterIdx (p)]; double best = 0; for (float v : { d.min, d.max }) { const auto b = go (p, v); double e = 0, q = 1e-12; const auto ref = p == Mst::loFreq || p == Mst::midFreq || p == Mst::midQ || p == Mst::hiFreq ? go (p, d.def) : n; for (size_t i = 0; i < b.l.size(); ++i) { e += std::pow (b.l[i] - ref.l[i], 2.0) + std::pow (b.r[i] - ref.r[i], 2.0); q += ref.l[i] * ref.l[i] + ref.r[i] * ref.r[i]; } best = std::max (best, std::sqrt (e / q)); } CHECK (best > 0.01, "%s changes nothing", d.id.c_str()); }
    const auto mono = go (Mst::width, 0); double diff = 0; for (size_t i = 0; i < mono.l.size(); ++i) diff = std::max (diff, (double) std::fabs (mono.l[i] - mono.r[i])); CHECK (diff < 1e-4, "width 0 is not mono");
}
TEST ("design", "same seed, same sound; characters steer the result; sounds are usable")
{
    const State base; std::set<std::string> seen; int bad = 0;
    for (uint64_t seed = 1; seed <= 60; ++seed)
    {
        DesignSettings d; d.seed = seed; d.characters = 1u << (seed % kCharacters); auto a = designSound (base, d), b = designSound (base, d); a.contents = b.contents = State::Sound; CHECK (a.toText() == b.toText()); seen.insert (a.toText());
        Rig r; load (r, a); const auto x = r.run (1.0, { on (0, 60, 0.9f), off (30000, 60) }); CHECK (x.finite()); if (x.peak() < 0.03f || x.peak() > 0.967f) { ++bad; std::printf ("    seed %d: peak %.3f\n", (int) seed, (double) x.peak()); }
        CHECK (a.params[(size_t) engineIdx (0, Imp::sub)] == 0 || a.params[(size_t) commonIdx (0, Com::on)] == 0, "a kick without asking"); for (int k : { (int) Tex::sourceA, (int) Tex::sourceB }) if (a.params[(size_t) commonIdx (5, Com::on)] > 0) { const int t = (int) a.params[(size_t) engineIdx (5, k)]; CHECK (t != 1 && t != 5, "wind"); }
    }
    CHECK (seen.size() == 60); CHECK (bad <= 2, "%d of 60 unusable", bad);
    auto high = [&] (uint32_t c) { double s = 0; for (uint64_t k = 1; k <= 10; ++k) { DesignSettings d; d.seed = k; d.characters = c; d.engines = 6; Rig r; load (r, designSound (base, d)); const auto x = r.run (0.6, { on (0, 60) }); s += band (x.l, 5000, 16000) - band (x.l, 200, 1500); } return s / 10; };
    CHECK (high (Character::Bright) > high (Character::Dark) + 6, "bright is not brighter than dark");
}
TEST ("design", "locks, amount and rhythm separation")
{
    const State a = withRhythm (buildSound (factoryPresets()[5]), buildRhythm (factoryRhythms()[8])); DesignSettings d; d.seed = 5; d.amount = 0; CHECK (designSound (a, d).params == a.params, "amount 0 must change nothing"); d.amount = 1;
    State k = a; k.params[(size_t) commonIdx (1, Com::lock)] = 1; ParamLocks lock ((size_t) kNumParams); const int one = fxIdx (Eff::revDecay); lock[(size_t) one] = 1; const auto s = designSound (k, d, lock); CHECK (s.params[(size_t) one] == a.params[(size_t) one]); for (int i = engineBase (1); i < engineBase (2); ++i) CHECK (s.params[(size_t) i] == k.params[(size_t) i], "%s", paramDefs()[(size_t) i].id.c_str());
    for (int i = 0; i < kNumParams; ++i) if (scopeOf (i) != Scope::Sound) CHECK (s.params[(size_t) i] == k.params[(size_t) i], "%s", paramDefs()[(size_t) i].id.c_str());
    const auto q = randomRhythm (a, 1, 0.5f, 3); for (int i = 0; i < kNumParams; ++i) if (scopeOf (i) != Scope::Rhythm) CHECK (q.params[(size_t) i] == a.params[(size_t) i], "%s", paramDefs()[(size_t) i].id.c_str()); for (auto& p : q.patterns) for (auto& st : p.steps) CHECK (st.pitch == 0);
    const auto v = varySound (a, 1, 9); CHECK (v.params != a.params); CHECK (v.params[(size_t) commonIdx (0, Com::on)] == a.params[(size_t) commonIdx (0, Com::on)]);
}
TEST ("design", "the bank holds 500 uniquely named sounds, at least 20 per channel") { std::set<std::string> n; for (auto& f : factoryPresets()) n.insert (f.name); CHECK (factoryPresets().size() == 500 && n.size() == 500, "%d, %d names", (int) factoryPresets().size(), (int) n.size()); for (int e = 0; e < 6; ++e) CHECK (presetsForChannel (e).size() >= 20, "%s has %d", engineName (e), (int) presetsForChannel (e).size()); }
TEST ("design", "generated sounds and rhythms are identical with every compiler")
{
    // Fixed designer seeds, not the bank, so that editing the bank does not touch the reference.
    // Choices must match exactly. Continuous values may differ in the last digits of pow() and exp().
    uint64_t steps = 1, choices = 1; double sum = 0; Instrument in;
    for (int i = 0; i < 40; ++i)
    {
        DesignSettings d; d.seed = (uint64_t) (500 + i); d.characters = 1u << (i % 12); d.complexity = 0.9f; const State s = designSound (State::capture (in), d, {});
        for (int k = 0; k < kNumParams; ++k) { const auto& def = paramDefs()[(size_t) k]; if (def.discrete()) choices = hashOf (choices, (uint64_t) k, (uint64_t) std::lround (s.params[(size_t) k])); else sum += (s.params[(size_t) k] - def.min) / (def.max - def.min); }
        PatternBank b; GenSettings g; g.density = 0.5f; g.complexity = 0.8f; g.randomness = 0.5f; g.humanize = 0.6f; g.variation = 0.6f; g.syncopation = 0.4f; generatePattern (b, i % 6, 0, (uint64_t) i, g);
        for (int k = 0; k < 32; ++k) { const Step t = b.step (i % 6, 0, k); steps = hashOf (steps, (uint64_t) t.velocity * 256 + t.probability, (uint64_t) t.flags * 256 + (uint8_t) t.decay); }
    }
    CHECK (steps == 15899814021072889167u, "rhythm reference is %lluu", (unsigned long long) steps);
    CHECK (choices == 17869261712020430432u, "choice reference is %lluu", (unsigned long long) choices);
    CHECK (std::fabs (sum - 7175.3308) < 0.01, "value reference is %.4f", sum);
}
