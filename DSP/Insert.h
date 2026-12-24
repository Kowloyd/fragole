#pragma once
// One insert slot on a channel: thirteen processors sharing two macro controls and a mix.
#include "Filters.h"
#include "Shapers.h"
namespace fx
{
constexpr const char* kInsertNames = "Off|Saturation|Tape|Clipper|Bitcrush|Wavefold|Ring Mod|Freq Shift|Pitch Shift|Short Delay|Transient|Compressor|Stutter|Reverse";
const char* insertLabel (int type, int control); // what Amount / Color mean for this type
class Insert
{
public:
    enum Type { Off, Saturation, Tape, Clipper, Bitcrush, Fold, Ring, FreqShift, PitchShift, ShortDelay, Transient, Compressor, Stutter, Reverse };
    void prepare (double r) { sr = r; for (auto& c : ch) c.buf.assign ((size_t) (2.05 * r) + 16, 0.0f); reset(); }
    void reset() { for (auto& c : ch) { auto b = std::move (c.buf); c = Chan {}; std::fill (b.begin(), b.end(), 0.0f); c.buf = std::move (b); c.dc.set (sr); } w = 0; ph = lfo = 0; fast = slow = gainDb = 0; fade = 0; slice = -1; age = 0; holdCount = 0; }
    void set (int newType, float a, float b, float mixAmount, double beatsPerSample);
    // `beat` drives the tempo-locked types; pass a running count when the sequencer is stopped.
    void process (float* L, float* R, int n, double beat);
    bool active() const { return type != Off; }
private:
    struct Chan { AdaaTanh sat; AdaaFold fold; OnePole tone, lo; FrequencyShifter shift; DcBlock dc; float hold = 0; double x1 = 0, F1 = 0; std::vector<float> buf; };
    float rd (int c, float d) const { const int N = (int) ch[c].buf.size(); d = clamp (d, 0.0f, (float) N - 4.0f); float q = (float) w - d; if (q < 0) q += (float) N; const int i = (int) q; const float f = q - (float) i; return ch[c].buf[(size_t) (i % N)] + f * (ch[c].buf[(size_t) ((i + 1) % N)] - ch[c].buf[(size_t) (i % N)]); }
    Chan ch[2]; double sr = 48000, bps = 0; int type = Off, w = 0; float A = 0, B = 0, mix = 1, a1 = 0, a2 = 0, a3 = 0, ph = 0, lfo = 0, fast = 0, slow = 0, gainDb = 0, fade = 0, time = 100, holdCount = 0; int64_t slice = -1, age = 0; double sliceBeats = 0.25; bool repeat = false;
};
}
