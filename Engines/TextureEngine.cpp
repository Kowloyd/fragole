// ENGINE 6: two evolving layers chosen from seven generators, moving along a slow
// spectral path whose duration is Texture Length.
#include "Engines.h"
#include "../DSP/Envelope.h"
#include "../DSP/Noise.h"
#include "../DSP/Modal.h"
#include "../DSP/Shapers.h"
namespace fx
{
class TextureEngine final : public EngineVoice
{
    static constexpr int kPart = 24, kGr = 10, kSlow = 4; // spectra move slowly: update every 4th tick and ramp
    struct Wander { float v = 0, tgt = 0; void step (Rng& r, float rate) { if (r.uni() < rate) tgt = r.bi(); v += (tgt - v) * std::min (1.0f, rate * 2); } };
    struct Layer
    {
        alignas (32) std::array<float, kPart> ph {}, inc {}, aL {}, aR {}, dL {}, dR {}; std::array<Wander, kPart> amp, pit; std::array<float, kPart> rate {}, off {}, pan {};
        ModalBank bank; Svf f[4]; PinkNoise pink[2]; Rng rng; std::vector<float> d[2]; int w = 0; float lp[2] {}; AdaaTanh sat[2]; Wander c1, c2; float len[2] { 1000, 1300 }, lenT[2] { 1000, 1300 };
        struct G { int pos = 0, len = 0; float ph = 0, inc = 0, l = 0, r = 0, idx = 0; } g[kGr]; float gNext = 0; int tick = 0;
    } layer[2];
    double sr = 48000, t = 0, hz0 = 130; float P[Tex::count] {}; Rng rng; int slow = 0; float tail = 1, tailK = 1, lfo = 0, trem = 1, dTrem = 0;

