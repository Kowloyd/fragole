#include "Test.h"
#include "../DSP/Modal.h"
#include "../DSP/Oscillators.h"
using namespace fx;
TEST ("dsp", "fast sine error below 1e-5") { float e = 0; for (int i = -30000; i < 30000; ++i) { const float x = (float) i * 0.001f; e = std::max (e, std::fabs (sinTurns (x) - (float) std::sin (2 * kPi * (double) x))); } CHECK (e < 1.0e-5f, "err %g", (double) e); }
TEST ("dsp", "modal bank and waveguide are in tune at 44.1 and 96 kHz")
{
    for (double sr : { 44100.0, 96000.0 }) for (double f : { 55.0, 220.0, 880.0 })
    {
        ModalBank b; b.reset(); b.setCount (8); b.setMode (0, f, 4, 1, 1, sr); std::vector<float> x ((size_t) sr); for (size_t i = 0; i < x.size(); ++i) { float l = 0, r = 0; b.tick (i == 0 ? 1.0f : 0.0f, l, r); x[i] = l; }
        double m = pitchOf (x, sr, f * 0.95, f * 1.05, 0, (size_t) (sr / 2)); CHECK (std::fabs (1200 * std::log2 (m / f)) < 3, "modal %.1f got %.2f", f, m);
        Waveguide w; w.prepare (sr); w.set (f, 4, 0.1f, 6000); for (size_t i = 0; i < x.size(); ++i) x[i] = w.tick (i == 0 ? 1.0f : 0.0f);
        m = pitchOf (x, sr, f * 0.95, f * 1.05, 0, (size_t) (sr / 2)); CHECK (std::fabs (1200 * std::log2 (m / f)) < 12, "waveguide %.1f got %.2f", f, m);
    }
}
TEST ("dsp", "wavetables stay band-limited") // energy off the harmonic series of a high saw is alias energy
{
    const auto& w = Wavetables::get(); const double sr = 48000, f = 48000.0 * 85 / 1024; std::vector<double> x (1024); float ph = 0; for (auto& v : x) { v = w.read (1, Wavetables::mipFor ((float) (f / sr)), ph); ph = wrap01 (ph + (float) (f / sr)); }
    double sig = 0, alias = 0; for (int k = 1; k < 512; ++k) { double c = 0, s = 0; for (int i = 0; i < 1024; ++i) { c += x[(size_t) i] * std::cos (2 * kPi * k * i / 1024); s += x[(size_t) i] * std::sin (2 * kPi * k * i / 1024); } (k % 85 == 0 ? sig : alias) += c * c + s * s; }
    CHECK (10 * std::log10 (alias / sig) < -60, "alias %.1f dB", 10 * std::log10 (alias / sig));
}
TEST ("dsp", "limiter never exceeds its ceiling") { Limiter l; l.prepare (48000); Rng r; r.seed (3); float pk = 0; for (int b = 0; b < 500; ++b) { float x[64], y[64]; for (int i = 0; i < 64; ++i) { const float g = r.uni() < 0.01f ? 20.0f : 0.5f; x[i] = g * r.bi(); y[i] = g * r.bi(); } l.process (x, y, 64, true); for (float v : x) pk = std::max (pk, std::fabs (v)); } CHECK (pk <= 0.9665f && pk > 0.9f, "peak %f", (double) pk); }
TEST ("engines", "each engine sounds alone, finite, at all six sample rates")
{
    for (double sr : { 44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0 }) for (int e = 0; e < 6; ++e)
    { Rig r (sr); r.only (e); const auto b = r.run (1.0, { on (0, 60) }); CHECK (b.finite() && b.peak() > 0.05f && b.peak() < 2.5f, "engine %d at %.0f: peak %.3f", e, sr, (double) b.peak()); }
}
TEST ("engines", "loudness is consistent between 48 and 192 kHz (within 2.5 dB)")
{ auto hits = [] (int sr) { std::vector<MidiEvent> v; for (int i = 0; i < 12; ++i) v.push_back (on (sr / 4 * i, 48 + i * 2)); return v; }; for (int e = 0; e < 6; ++e) { Rig a (48000), b (192000); a.only (e); b.only (e); const double d = 20 * std::log10 (b.run (4, hits (192000)).rms() / a.run (4, hits (48000)).rms()); CHECK (std::fabs (d) < 2.5, "engine %d: %.2f dB", e, d); } }
TEST ("engines", "every option of every selector is audible and bounded")
{
    for (int e = 0; e < 6; ++e) for (int p = 0; p < kEngineCounts[(size_t) e]; ++p)
    {
        const int i = engineIdx (e, p); const auto& d = paramDefs()[(size_t) i]; if (d.kind != Kind::Choice) continue;
        for (int c = 0; c < (int) d.choices.size(); ++c)
        {
            Rig r; r.only (e); r.in.setParam (i, (float) c);
            if (d.id == "res_xmodel2") { r.set ("res_xlevel1", 0); r.set ("res_xlevel2", 1); } if (d.id == "res_xmodel3") { r.set ("res_xlevel1", 0); r.set ("res_xlevel3", 1); }
            if (d.id.find ("sourceA") != std::string::npos) r.in.setParam (engineIdx (e, e == 3 ? (int) Gli::mix : (int) Tex::mix), 0); if (d.id.find ("sourceB") != std::string::npos) r.in.setParam (engineIdx (e, e == 3 ? (int) Gli::mix : (int) Tex::mix), 1);
            const auto b = r.run (1.0, { on (0, 60) }); CHECK (b.finite() && b.peak() > 0.02f && b.peak() < 3.0f, "%s = %s: peak %.4f", d.id.c_str(), d.choices[(size_t) c].c_str(), (double) b.peak());
        }
    }
}
// The "no fake controls" test: moving any engine parameter must change the audio.
TEST ("engines", "every engine parameter audibly does something")
{
    struct Ctx { const char* set; }; static const std::vector<const char*> ctx[6] {
        { "", "imp_xosc2 0.6 imp_xwave 1.5 imp_xlayers 4 imp_xdrive 0.5 imp_xresonance 0.8 imp_xnoise 0.6" },
        { "", "res_xlevel2 0.8 res_xlevel3 0.8 res_xexciter 1 res_xinharm 0.8", "res_xmodel1 20 res_xexciter 5" },
        { "grn_xdensity 60", "grn_xsourceMix 0.5 grn_xsource 2 grn_xspread 0 grn_xcloud 2", "grn_xsync 4 grn_xsource 1" },
        { "", "gli_xburst 8 gli_xstutter 0.8 gli_xglitch 0.8 gli_xring 0.5 gli_xsourceA 4 gli_xbodyTime 2", "gli_xsourceA 5 gli_xsourceB 8 gli_xbodyTime 2" },
        { "syn_xlevel1 0.8 syn_xlevel2 0.6 syn_xlevel3 0.6 syn_xlevel4 0.6 syn_xpm1 0.4 syn_xpm2 0.4 syn_xpm3 0.4 syn_xinput4 1 syn_xpm4 0.4 syn_xnoise 0.5 syn_xclaps 3 syn_xunison 3 syn_xpitchAmt 12",
          "syn_xwave1 5 syn_xwave2 4 syn_xlevel2 0.7 syn_xmorph 0.3 syn_xtableEnv 0.3", "syn_xwave1 5 syn_xinput1 2 syn_xratio2 0.7 syn_xsync1 0" },
        { "", "tex_xsourceA 0 tex_xsourceB 5 tex_xmix 0.5", "tex_xsourceA 1 tex_xsourceB 6 tex_xlength 0.5" } };
    for (int e = 0; e < 6; ++e)
    {
        auto render = [&] (const char* setup, int idx, float v) { Rig r; r.only (e); std::string s (setup), id; size_t a = 0; while (a < s.size()) { const auto sp = s.find (' ', a); id = s.substr (a, sp - a); const auto en = s.find (' ', sp + 1); r.set (id.c_str(), std::strtof (s.c_str() + sp, nullptr)); a = en == std::string::npos ? s.size() : en + 1; } if (idx >= 0) r.in.setParam (idx, v); return r.run (1.0, { on (0, 60, 0.7f), off (30000, 60) }); };
        std::vector<Buf> base; for (auto* c : ctx[e]) base.push_back (render (c, -1, 0));
        for (int p = 0; p < kEngineCounts[(size_t) e]; ++p)
        {
            const int i = engineIdx (e, p); const auto& d = paramDefs()[(size_t) i]; double best = 0;
            for (size_t c = 0; c < ctx[e].size() && best < 0.02; ++c) for (float v : { d.min + 0.9f * (d.max - d.min), d.min + 0.1f * (d.max - d.min) })
            { const auto b = render (ctx[e][c], i, v); double diff = 0, en = 1e-12; for (size_t k = 0; k < b.l.size(); ++k) { diff += std::pow (b.l[k] - base[c].l[k], 2.0) + std::pow (b.r[k] - base[c].r[k], 2.0); en += std::pow (base[c].l[k], 2.0) + std::pow (base[c].r[k], 2.0); } best = std::max (best, std::sqrt (diff / en)); }
            CHECK (best >= 0.02, "%s changes nothing (%.4f)", d.id.c_str(), best);
        }
    }
}
TEST ("engines", "played notes track the keyboard (resonator, synth)")
{
    for (int e : { 1, 4 }) for (int n : { 48, 60, 72 }) { Rig r; r.only (e); if (e == 1) { r.set ("res_xmodel1", 13); r.set ("res_xexcTime", 0.1f); } r.set ("syn_xpm1", 0); const auto b = r.run (0.6, { on (0, n) }); const double f = noteToHz (n + (e == 1 ? 0 : 0)), m = pitchOf (b.l, 48000, f * 0.9, f * 1.1, 2000, 16000); CHECK (std::fabs (1200 * std::log2 (m / f)) < 6, "engine %d note %d: %.2f vs %.2f Hz", e, n, m, f); }
}
TEST ("engines", "Air adds real energy above 7 kHz to every engine")
{
    auto top = [] (int e, float air) { Rig r; r.only (e); r.in.setParam (commonIdx (e, Com::air), air); const auto b = r.run (0.6, { on (0, 60) }); Svf f, g; f.set (7000, 0.7f, 48000); g.set (7000, 0.7f, 48000); double s = 0; for (float x : b.l) { const float y = g.high (f.high (x)); s += y * y; } return 10 * std::log10 (s + 1e-9); };
    for (int e = 0; e < 6; ++e) CHECK (top (e, 1) > top (e, 0) + 3, "engine %d: %.1f to %.1f dB", e, top (e, 0), top (e, 1));
}
TEST ("engines", "A, D, S and R each shape every engine, one-shot or held")
{
    for (int e = 0; e < 6; ++e) for (float shot : { 0.0f, 1.0f })
    {
        auto go = [&] (int c, float v) { Rig r; r.only (e); auto set = [&] (int k, float x) { r.in.setParam (commonIdx (e, k), x); }; if (e == 0) { r.set ("imp_xbodyTime", 8); r.set ("imp_xsubTime", 8); } if (e == 1) r.set ("res_xring", 6); if (e == 2) r.set ("grn_xdensity", 100); if (e == 3) r.set ("gli_xbodyTime", 8); if (e == 4) r.set ("syn_xtime1", 12);
            set (Com::oneShot, shot); set (Com::attack, 0.01f); set (Com::decay, 0.3f); set (Com::sustain, 0.5f); set (Com::release, 0.1f); if (c >= 0) set (c, v); return r.run (1.0, { on (0, 60), off (19200, 60) }); };
        const auto base = go (-1, 0); const std::pair<int, float> moves[] { { Com::attack, 0.2f }, { Com::decay, 0.05f }, { Com::sustain, 0.05f }, { Com::release, 0.8f } };
        for (auto [c, v] : moves) { const auto b = go (c, v); double d = 0, n = 1e-12; for (size_t i = 0; i < b.l.size(); ++i) { d += std::pow (b.l[i] - base.l[i], 2.0); n += std::pow (base.l[i], 2.0); } CHECK (std::sqrt (d / n) > 0.03, "engine %d oneShot %.0f param %d: %.4f", e, shot, c, std::sqrt (d / n)); }
    }
}
TEST ("engines", "Air stays smooth over a deep bass hit (no bit-crush-like rattle, no steady wind)")
{
    auto top = [] (float air) { Rig r; r.only (4); r.set ("syn_xratio1", 0.17f); r.set ("syn_xtime1", 8); r.set ("syn_xdrive", 0); r.in.setParam (commonIdx (4, Com::air), air); auto b = r.run (1.5, { on (0, 60) }); Svf f, g; f.set (5000, .7f, 48000); g.set (5000, .7f, 48000); std::vector<double> e; double a = 0; for (size_t i = 0; i < b.l.size(); ++i) { const float y = g.high (f.high (b.l[i])); a += y * y; if (i % 48 == 47) { e.push_back (std::sqrt (a / 48)); a = 0; } } return e; };
    const auto e = top (1); double dev = 0, early = 0, late = 0; for (size_t i = 30; i < 160; ++i) { double s = 0; for (size_t k = i - 12; k <= i + 12; ++k) s += e[k] / 25; dev += (e[i] - s) * (e[i] - s) / (s * s); early += s; } for (size_t i = 1200; i < 1330; ++i) late += e[i];
    CHECK (std::sqrt (dev / 130) < 0.3, "ripple %.2f", std::sqrt (dev / 130)); CHECK (late < early * 0.05, "steady hiss %.3f", late / early);
}
TEST ("engines", "Lo Cut and Hi Cut remove what they should on every channel")
{
    for (int e = 0; e < 6; ++e)
    {
        auto band = [&] (int which, float hz, bool lowSide) { Rig r; r.only (e); if (which >= 0) r.in.setParam (commonIdx (e, which), hz); r.in.setParam (commonIdx (e, Com::air), 0.5f); const auto b = r.run (0.8, { on (0, 60) }); Svf f, g; f.set (lowSide ? 500 : 4000, .7f, 48000); g.set (lowSide ? 500 : 4000, .7f, 48000); double s = 0; for (float x : b.l) { const float y = lowSide ? g.low (f.low (x)) : g.high (f.high (x)); s += y * y; } return 10 * std::log10 (s + 1e-9); };
        CHECK (band (Com::loCut, 2000, true) < band (-1, 0, true) - 12, "engine %d lo cut", e); CHECK (band (Com::hiCut, 1000, false) < band (-1, 0, false) - 15, "engine %d hi cut", e);
    }
}
