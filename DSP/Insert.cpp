#include "Insert.h"
namespace fx
{
const char* insertLabel (int t, int c)
{
    static const char* n[14][2] { { "Amount", "Color" }, { "Drive", "Tone" }, { "Drive", "Wobble" }, { "Drive", "Softness" }, { "Bits", "Rate" }, { "Fold", "Bias" }, { "Frequency", "Shape" }, { "Shift", "Spread" }, { "Pitch", "Grain" }, { "Time", "Feedback" }, { "Attack", "Sustain" }, { "Amount", "Release" }, { "Chance", "Slice" }, { "Chance", "Slice" } };
    return n[clamp (t, 0, 13)][c & 1];
}
void Insert::set (int t, float a, float b, float m, double beatsPerSample)
{
    if (t != type) { reset(); type = t; }                       // new type starts clean and fades in over 5 ms
    A = a; B = b; mix = m; bps = beatsPerSample;
    switch (type)
    {
        case Saturation: a1 = 1 + a * a * 40; a2 = 1.0f / std::pow (a1, 0.6f); for (auto& c : ch) c.tone.set (700.0 * std::pow (26.0, (double) b), sr); break;
        case Tape: a1 = 1 + a * a * 14; a2 = 1.0f / std::pow (a1, 0.6f); for (auto& c : ch) { c.tone.set (15000 - 9000 * a, sr); c.lo.set (90, sr); } break;
        case Clipper: a1 = 1 + a * a * 60; a2 = 0.9f / std::pow (a1, 0.55f); break;
        case Bitcrush: a1 = std::exp2 (15.0f - 13.5f * a); a2 = std::pow (60.0f, b) * (float) (sr / 48000.0); break;
        case Fold: a1 = 1 + a * a * 22; a2 = b * 1.5f; break;
        case Ring: a1 = (float) (20.0 * std::pow (350.0, (double) a) / sr); break;
        case FreqShift: { const float x = 2 * a - 1; a1 = (float) (x * std::fabs (x) * 1800.0 / sr); a2 = a1 * (1 - 2 * b); } break;
        case PitchShift: a1 = std::exp2 (std::round ((2 * a - 1) * 12.0f) / 12.0f); a2 = (float) ((0.005 + 0.011 * b) * sr); break; // short grains: a hit may not arrive more than a few ms late
        case ShortDelay: { double t = 0.0008 * std::pow (250.0, (double) a); if (t > 0.04 && bps > 0) { const double beats = t * bps * sr; t *= std::exp2 (std::round (std::log2 (beats))) / beats; } time = (float) (t * sr); } a2 = b * 0.94f; break; // above 40 ms: nearest 1/64, 1/32, 1/16 ...
        case Compressor: a1 = -6 - 34 * a; a2 = 1.0f - (float) std::exp (-1.0 / ((0.02 + 0.5 * b * b) * sr)); a3 = 1.0f - (float) std::exp (-1.0 / (0.002 * sr)); break;
        case Stutter: case Reverse: { static constexpr double d[] { 1, 0.5, 0.25, 0.125, 0.0625 }; sliceBeats = d[clamp ((int) (b * 4.99f), type == Reverse ? 0 : 1, type == Reverse ? 3 : 4)]; } break; // straight divisions only
        default: break;
    }
}
void Insert::process (float* L, float* R, int n, double beat)
{
    if (type == Off) return;
    const float up = (float) (1.0 / (0.005 * sr)); const int N = (int) ch[0].buf.size();
    for (int i = 0; i < n; ++i)
    {
        float x[2] { L[i], R[i] }, y[2] { x[0], x[1] }; fade = std::min (1.0f, fade + up);
        switch (type)
        {
            case Saturation: for (int c = 0; c < 2; ++c) y[c] = ch[c].tone.low (ch[c].sat.tick (x[c] * a1) * a2); break;
            case Tape:
                lfo = wrap01 (lfo + (float) (0.8 / sr)); ph = wrap01 (ph + (float) (6.3 / sr));
                for (int c = 0; c < 2; ++c) { ch[c].buf[(size_t) w] = x[c]; const float v = rd (c, (float) sr * (0.0004f + B * 0.0022f * (1 + 0.8f * sinTurns (lfo + 0.2f * (float) c) + 0.2f * sinTurns (ph)))); y[c] = ch[c].tone.low (ch[c].dc.tick (ch[c].sat.tick ((v + 0.35f * ch[c].lo.low (v)) * a1 + 0.12f * A)) * a2); } break;
            case Clipper: // hard clip with antiderivative anti-aliasing, blended towards tanh
                for (int c = 0; c < 2; ++c) { const double v = x[c] * a1, F = std::fabs (v) < 1 ? 0.5 * v * v : std::fabs (v) - 0.5, d = v - ch[c].x1; const float h = (float) (std::fabs (d) > 1.0e-4 ? (F - ch[c].F1) / d : clamp (0.5 * (v + ch[c].x1), -1.0, 1.0)); ch[c].x1 = v; ch[c].F1 = F; y[c] = lerp (h, ch[c].sat.tick (v), B) * a2; } break;
            case Bitcrush: if ((holdCount += 1) >= a2) { holdCount -= a2; if (holdCount > a2) holdCount = 0; for (int c = 0; c < 2; ++c) ch[c].hold = std::round (x[c] * a1) / a1; } y[0] = ch[0].hold; y[1] = ch[1].hold; break;
            case Fold: for (int c = 0; c < 2; ++c) y[c] = ch[c].dc.tick (ch[c].fold.tick (x[c] * a1 + a2 * std::min (1.0f, std::fabs (x[c]) * 8)) * 0.75f); break;
            case Ring: { ph = wrap01 (ph + a1); const float s = sinTurns (ph), q = lerp (s, clamp (s * 12, -1.0f, 1.0f), B); y[0] = x[0] * q * 1.2f; y[1] = x[1] * q * 1.2f; } break;
            case FreqShift: y[0] = ch[0].shift.tick (x[0], a1); y[1] = ch[1].shift.tick (x[1], a2); break;
            case PitchShift: {
                { const float p = std::max (std::fabs (x[0]), std::fabs (x[1])); slow += (p - slow) * (float) (60.0 / sr); if ((holdCount -= 1) <= 0 && p > 0.02f && p > 5 * slow) { ph = 0.5f; holdCount = (float) (0.03 * sr); } } // a new hit re-centres the grain: constant, short lag
                ph = ph + (1 - a1) / a2; ph -= std::floor (ph); for (int c = 0; c < 2; ++c) { ch[c].buf[(size_t) w] = x[c]; y[c] = 0; for (int k = 0; k < 2; ++k) { const float p = wrap01 (ph + 0.5f * (float) k); y[c] += rd (c, 2 + p * a2) * (0.5f - 0.5f * sinTurns (p + 0.25f)); } } } break;
            case ShortDelay: for (int c = 0; c < 2; ++c) { ch[c].hold += 0.0008f * (time - ch[c].hold); if (age < 2) ch[c].hold = time; const float d = rd (c, std::max (1.0f, ch[c].hold * (c || time > 0.04 * sr ? 1.0f : 0.985f))); y[c] = x[c] + 0.85f * d; const float v = x[c] + d * a2; ch[c].buf[(size_t) w] = std::fabs (v) > 1 ? std::copysign (1 + std::tanh (std::fabs (v) - 1), v) : v; } break;
            case Transient: {
                const float p = std::max (std::fabs (x[0]), std::fabs (x[1])) + 1.0e-6f; fast = p > fast ? fast + (p - fast) * (float) std::min (1.0, 48.0 / (0.05 * sr)) : fast * (1 - (float) (12.0 / sr)); slow += (fast - slow) * (float) (45.0 / sr);
                const float r = std::log2 (fast / (slow + 1.0e-6f)), g = r > 0 ? std::min (r, 3.0f) * (2 * A - 1) * 5.0f : std::max (r, -4.0f) * -(2 * B - 1) * 5.0f; gainDb += (clamp (g, -30.0f, 15.0f) - gainDb) * (float) std::min (1.0, 1200.0 / sr); const float k = fastExp2 (gainDb * 0.16609640f); y[0] = x[0] * k; y[1] = x[1] * k; } break;
            case Compressor: { const float p = 20.0f * std::log10 (std::max (std::fabs (x[0]), std::fabs (x[1])) + 1.0e-6f), over = std::max (0.0f, p - a1) * -0.8f; gainDb += (over - gainDb) * (over < gainDb ? a3 : a2); const float k = fastExp2 ((gainDb - a1 * 0.32f) * 0.16609640f); y[0] = x[0] * k; y[1] = x[1] * k; } break;
            default: // Stutter, Reverse: slices locked to the beat
            {
                const double b = beat + i * bps; const auto s = (int64_t) std::floor (b / sliceBeats + 1.0e-9); const int len = clamp ((int) (sliceBeats / std::max (bps, 1.0e-9)), 64, N - 16);
                if (s != slice) { slice = s; repeat = age > len && hash01 (hashOf (17, s, type)) < A; holdCount = 0; }
                const float k = holdCount, edge = std::min (1.0f, std::min (k, (float) len - k) / 96.0f);
                for (int c = 0; c < 2; ++c) ch[c].buf[(size_t) w] = x[c];
                if (repeat) for (int c = 0; c < 2; ++c) y[c] = rd (c, type == Stutter ? (float) len : 2 * k + 1) * std::max (0.0f, edge);
                holdCount += 1;
            } break;
        }
        w = w + 1 >= N ? 0 : w + 1; ++age; const float m = mix * fade;
        L[i] = x[0] + m * (y[0] - x[0]); R[i] = x[1] + m * (y[1] - x[1]);
    }
}
}
