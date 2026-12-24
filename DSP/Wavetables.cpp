#include "Oscillators.h"
namespace fx
{
const Wavetables& Wavetables::get() { static const Wavetables w; return w; }
Wavetables::Wavetables() : data ((size_t) kFrames * kMips * (kSize + 1))
{
    std::vector<double> sine ((size_t) kSize);
    for (int i = 0; i < kSize; ++i) sine[(size_t) i] = std::sin (2.0 * kPi * i / kSize);
    for (int f = 0; f < kFrames; ++f)
    {
        // harmonic recipe, amplitude and phase offset
        auto amp = [f] (int h) -> std::pair<double, int>
        {
            const bool odd = h & 1; const int q = kSize / 4;
            switch (f)
            {
                case 0: return { odd ? (((h / 2) & 1) ? -1.0 : 1.0) / (h * (double) h) : 0.0, 0 };
                case 1: return { ((h & 1) ? 1.0 : -1.0) / h, 0 };
                case 2: return { odd ? 1.0 / h : 0.0, 0 };
                case 3: return { h == 1 ? 1.0 : 0.0, 0 };                                        // pure
                case 4: return { std::exp (-0.5 * std::pow ((h - 4) / 1.5, 2)) + (h == 1), q };   // low formant
                case 5: return { std::exp (-0.5 * std::pow ((h - 11) / 3.0, 2)) + 0.6 * (h == 1), q };
                case 6: return { (h % 3 == 1) ? 1.0 / std::sqrt ((double) h) : 0.0, h * 97 };     // hollow metal
                case 7: { double r = std::sqrt ((double) h); return { std::fabs (r - std::round (r)) < 1e-9 ? 1.0 / r : 0.0, h * 53 }; } // squares
                case 8: return { hash01 (mix64 ((uint64_t) h)) / std::sqrt ((double) h), (int) (mix64 ((uint64_t) h * 7) & (kSize - 1)) };
                case 9: return { (h & 7) == 0 || h == 1 ? 1.0 / std::pow (h, 0.35) : 0.0, 0 };    // digital
                default:return { std::pow (h, -0.4), (h * h * 5) & (kSize - 1) };                 // dispersed noise-like pulse
            }
        };
        double norm = 0;
        for (int m = 0; m < kMips; ++m)
        {
            std::vector<double> acc ((size_t) kSize, 0.0);
            const int maxH = std::max (1, std::min (kSize / 2 - 1, 1 << (kMips - 1 - m)));
            for (int h = 1; h <= maxH; ++h)
            {
                const auto [a, ph] = amp (h);
                if (std::fabs (a) < 1.0e-6) continue;
                for (int i = 0; i < kSize; ++i) acc[(size_t) i] += a * sine[(size_t) ((i * h + ph) & (kSize - 1))];
            }
            if (m == 0) { double e = 0; for (double v : acc) e += v * v; norm = 0.6 / std::sqrt (e / kSize); }
            float* t = data.data() + ((size_t) f * kMips + (size_t) m) * (kSize + 1);
            for (int i = 0; i <= kSize; ++i) t[i] = (float) (norm * acc[(size_t) (i & (kSize - 1))]);
        }
    }
}
}
