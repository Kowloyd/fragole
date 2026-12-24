#pragma once
#include "Filters.h"
namespace fx
{
struct DelaySettings { int mode = 0; float seconds = .375f, feedback = .4f, tone = 6000, mod = .1f, diffusion = 0, width = 1; };
// Seven delay types around one stereo buffer. Feedback passes a soft limiter, so settings above 100 % sustain instead of exploding.
class Delay
{
public:
    enum Mode { Stereo, PingPong, MultiTap, Tape, Granular, Rhythmic, Matrix };
    void prepare (double r) { sr = r; for (auto& b : buf) b.assign ((size_t) (4.2 * r) + 16, 0.0f); for (auto& c : ap) for (auto& a : c) a.assign ((size_t) (0.02 * r) + 4, 0.0f); slew = 1.0f - (float) std::exp (-1.0 / (0.12 * r)); reset(); }
    void reset() { for (auto& b : buf) std::fill (b.begin(), b.end(), 0.0f); for (auto& c : ap) for (auto& a : c) std::fill (a.begin(), a.end(), 0.0f); for (auto& t : tone) t.z = 0; for (auto& d : dc) d = {}; for (auto& d : dc) d.set (sr); w = aw = 0; lfo = 0; len = target; rng.seed (77); for (auto& g : gr) g = {}; next = 0; }
    void set (const DelaySettings& s) { p = s; target = clamp ((float) (s.seconds * sr), 8.0f, (float) buf[0].size() * 0.48f); if (first) { len = target; first = false; } for (auto& t : tone) t.set (s.mode == Tape ? s.tone * 0.6f : s.tone, sr); }
    void process (const float* inL, const float* inR, float* oL, float* oR, int n)
    {
        const int N = (int) buf[0].size(); const float fb = p.feedback, wow = p.mod * (p.mode == Tape ? 0.0035f : 0.0012f) * (float) sr;
        for (int i = 0; i < n; ++i)
        {
            len += slew * (target - len); lfo = wrap01 (lfo + (float) ((p.mode == Tape ? 0.9 : 0.35) / sr)); const float m = wow * sinTurns (lfo), m2 = wow * sinTurns (lfo + 0.31f); // centred, so modulation never shifts the average time
            float a = 0, b = 0, fl = 0, fr = 0, xl = inL[i], xr = inR[i];
            switch (p.mode)
            {
                case PingPong: { a = rd (0, len + m); b = rd (1, len + m2); fl = b; fr = a; const float mono = 0.7f * (xl + xr); xl = mono; xr = 0; } break;
                case MultiTap: { static const float t[] { .25f, .5f, .75f, 1 }, g[] { .5f, .7f, .55f, .8f }; for (int k = 0; k < 4; ++k) { const float v0 = rd (0, len * t[k] + m), v1 = rd (1, len * t[k] + m2); a += g[k] * (k & 1 ? 0.25f : 1.0f) * v0; b += g[k] * (k & 1 ? 1.0f : 0.25f) * v1; } fl = rd (0, len + m); fr = rd (1, len + m2); } break;
                case Rhythmic: { static const float t[] { .375f, .75f, 1 }, g[] { .75f, .6f, .9f }; for (int k = 0; k < 3; ++k) { a += g[k] * (k == 1 ? 0.2f : 1.0f) * rd (0, len * t[k] + m); b += g[k] * (k == 0 ? 0.2f : 1.0f) * rd (1, len * t[k] + m2); } fl = rd (0, len + m); fr = rd (1, len + m2); } break; // 3-3-2
                case Granular: {
                    if ((next -= 1) <= 0) { next += (float) sr * 0.022f * (0.5f + rng.uni()); for (auto& g : gr) if (g.pos >= g.len) { g.pos = 0; g.len = (int) (sr * (0.03 + 0.09 * rng.uni())); static const float at[] { 0.5f, 0.75f, 1, 1 }; const float n1 = rng.uni(), n2 = rng.bi(); g.at = len * at[(int) (n1 * 3.99f)] * (1.0f + 0.15f * p.mod * n2); g.rate = rng.uni() < 0.25f ? -1.0f : rng.uni() < 0.2f ? 2.0f : 1.0f; g.pan = rng.uni(); break; } }
                    for (auto& g : gr) if (g.pos < g.len) { const float x = (float) g.pos / (float) g.len, d = g.at + (1 - g.rate) * (float) g.pos + 2.0f + (g.rate > 1 ? (float) g.len : 0.0f); const float v = 0.9f * (rd (0, d) + rd (1, d)) * (0.5f - 0.5f * sinTurns (x + 0.25f)); a += v * (1 - g.pan); b += v * g.pan; ++g.pos; }
                    fl = a; fr = b; } break;
                case Matrix: { const float c = rd (0, len + m), d = rd (1, len * 0.75f + m2), e = rd (0, len * 0.5f + m2), f = rd (1, len * 0.25f + m); a = 0.6f * (c + f); b = 0.6f * (d + e); fl = 0.5f * (c + d + e - f); fr = 0.5f * (c - d + e + f); } break;
                default: a = rd (0, len + m); b = rd (1, len + m2); fl = a; fr = b; break;
            }
            float y[2] { fl * fb, fr * fb };
            for (int c = 0; c < 2; ++c) { y[c] = dc[c].tick (tone[c].low (y[c])); if (p.mode == Tape) y[c] = std::tanh (y[c] * 1.4f) / 1.4f; y[c] += c ? xr : xl; if (p.diffusion > 0) y[c] = diffuse (c, y[c]); const float s = std::fabs (y[c]); if (s > 0.9f) y[c] = std::copysign (0.9f + std::tanh (s - 0.9f) * 0.6f, y[c]); buf[c][(size_t) w] = y[c]; }
            w = (w + 1) % N; aw = (aw + 1) % (int) ap[0][0].size(); const float mid = 0.5f * (a + b), sd = 0.5f * (a - b) * p.width; oL[i] = mid + sd; oR[i] = mid - sd;
        }
    }
private:
    float rd (int c, float d) const { const int N = (int) buf[c].size(); d = clamp (d, 1.0f, (float) N - 4.0f); float q = (float) w - d; if (q < 0) q += (float) N; const int i = (int) q; const float f = q - (float) i; return buf[c][(size_t) i] + f * (buf[c][(size_t) ((i + 1) % N)] - buf[c][(size_t) i]); }
    float diffuse (int c, float x) { static const float t[] { .0049f, .0083f, .0131f }; const float g = p.diffusion * 0.65f; const int N = (int) ap[0][0].size(); for (int k = 0; k < 3; ++k) { auto& b = ap[c][k]; const int r = (aw - (int) (t[k] * (float) sr) + N) % N; const float z = b[(size_t) r], y = z - g * x; b[(size_t) aw] = x + g * y; x = y; } return x; }
    struct Gr { int pos = 0, len = 0; float at = 0, rate = 1, pan = .5f; } gr[10]; double sr = 48000; DelaySettings p; std::vector<float> buf[2], ap[2][3]; OnePole tone[2]; DcBlock dc[2]; int w = 0, aw = 0; float len = 1000, target = 1000, lfo = 0, slew = .001f, next = 0; bool first = true; Rng rng;
};
}
