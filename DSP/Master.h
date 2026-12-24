#pragma once
// Master section: three-band parametric EQ, mid/side width with mono bass, glue compressor.
// At neutral settings the signal passes untouched.
#include "../Core/Common.h"
namespace fx
{
struct MasterSettings { float loGain = 0, loFreq = 110, midGain = 0, midFreq = 1200, midQ = 0.8f, hiGain = 0, hiFreq = 7500, width = 1, monoBelow = 20, glue = 0; };
class Master
{
public:
    void prepare (double r) { sr = r; reset(); }
    void reset() { for (auto& b : band) for (auto& c : b.z) c = {}; for (auto& v : sideHp) v = 0; env = 0; gain = 1; count = 0; cur = goal; first = true; }
    void set (const MasterSettings& s) { goal = s; if (first) { cur = goal; } }
    void process (float* L, float* R, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            if (count == 0) update();
            count = (count + 1) % 32;
            double l = L[i], r = R[i];
            if (eq) for (auto& b : band) { l = b.tick (0, l); r = b.tick (1, r); }
            if (stereo)
            {
                double m = 0.5 * (l + r), s = 0.5 * (l - r) * widthNow;
                sideHp[0] += hpCoeff * (s - sideHp[0]); const double a = s - sideHp[0]; sideHp[1] += hpCoeff * (a - sideHp[1]); s = a - sideHp[1]; // side signal loses its bass
                l = m + s; r = m - s;
            }
            if (cur.glue > 0.001f)
            {
                const float p = (float) std::max (std::fabs (l), std::fabs (r)); env += (p > env ? att : rel) * (p - env);
                const float over = env > thresh ? std::pow (thresh / env, 0.6f) : 1.0f; gain += 0.01f * (over - gain); l *= gain * makeup; r *= gain * makeup;
            }
            L[i] = (float) l; R[i] = (float) r;
        }
    }
    float reduction() const { return cur.glue > 0.001f ? gain : 1.0f; }
private:
    struct Biquad
    {
        double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0; std::array<std::array<double, 2>, 2> z {};
        double tick (int c, double x) { auto& q = z[(size_t) c]; const double y = b0 * x + q[0]; q[0] = b1 * x - a1 * y + q[1]; q[1] = b2 * x - a2 * y; return y; }
        void norm (double B0, double B1, double B2, double A0, double A1, double A2) { b0 = B0 / A0; b1 = B1 / A0; b2 = B2 / A0; a1 = A1 / A0; a2 = A2 / A0; }
    };
    void update()
    {
        auto move = [this] (float MasterSettings::* m) { const float d = goal.*m - cur.*m; cur.*m = first || std::fabs (d) < 1.0e-5f ? goal.*m : cur.*m + d * 0.06f; };
        for (auto m : { &MasterSettings::loGain, &MasterSettings::loFreq, &MasterSettings::midGain, &MasterSettings::midFreq, &MasterSettings::midQ, &MasterSettings::hiGain, &MasterSettings::hiFreq, &MasterSettings::width, &MasterSettings::monoBelow, &MasterSettings::glue }) move (m);
        first = false;
        eq = std::fabs (cur.loGain) + std::fabs (cur.midGain) + std::fabs (cur.hiGain) > 0.01f; stereo = std::fabs (cur.width - 1) > 0.001f || cur.monoBelow > 20.5f; widthNow = cur.width;
        hpCoeff = 1.0 - std::exp (-2.0 * kPi * (cur.monoBelow > 20.5f ? cur.monoBelow : 1.0) / sr);
        shelf (band[0], cur.loFreq, cur.loGain, false); peak (band[1], cur.midFreq, cur.midGain, cur.midQ); shelf (band[2], cur.hiFreq, cur.hiGain, true);
        thresh = dbToGain (-4 - 20 * cur.glue); makeup = dbToGain (6.0f * cur.glue); att = 1.0f - (float) std::exp (-1.0 / (0.012 * sr)); rel = 1.0f - (float) std::exp (-1.0 / (0.16 * sr));
    }
    double omega (double hz) const { return 2 * kPi * std::min (hz, sr * 0.45) / sr; }
    void peak (Biquad& b, double hz, double db, double q) { const double A = std::pow (10.0, db / 40), w = omega (hz), al = std::sin (w) / (2 * q), c = std::cos (w); b.norm (1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A); }
    void shelf (Biquad& b, double hz, double db, bool high)
    {
        const double A = std::pow (10.0, db / 40), w = omega (hz), c = std::cos (w), al = std::sin (w) * 0.70710678, k = 2 * std::sqrt (A) * al, h = high ? -1 : 1;
        b.norm (A * ((A + 1) - h * (A - 1) * c + k), h * 2 * A * ((A - 1) - h * (A + 1) * c), A * ((A + 1) - h * (A - 1) * c - k), (A + 1) + h * (A - 1) * c + k, -h * 2 * ((A - 1) + h * (A + 1) * c), (A + 1) + h * (A - 1) * c - k);
    }
    std::array<Biquad, 3> band; std::array<double, 2> sideHp {}; MasterSettings cur, goal; double sr = 48000, hpCoeff = 0, widthNow = 1; float env = 0, gain = 1, thresh = 1, makeup = 1, att = 0, rel = 0; int count = 0; bool eq = false, stereo = false, first = true;
};
// Channel-to-channel audio. Forward routes are immediate; backward routes and self feedback pass
// through a delay and a soft clip, so no setting can run away.
class Feedback
{
public:
    void prepare (double r) { sr = r; for (auto& b : buf) b.assign ((size_t) (0.26 * r) + 64, 0.0f); reset(); }
    void reset() { for (auto& b : buf) std::fill (b.begin(), b.end(), 0.0f); w = 0; for (auto& v : lp) v = 0; for (auto& v : dc) v = 0; len = 0; quiet = true; }
    void add (float* L, float* R, int n, float amount, float seconds) // self feedback: x + a * clip (delayed output)
    {
        if (amount < 1.0e-4f && quiet) return; const float want = clamp ((float) (seconds * sr), 32.0f, (float) buf[0].size() - 8.0f); if (len <= 0) len = want; quiet = false; float pk = 0; const int N = (int) buf[0].size();
        for (int i = 0; i < n; ++i)
        {
            len += 0.0006f * (want - len); float* x[2] { L + i, R + i };
            for (int c = 0; c < 2; ++c)
            {
                float p = (float) w - len; if (p < 0) p += (float) N; const int k = (int) p; const float f = p - (float) k; const auto& b = buf[(size_t) c]; float d = b[(size_t) k] + f * (b[(size_t) ((k + 1) % N)] - b[(size_t) k]);
                lp[c] += 0.55f * (d - lp[c]); d = lp[c]; dc[c] += 0.0012f * (d - dc[c]); d -= dc[c]; const float y = *x[c] + amount * std::tanh (d); buf[(size_t) c][(size_t) w] = y; *x[c] = y; pk = std::max (pk, std::fabs (y));
            }
            w = (w + 1) % N;
        }
        silent = pk < 1.0e-6f ? silent + n : 0; if (amount < 1.0e-4f && silent > N) quiet = true;
    }
private:
    std::array<std::vector<float>, 2> buf; double sr = 48000; float lp[2] {}, dc[2] {}, len = 0; int w = 0, silent = 0; bool quiet = true;
};
}
