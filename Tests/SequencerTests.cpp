#include "Test.h"
using namespace fx;
struct SeqRig
{
    PatternBank b; std::vector<float> p; SeqRig() { for (auto& d : paramDefs()) p.push_back (d.def); for (int t = 1; t < 6; ++t) p[(size_t) trackIdx (t, Trk::on)] = 0; }
    struct Hit { double beat; SeqEvent e; };
    std::vector<Hit> play (double beats, int chunk = 32) { Sequencer s (b); std::vector<Hit> h; const double bps = 1.0 / 24000; const int n = (int) (beats * 24000); for (int i = 0; i < n; i += chunk) { SeqEventList l; s.process (i * bps, (i + chunk) * bps, bps, p.data(), l); for (int k = 0; k < l.n; ++k) h.push_back ({ (i + l.e[(size_t) k].offset) * bps, l.e[(size_t) k] }); } return h; }
    void put (int s, Step st = {}) { st.flags |= Step::On; b.setStep (0, 0, s, st); }
    TrackHeader head() { return b.header (0, 0); }
};
static bool near (double a, double b) { return std::fabs (a - b) < 1e-4; }
TEST ("sequencer", "steps land on the grid in every division") { for (int d = 0; d < kDivisions; ++d) { SeqRig r; auto h = r.head(); h.division = (uint8_t) d; h.length = 4; r.b.setHeader (0, 0, h); r.put (0); r.put (3); const auto v = r.play (divisionBeats (d) * 8 - 0.01); CHECK (v.size() == 4, "%s: %d", divisionName (d), (int) v.size()); if (v.size() == 4) CHECK (near (v[1].beat, 3 * divisionBeats (d)) && near (v[2].beat, 4 * divisionBeats (d)), "%s", divisionName (d)); } }
TEST ("sequencer", "ratchets 1..8, swing, micro-timing, flam") {
    for (int n = 1; n <= 8; ++n) { SeqRig r; Step s; s.setRatchet (n); r.put (4, s); const auto v = r.play (3.9); CHECK ((int) v.size() == n); for (size_t k = 0; k < v.size(); ++k) CHECK (near (v[k].beat, 1 + 0.25 * (double) k / n)); }
    SeqRig w; auto h = w.head(); h.swing = 50; w.b.setHeader (0, 0, h); w.put (0); w.put (1); auto v = w.play (3.9); CHECK (v.size() == 2 && near (v[1].beat, 0.25 + 0.0625));
    SeqRig m; Step s; s.micro = -40; m.put (4, s); v = m.play (3.9); CHECK (v.size() == 1 && near (v[0].beat, 0.9)); SeqRig f; Step q; q.flags = Step::Flam; f.put (8, q); v = f.play (3.9); CHECK (v.size() == 2 && v[0].e.velocity < v[1].e.velocity && near (v[1].beat, 2)); }
TEST ("sequencer", "probability, conditions and polymeter") {
    SeqRig r; Step s; s.probability = 30; for (int i = 0; i < 16; ++i) r.put (i, s); const auto n = (double) r.play (400).size() / 1600; CHECK (std::fabs (n - 0.3) < 0.04, "%.3f", n);
    SeqRig c; for (int k = 1; k <= 11; ++k) { Step t; t.setCondition (k); c.put (k, t); } std::array<int, 12> cnt {}; for (auto& h : c.play (48)) ++cnt[(size_t) ((int) std::lround (h.beat * 4) % 16)]; const int want[] { 0, 6, 6, 4, 4, 4, 3, 3, 3, 3, 1, 11 }; for (size_t k = 1; k < 12; ++k) CHECK (cnt[k] == want[k], "%s %d", conditionName ((int) k), cnt[k]);
    SeqRig p; p.p[(size_t) trackIdx (1, Trk::on)] = 1; auto h = p.head(); h.length = 12; p.b.setHeader (1, 0, h); p.put (0); p.b.setStep (1, 0, 0, p.b.step (0, 0, 0)); int a = 0, b = 0, both = 0; double la = -1; for (auto& e : p.play (48)) { (e.e.track == 0 ? a : b)++; both += e.beat == la; la = e.beat; } CHECK (a == 12 && b == 16 && both == 4, "%d %d %d", a, b, both); }
