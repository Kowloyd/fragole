#pragma once
#include "../Core/Common.h"
namespace fx
{
struct Adsr
{
    enum Stage { Idle, Attack, Decay, Release, Fade } stage = Idle;
    float v = 0, aInc = 1, dK = 0, rK = 0, sus = 1, fadeInc = 0; double sr = 48000;
    bool oneShot = false; double holdSec = 0; int64_t inDecay = 0; // one-shot: A, D, then R on its own, whatever the key does
    void prepare (double r) { sr = r; stage = Idle; v = 0; }
    void set (float a, float d, float s, float r)
    {
        aInc = (float) (1.0 / std::max (1.0, a * sr)); dK = t60Coeff (d, sr); rK = t60Coeff (r, sr); sus = s; holdSec = d;
    }
    void start() { stage = Attack; v = 0; inDecay = 0; }
    void release() { if (stage == Attack || stage == Decay) stage = Release; }
    void fadeOut (double seconds) { if (stage != Idle) { stage = Fade; fadeInc = (float) (std::max (v, 1.0e-3f) / (seconds * sr)); } }
    bool active() const { return stage != Idle; }
    float tick()
    {
        switch (stage)
        {
            case Attack:  v += aInc; if (v >= 1.0f) { v = 1.0f; stage = Decay; } break;
            case Decay:   if (oneShot && (double) ++inDecay >= holdSec * sr) { stage = Release; break; } v = sus + (v - sus) * dK; if (sus < 1.0e-4f && v < 3.0e-5f) { v = 0; stage = Idle; } break;
            case Release: v *= rK; if (v < 3.0e-5f) { v = 0; stage = Idle; } break;
            case Fade:    v -= fadeInc; if (v <= 0) { v = 0; stage = Idle; } break;
            case Idle:    v = 0; break;
        }
        return v;
    }
};
// Decaying exponential, or its exact time reversal.
struct Decay
{
    float v = 0, k = 0;
    void start (double t60, double sr, double reverseSeconds = 0)
    {
        k = t60Coeff (t60, sr); v = 1;
        if (reverseSeconds > 0) { v = (float) std::exp (-6.907755 * reverseSeconds / std::max (1.0e-4, t60)); k = 1.0f / k; }
    }
    void stop (double sr) { k = t60Coeff (0.02, sr); v = std::min (v, 1.0f); }
    float tick() { const float o = v; v *= k; return std::min (o, 1.0f); }
};
}
