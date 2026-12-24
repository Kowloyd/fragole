#pragma once
#include "../Core/Common.h"
#include "Filters.h"
namespace fx
{
// Bank of damped complex rotators (coupled form). Unconditionally stable for r < 1,
// so frequency and decay can move while it rings. Laid out for auto-vectorisation.
class ModalBank
{
public:
    static constexpr int kMax = 48, kLanes = 8;
    void reset() { x.fill (0); y.fill (0); n = 0; last = 0; }
    void setCount (int c) { c = clamp ((c + kLanes - 1) / kLanes * kLanes, 0, kMax); for (int i = c; i < n; ++i) x[(size_t) i] = y[(size_t) i] = 0; n = c; }
    void setMode (int i, double hz, double t60, float gainL, float gainR, double sr)
    {
        const auto u = (size_t) i;
        if (hz > sr * 0.45 || hz < 5.0) { c[u] = s[u] = 0; gl[u] = gr[u] = 0; in[u] = 0; return; }
        const double r = std::exp (-6.907755 / (std::max (0.002, t60) * sr)), w = 2.0 * kPi * hz / sr;
        c[u] = (float) (r * std::cos (w)); s[u] = (float) (r * std::sin (w));
        gl[u] = gainL; gr[u] = gainR; in[u] = 1.0f;
    }
    inline void tick (float e, float& L, float& R)
    {
        float sl[kLanes] {}, srr[kLanes] {};
        for (int b = 0; b < n; b += kLanes)
        {
            float* __restrict px = x.data() + b; float* __restrict py = y.data() + b;
            const float* __restrict pc = c.data() + b; const float* __restrict ps = s.data() + b;
            const float* __restrict a = gl.data() + b; const float* __restrict d = gr.data() + b; const float* __restrict pi = in.data() + b;
            for (int k = 0; k < kLanes; ++k)
            {
                const float nx = pc[k] * px[k] - ps[k] * py[k] + e * pi[k];
                const float ny = ps[k] * px[k] + pc[k] * py[k];
                px[k] = nx; py[k] = ny; sl[k] += ny * a[k]; srr[k] += ny * d[k];
            }
        }
        float l = 0, r = 0; for (int k = 0; k < kLanes; ++k) { l += sl[k]; r += srr[k]; }
        L += l; R += r; last = 0.5f * (l + r);
    }
    float last = 0;
private:
    int n = 0;
    alignas (32) std::array<float, kMax> x {}, y {}, c {}, s {}, gl {}, gr {}, in {};
};
// Digital waveguide with dispersion all-passes: springs, cables and pipes.
class Waveguide
{
public:
    void prepare (double r) { sr = r; buf.assign ((size_t) (r / 18.0) + 8, 0.0f); reset(); }
    void reset() { std::fill (buf.begin(), buf.end(), 0.0f); w = 0; damp.z = 0; for (auto& a : ap) a = 0; }
    void set (double hz, double t60, float dispersion, double dampHz)
    {
        hz = clamp (hz, 20.0, sr * 0.2);
        coeff = clamp (dispersion, 0.0f, 0.85f);
        damp.set (dampHz, sr);
        const double w0 = 2.0 * kPi * hz / sr, a = coeff; // subtract all-pass and damping phase delay to stay in tune
        const double apDelay = (w0 + 2.0 * std::atan2 (a * std::sin (w0), 1.0 - a * std::cos (w0))) / w0;
        const double lp = 1.0 - damp.a, lpDelay = std::atan2 (lp * std::sin (w0), 1.0 - lp * std::cos (w0)) / w0;
        const double total = sr / hz;
        int st = kStages; while (st > 0 && total - lpDelay - st * std::fabs (apDelay) < 4.0) --st;
        stages = st;
        delay = clamp ((float) (total - lpDelay - stages * std::fabs (apDelay)), 2.0f, (float) buf.size() - 4.0f);
        fb = (float) std::exp (-6.907755 / (std::max (0.01, t60) * hz));
    }
    float tick (float in)
    {
        float rp = (float) w - delay; if (rp < 0) rp += (float) buf.size();
        const int i = (int) rp; const float f = rp - (float) i; const size_t N = buf.size();
        float v = buf[(size_t) i] + f * (buf[((size_t) i + 1) % N] - buf[(size_t) i]);
        v = damp.low (v);
        for (int k = 0; k < stages; ++k) { const float y = -coeff * v + ap[k]; ap[k] = v + coeff * y; v = y; }
        const float o = in + v * fb;
        buf[(size_t) w] = o; w = (w + 1) % (int) N;
        return v;
    }
private:
    static constexpr int kStages = 6;
    std::vector<float> buf; int w = 0, stages = kStages; double sr = 48000; float delay = 100, fb = 0, coeff = 0, ap[kStages] {}; OnePole damp;
};
}
