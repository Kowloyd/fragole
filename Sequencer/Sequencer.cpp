#include "Sequencer.h"
namespace fx
{
// Patterns are written in steps, bars are not always 16 of them. Outside 4/4 (or always, if asked)
// a pattern restarts on the bar line after as many whole bars as fit into it.
double Sequencer::phraseBeats (const TrackHeader& h, double bar, int fit)
{
    if (h.resetBars > 0) return bar * h.resetBars;
    if (fit == 2 || (fit == 0 && std::fabs (bar - 4) < 1.0e-6)) return 0;
    const double own = divisionBeats (h.division) * std::max<int> (1, h.length); return bar * std::max (1.0, std::floor (own / bar + 1.0e-6));
}
int Sequencer::mapStep (int64_t i, const TrackHeader& h, uint64_t seed, int track)
{
    const int64_t len = clamp ((int) h.length, 1, kSteps); int64_t s = i % len;
    switch (h.direction)
    {
        case TrackHeader::Reverse:  s = len - 1 - s; break;
        case TrackHeader::PingPong: if (len > 1) { const int64_t q = i % (2 * len - 2); s = q < len ? q : 2 * len - 2 - q; } break;
        case TrackHeader::Random:   s = (int64_t) (hash01 (hashOf (seed, 501, track, i)) * (float) len); break;
        default: break;
    }
    return (int) ((s + h.rotation) % len);
}
int Sequencer::stepAt (int t, int p, double beat, double bar, int fit) const { if (beat < 0) return -1; const auto h = bank.header (t, p); const double l = divisionBeats (h.division), P = phraseBeats (h, bar, fit); if (P > 0) beat -= std::floor (beat / P + 1.0e-9) * P; return mapStep ((int64_t) std::floor (std::max (0.0, beat) / l + 1.0e-9), h, 0, t); }

Sequencer::Snap Sequencer::nearest (int t, double beat, double bar, const float* P) const
{
    Snap r; double origin = 0; r.pattern = (int) P[trackIdx (t, Trk::pattern)] - 1;
    if (P[Glo::songMode] > 0.5f) { const auto pl = locate (beat, bar); if (pl.section >= 0) { origin = pl.start; const int q = bank.section (pl.section).pattern[(size_t) t]; if (q > 0 && q != 255) r.pattern = q - 1; } }
    const auto h = bank.header (t, r.pattern); const double l = divisionBeats (h.division), ph = phraseBeats (h, bar, (int) P[Glo::meterFit]); double x = beat - origin, base = 0; if (ph > 0) { base = std::floor (x / ph + 1.0e-9) * ph; x -= base; }
    auto j = (int64_t) std::floor (x / l + 0.5); if (ph > 0 && (double) j * l > ph - 1.0e-6) { j = 0; base += ph; } r.step = mapStep (j, h, (uint64_t) P[Glo::seed] + 1, t); r.beat = origin + base + (double) j * l; return r;
}
Sequencer::Place Sequencer::locate (double beat, double bar) const
{
    double total = 0; for (int i = 0; i < kSections; ++i) { const auto s = bank.section (i); total += bar * s.bars * std::max<int> (1, s.repeats); }
    Place r; if (total <= 0) { r.end = 1.0e18; r.local = beat; return r; }
    const double lap = std::floor (beat / total) * total; double at = lap;
    for (int i = 0; i < kSections; ++i)
    {
        const auto s = bank.section (i); if (s.bars == 0) continue; const double once = bar * s.bars;
        for (int k = 0; k < std::max<int> (1, s.repeats); ++k, at += once)
            if (beat < at + once) return { i, at, at + once, beat - at, (int) ((beat - at) / bar) };
    }
    return { -1, at, at + 1, 0, 0 };
}
Step Sequencer::evolved (Step st, int t, int s, int64_t epoch, uint64_t seed, const float* P, float extra)
{
    const float amount = std::min (1.0f, P[Glo::evoAmount] + extra); if (amount <= 0 || epoch <= 0) return st;
    const float vary = P[Glo::evoVary], stable = P[Glo::evoStable], strong = s % 16 == 0 ? 1.0f : s % 8 == 0 ? 0.8f : s % 4 == 0 ? 0.6f : 0.15f;
    const float rate = amount * 0.4f * (1.0f - stable * strong);                      // strong beats resist change
    for (int64_t e = epoch; e > std::max<int64_t> (0, epoch - 16); --e)
    {
        const uint64_t h = hashOf (seed, 700, t, s, e); if (hash01 (h) >= rate) continue;
        const float kind = hash01 (mix64 (h)), x = hash01 (mix64 (h + 1));
        if (x < stable * 0.35f) return st;                                            // drift back to the written step
        if (kind < 0.45f) { if (st.on()) st.flags &= (uint8_t) ~Step::On; else if (x > 0.5f) { st.flags = Step::On; st.velocity = (uint8_t) (45 + 50 * x); } }
        else if (kind < 0.7f) st.velocity = (uint8_t) clamp ((int) st.velocity + (int) ((x - 0.5f) * 90 * vary), 10, 127);
        else if (kind < 0.7f + 0.2f * vary) st.setRatchet (2 + (int) (x * 2.9f));
        else st.decay = (int8_t) clamp (st.decay + (int) ((x - 0.5f) * 120 * vary), -100, 100);
        return st;                                                                    // the latest change wins, so it moves gradually
    }
    return st;
}
void Sequencer::track (int t, int pat, double from, double to, double origin, double bps, const float* P, float evo, SeqEventList& out, double bar) const
{
    const float* T = P + trackIdx (t, 0); const auto h = bank.header (t, pat); const double len = divisionBeats (h.division);
    const uint64_t seed = (uint64_t) P[Glo::seed] + 1; const double period = 16.0 * std::exp2 (-3.0 * P[Glo::evoSpeed]), bpsec = P[Glo::tempo] / 60.0 * std::exp2 (P[Glo::speed] - 1.0f);
    const double phrase = phraseBeats (h, bar, (int) P[Glo::meterFit]); const int64_t n = clamp ((int) h.length, 1, kSteps), per = phrase > 0 ? (int64_t) std::ceil (phrase / len - 1.0e-6) : 0;
    const int64_t m0 = per > 0 ? std::max<int64_t> (0, (int64_t) std::floor ((from - 2 * len) / phrase)) : 0, m1 = per > 0 ? (int64_t) std::floor ((to + 2 * len) / phrase) : 0;
    for (int64_t m = m0; m <= m1; ++m)
    for (int64_t j = std::max<int64_t> (0, (int64_t) std::floor ((from - (double) m * phrase) / len) - 2), last = (int64_t) std::floor ((to - (double) m * phrase) / len) + 2; j <= last && (per == 0 || j < per); ++j)
    {
        const double start = (double) m * phrase; const int64_t i = m * per + j; // i: running number of the step, for seeds
        const int s = mapStep (j, h, seed, t); const int64_t cycle = per > 0 ? m * ((per + n - 1) / n) + j / n : j / n;
        Step st = evolved (bank.step (t, pat, s), t, s, (int64_t) std::floor ((start + (double) j * len) / period), seed, P, evo);
        if (! st.on()) continue;
        const uint64_t hs = hashOf (seed, 11, t, i, (int64_t) std::llround (origin * 4));
        if (hash01 (hs) >= (float) st.probability * 0.01f * T[Trk::prob]) continue;
        const int c = st.condition();
        const bool pass = c == 0 || (c <= 2 && cycle % 2 == c - 1) || (c >= 3 && c <= 5 && cycle % 3 == c - 3) || (c >= 6 && c <= 9 && cycle % 4 == c - 6) || (c == 10 && cycle == 0) || (c == 11 && cycle > 0);
        if (! pass) continue;
        const double base = std::max (0.0, start + (double) j * len + ((j & 1) ? h.swing * 0.01 * len * 0.5 : 0.0) + st.micro * 0.01 * len);
        const int rat = st.ratchet(); float vel = (float) st.velocity / 127.0f * T[Trk::velocity]; if (st.flags & Step::Ghost) vel *= 0.45f;
        vel *= 1.0f - T[Trk::rndVel] * 0.8f * hash01 (mix64 (hs + 2));
        auto emit = [&] (double at, float v, int k)
        {
            if (at < from || at >= to) return;
            SeqEvent e; e.track = t; e.offset = (int) std::ceil ((at - from) / bps - 1.0e-6);
            e.note = T[Trk::note] + st.pitch + std::round (T[Trk::rndPitch] * (hash01 (mix64 (hs + 3 + (uint64_t) k)) * 2 - 1));
            e.velocity = clamp (v, 0.0f, 1.0f); e.pan = clamp (st.pan * 0.01f + T[Trk::rndPan] * (hash01 (mix64 (hs + 40 + (uint64_t) k)) * 2 - 1), -1.0f, 1.0f);
            e.decay = std::exp2 (st.decay * 0.02f + T[Trk::rndDecay] * 1.5f * (hash01 (mix64 (hs + 80 + (uint64_t) k)) * 2 - 1));
            e.gate = std::max (1, (int) (len * gateSteps (h.gate) / rat / bps)); e.seed = hashOf (hs, 90, k); out.add (e);
        };
        for (int k = 0; k < rat; ++k) emit (base + len * k / rat, vel * (k == 0 ? 1.0f : 0.72f + 0.06f * (float) (k & 1)), k);
        if (st.flags & Step::Flam) { const double f = base - 0.024 * bpsec; if (f >= 0) emit (f, vel * 0.45f, 9); }
    }
}
void Sequencer::process (double from, double to, double bps, const float* P, SeqEventList& out, double bar) const
{
    const bool song = P[Glo::songMode] > 0.5f; const double begin = from;
    while (from < to - 1.0e-12)
    {
        Place pl; double end = to, origin = 0; Section sec;
        if (song) { pl = locate (from + 1.0e-9, bar); if (pl.section >= 0) { sec = bank.section (pl.section); origin = pl.start; end = std::min (to, std::max (pl.end, from + 1.0e-9)); } }
        const int before = out.n;
        for (int t = 0; t < kNumEngines; ++t)
        {
            if (P[trackIdx (t, Trk::on)] < 0.5f) continue;
            int pat = (int) P[trackIdx (t, Trk::pattern)] - 1;
            if (pl.section >= 0) { const int q = sec.pattern[(size_t) t]; if (q == 255) continue; if (q > 0) pat = q - 1; }
            track (t, pat, std::max (0.0, from - origin), end - origin, origin, bps, P, sec.evolve * 0.01f, out, bar);
        }
        const int shift = (int) std::lround ((from - begin) / bps); for (int k = before; k < out.n; ++k) out.e[(size_t) k].offset += shift;
        from = end;
    }
}
}
