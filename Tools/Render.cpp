// Offline renderer and CPU benchmark.
//   fragments_render list | sound <name> <seconds> <out.wav> [rhythm name] [song] | rhythms | bench
#include "../Core/State.h"
#include <chrono>
#include <cstdio>
#include <cstring>
#include <string>
using namespace fx;
static void put (FILE* f, uint32_t v, int bytes) { for (int i = 0; i < bytes; ++i) std::fputc ((int) (v >> (8 * i)) & 255, f); }
static bool wav (const char* path, const std::vector<float>& l, const std::vector<float>& r, int sr)
{
    FILE* f = std::fopen (path, "wb"); if (! f) return false; const auto bytes = (uint32_t) l.size() * 6;
    std::fputs ("RIFF", f); put (f, 36 + bytes, 4); std::fputs ("WAVEfmt ", f); put (f, 16, 4); put (f, 1, 2); put (f, 2, 2); put (f, (uint32_t) sr, 4); put (f, (uint32_t) sr * 6, 4); put (f, 6, 2); put (f, 24, 2); std::fputs ("data", f); put (f, bytes, 4);
    for (size_t i = 0; i < l.size(); ++i) for (float x : { l[i], r[i] }) put (f, (uint32_t) (int32_t) std::lround (clamp (x, -1.0f, 1.0f) * 8388607.0f), 3);
    std::fclose (f); return true;
}
int main (int argc, char** argv)
{
    const std::string cmd = argc > 1 ? argv[1] : "list"; constexpr int sr = 48000, block = 256;
    if (cmd == "list") { for (auto& p : factoryPresets()) std::printf ("%-32s %s\n", p.name, p.category); return 0; }
    if (cmd == "rhythms") { for (auto& r : factoryRhythms()) std::printf ("%-24s %s\n", r.name, r.category); return 0; }
    if ((cmd == "sound" || cmd == "preset") && argc > 4)
        for (auto& p : factoryPresets()) if (std::strcmp (p.name, argv[2]) == 0)
        {
            Instrument in; in.prepare (sr, block); const FactoryRhythm* rh = &factoryRhythms()[7]; if (argc > 5) for (auto& r : factoryRhythms()) if (std::strcmp (r.name, argv[5]) == 0) rh = &r;
            withRhythm (withSound (State::capture (in), buildSound (p)), buildRhythm (*rh)).apply (in); in.setParam (Glo::seqRun, 1); if (argc > 6) in.setParam (Glo::songMode, 1);
            const int n = (int) (std::atof (argv[3]) * sr) / block * block, tail = sr * 3 / block * block; std::vector<float> l ((size_t) (n + tail)), r (l.size());
            for (int i = 0; i < n + tail; i += block) { if (i == n) in.setParam (Glo::seqRun, 0); float* o[Instrument::kOutputs] { l.data() + i, r.data() + i }; in.process (nullptr, 0, o, block); }
            return wav (argv[4], l, r, sr) ? 0 : 1;
        }
    if (cmd == "bench")
    {
        for (int e = 0; e <= 6; ++e)
        {
            Instrument in; in.prepare (sr, block); for (int k = 0; k < 6; ++k) in.setParam (commonIdx (k, Com::on), e == 6 || e == k); std::vector<float> l (block), r (block); float* o[Instrument::kOutputs] { l.data(), r.data() };
            in.setParam (commonIdx (1, Com::sustain), 1); in.setParam (engineIdx (1, Res::ring), 8);
            double busy = 0, worst = 0; const int blocks = sr * 4 / block; int voices = 0;
            for (int i = 0; i < blocks; ++i) { MidiEvent ev[2]; int n = 0; if (i % 8 == 0) ev[n++] = { MidiEvent::NoteOn, 0, 40 + (i / 8) % 40, 0.8f }; const auto a = std::chrono::steady_clock::now(); in.process (ev, n, o, block); const double t = std::chrono::duration<double> (std::chrono::steady_clock::now() - a).count(); busy += t; worst = std::max (worst, t); voices = std::max (voices, in.meters.voices.load()); }
            std::printf ("%-18s %2d voices  average %5.1f%%  worst block %5.1f%% of one core\n", e == 6 ? "ALL SIX" : engineName (e), voices, 100 * busy / 4, 100 * worst * sr / block);
        }
        return 0;
    }
    std::fprintf (stderr, "usage: fragments_render list | rhythms | sound <name> <seconds> <out.wav> [rhythm] [song] | bench\n"); return 2;
}
