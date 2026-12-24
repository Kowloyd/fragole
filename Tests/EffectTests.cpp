#include "Test.h"
#include "../DSP/Insert.h"
using namespace fx;
static Buf wet (std::vector<std::pair<int, float>> set, double seconds, int sendParam, bool bypassDry = true)
{
    Rig r; r.only (4); r.set ("syn_xnoise", 1); r.set ("syn_xlevel1", 0); r.set ("syn_xnoiseTime", 0.01f); r.set ("syn_decay", 0.05f); r.set ("syn_sustain", 0); r.set ("fx_dlyRev", 0);
    r.in.setParam (commonIdx (4, sendParam), 1); for (auto [i, v] : set) r.in.setParam (i, v); auto b = r.run (seconds, { on (0, 60) });
    if (bypassDry) for (size_t i = 0; i < std::min<size_t> (b.l.size(), 3000); ++i) b.l[i] = b.r[i] = 0; return b;
}
static double energy (const Buf& b, double t0, double t1) { double e = 0; for (size_t i = (size_t) (t0 * 48000); i < (size_t) (t1 * 48000); ++i) e += b.l[i] * b.l[i] + b.r[i] * b.r[i]; return 10 * std::log10 (e / ((t1 - t0) * 48000) + 1e-14); }
static double total (const Buf& b) { double e = 0; for (size_t i = 0; i < b.l.size(); ++i) e += b.l[i] * b.l[i] + b.r[i] * b.r[i]; return 10 * std::log10 (e + 1e-14); }
TEST ("effects", "wet level is in proportion to the send in every mode")
{
    const double dry = total (wet ({}, 0.3, Com::fine, false));
    for (int m = 0; m < 7; ++m) { const double r = total (wet ({ { fxIdx (Eff::revMode), (float) m }, { fxIdx (Eff::revPre), 0.1f } }, 3, Com::sendRev)) - dry, d = total (wet ({ { fxIdx (Eff::dlyMode), (float) m } }, 3, Com::sendDly)) - dry; CHECK (r > -9 && r < 12 && d > -9 && d < 9, "mode %d: reverb %+.1f dB, delay %+.1f dB against the dry hit", m, r, d); }
}
TEST ("effects", "reverb decay time matches the knob") { for (float t : { 1.0f, 3.0f }) { const auto b = wet ({ { fxIdx (Eff::revDecay), t }, { fxIdx (Eff::revDamp), 0.0f } }, 1.2 * t + 0.3, Com::sendRev); const double a = energy (b, 0.15, 0.15 + 0.1 * t), c = energy (b, 0.15 + 0.5 * t, 0.15 + 0.6 * t), t60 = 60 * 0.5 * t / (a - c); CHECK (t60 > 0.7 * t && t60 < 1.3 * t, "%.1f s knob, %.2f s measured", (double) t, t60); } }
TEST ("effects", "freeze holds the tail") { Rig r; r.only (4); r.set ("syn_xnoise", 1); r.set ("syn_sendRev", 1); r.set ("fx_revDecay", 1); r.run (0.3, { on (0, 60) }); r.set ("fx_revFreeze", 1); r.run (8, {}); const auto a = r.run (2, {}), b = (r.run (16, {}), r.run (2, {})); const double d = energy (b, 0, 2) - energy (a, 0, 2); CHECK (energy (a, 0, 2) > -80 && std::fabs (d) < 1.5, "level %.1f, change over 18 s %.2f dB", energy (a, 0, 2), d); }
TEST ("effects", "every reverb and delay mode sounds, stays bounded and dies away")
{
    for (int m = 0; m < 7; ++m) { const auto b = wet ({ { fxIdx (Eff::revMode), (float) m } }, 2, Com::sendRev); CHECK (b.finite() && energy (b, 0.1, 0.5) > -90 && b.peak() < 1, "reverb %d: %.1f", m, energy (b, 0.1, 0.5)); if (m != 5) CHECK (energy (b, 1.5, 2) < energy (b, 0.1, 0.5) - 6, "reverb %d keeps ringing", m); }
    for (int m = 0; m < 7; ++m) { const auto b = wet ({ { fxIdx (Eff::dlyMode), (float) m } }, 2, Com::sendDly); CHECK (b.finite() && energy (b, 0.1, 1.2) > -90, "delay %d: %.1f", m, energy (b, 0.1, 1.2)); }
    for (int m = 0; m < 7; ++m) { Rig r; for (int e = 0; e < 6; ++e) { r.in.setParam (commonIdx (e, Com::on), 1); r.in.setParam (commonIdx (e, Com::sendRev), 1); r.in.setParam (commonIdx (e, Com::sendDly), 1); } r.set ("fx_dlyFb", 1.1f); r.set ("fx_dlyRev", 1); r.set ("fx_revDecay", 30); r.set ("fx_revMode", (float) m); r.set ("fx_dlyMode", (float) m); r.set ("glo_limiter", 0); std::vector<MidiEvent> ev; for (int i = 0; i < 60; ++i) ev.push_back (on (i * 4000, 40 + i % 30, 1)); const auto b = r.run (8, ev); CHECK (b.finite() && b.peak() < 40, "mode %d peak %.1f", m, (double) b.peak()); }
}
TEST ("effects", "synced delay lands on the beat") { Rig r; r.only (4); r.set ("syn_xnoise", 1); r.set ("syn_xlevel1", 0); r.set ("syn_xnoiseTime", 0.005f); r.set ("syn_sendDly", 1); r.set ("fx_dlyMode", 0); r.set ("fx_dlySync", 6); r.set ("fx_dlyMod", 0); r.set ("fx_dlyRev", 0); r.set ("glo_tempo", 120); const auto b = r.run (0.4, { on (0, 60) }); float best = 0; size_t at = 0; for (size_t i = 9000; i < 16000; ++i) if (std::fabs (b.l[i]) > best * 1.0001f) { best = std::fabs (b.l[i]); at = i; } CHECK (best > 0.005f && std::abs ((int) at - 12000 - r.in.latency()) < 200, "at %d", (int) at); }
TEST ("effects", "every effect control and send changes the audio")
{
    auto go = [] (int idx, float v, bool freeTime) { Rig r; r.only (4); r.set ("syn_xnoise", 1); r.set ("syn_xnoiseTime", 0.05f); r.set ("syn_sendRev", 0.5f); r.set ("syn_sendDly", 0.5f); if (freeTime) r.set ("fx_dlySync", 0); if (idx >= 0) r.in.setParam (idx, v); return r.run (1.5, { on (0, 60) }); };
    std::vector<int> all { commonIdx (4, Com::sendRev), commonIdx (4, Com::sendDly) }; for (int i = 0; i < Eff::count; ++i) all.push_back (fxIdx (i));
    for (int i : all) { const auto& d = paramDefs()[(size_t) i]; const bool ft = i == fxIdx (Eff::dlyTime); const auto base = go (-1, 0, ft); double best = 0; for (float v : { d.min, d.max }) { const auto b = go (i, v, ft); double e = 0, n = 1e-12; for (size_t k = 0; k < b.l.size(); ++k) { e += std::pow (b.l[k] - base.l[k], 2.0); n += std::pow (base.l[k], 2.0); } best = std::max (best, std::sqrt (e / n)); } CHECK (best > 0.01, "%s changes nothing (%.4f)", d.id.c_str(), best); }
}
TEST ("effects", "every delay type puts its echoes on the beat, left and right")
{
    for (int m = 0; m < 7; ++m)
    {
        Delay d; d.prepare (48000); d.set ({ m, 0.25f, 0.4f, 18000, 0.1f, 0, 1 }); d.reset(); std::vector<float> x (40000), y (40000), l (40000), r (40000); x[0] = y[0] = 1; d.process (x.data(), y.data(), l.data(), r.data(), 40000);
        double on = 0, all = 1e-12; for (int i = 100; i < 40000; ++i) { const double e = l[(size_t) i] * l[(size_t) i] + r[(size_t) i] * r[(size_t) i], g = 1500; all += e; if (std::fabs (i - std::round (i / g) * g) < (m == Delay::Granular ? 260 : 150)) on += e; } // 1/8 of the delay time
        CHECK (on / all > (m == Delay::Granular ? 0.6 : 0.97), "type %d: %.0f%% of echo energy on the grid", m, 100 * on / all);
    }
}
TEST ("effects", "inserts keep hits on the beat")
{
    for (int t = 1; t < 14; ++t) for (float a : { 0.3f, 0.8f }) for (float b : { 0.2f, 0.5f, 0.8f })
    {
        Insert in; in.prepare (48000); const double bps = 1.0 / 24000; in.set (t, a, b, 1, bps); in.reset(); std::vector<float> l (192000), r; Rng q; q.seed (2); for (int h = 0; h < 32; ++h) if (h % 8 != 5) for (int i = 0; i < 300; ++i) l[(size_t) (h * 6000 + i)] = 0.6f * q.bi() * std::exp (-(float) i / 60); r = l;
        for (int i = 0; i < 192000; i += 32) { in.set (t, a, b, 1, bps); in.process (l.data() + i, r.data() + i, 32, i * bps); }
        double on = 0, all = 1e-12; const int tol = 750; for (int i = 0; i < 192000; ++i) { const double e = l[(size_t) i] * l[(size_t) i]; const int g = i % 1500; all += e; if (g < tol || g > 1500 - (t == Insert::Reverse ? 400 : 60)) on += e; } CHECK (on / all > 0.85, "type %d a %.1f b %.1f: %.0f%% on the 1/64 grid", t, (double) a, (double) b, 100 * on / all);
        double strong = 0; for (int i = 0; i < 192000; ++i) { const int g = i % 3000; if (g < 600 || g > 2600) strong += l[(size_t) i] * l[(size_t) i]; } if (t != Insert::ShortDelay && ! (t >= Insert::Stutter && b > 0.7f)) CHECK (strong / all > 0.85, "type %d a %.1f b %.1f: %.0f%% on 1/32", t, (double) a, (double) b, 100 * strong / all);
    }
}