TEST ("sequencer", "direction, rotation and euclid") {
    SeqRig r; auto h = r.head(); h.length = 4; h.direction = TrackHeader::Reverse; r.b.setHeader (0, 0, h); r.put (0); CHECK (near (r.play (1)[0].beat, 0.75)); h.direction = TrackHeader::PingPong; r.b.setHeader (0, 0, h); auto v = r.play (3); CHECK (v.size() == 2 && near (v[1].beat, 1.5)); h.direction = 0; h.rotation = 1; r.b.setHeader (0, 0, h); CHECK (near (r.play (1)[0].beat, 0.75));
    PatternBank b; for (int len = 1; len <= 32; ++len) for (int k = 0; k <= len; ++k) { b.euclid (0, 0, k, len, 0, 100); int n = 0, last = -1, lo = 99, hi = 0, first = -1; for (int s = 0; s < 32; ++s) if (b.step (0, 0, s).on()) { ++n; if (last >= 0) { lo = std::min (lo, s - last); hi = std::max (hi, s - last); } else first = s; last = s; } if (n > 1) { const int wrap = len - last + first; lo = std::min (lo, wrap); hi = std::max (hi, wrap); } CHECK (n == k && (n < 2 || hi - lo <= 1), "E(%d,%d)", k, len); } }
TEST ("sequencer", "arrangement plays sections in order with their own patterns") {
    SeqRig r; r.p[Glo::songMode] = 1; r.put (0); auto st = r.b.step (0, 0, 0); r.b.setStep (0, 1, 0, st); r.b.setStep (0, 1, 8, st); Section a; a.bars = 1; a.repeats = 2; a.pattern[0] = 1; Section b; b.bars = 1; b.pattern[0] = 2; Section c; c.bars = 1; c.pattern[0] = 255; r.b.setSection (0, a); r.b.setSection (1, b); r.b.setSection (2, c);
    const auto v = r.play (32); std::vector<double> want { 0, 4, 8, 10, 16, 20, 24, 26 }; CHECK (v.size() == want.size(), "%d", (int) v.size()); for (size_t i = 0; i < std::min (v.size(), want.size()); ++i) CHECK (near (v[i].beat, want[i]), "%f", v[i].beat); }
TEST ("sequencer", "generator is seeded, varied, and follows its controls") {
    PatternBank a, b; auto cnt = [] (PatternBank& k, int t) { int n = 0; for (int s = 0; s < 32; ++s) n += k.step (t, 0, s).on(); return n; }; int differ = 0; for (int t = 0; t < 6; ++t) { generatePattern (a, t, 0, 5, {}); generatePattern (b, t, 0, 5, {}); for (int s = 0; s < 32; ++s) CHECK (a.step (t, 0, s) == b.step (t, 0, s)); generatePattern (b, t, 0, 6, {}); bool d = false; for (int s = 0; s < 32; ++s) d |= ! (a.step (t, 0, s) == b.step (t, 0, s)); differ += d; } CHECK (differ == 6);
    int lo = 0, hi = 0, down = 0; for (int s = 0; s < 40; ++s) { GenSettings g; g.density = 0.15f; generatePattern (a, 2, 0, (uint64_t) s, g); lo += cnt (a, 2); g.density = 0.9f; generatePattern (a, 2, 0, (uint64_t) s, g); hi += cnt (a, 2); g = {}; g.stability = 1; generatePattern (a, 0, 0, (uint64_t) s, g); down += a.step (0, 0, 0).on(); } CHECK (hi > lo * 2 && down == 40, "%d %d %d", lo, hi, down); }
