// ENGINE 2: up to three coupled-form modal banks plus dispersive waveguides, struck,
// plucked, blown with noise, or bowed through a velocity-dependent friction curve.
#include "Engines.h"
#include <cstring>
#include "../DSP/Modal.h"
#include "../DSP/Shapers.h"
namespace fx
{
namespace
{
enum Family { Bar, TunedBar, Tubular, Circular, TimpaniF, RectPlate, Shell, SteelPan, Block, Bowl, Ceram, Harmonic };
struct Model { Family fam; float t60, slope, jitter, tilt; bool wave; float dispersion; float pitch; };
// t60: seconds at the fundamental. slope: how much faster high modes die. pitch: semitone offset of the lowest mode.
constexpr Model kModels[28] {
    { Shell,     9.0f, 0.45f, 0.020f, 0.30f, false, 0, -12 },    // Gong
    { RectPlate, 11.0f,0.40f, 0.050f, 0.10f, false, 0, -19 },    // Tam-Tam
    { Tubular,   6.0f, 0.55f, 0.002f, 0.50f, false, 0, 0 },      // Tubular Bell
    { RectPlate, 4.5f, 0.50f, 0.010f, 0.25f, false, 0, -5 },     // Metal Plate
    { Bar,       5.0f, 0.70f, 0.001f, 0.45f, false, 0, 0 },      // Metal Bar
    { SteelPan,  2.2f, 0.80f, 0.004f, 0.70f, false, 0, 0 },      // Steel Drum
    { Bar,       2.0f, 0.30f, 0.030f, 0.05f, false, 0, 16 },     // Anvil
    { RectPlate, 3.5f, 0.12f, 0.080f,-0.20f, false, 0, 3 },      // Cymbal
    { Shell,     7.0f, 0.50f, 0.040f, 0.25f, false, 0, 2 },      // Suspended Metal
    { Block,     0.10f,0.80f, 0.010f, 0.60f, false, 0, 12 },     // Woodblock
    { Block,     0.18f,0.90f, 0.015f, 1.00f, false, 0, 5 },      // Temple Block
    { Block,     0.45f,1.00f, 0.010f, 1.10f, false, 0, -7 },     // Log Drum
    { TunedBar,  0.35f,1.10f, 0.020f, 0.90f, false, 0, -5 },     // Slit Drum
    { TunedBar,  0.90f,1.20f, 0.001f, 1.00f, false, 0, 0 },      // Marimba
    { Bowl,      7.0f, 0.70f, 0.002f, 0.60f, false, 0, 0 },      // Glass Bowl
    { Bowl,      3.0f, 0.45f, 0.004f, 0.30f, false, 0, 12 },     // Glass Bell
    { Ceram,     0.60f,0.60f, 0.020f, 0.45f, false, 0, 7 },      // Ceramic
    { Bowl,      5.0f, 0.25f, 0.030f, 0.00f, false, 0, 19 },     // Crystal
    { Harmonic,  2.5f, 0.50f, 0.010f, 0.80f, true, 0.72f, -12 }, // Spring
    { Tubular,   3.0f, 0.60f, 0.006f, 0.40f, true, 0.25f, -12 }, // Industrial Pipe
    { Harmonic,  4.0f, 0.60f, 0.002f, 0.80f, true, 0.10f, -12 }, // Cable
    { Ceram,     0.90f,0.40f, 0.090f, 0.20f, true, 0.50f, -7 },  // Mechanical
    { RectPlate, 2.0f, 0.20f, 0.100f, 0.00f, true, 0.40f, 0 },   // Scraped Metal
    { Circular,  0.70f,0.90f, 0.003f, 0.80f, false, 0, -12 },    // Drum Membrane
    { TimpaniF,  2.20f,1.00f, 0.001f, 0.90f, false, 0, -17 },    // Timpani
    { Circular,  1.20f,0.70f, 0.006f, 0.55f, false, 0, -10 },    // Frame Drum
    { Circular,  0.35f,0.80f, 0.004f, 0.75f, false, 0, -3 },     // Hand Drum
    { TimpaniF,  0.90f,0.80f, 0.002f, 0.80f, false, 0, -7 } };   // Tunable Membrane

// Frequency ratio of mode k relative to the lowest mode, from textbook mode theory or measured instruments.
float ratioFor (Family f, int k)
{
    static const auto tables = []
    {
        std::array<std::array<float, 48>, 12> t {};
        auto extend = [] (std::array<float, 48>& a, int from, float p) { for (int i = from; i < 48; ++i) a[(size_t) i] = a[(size_t) i - 1] + p * std::pow ((float) i, 0.35f); };
        auto put = [] (std::array<float, 48>& a, std::initializer_list<float> v) { int i = 0; for (float x : v) a[(size_t) i++] = x; return i; };
        for (int i = 0; i < 48; ++i)
        {
            const float b = (2.0f * (float) i + 3.0f) / 3.0112f;
            t[Bar][(size_t) i] = b * b;                                             // free-free Euler beam
            t[Harmonic][(size_t) i] = (float) i + 1;
        }
        extend (t[TunedBar], put (t[TunedBar], { 1, 3.99f, 9.24f, 10.65f, 16.8f, 21.6f }), 1.4f);
        extend (t[Tubular], put (t[Tubular], { 0.55f, 1, 1.51f, 2.0f, 2.99f, 4.17f, 5.43f, 6.79f, 8.21f, 9.7f }), 0.7f);
        extend (t[Circular], put (t[Circular], { 1, 1.594f, 2.136f, 2.296f, 2.653f, 2.918f, 3.156f, 3.501f, 3.600f, 3.652f, 4.060f, 4.154f, 4.231f, 4.601f, 4.610f, 4.832f, 4.903f, 5.131f }), 0.065f);
        extend (t[TimpaniF], put (t[TimpaniF], { 1, 1.504f, 1.742f, 2.0f, 2.245f, 2.494f, 2.800f, 2.852f, 2.979f, 3.462f }), 0.10f);
        extend (t[SteelPan], put (t[SteelPan], { 1, 2.0f, 3.01f, 4.02f, 5.1f, 6.2f, 7.6f, 8.9f }), 0.45f);
        extend (t[Block], put (t[Block], { 1, 1.42f, 2.572f, 3.9f, 4.644f, 6.984f, 7.723f, 9.0f }), 0.6f);
        extend (t[Bowl], put (t[Bowl], { 1, 2.32f, 4.25f, 6.63f, 9.38f, 12.22f, 15.4f }), 1.2f);
        extend (t[Ceram], put (t[Ceram], { 1, 1.73f, 2.41f, 3.17f, 4.36f, 5.02f, 6.11f, 7.45f }), 0.42f);
        std::vector<float> plate, shell;                                            // simply supported plate; stiffened shell
        for (int m = 1; m <= 12; ++m) for (int n = 1; n <= 12; ++n) { const float v = (float) (m * m) + 0.618f * (float) (n * n); plate.push_back (v / 1.618f); shell.push_back (std::pow (v / 1.618f, 0.72f)); }
        std::sort (plate.begin(), plate.end()); std::sort (shell.begin(), shell.end());
        for (size_t i = 0; i < 48; ++i) { t[RectPlate][i] = plate[i]; t[Shell][i] = shell[i]; }
        return t;
    }();
    return tables[(size_t) f][(size_t) k];
}
}
class ResonatorEngine final : public EngineVoice
{
    static constexpr int kBanks = 3;
    double sr = 48000, t = 0; Rng rng; uint64_t seed = 1; float decayScale = 1, vel = 1;
    ModalBank bank[kBanks]; Waveguide wg[kBanks]; bool useWg[kBanks] {}; float lvl[kBanks] {};
    AdaaTanh satL, satR; Svf exFilt; OnePole exLp; DcBlock dcL, dcR;
    int type = 0; float excLen = 0.01f, hard = 0.5f, bowGate = 0, bowTarget = 0, bowK = 0, stick = 0, prevDisp = 0; float smoothN = 0, grab = 0;
    double coeffHz = 0; uint64_t coeffKey = 0; int ctl = 0;

