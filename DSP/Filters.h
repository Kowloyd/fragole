#pragma once
#include "../Core/Common.h"
namespace fx
{
// Topology-preserving state-variable filter: stays stable under fast modulation.
struct Svf
{
    float g = 0, k = 1, a1 = 0, a2 = 0, a3 = 0, s1 = 0, s2 = 0, lp = 0, bp = 0, hp = 0;
    void reset() { s1 = s2 = lp = bp = hp = 0; }
    void set (double hz, float q, double sr)
    {
        g = (float) std::tan (kPi * clamp (hz, 10.0, sr * 0.45) / sr);
        k = 1.0f / std::max (0.3f, q);
        a1 = 1.0f / (1.0f + g * (g + k)); a2 = g * a1; a3 = g * a2;
    }
    void tick (float x)
    {
        const float v3 = x - s2;
        bp = a1 * s1 + a2 * v3;
        lp = s2 + a2 * s1 + a3 * v3;
        s1 = 2.0f * bp - s1; s2 = 2.0f * lp - s2;
        hp = x - k * bp - lp;
    }
    float low  (float x) { tick (x); return lp; }
    float high (float x) { tick (x); return hp; }
    float band (float x) { tick (x); return bp * k; } // unity gain at centre
};
struct OnePole
{
    float a = 1, z = 0;
    void set (double hz, double sr) { a = 1.0f - (float) std::exp (-2.0 * kPi * std::min (hz, sr * 0.49) / sr); }
    float low (float x) { z += a * (x - z); return z; }
    float high (float x) { return x - low (x); }
};
struct DcBlock
{
    float x1 = 0, y1 = 0, r = 0.999f;
    void set (double sr) { r = (float) std::exp (-2.0 * kPi * 8.0 / sr); }
    float tick (float x) { y1 = x - x1 + r * y1; x1 = x; return y1; }
};
}