TEST ("sequencer", "EVOLVE drifts gradually and is repeatable") {
    SeqRig r; for (int i = 0; i < 16; i += 2) r.put (i); auto sig = [&] { std::vector<std::vector<int>> bars (16); for (auto& h : r.play (64)) bars[(size_t) (h.beat / 4)].push_back ((int) std::lround (h.beat * 48) % 192); return bars; }; const auto still = sig(); for (auto& b : still) CHECK (b == still[0]); r.p[Glo::evoAmount] = 0.6f; r.p[Glo::evoSpeed] = 0.7f; r.p[Glo::evoStable] = 0.3f; const auto e = sig(); CHECK (e[0] == still[0]); int changed = 0; for (auto& b : e) changed += b != still[0]; CHECK (changed >= 8, "%d bars changed", changed); CHECK (e == sig()); }
TEST ("sequencer", "follows the host: start mid-song, loop back, no lost or doubled hits") {
    Rig r; r.only (0); Step s; s.flags = Step::On; r.in.patterns().setStep (0, 0, 0, s); int hits = 0; float prev = 0; std::vector<float> l (480), q (480); float* out[14] { l.data(), q.data() }; double ppq = 0; r.set ("imp_xbodyTime", 0.03f); r.set ("imp_xsubTime", 0.03f); r.set ("imp_xresonance", 0); r.set ("imp_xnoise", 0);
    for (int i = 0; i < 1000; ++i) { r.in.process (nullptr, 0, out, 480, { true, true, ppq, 120 }); float p = 0; for (float x : l) p = std::max (p, std::fabs (x)); if (p > 0.05f && prev < 0.01f) ++hits; prev = p; ppq += 480.0 / 24000; if (ppq >= 4 - 1e-9) ppq -= 4; } CHECK (hits == 5, "%d", hits); }