    void controlLayer (Layer& y, int type, bool snap)
    {
        const float tick = (float) (kSlow * kControlInterval / sr), prog = clamp ((float) t / P[Tex::length], 0.0f, 1.0f), evo = P[Tex::evolution];
        const float arc = evo * (0.5f - 0.5f * sinTurns (prog + 0.25f)), mr = P[Tex::motionRate];           // rises then falls across the length
        const float bright = clamp (P[Tex::bright] + 0.45f * arc * (P[Tex::bright] < 0.55f ? 1.0f : -1.0f), 0.0f, 1.0f);
        const float centre = (float) hz0 * std::exp2 (0.5f + 5.0f * bright);
        y.c1.step (y.rng, tick * mr * 2); y.c2.step (y.rng, tick * mr * 1.3f);
        if (type == 0 || type == 2)
        {
            const int act = 4 + (int) (P[Tex::density] * 20.0f); float e = 0; float aL[kPart], aR[kPart];
            for (int k = 0; k < kPart; ++k)
            {
                const auto u = (size_t) k; y.amp[u].step (y.rng, tick * (0.15f + 1.2f * evo) * (1 + mr)); y.pit[u].step (y.rng, tick * 0.7f);
                float r;
                if (type == 2) { static const float ch[] { 1, 2, 3, 4, 6, 8, 1.5f, 5, 9, 12, 7, 10 }; r = ch[k % 12] * (k >= 12 ? 1.004f : 1.0f); }
                else r = 1.0f + (float) k * (0.25f + 1.2f * P[Tex::specSpread]);
                const float in = std::pow (r, 1.0f + 0.25f * (hash01 (hashOf (31, k)) * 2 - 0.6f)) * (1 + 0.21f * hash01 (hashOf (37, k)));
                r = std::exp2 (lerp (std::log2 (in), std::log2 (r), P[Tex::harmonicity]));
                r *= std::exp2 ((P[Tex::drift] * 45.0f * y.pit[u].v + P[Tex::modDepth] * 14.0f * sinTurns (lfo + y.off[u])) / 1200.0f);
                const float hz = (float) hz0 * r; y.inc[u] = hz < (float) sr * 0.45f ? hz / (float) sr : 0.0f;
                const float oct = std::log2 (std::max (0.01f, hz / centre)), sp = 0.7f + 2.6f * P[Tex::specSpread], gate = k < act && hz < sr * 0.45 ? 1.0f : 0.0f;
                const float shape = std::exp (-0.5f * oct * oct / (sp * sp)) * std::pow (r, -0.35f);
                const float mv = clamp (1.0f - P[Tex::motion] * 0.5f * (1 - sinTurns (lfo * y.rate[u] + y.off[u])), 0.0f, 1.0f);
                const float a = gate * shape * mv * clamp (0.65f + (0.3f + 0.5f * evo) * y.amp[u].v, 0.0f, 1.2f), an = 0.7853982f * (1 + y.pan[u]);
                aL[k] = a * std::cos (an); aR[k] = a * std::sin (an); e += gate * shape * shape;
            }
            const float g = 1.1f / std::sqrt (std::max (e, 1.0e-3f));
            for (size_t k = 0; k < kPart; ++k) { if (snap) { y.aL[k] = aL[k] * g; y.aR[k] = aR[k] * g; } y.dL[k] = (aL[k] * g - y.aL[k]) / (kSlow * kControlInterval); y.dR[k] = (aR[k] * g - y.aR[k]) / (kSlow * kControlInterval); }
        }
        else if (type == 3 && (snap || (y.tick++ & 1) == 0))
        {
            const int cnt = 8 + 8 * (int) (P[Tex::density] * 2.99f); y.bank.setCount (cnt); const float q = P[Tex::resonance];
            for (int k = 0; k < cnt; ++k)
            {
                float r = 1 + (float) k * (0.5f + P[Tex::specSpread]); r = lerp (std::pow (r, 1.13f) * (1 + 0.08f * hash01 (hashOf (41, k))), r, P[Tex::harmonicity]);
                y.pit[(size_t) k].step (y.rng, tick * 6); r *= std::exp2 (P[Tex::drift] * 30.0f * y.pit[(size_t) k].v / 1200.0f);
                const double hz = hz0 * r, t60 = 0.15 + 9.0 * q * q; const float oct = std::log2 ((float) hz / centre);
                const float g = std::exp (-0.12f * oct * oct) * std::pow (r, -0.4f) * 0.5f / std::sqrt ((float) (t60 * sr * 0.036 * cnt)) * (1 + 0.6f * P[Tex::motion] * sinTurns (lfo * y.rate[(size_t) k] + y.off[(size_t) k]));
                const float an = 0.7853982f * (1 + y.pan[(size_t) k]); y.bank.setMode (k, hz, t60, g * std::cos (an) * 2.6f, g * std::sin (an) * 2.6f, sr);
            }
        }
        else if (type == 1 || type == 5)
        {
            const float q = 0.7f + 14.0f * P[Tex::resonance] * P[Tex::resonance], m = P[Tex::motion] * 1.8f;
            const float md = type == 5 ? P[Tex::modDepth] * 2.0f * sinTurns (lfo) : 0.0f;
            y.f[0].set (centre * std::exp2 (y.c1.v * m + md), q, sr); y.f[1].set (centre * std::exp2 (y.c1.v * m * 0.8f + md + 0.12f), q, sr);
            const float sp = P[Tex::specSpread] * 2.5f; y.f[2].set (centre * std::exp2 (sp + y.c2.v * m - md), q, sr); y.f[3].set (centre * std::exp2 (sp + 0.1f + y.c2.v * m - md), q, sr);
        }
        else if (type == 6)
            for (int c = 0; c < 2; ++c) y.lenT[c] = clamp ((float) (sr / hz0) * (c ? 1.0f + 0.5f * (1 - P[Tex::harmonicity] * 0.99f) : 1.0f) * std::exp2 (P[Tex::drift] * 0.04f * (c ? y.c1.v : y.c2.v)), 8.0f, (float) y.d[0].size() - 4);
    }
    void renderLayer (Layer& y, int type, float gain, float* L, float* R, int n)
    {
        const float dens = P[Tex::density], nr = (float) std::sqrt (sr / 48000.0);
        for (int i = 0; i < n; ++i)
        {
            float l = 0, r = 0;
            switch (type)
            {
                case 0: case 2: {
                    float sl[8] {}, s2[8] {};
                    for (size_t b = 0; b < kPart; b += 8) for (size_t k = 0; k < 8; ++k)
                    { const size_t u = b + k; const float s = sinTurns (y.ph[u]); float p = y.ph[u] + y.inc[u]; p -= p >= 1.0f ? 1.0f : 0.0f; y.ph[u] = p; sl[k] += s * y.aL[u]; s2[k] += s * y.aR[u]; y.aL[u] += y.dL[u]; y.aR[u] += y.dR[u]; }
                    for (int k = 0; k < 8; ++k) { l += sl[k]; r += s2[k]; } } break;
                case 1: case 5: {
                    const float a = type == 1 ? y.pink[0].tick (y.rng.bi()) : (y.rng.uni() < (0.002f + dens * dens) ? y.rng.bi() : 0.0f), b = type == 1 ? y.pink[1].tick (y.rng.bi()) : (y.rng.uni() < (0.002f + dens * dens) ? y.rng.bi() : 0.0f);
                    const float g = (type == 1 ? 2.2f : 1.3f / std::sqrt (0.05f + dens)) * (1 + 2.0f * P[Tex::resonance]) * nr;
                    l = (y.f[0].band (a) + 0.7f * y.f[2].band (b)) * g; r = (y.f[1].band (b) + 0.7f * y.f[3].band (a)) * g; } break;
                case 3: y.bank.tick (y.rng.bi(), l, r); break;
                case 4: {
                    if ((y.gNext -= 1) <= 0)
                    {
                        y.gNext += (float) sr * (0.3f - 0.26f * dens) * (0.4f + 1.2f * y.rng.uni());
                        for (auto& g : y.g) if (g.pos >= g.len)
                        {
                            static const float ch[] { 0.5f, 1, 1.5f, 2, 3, 4, 5, 6, 8 }; const int top = 3 + (int) (P[Tex::bright] * 5.9f);
                            float q = ch[(int) (y.rng.uni() * (float) top)]; const float n1 = y.rng.bi(), n2 = y.rng.bi(); q *= std::exp2 ((1 - P[Tex::harmonicity]) * 0.8f * n1 + P[Tex::drift] * 0.02f * n2);
                            g.pos = 0; g.len = (int) (sr * (0.15f + 0.9f * y.rng.uni()) * (0.5f + dens)); g.ph = 0; g.inc = std::min (0.45f, (float) (hz0 / sr) * q); const float a = 0.7853982f * (1 + P[Tex::width] * y.rng.bi()); g.l = std::cos (a) * 0.42f; g.r = std::sin (a) * 0.42f; g.idx = P[Tex::modDepth] * 0.6f * y.rng.uni(); break;
                        }
                    }
                    for (auto& g : y.g) if (g.pos < g.len) { const float x = (float) g.pos++ / (float) g.len, e = 0.5f - 0.5f * sinTurns (x + 0.25f), s = sinTurns (g.ph + g.idx * sinTurns (g.ph * 2.0f)) * e; g.ph = wrap01 (g.ph + g.inc); l += s * g.l; r += s * g.r; } } break;
                default: { // two saturating delay lines feeding each other: loop gain is bounded by tanh
                    const int N = (int) y.d[0].size(); float o[2]; const float lpA = 0.25f + 0.65f * P[Tex::bright];
                    for (int c = 0; c < 2; ++c) { y.len[c] += 0.0005f * (y.lenT[c] - y.len[c]); float rp = (float) y.w - y.len[c]; if (rp < 0) rp += (float) N; const int a = (int) rp; const float f = rp - (float) a; o[c] = lerp (y.d[c][(size_t) a % (size_t) N], y.d[c][(size_t) (a + 1) % (size_t) N], f); y.lp[c] += lpA * (o[c] - y.lp[c]); }
                    const float fb = 0.9f + 0.45f * P[Tex::resonance], x = 0.15f * P[Tex::specSpread], ex = 0.10f * (0.4f + dens) * (0.6f + 0.9f * (1 - P[Tex::resonance]));
                    for (int c = 0; c < 2; ++c) y.d[c][(size_t) y.w] = y.sat[c].tick (fb * (y.lp[c] * (1 - x) - y.lp[1 - c] * x) + ex * y.rng.bi());
                    y.w = (y.w + 1) % N; l = o[0] * 0.9f; r = o[1] * 0.9f; } break;
            }
            L[i] += l * gain; R[i] += r * gain;
        }
    }
    DcBlock dc[2];
public:
    void prepare (double r) override { sr = r; for (auto& y : layer) for (auto& b : y.d) b.assign ((size_t) (r / 15.0) + 8, 0.0f); }
    void start (const NoteInfo& n, const float* p, double hz) override
    {
        rng.seed (n.seed); t = 0; tail = 1; lfo = rng.uni(); trem = 1;
        for (int c = 0; c < 2; ++c) { dc[c] = {}; dc[c].set (sr); }
        std::copy (p, p + Tex::count, P);
        int j = 0;
        for (auto& y : layer)
        {
            y.rng.seed (hashOf (n.seed, 20 + j)); y.bank.reset(); y.tick = 0; y.w = 0; y.gNext = 0; for (auto& g : y.g) g = {}; for (auto& f : y.f) f.reset(); for (auto& q : y.pink) q = {};
            for (int c = 0; c < 2; ++c) { y.lp[c] = 0; y.sat[c].reset(); }
            if ((int) P[j == 0 ? Tex::sourceA : Tex::sourceB] == 6) for (auto& b : y.d) std::fill (b.begin(), b.end(), 0.0f);
            for (size_t k = 0; k < kPart; ++k) { y.ph[k] = y.rng.uni(); y.off[k] = y.rng.uni(); y.rate[k] = 0.4f + 1.2f * y.rng.uni(); y.pan[k] = k == 0 ? 0 : P[Tex::width] * y.rng.bi(); y.amp[k].v = y.amp[k].tgt = y.rng.bi(); y.pit[k].v = y.pit[k].tgt = y.rng.bi(); }
            y.c1 = {}; y.c2 = {}; ++j;
        }
        update (p, hz, true); for (auto& y : layer) for (int c = 0; c < 2; ++c) y.len[c] = y.lenT[c];
    }
    void update (const float* p, double hz, bool snap)
    {
        std::copy (p, p + Tex::count, P); hz0 = hz; lfo += (float) (P[Tex::motionRate] * kControlInterval / sr); if (lfo > 1000) lfo -= 1000;
        const float target = 1.0f - 0.45f * P[Tex::modDepth] * (1 - sinTurns (lfo)); if (snap) trem = target; dTrem = (target - trem) / kControlInterval;
        tailK = t > P[Tex::length] ? t60Coeff (std::max (0.2f, P[Tex::length] * 0.8f), sr) : 1.0f;
        if (snap) slow = 0; else if ((++slow % kSlow) != 0) return;
        controlLayer (layer[0], (int) P[Tex::sourceA], snap); controlLayer (layer[1], (int) P[Tex::sourceB], snap);
    }
    void control (const float* p, double hz) override { update (p, hz, false); }
    bool diesNaturally (const float* p) const override { return t > p[Tex::length]; }
    void render (float* L, float* R, int n) override
    {
        std::fill (L, L + n, 0.0f); std::fill (R, R + n, 0.0f);
        const float m = P[Tex::mix];
        if (m < 0.999f) renderLayer (layer[0], (int) P[Tex::sourceA], std::sqrt (1 - m), L, R, n);
        if (m > 0.001f) renderLayer (layer[1], (int) P[Tex::sourceB], std::sqrt (m), L, R, n);
        const float w = P[Tex::width];
        for (int i = 0; i < n; ++i)
        {
            const float mid = 0.5f * (L[i] + R[i]), s = 0.5f * (L[i] - R[i]) * w * 1.3f, g = 0.6f * trem * tail; tail *= tailK; trem += dTrem;
            L[i] = dc[0].tick ((mid + s) * g); R[i] = dc[1].tick ((mid - s) * g);
        }
        t += n / sr;
    }
};
std::unique_ptr<EngineVoice> makeTexture() { return std::make_unique<TextureEngine>(); }
}
