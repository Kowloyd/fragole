// ENGINE 1: three-part impact (transient / body / sub) with a pitch sweep, a noise
// burst, a tuned membrane body resonance, layered hits and a true time-reversed mode.
#include "Engines.h"
#include "../DSP/Envelope.h"
#include "../DSP/Oscillators.h"
#include "../DSP/Shapers.h"
#include "../DSP/Modal.h"
namespace fx
{
class ImpactEngine final : public EngineVoice
{
    double sr = 48000, hz0 = 50; Rng rng;
    MorphOsc o1, o2; float subPh = 0, chirpPh = 0;
    Decay eBody, eSub, eTrans, eNoise, ePunch; float layerEnv = 0, layerK = 0;
    Svf transBp, noiseL, noiseR; OnePole tiltL, tiltR; AdaaTanh satL, satR; ModalBank body; DcBlock dcL, dcR;
    double t = 0; int layersLeft = 0; double nextLayer = 0, spacing = 0.012; float layerGain = 1, revSec = 0; bool revDone = false;
    float ps = 0, pe = 0, pT = 0.1f, pC = 0.8f, wave = 0, l2 = 0, r2 = 1, gT = 0, gB = 0, gS = 0, gN = 0, gR = 0, punch = 0, drive = 1, comp = 1, transHz = 2000, subMul = 1, click = 0;
public:
    void prepare (double r) override { sr = r; dcL.set (r); dcR.set (r); }
    void start (const NoteInfo& n, const float* p, double hz) override
    {
        rng.seed (n.seed);
        o1 = {}; o2 = {}; subPh = chirpPh = 0; t = 0; revDone = false;
        transBp.reset(); noiseL.reset(); noiseR.reset(); satL.reset(); satR.reset(); body.reset(); dcL = {}; dcR = {}; dcL.set (sr); dcR.set (sr); tiltL.z = tiltR.z = 0;
        revSec = p[Imp::reverse] < 0.02f ? 0.0f : p[Imp::reverse];
        const float ds = n.decayScale;
        eBody.start (p[Imp::bodyTime] * ds, sr, revSec); eSub.start (p[Imp::subTime] * ds, sr, revSec);
        eNoise.start (p[Imp::noiseTime] * ds, sr, revSec); eTrans.start (p[Imp::transTime], sr, revSec); ePunch.start (0.035, sr, revSec);
        layerEnv = 0; layerK = t60Coeff (p[Imp::transTime] * 1.5, sr);
        layersLeft = revSec > 0 ? 0 : (int) p[Imp::layers] - 1; spacing = p[Imp::layerTime]; nextLayer = spacing; layerGain = 0.85f; click = revSec > 0 ? 0.0f : 1.0f;
        control (p, hz);
    }
    void control (const float* p, double hz) override
    {
        hz0 = hz; ps = p[Imp::pitchStart]; pe = p[Imp::pitchEnd]; pT = p[Imp::pitchTime]; pC = p[Imp::pitchCurve]; wave = p[Imp::wave];
        l2 = p[Imp::osc2]; r2 = p[Imp::osc2Ratio]; gT = p[Imp::transient] * 1.6f; gB = p[Imp::body]; gS = p[Imp::sub]; gN = p[Imp::noise] * 1.2f; punch = p[Imp::punch] * 1.8f;
        const float d = p[Imp::drive]; drive = 1.0f + d * d * 18.0f; comp = 1.0f / std::pow (drive, 0.55f);
        transHz = p[Imp::transTone]; transBp.set (transHz, 1.2f, sr); subMul = p[Imp::subOct] > 0.5f ? 0.5f : 1.0f;
        const double br = 150.0 * std::pow (110.0, (double) p[Imp::bright]);
        noiseL.set (br * 0.7, 0.8f, sr); noiseR.set (br * 0.74, 0.8f, sr); tiltL.set (br * 1.6, sr); tiltR.set (br * 1.6, sr);
        gR = p[Imp::resonance] * 0.5f;
        static const float ratios[8] { 1.0f, 1.594f, 2.136f, 2.296f, 2.653f, 2.918f, 3.156f, 3.501f };
        body.setCount (8);
        const double f = hz0 * std::exp2 (pe / 12.0) * 2.0, t60 = 0.08 + 2.2 * std::pow (1.0 - p[Imp::damping], 2.0);
        for (int i = 0; i < 8; ++i) { const float g = 1.0f / (1.0f + 0.45f * (float) i), s = (i & 1) ? 0.35f : -0.35f * (i > 0); body.setMode (i, f * ratios[i], t60 / (1.0 + 0.35 * i), g * (1 + s), g * (1 - s), sr); }
    }
    void render (float* L, float* R, int n) override
    {
        const double dt = 1.0 / sr; const float isr = (float) dt, peMul = std::exp2 (pe / 12.0f);
        for (int i = 0; i < n; ++i, t += dt)
        {
            double u = t; // time on the sweep axis, runs backwards in reverse mode
            if (revSec > 0) { u = std::max (0.0, (double) revSec - t); if (t >= revSec && ! revDone) { revDone = true; for (auto* e : { &eBody, &eSub, &eTrans, &eNoise, &ePunch }) e->stop (sr); } }
            const float x = (float) u / pT, lin = x < 1 ? 1 - x : 0.0f, ex = x < 4 ? fastExp2 (-7.2134752f * x) : 0.0f;
            const float sweep = lerp (lin, ex, pC);
            const float f = (float) hz0 * fastExp2 ((pe + (ps - pe) * sweep) * (1.0f / 12.0f)) * isr;
            if (layersLeft > 0 && t >= nextLayer) { --layersLeft; nextLayer += spacing * (0.8 + 0.4 * rng.uni()); layerEnv = layerGain * (0.7f + 0.3f * rng.uni()); layerGain *= 0.9f; click = layerEnv; }
            layerEnv *= layerK;
            const float eb = eBody.tick(), pn = 1.0f + punch * ePunch.tick();
            float b = o1.tick (f, wave); if (l2 > 0) b = (b + l2 * o2.tick (f * r2, wave)) / (1 + 0.5f * l2);
            b *= eb * gB * pn;
            subPh += (float) (hz0 * subMul) * peMul * isr * (1.0f + sweep * 1.5f); subPh -= std::floor (subPh);
            const float s = sinTurns (subPh) * eSub.tick() * gS * 0.9f;
            const float te = eTrans.tick() + layerEnv, w1 = rng.bi(), w2 = rng.bi();
            chirpPh += transHz * isr * (0.5f + te); chirpPh -= std::floor (chirpPh);
            const float tr = (transBp.band (w1 * 2.0f + click * 6.0f) + 0.4f * sinTurns (chirpPh)) * te * gT; click = 0;
            const float ne = (eNoise.tick() + layerEnv) * gN, nl = noiseL.low (w1) * ne, nr = noiseR.low (w2) * ne;
            float rl = 0, rr = 0; if (gR > 0) body.tick ((tr + 0.5f * nl) * 0.12f, rl, rr);
            const float mono = b + s;
            L[i] = dcL.tick (tiltL.low (satL.tick ((mono + tr + nl + rl * gR) * drive) * comp));
            R[i] = dcR.tick (tiltR.low (satR.tick ((mono + tr * 0.92f + nr + rr * gR) * drive) * comp));
        }
    }
};
std::unique_ptr<EngineVoice> makeImpact() { return std::make_unique<ImpactEngine>(); }
}
