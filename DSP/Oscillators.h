#pragma once
#include "../Core/Common.h"
#include <memory>
namespace fx
{
inline float polyBlep (float t, float dt)
{
    if (t < dt)        { t /= dt; return t + t - t * t - 1.0f; }
    if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
    return 0.0f;
}
// Band-limited oscillator morphing sine > triangle > saw > square.
struct MorphOsc
{
    float ph = 0;
    float tick (float inc, float morph)
    {
        inc = std::min (inc, 0.49f);
        const float p = ph; ph += inc; if (ph >= 1.0f) ph -= 1.0f;
        const int seg = clamp ((int) morph, 0, 2); const float f = clamp (morph - (float) seg, 0.0f, 1.0f);
        auto wave = [&] (int w) -> float
        {
            switch (w)
            {
                case 0: return sinTurns (p);
                case 1: { float t = p + 0.25f; if (t >= 1) t -= 1; return 1.0f - 4.0f * std::fabs (t - 0.5f); }
                case 2: { float t = p + 0.5f; if (t >= 1) t -= 1; return 0.75f * (2.0f * t - 1.0f - polyBlep (t, inc)); }
                default:{ float t = p + 0.5f; if (t >= 1) t -= 1; return 0.65f * ((p < 0.5f ? 1.0f : -1.0f) + polyBlep (p, inc) - polyBlep (t, inc)); }
            }
        };
        return f < 1.0e-3f ? wave (seg) : lerp (wave (seg), wave (seg + 1), f);
    }
};
// Wavetables computed from Fourier series at start-up: one band-limited copy per octave.
// Bank 0..2 are triangle, saw and square; bank 3 is an 8-frame morphing table.
class Wavetables
{
public:
    static constexpr int kSize = 2048, kMips = 11, kFrames = 11;
    static const Wavetables& get();
    float read (int frame, int mip, float phase) const
    {
        const float x = phase * kSize; const int i = (int) x; const float f = x - (float) i;
        const float* t = data.data() + ((size_t) frame * kMips + (size_t) mip) * (kSize + 1) ;
        const int j = i & (kSize - 1);
        return t[j] + f * (t[j + 1] - t[j]);
    }
    static int mipFor (float inc) { const float h = 0.5f / std::max (inc, 1.0e-6f); return clamp (kMips - 1 - (int) std::floor (std::log2 (std::max (1.0f, h))), 0, kMips - 1); }
private:
    Wavetables();
    std::vector<float> data;
};
}
