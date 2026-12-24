#include "Reverb.h"
namespace fx
{
static constexpr double kLen[] { 0.0297, 0.0371, 0.0411, 0.0437, 0.0539, 0.0613, 0.0719, 0.0833 };
struct Voicing { float scale, diffusion, damp, early; };
static constexpr Voicing kVoice[] { { .38f, .8f, 1.15f, .8f }, { .6f, .95f, 1.0f, .5f }, { 1.25f, 1, .9f, .2f }, { .72f, 1.15f, .5f, 0 }, { 1.4f, 1, .7f, 0 }, { 1.7f, 1, .45f, 0 }, { 1.1f, .6f, .6f, .3f } };
void Reverb::prepare (double r)
{
    sr = r; for (int i = 0; i < kLines; ++i) { line[(size_t) i].d.assign ((size_t) (kLen[i] * 1.7 * 2.0 * r) + 256, 0.0f); line[(size_t) i].dc.set (r); }
    static constexpr double ap[2][kDiff] { { .00477, .00359, .01273, .00930 }, { .00511, .00337, .01193, .00981 } };
    for (int c = 0; c < 2; ++c) { for (int k = 0; k < kDiff; ++k) { diff[c][k].len = std::max (1, (int) (ap[c][k] * r)); diff[c][k].d.assign ((size_t) diff[c][k].len, 0.0f); } preBuf[c].assign ((size_t) (0.3 * r) + 8, 0.0f); oct[c].d.assign ((size_t) (0.09 * r) + 8, 0.0f); }
    slew = 1.0f - (float) std::exp (-1.0 / (0.15 * r)); reset();
}
void Reverb::reset()
{
    int k = 0; for (auto& l : line) { std::fill (l.d.begin(), l.d.end(), 0.0f); l.damp.z = 0; l.lfo = (float) k++ / kLines; l.dc.x1 = l.dc.y1 = 0; l.len = l.target; }
    for (int c = 0; c < 2; ++c) { for (auto& a : diff[c]) { std::fill (a.d.begin(), a.d.end(), 0.0f); a.w = 0; } std::fill (preBuf[c].begin(), preBuf[c].end(), 0.0f); std::fill (oct[c].d.begin(), oct[c].d.end(), 0.0f); shift[c].reset(); fb[c] = 0; oct[c].w = 0; }
    pw = 0; for (auto& l : line) l.w = 0;
    preLen = preTarget;
}
void Reverb::set (const ReverbSettings& s)
{
    const auto& v = kVoice[clamp (s.mode, 0, 6)]; const float scale = v.scale * (0.35f + 1.0f * s.size); const bool hold = s.freeze;
    const double t60 = s.mode == Infinite ? 20.0 + s.decay * 8.0 : s.decay;
    for (int i = 0; i < kLines; ++i)
    {
        auto& l = line[(size_t) i]; l.target = clamp ((float) (kLen[i] * scale * sr), 32.0f, (float) l.d.size() - 200.0f);
        l.g = hold ? 1.0f : (float) std::exp (-6.907755 * l.target / (t60 * sr)); l.damp.set (hold ? sr : 600.0 * std::pow (30.0, 1.0 - (double) clamp (s.damping * v.damp, 0.0f, 1.0f)), sr); if (hold) l.damp.a = 1;
        l.inc = (float) ((0.17 + 0.11 * i) * (0.4 + 1.6 * s.mod) / sr);
    }
    modDepth = hold ? 0 : s.mod * (float) (0.00045 * sr) * (s.mode == Experimental ? 5.0f : 1.0f); dg = clamp (s.diffusion * v.diffusion * 0.72f, 0.0f, 0.8f); preTarget = clamp ((float) (s.pre * sr), 1.0f, (float) preBuf[0].size() - 4.0f);
    width = s.width; inGain = hold ? 0.0f : s.mode == Infinite ? 0.5f : 1.0f; shimmer = s.mode == Shimmer && ! hold ? 0.42f : 0.0f; weird = s.mode == Experimental && ! hold ? 0.6f : 0.0f; early = v.early;
}
float Reverb::Octave::tick (float x) // two crossfaded read heads running at double speed
{
    const int n = (int) d.size(); d[(size_t) w] = x; const float span = (float) n - 4; float o = 0;
    for (int k = 0; k < 2; ++k) { const float p = wrap01 (ph + 0.5f * (float) k); o += tap (d, w, 1.0f + span * (1.0f - p)) * (0.5f - 0.5f * sinTurns (p + 0.25f)); }
    ph = wrap01 (ph + 1.0f / span); w = (w + 1) % n; return o;
}
void Reverb::process (const float* inL, const float* inR, float* outL, float* outR, int n)
{
    const int P = (int) preBuf[0].size();
    for (int i = 0; i < n; ++i)
    {
        preLen += slew * (preTarget - preLen); preBuf[0][(size_t) pw] = inL[i]; preBuf[1][(size_t) pw] = inR[i];
        float x[2] { tap (preBuf[0], pw, preLen) * inGain, tap (preBuf[1], pw, preLen) * inGain }; pw = (pw + 1) % P; const float e0 = x[0], e1 = x[1];
        for (int c = 0; c < 2; ++c) { for (auto& a : diff[c]) x[c] = a.tick (x[c], dg); x[c] += fb[c]; }
        float v[kLines];
        for (int k = 0; k < kLines; ++k)
        {
            auto& l = line[(size_t) k]; l.len += slew * (l.target - l.len); if (std::fabs (l.len - l.target) < 0.01f) l.len = l.target; l.lfo = wrap01 (l.lfo + l.inc);
            const float len = modDepth > 0 ? l.len + modDepth * (1.0f + sinTurns (l.lfo)) : std::round (l.len); // whole samples when frozen: lossless
            v[k] = tap (l.d, l.w, len); v[k] = l.damp.low (v[k]) * l.g;
        }
        const float oL = v[0] - v[2] + v[4] - v[6], oR = v[1] - v[3] + v[5] - v[7];
        for (int h = 1; h < kLines; h *= 2) for (int a = 0; a < kLines; a += 2 * h) for (int b = a; b < a + h; ++b) { const float p = v[b], q = v[b + h]; v[b] = p + q; v[b + h] = p - q; }
        for (int k = 0; k < kLines; ++k)
        {
            auto& l = line[(size_t) k]; float y = v[k] * 0.35355339f + x[k & 1] * 0.5f; if (std::fabs (y) > 1.5f) y = std::copysign (1.5f + std::tanh (std::fabs (y) - 1.5f), y); // bounded even with endless decay
            l.d[(size_t) l.w] = y; l.w = l.w + 1 >= (int) l.d.size() ? 0 : l.w + 1;
        }
        if (shimmer > 0) { fb[0] = shimmer * oct[0].tick (oL * 0.5f); fb[1] = shimmer * oct[1].tick (oR * 0.5f); }
        else if (weird > 0) { fb[0] = weird * 0.5f * shift[0].tick (oR, (float) (170.0 / sr)); fb[1] = weird * 0.5f * shift[1].tick (oL, (float) (-113.0 / sr)); }
        else fb[0] = fb[1] = 0;
        const float a = oL * 0.7f + e0 * early * 0.5f, b = oR * 0.7f + e1 * early * 0.5f, m = 0.5f * (a + b), s = 0.5f * (a - b) * width; outL[i] += m + s; outR[i] += m - s;
    }
}
}
