#pragma once
#include "../Core/Common.h"
namespace fx
{
// First-order antiderivative anti-aliasing: distortion without oversampling latency.
struct AdaaTanh
{
    double x1 = 0, F1 = 0;
    static double F (double x) { const double a = std::fabs (x); return a + std::log1p (std::exp (-2.0 * a)) - 0.6931471805599453; }
    void reset() { x1 = F1 = 0; }
    float tick (double x)
    {
        const double f = F (x), d = x - x1;
        const double y = std::fabs (d) > 1.0e-4 ? (f - F1) / d : std::tanh (0.5 * (x + x1));
        x1 = x; F1 = f;
        return (float) y;
    }
};
struct AdaaFold // sine wavefolder
{
    double x1 = 0, F1 = -1;
    void reset() { x1 = 0; F1 = -1; }
    float tick (double x)
    {
        const double f = -std::cos (x), d = x - x1;
        const double y = std::fabs (d) > 1.0e-4 ? (f - F1) / d : std::sin (0.5 * (x + x1));
        x1 = x; F1 = f;
        return (float) y;
    }
};
// Single-sideband frequency shifter (two 4-stage all-pass chains in quadrature).
struct FrequencyShifter
{
    struct Ap { double c = 0, x1 = 0, x2 = 0, y1 = 0, y2 = 0;
        double tick (double x) { const double y = c * (x + y2) - x2; x2 = x1; x1 = x; y2 = y1; y1 = y; return y; } };
    Ap a[4], b[4]; double dly = 0; float ph = 0;
    FrequencyShifter()
    {
        const double ca[] { 0.6923878, 0.9360654322959, 0.9882295226860, 0.9987488452737 };
        const double cb[] { 0.4021921162426, 0.8561710882420, 0.9722909545651, 0.9952884791278 };
        for (int i = 0; i < 4; ++i) { a[i].c = ca[i] * ca[i]; b[i].c = cb[i] * cb[i]; }
    }
    void reset() { for (auto& s : a) { const double c = s.c; s = {}; s.c = c; } for (auto& s : b) { const double c = s.c; s = {}; s.c = c; } dly = 0; ph = 0; }
    float tick (float x, float incTurns)
    {
        double p = x, q = x;
        for (auto& s : a) p = s.tick (p);
        for (auto& s : b) q = s.tick (q);
        const double i = dly; dly = p;
        ph += incTurns; ph -= std::floor (ph);
        return (float) (i * sinTurns (ph + 0.25f) - q * sinTurns (ph));
    }
};
}
