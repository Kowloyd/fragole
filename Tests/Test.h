#pragma once
#include "../Core/State.h"
#include <cstdio>
#include <functional>
#include <string>
struct TestCase { const char* group; const char* name; std::function<void()> fn; };
std::vector<TestCase>& registry(); extern int gFails;
struct Reg { Reg (const char* g, const char* n, std::function<void()> f) { registry().push_back ({ g, n, std::move (f) }); } };
#define CAT2(a,b) a##b
#define CAT(a,b) CAT2(a,b)
#define TEST(group, name) static void CAT(t_,__LINE__)(); static Reg CAT(r_,__LINE__) (group, name, CAT(t_,__LINE__)); static void CAT(t_,__LINE__)()
#define CHECK(c, ...) do { if (! (c)) { ++gFails; std::printf ("    FAIL %s:%d  %s  ", __FILE__, __LINE__, #c); std::printf (" " __VA_ARGS__); std::printf ("\n"); } } while (0)

extern std::atomic<bool> gCountAllocs; extern std::atomic<int> gAllocs;
struct Buf { std::vector<float> l, r; float peak() const { float p = 0; for (float x : l) p = std::max (p, std::fabs (x)); for (float x : r) p = std::max (p, std::fabs (x)); return p; }
    double rms() const { double e = 0; for (float x : l) e += x * x; for (float x : r) e += x * x; return std::sqrt (e / (double) std::max<size_t> (1, l.size() * 2)); }
    bool finite() const { for (float x : l) if (! std::isfinite (x)) return false; for (float x : r) if (! std::isfinite (x)) return false; return true; } };
struct Rig
{
    fx::Instrument in; double sr;
    explicit Rig (double s = 48000, int block = 512) : sr (s) { in.prepare (s, block); }
    void set (const char* id, float v) { const int i = fx::findParam (id); CHECK (i >= 0, "%s", id); if (i >= 0) in.setParam (i, v); }
    void only (int e) { for (int k = 0; k < 6; ++k) in.setParam (fx::commonIdx (k, fx::Com::on), k == e ? 1.0f : 0.0f); in.setParam (fx::Glo::variation, 0); in.setParam (fx::Glo::limiter, 0); }
    // Renders in `block`-sized calls; block 0 uses irregular sizes.
    Buf run (double seconds, std::vector<fx::MidiEvent> ev, int block = 512, fx::HostTransport host = {})
    {
        const int n = (int) (seconds * sr); Buf b; b.l.resize ((size_t) n); b.r.resize ((size_t) n); fx::Rng rr; rr.seed (5); size_t k = 0; std::vector<fx::MidiEvent> now; now.reserve (64); const double p0 = host.ppq;
        for (int at = 0; at < n;)
        {
            const int m = std::min (n - at, block > 0 ? block : 1 + (int) (rr.uni() * 700)); now.clear();
            while (k < ev.size() && ev[k].offset < at + m) { now.push_back (ev[k++]); now.back().offset -= at; }
            float* out[fx::Instrument::kOutputs] {}; out[0] = b.l.data() + at; out[1] = b.r.data() + at; host.ppq = p0 + at * host.bpm / (60 * sr);
            gCountAllocs = true; in.process (now.data(), (int) now.size(), out, m, host); gCountAllocs = false; at += m;
        }
        return b;
    }
};
inline fx::MidiEvent on (int t, int n, float v = 0.8f) { return { fx::MidiEvent::NoteOn, t, n, v }; }
inline fx::MidiEvent off (int t, int n) { return { fx::MidiEvent::NoteOff, t, n, 0 }; }
double pitchOf (const std::vector<float>&, double sr, double lo, double hi, size_t from, size_t len);