TEST ("sequencer", "factory rhythms are in time and in metre")
{
    for (auto& f : factoryRhythms())
    {
        const auto s = buildRhythm (f); const double bar = meterFromIndex ((int) s.params[Glo::meter]).beats(); PatternBank b; s.applyPatterns (b); const Sequencer q (b); const double bpm = s.params[Glo::tempo], bps = bpm / 60 / 48000; const bool human = std::string (f.category) == "Human", poly = std::string (f.category) == "Polymeter"; int hits = 0, off = 0, down[6] {}, reset = 0;
        for (double a = 0; a < 16 * bar; a += 32 * bps) { SeqEventList l; q.process (a, a + 32 * bps, bps, s.params.data(), l, bar); for (int k = 0; k < l.n; ++k) { const auto& e = l.e[(size_t) k]; const double p = a + e.offset * bps; auto dev = [&] (double u) { return std::fabs (p - std::round (p / u) * u) * 60000 / bpm; }; ++hits; off += std::min (dev (0.0625), dev (1.0 / 12)) > 3.0; if (dev (bar) < 3) ++down[e.track]; if (dev (4 * bar) < 3) ++reset; } }
        if (! human) CHECK (off * 50 <= hits, "%s: %d of %d hits off the grid", f.name, off, hits);
        if (! poly && bar == 4) for (int t = 0; t < 6; ++t) { const auto h = b.header (t, 0); CHECK (std::fmod (h.length * divisionBeats (h.division) + 1e-6, 2.0) < 1e-3, "%s track %d has an odd length", f.name, t); }
        int carry = 0; for (int t = 0; t < 5; ++t) carry += down[t] >= 7; CHECK (carry >= (poly || f.grid != nullptr ? 1 : 3), "%s: only %d tracks mark the downbeat", f.name, carry); CHECK (reset > 0);
    }
}
TEST ("sequencer", "odd lengths return to step 1 at the reset bar") { SeqRig r; auto h = r.head(); h.length = 10; h.resetBars = 2; r.b.setHeader (0, 0, h); r.put (0); std::vector<double> at; for (auto& e : r.play (16)) at.push_back (e.beat); const std::vector<double> want { 0, 2.5, 5, 7.5, 8, 10.5, 13, 15.5 }; CHECK (at.size() == want.size(), "%d", (int) at.size()); for (size_t i = 0; i < std::min (at.size(), want.size()); ++i) CHECK (near (at[i], want[i]), "%f", at[i]); }
TEST ("sequencer", "metre: accents and bar lengths of 3/8, 5/8, 6/8, 7/8")
{
    auto groups = [] (Meter m) { std::vector<int> g; for (int s = 0; s < m.steps(); ++s) if (metricStrength (s, m) > 0.7f) g.push_back (s / 2); return g; };
    CHECK (groups ({ 5, 8 }) == (std::vector<int> { 0, 3 })); CHECK (groups ({ 6, 8 }) == (std::vector<int> { 0, 3 })); CHECK (groups ({ 7, 8 }) == (std::vector<int> { 0, 2, 4 })); CHECK (groups ({ 3, 8 }) == (std::vector<int> { 0 })); CHECK (groups ({ 9, 8 }) == (std::vector<int> { 0, 3, 6 }));
    for (auto [m, steps] : { std::pair<Meter, int> { { 3, 8 }, 6 }, { { 5, 8 }, 10 }, { { 6, 8 }, 12 }, { { 7, 8 }, 14 } }) { CHECK (m.steps() == steps); PatternBank b; GenSettings g; g.meter = m; for (int t = 0; t < 6; ++t) for (int k = 0; k < 20; ++k) { generatePattern (b, t, 0, (uint64_t) k, g); CHECK (b.header (t, 0).length % steps == 0, "%d/8 track %d length %d", m.num, t, b.header (t, 0).length); } }
}
TEST ("sequencer", "a 4/4 pattern restarts on the bar line in any time signature")
{
    for (Meter m : { Meter { 3, 8 }, Meter { 5, 8 }, Meter { 6, 8 }, Meter { 7, 8 }, Meter { 5, 4 } }) for (int len : { 16, 32 })
    { SeqRig r; auto h = r.head(); h.length = (uint8_t) len; r.b.setHeader (0, 0, h); r.put (0); Sequencer s (r.b); const double bps = 1.0 / 24000, bar = m.beats(), phrase = bar * std::max (1.0, std::floor (len / 4.0 / bar)); std::vector<double> at; for (int i = 0; i < (int) (8 * phrase * 24000); i += 32) { SeqEventList l; s.process (i * bps, (i + 32) * bps, bps, r.p.data(), l, bar); for (int k = 0; k < l.n; ++k) at.push_back ((i + l.e[(size_t) k].offset) * bps); } int on = 0; for (double a : at) { const double d = std::fmod (a + 1e-5, phrase); on += d < 1e-3; } CHECK (on == 8, "%d/%d len %d: %d of 8 phrase starts", m.num, m.den, len, on); }
}
TEST ("sequencer", "follows the host's time signature, also when it changes mid-song")
{
    Rig r; r.only (0); Step s; s.flags = Step::On; r.in.patterns().setStep (0, 0, 0, s); r.set ("imp_xbodyTime", 0.03f); r.set ("imp_xsubTime", 0.03f); r.set ("imp_xresonance", 0); r.set ("imp_xnoise", 0); std::vector<float> l (480), q (480); float* out[14] { l.data(), q.data() }; std::vector<double> hits; float prev = 0;
    for (int i = 0; i < 1400; ++i) // two bars of 4/4, then 7/8
    { const double ppq = i * 480.0 / 24000; HostTransport h { true, true, ppq, 120 }; if (ppq < 8 - 1e-9) { h.meter = { 4, 4 }; h.barStart = std::floor (ppq / 4 + 1e-9) * 4; } else { h.meter = { 7, 8 }; h.barStart = 8 + std::floor ((ppq - 8) / 3.5 + 1e-9) * 3.5; } r.in.process (nullptr, 0, out, 480, h); float p = 0; for (float x : l) p = std::max (p, std::fabs (x)); if (p > 0.05f && prev < 0.01f) hits.push_back (ppq); prev = p; }
    const std::vector<double> want { 0, 4, 8, 11.5, 15, 18.5, 22, 25.5 }; CHECK (hits.size() >= want.size(), "%d hits", (int) hits.size()); for (size_t i = 0; i < std::min (hits.size(), want.size()); ++i) CHECK (std::fabs (hits[i] - want[i]) < 0.03, "hit %d at %.2f, expected %.2f", (int) i, hits[i], want[i]); CHECK (r.in.meter() == (Meter { 7, 8 }));
}
TEST ("sequencer", "half and double time stay on the host's beat and switch on the bar line")
{
    auto hits = [] (std::function<float (double)> speedAt) { Rig r; r.only (0); Step s; s.flags = Step::On; for (int i = 0; i < 16; i += 8) r.in.patterns().setStep (0, 0, i, s); r.set ("imp_xbodyTime", 0.03f); r.set ("imp_xsubTime", 0.03f); r.set ("imp_xresonance", 0); r.set ("imp_xnoise", 0); std::vector<float> l (480), q (480); float* out[14] { l.data(), q.data() }; std::vector<double> at; float prev = 0;
        for (int i = 0; i < 799; ++i) { const double ppq = i * 0.02; r.in.setParam (Glo::speed, speedAt (ppq)); r.in.process (nullptr, 0, out, 480, { true, true, ppq, 120 }); float p = 0; for (float x : l) p = std::max (p, std::fabs (x)); if (p > 0.05f && prev < 0.01f) at.push_back (ppq); prev = p; } return at; };
    auto same = [] (const std::vector<double>& a, const std::vector<double>& b) { if (a.size() != b.size()) return false; for (size_t i = 0; i < a.size(); ++i) if (std::fabs (a[i] - b[i]) > 0.03) return false; return true; };
    CHECK (same (hits ([] (double) { return 1.0f; }), { 0, 2, 4, 6, 8, 10, 12, 14 })); CHECK (same (hits ([] (double) { return 0.0f; }), { 0, 4, 8, 12 })); CHECK (same (hits ([] (double) { return 2.0f; }), { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15 }));
    CHECK (same (hits ([] (double b) { return b < 5 ? 1.0f : 2.0f; }), { 0, 2, 4, 6, 8, 9, 10, 11, 12, 13, 14, 15 }), "a change in bar 2 must wait for bar 3");
}
TEST ("sequencer", "live recording writes the nearest step once and does not double it")
{
    for (int late : { -900, 0, 1100 }) for (Meter m : { Meter { 4, 4 }, Meter { 7, 8 } })
    {
        Rig r; r.only (4); r.set ("syn_xtime1", 0.03f); r.in.setParam (Glo::seqRun, 1); r.in.setParam (Glo::meter, m.den == 8 ? 9.0f : 0.0f); r.in.armRecording (4); // 1/16 = 6000 samples at 120 bpm; play step 5 (index 5), a little early or late
        std::vector<MidiEvent> ev { on (5 * 6000 + late, 60, 0.8f) }; const auto b = r.run (1.0, ev); const auto& bank = r.in.patterns(); int n = 0; for (int s = 0; s < 32; ++s) n += bank.step (4, 0, s).on(); CHECK (n == 1 && bank.step (4, 0, 5).on() && bank.step (4, 0, 5).pitch == 0 && std::abs (bank.step (4, 0, 5).velocity - 102) <= 1, "offset %d: %d steps", late, n);
        int onsets = 0; float prev = 0; for (size_t i = 0; i + 480 < b.l.size(); i += 480) { float p = 0; for (size_t k = 0; k < 480; ++k) p = std::max (p, std::fabs (b.l[i + k])); onsets += p > 0.05f && prev < 0.02f; prev = p; } CHECK (onsets == 1, "offset %d: heard %d times", late, onsets);
        const auto c = r.run (m.den == 8 ? 1.75 : 2.0, {}); CHECK (c.peak() > 0.05f, "does not play back"); CHECK (r.in.recordedHits() == 1);
    }
}
