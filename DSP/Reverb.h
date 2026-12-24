#pragma once
// Algorithmic reverb: input diffusion into an 8-line feedback delay network with an
// orthogonal (Hadamard) matrix. No impulse responses.
#include "Filters.h"
#include "Shapers.h"
namespace fx
{
struct ReverbSettings { int mode = 2; float size = .5f, decay = 2, pre = .01f, diffusion = .7f, damping = .4f, mod = .3f, width = 1; bool freeze = false; };
class Reverb
{
public:
    enum Mode { Room, Chamber, Hall, Plate, Shimmer, Infinite, Experimental };
    void prepare (double r);
    void reset();
    void set (const ReverbSettings&);                              // control rate
    void process (const float* inL, const float* inR, float* outL, float* outR, int n); // adds
private:
    static constexpr int kLines = 8, kDiff = 4;
    struct Line { std::vector<float> d; int w = 0; float len = 1000, target = 1000, g = 0, lfo = 0, inc = 0; OnePole damp; DcBlock dc; };
    struct Ap { std::vector<float> d; int len = 1, w = 0; float tick (float x, float g) { float& c = d[(size_t) w]; const float y = c - g * x; c = x + g * y; w = w + 1 >= len ? 0 : w + 1; return y; } };
    struct Octave { std::vector<float> d; int w = 0; float ph = 0; float tick (float); };
    static float tap (const std::vector<float>& d, int w, float len) { float p = (float) w - len; if (p < 0) p += (float) d.size(); const int i = (int) p; const float f = p - (float) i; const size_t n = d.size(); return d[(size_t) i] + f * (d[((size_t) i + 1) % n] - d[(size_t) i]); }
    double sr = 48000; std::array<Line, kLines> line; Ap diff[2][kDiff]; Octave oct[2]; FrequencyShifter shift[2]; std::vector<float> preBuf[2]; int pw = 0; float preLen = 1, preTarget = 1, dg = .6f, modDepth = 0, width = 1, inGain = 1, shimmer = 0, weird = 0, early = 0, slew = 0.001f; float fb[2] {};
};
}