    void setCoeffs (const float* p, double hz)
    {
        const int cnt = 8 + (int) (p[Res::density] * 40.0f);
        const float mat = p[Res::material], damp = p[Res::damping], bright = p[Res::bright];
        for (int b = 0; b < kBanks; ++b)
        {
            const float want = p[b == 0 ? Res::level1 : b == 1 ? Res::level2 : Res::level3];
            lvl[b] = want;
            if (want < 1.0e-4f) { bank[b].setCount (0); useWg[b] = false; continue; }
            const Model& m = kModels[clamp ((int) p[b == 0 ? Res::model1 : b == 1 ? Res::model2 : Res::model3], 0, 27)];
            const double f0 = hz * std::exp2 ((m.pitch + (b == 1 ? p[Res::tune2] : b == 2 ? p[Res::tune3] : 0.0f)) / 12.0);
            const double base = m.t60 * p[Res::ring] * decayScale * (1.0 - 0.85 * damp);
            const float slope = m.slope * (1.7f - 1.3f * mat) + damp * 0.8f;
            bank[b].setCount (cnt);
            float e = 0; float gains[ModalBank::kMax] {}, pans[ModalBank::kMax] {}; double fr[ModalBank::kMax] {};
            for (int k = 0; k < cnt; ++k)
            {
                float r = 1.0f + (ratioFor (m.fam, k) - 1.0f) * p[Res::inharm] + (1.0f - std::min (1.0f, p[Res::inharm])) * (float) k; // 0 = harmonic series
                r = std::pow (std::max (0.1f, r), 1.0f + 0.35f * p[Res::distrib]);
                r *= std::sqrt (1.0f + p[Res::stiffness] * 0.03f * r * r);
                const float j = hash01 (hashOf (77, b, k)) * 2 - 1;  // fixed per object, not per hit
                r *= 1.0f + m.jitter * j * (k > 0 ? 1.0f : 0.0f);
                // Tonality: scatter the modes and lift them out of the pitched region, so metal and wood read as noise, not as a bell.
                const float loose = 1.0f - p[Res::tonal];
                r *= std::exp2 (loose * (1.1f * (hash01 (hashOf (55, b, k)) * 2 - 1) + 1.0f * (float) k / (float) cnt));
                fr[k] = f0 * r;
                const float pos = std::fabs (std::sin ((float) kPi * p[Res::strike] * ((float) (k % 9) + 1.0f)));
                const float roll = std::pow (std::max (1.0f, r), -(m.tilt + (1.0f - bright) * 1.6f - 0.3f));
                gains[k] = (0.12f + 0.88f * pos) * std::pow (roll, 1.0f - 0.85f * loose) * (r < 3.0f ? 1.0f - 0.75f * loose : 1.0f) * (0.75f + 0.5f * std::fabs (j));
                pans[k] = k == 0 ? 0.0f : (hash01 (hashOf (99, b, k)) * 2 - 1) * p[Res::spread];
                if (fr[k] < sr * 0.45) e += gains[k] * gains[k];
            }
            const float norm = 0.55f / std::sqrt (std::max (e, 1.0e-6f));
            for (int k = 0; k < cnt; ++k)
            {
                const double q = std::max (1.0, fr[k] / f0), t60 = base / std::pow (q, (double) slope) * (0.6 + 0.8 * p[Res::resonance]) * (1.0 - 0.8 * (1.0 - p[Res::tonal]));
                const float a = 0.25f * (float) kPi * (1 + pans[k]), g = gains[k] * norm * 1.41421f;
                bank[b].setMode (k, fr[k], t60, g * std::cos (a), g * std::sin (a), sr);
            }
            useWg[b] = m.wave;
            if (m.wave) wg[b].set (f0, base * (1.0 - 0.8 * (1.0 - p[Res::tonal])), m.dispersion * (0.5f + 0.5f * p[Res::inharm]), 500.0 * std::pow (30.0, (double) (0.3f + 0.7f * bright) * (0.5 + 0.5 * mat)));
        }
        static const float lens[] { 0.0f, 0.004f, 0.0006f, 0, 0, 0.0008f }, maxs[] { 0.0002f, 0.4f, 0.014f, 0, 0, 0.006f };
        excLen = type < 6 ? lens[type] + maxs[type] * p[Res::excTime] * p[Res::excTime] : 0.01f; hard = p[Res::excHard];
        bowTarget = 0.12f + 0.5f * p[Res::excTime];
        exFilt.set (clamp ((double) (200.0 * std::pow (60.0, (double) hard)), 80.0, 14000.0), 0.8f, sr);
        exLp.set (400.0 * std::pow (45.0, (double) hard), sr);
    }
public:
    void prepare (double r) override { sr = r; for (auto& w : wg) w.prepare (r); (void) ratioFor (Bar, 0); }
    void start (const NoteInfo& n, const float* p, double hz) override
    {
        rng.seed (n.seed); seed = n.seed; decayScale = n.decayScale; vel = n.velocity; t = 0; ctl = 0;
        for (auto& b : bank) b.reset();
        for (auto& w : wg) w.reset();
        satL.reset(); satR.reset(); exFilt.reset(); exLp.z = 0; dcL = {}; dcR = {}; dcL.set (sr); dcR.set (sr);
        type = (int) p[Res::exciter]; bowGate = 0; stick = 0; prevDisp = 0; bowK = 1.0f; smoothN = 0; coeffHz = 0; coeffKey = 0; control (p, hz);
        if (type == 4) { bowGate = bowTarget; stick = 1.0f; grab = 1.0f; } // friction bites on the beat, then scrapes
    }
    void release() override { if (type == 3 || type == 4) bowTarget = 0, bowK = 0; }
    void control (const float* p, double hz) override
    {
        // Recompute the banks only when something moved: a settled voice costs no trigonometry.
        uint64_t key = 1469598103934665603ull;
        for (int i = 0; i < Res::count; ++i) { uint32_t u; const float q = p[i]; std::memcpy (&u, &q, 4); key = (key ^ u) * 1099511628211ull; }
        if (key != coeffKey || std::fabs (hz - coeffHz) > hz * 1.0e-6)
            if (coeffHz == 0 || (ctl++ & 3) == 0) { setCoeffs (p, hz); coeffKey = key; coeffHz = hz; }
        if (bowK == 0) bowTarget = 0;
    }
    void render (float* L, float* R, int n) override
    {
        const float dt = (float) (1.0 / sr), rateNorm = (float) std::sqrt (48000.0 / sr), smooth = 1.0f - std::exp (-dt / 0.02f);
        for (int i = 0; i < n; ++i, t += dt)
        {
            float e = 0; const float ft = (float) t;
            switch (type)
            {
                case 0: e = i == 0 && t < dt * 0.5 ? 1.0f : 0.0f; break;
                case 1: { const float w = exFilt.low (rng.bi()); e = ft < excLen * 4 ? w * std::exp (-ft / (excLen * 0.4f)) * 0.5f * rateNorm / (1.0f + 12.0f * excLen) : 0.0f; } break;
                case 2: { // Hertz-like raised-cosine contact: longer = softer; a little felt noise
                    const float len = excLen * (1.6f - 0.6f * vel);
                    e = ft < len ? (0.5f - 0.5f * sinTurns (ft / len + 0.25f)) * (2.0f * dt / len) * (1.0f + (1.0f + 6.0f * hard) * hard * rng.bi() / rateNorm) * (1.0f + 3.0f * len * 150.0f) : 0.0f; } break;
                case 3: { // bow: friction force falls with slip speed, so energy is fed until surface speed matches the bow
                    bowGate += smooth * (bowTarget - bowGate);
                    float v = 0, g = 0; for (int b = 0; b < kBanks; ++b) { v += bank[b].last * lvl[b]; g += lvl[b]; }
                    v /= std::max (g, 0.1f);
                    const float slip = bowGate - v; e = bowGate > 1.0e-4f ? slip * std::exp (0.5f - 6.0f * slip * slip) * 0.09f * (1.0f + 0.25f * rng.bi()) * (0.4f + hard) * (float) (48000.0 / sr) : 0.0f; } break;
                case 4: { // stick-slip: tension builds, releases irregularly, each release is a small filtered click
                    bowGate += smooth * (bowTarget - bowGate);
                    stick += dt * (30.0f + 900.0f * bowGate) * (0.3f + 1.4f * rng.uni());
                    float k = 0; if (stick >= 1.0f) { stick -= 1.0f; k = 0.5f + 0.5f * rng.uni() + 2.0f * grab; grab = 0; }
                    e = 0.45f * bowGate * (exFilt.low (k * 1.4f) + 0.05f * rng.bi() * rateNorm); } break;
                default: { // pluck: displacement ramp then sudden release
                    const float d = ft < excLen ? ft / excLen : 0.0f; e = exLp.low ((d - prevDisp) * 1.3f); prevDisp = d; } break;
            }
            float l = 0, r = 0;
            for (int b = 0; b < kBanks; ++b)
            {
                if (lvl[b] < 1.0e-4f) continue;
                float bl = 0, br = 0; bank[b].tick (e, bl, br);
                if (useWg[b]) { const float w = wg[b].tick (e * 1.2f); bl = bl * 0.45f + w * 0.8f; br = br * 0.45f + w * 0.8f; }
                l += bl * lvl[b]; r += br * lvl[b];
            }
            L[i] = dcL.tick (1.5f * satL.tick (l * 0.7)); R[i] = dcR.tick (1.5f * satR.tick (r * 0.7));
        }
    }
};
std::unique_ptr<EngineVoice> makeResonator() { return std::make_unique<ResonatorEngine>(); }
}
