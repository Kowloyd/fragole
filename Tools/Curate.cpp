// Curates the generated part of the bank. Every recipe is rendered and must be audible, on the beat,
// free of bell-like ringing, able to fall silent, and different from every other sound. A recipe that
// fails gets the next seed. Prints: name <tab> seed <tab> trim in dB.
#include "../Core/Designer.h"
#include <complex>
#include <cstdio>
#include <cstring>
using namespace fx;
namespace
{
struct Audio { std::vector<float> l, r; };
Audio note (const State& s, double seconds, int seed = 1, bool dry = false, bool* ended = nullptr) // the same situation as in the preset tests
{
    Instrument in; in.prepare (48000, 512); withRhythm (withSound (State::capture (in), s), buildRhythm (factoryRhythms()[7])).apply (in); in.setParam (Glo::seed, (float) seed);
    if (dry) for (int e = 0; e < 6; ++e) { in.setParam (commonIdx (e, Com::sendRev), 0); in.setParam (commonIdx (e, Com::sendDly), 0); }
    const int n = (int) (seconds * 100) * 480; Audio a; a.l.resize ((size_t) n); a.r.resize ((size_t) n);
    for (int i = 0; i < n; i += 480) { float* o[Instrument::kOutputs] { &a.l[(size_t) i], &a.r[(size_t) i] }; const bool on = i == 0, off = i <= 90000 && 90000 < i + 480; MidiEvent ev { on ? MidiEvent::NoteOn : MidiEvent::NoteOff, on ? 0 : 90000 - i, 60, 0.8f }; in.process (&ev, on || off, o, 480); }
    if (ended != nullptr) *ended = in.meters.voices == 0;
    return a;
}
std::vector<double> fingerprint (const Audio& k) // same measure as the preset test
{
    std::vector<double> fp; static const double edge[] { 0, .01, .025, .05, .1, .2, .4, .8, 1.6 }, hz[] { 90, 300, 900, 2500, 6000, 12000 }; const size_t start = (size_t) Limiter::latencyFor (48000);
    for (double h : hz) { Svf bp; bp.set (h, 1.4f, 48000); std::vector<float> y (k.l.size()); for (size_t i = 0; i < y.size(); ++i) y[i] = bp.band (k.l[i] + k.r[i]); for (int w = 0; w < 8; ++w) { double e = 0; const size_t a = start + (size_t) (edge[w] * 48000), z = start + (size_t) (edge[w + 1] * 48000); for (size_t i = a; i < z; ++i) e += y[i] * y[i]; fp.push_back (10 * std::log10 (e / (double) (z - a) + 1e-7)); } }
    return fp;
}
double lateness (const State& s) { double sum = 0; for (int seed = 1; seed <= 6; ++seed) { const auto b = note (s, 0.5, seed, true); std::vector<double> e; for (size_t i = (size_t) Limiter::latencyFor (48000); i < 19000; i += 48) { double a = 0; for (size_t k = 0; k < 144; ++k) a += b.l[i + k] * b.l[i + k] + b.r[i + k] * b.r[i + k]; e.push_back (std::sqrt (a)); } const double mx = *std::max_element (e.begin(), e.end()); size_t t = 0; while (e[t] < 0.5 * mx) ++t; sum += (double) t; } return sum / 6; }
// Bell measure: after 120 ms, is what still rings a handful of clear partials?
bool rings (const Audio& a)
{
    constexpr int N = 8192; std::vector<std::complex<double>> x (N); double early = 0, late = 0; for (int i = 0; i < 5000; ++i) early = std::max (early, (double) std::fabs (a.l[(size_t) i])); for (int i = 0; i < N; ++i) { const float v = a.l[(size_t) (5760 + i)]; late = std::max (late, (double) std::fabs (v)); x[(size_t) i] = v * (0.5 - 0.5 * std::cos (2 * kPi * i / N)); }
    if (late < 0.05 * early) return false;                   // already gone: a click may be tonal
    for (size_t i = 1, j = 0; i < N; ++i) { size_t bit = N >> 1; for (; j & bit; bit >>= 1) j ^= bit; j ^= bit; if (i < j) std::swap (x[i], x[j]); }
    for (size_t len = 2; len <= N; len <<= 1) { const auto wl = std::polar (1.0, -2 * kPi / (double) len); for (size_t i = 0; i < N; i += len) { std::complex<double> w (1); for (size_t k = 0; k < len / 2; ++k) { const auto u = x[i + k], v = x[i + k + len / 2] * w; x[i + k] = u + v; x[i + k + len / 2] = u - v; w *= wl; } } }
    std::vector<double> p; double sum = 1e-15, all = 1e-15; for (int i = 5; i < 3500; ++i) { const double e = std::norm (x[(size_t) i]); all += e; if (i > 42) { p.push_back (e); sum += e; } } std::sort (p.rbegin(), p.rend()); double top = 0; for (int i = 0; i < 12; ++i) top += p[(size_t) i];
    return sum > 0.2 * all && top > 0.72 * sum;
}
}
int main()
{
    std::vector<std::vector<double>> taken; for (auto& f : factoryPresets()) if (f.seed == 0) taken.push_back (fingerprint (note (buildSound (f), 2)));
    int moved = 0, index = 0;
    for (auto f : factoryRecipes())
    {
        const uint64_t first = f.seed; ++index; std::string text; f.settings = "";
        for (int tries = 0;; ++tries)
        {
            f.seed = first + (uint64_t) tries * 1000; if (tries > 150) { std::printf ("%s\tFAILED\t0\n", f.name); break; }
            f.settings = ""; State s = buildSound (f); bool ended = false; auto a = note (s, 2.2); float pk = 0; double e = 0; for (size_t i = 0; i < a.l.size(); ++i) { pk = std::max ({ pk, std::fabs (a.l[i]), std::fabs (a.r[i]) }); if (i < 24000) e += a.l[i] * a.l[i] + a.r[i] * a.r[i]; }
            if (! std::isfinite (pk) || pk < 0.03f || rings (a)) continue;
            const double loud = 10 * std::log10 (e / 48000 + 1e-12); if (std::min (-22.0 - loud, -3.5 - 20 * std::log10 ((double) pk)) > 12) continue; // too quiet to bring up
            const double trim = clamp (std::min (-22.0 - loud, -3.5 - 20 * std::log10 ((double) pk)), -12.0, 12.0); char t[32]; std::snprintf (t, sizeof t, "trim %.1f", trim); text = t; f.settings = text.c_str(); s = buildSound (f); a = note (s, 2.2);
            float p2 = 0; for (float v : a.l) p2 = std::max (p2, std::fabs (v)); if (p2 < 0.1f) continue;
            const auto fp = fingerprint (a); double nearest = 1e9; for (auto& o : taken) { double d = 0; for (size_t i = 0; i < fp.size(); ++i) d += std::fabs (fp[i] - o[i]); nearest = std::min (nearest, d / (double) fp.size()); } if (nearest < 3.05) continue;
            if (lateness (s) > 11.5) continue;
            note (s, 14, 1, false, &ended); if (! ended) continue;
            taken.push_back (fp); moved += tries > 0; std::printf ("%s\t%llu\t%.1f\n", f.name, (unsigned long long) f.seed, trim); break;
        }
        std::fflush (stdout); if (index % 50 == 0) std::fprintf (stderr, "%d done, %d reseeded\n", index, moved);
    }
    return 0;
}
