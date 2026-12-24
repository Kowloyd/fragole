// ENGINE 5: four oscillators, each with PM, linear FM, AM, ring modulation, feedback and
// hard sync from any other oscillator; wavetable and 16-partial additive waves; unison.
#include "Engines.h"
#include "../DSP/Envelope.h"
#include "../DSP/Oscillators.h"
#include "../DSP/Filters.h"
#include "../DSP/Shapers.h"
namespace fx
{
class SynthPercussionEngine final : public EngineVoice
{
    static constexpr int kOsc = 4, kUni = 5, kPer = Syn::ratio1 - Syn::wave1 == 1 ? Syn::wave2 - Syn::wave1 : 0;
    enum { W, Ratio, Fine, Phase, Level, Time, Input, Pm, Fm, Am, Rm, Fb, Sync };
    struct Osc { float ph = 0, out = 0, prev = 0; };
    Osc osc[kUni][kOsc]; float wrapAt[kUni][kOsc] {}; Decay env[kOsc], nEnv; Rng rng; double sr = 48000, hz0 = 261; float P[Syn::count] {};
    float subPh = 0, pEnv = 1, pK = 0, subEnv = 1, amp[16] {}, clapEnv = 0, clapK = 0; int harmonics = 16, clapsLeft = 0; double clapT = 0; Svf nf[2]; AdaaTanh sat[2]; DcBlock dc[2];
    int uni = 1; float inc[kUni][kOsc] {}, incNow[kUni][kOsc] {}, step[kUni][kOsc] {}, uL[kUni] {}, uR[kUni] {}; bool used[kOsc] {}; float decayScale = 1; double t = 0; const Wavetables* wt = nullptr; bool first = true;

    float o (int k, int f) const { return P[Syn::wave1 + k * kPer + f]; }
    float wave (int type, float ph, float effInc, float pos) const
    {
        ph = wrap01 (ph);
        if (type == 0) return sinTurns (ph);
        if (type <= 3) return wt->read (type - 1, Wavetables::mipFor (effInc), ph);
        if (type == 4) { const float x = pos * 6.999f; const int f = (int) x; const int m = Wavetables::mipFor (effInc); return lerp (wt->read (3 + f, m, ph), wt->read (4 + f, m, ph), x - (float) f); }
        // sin (n x) by recurrence, so the partials follow PM exactly and stop below Nyquist
        const float s1 = sinTurns (ph), c2 = 2.0f * sinTurns (ph + 0.25f); float a = 0, b = s1, y = amp[0] * s1;
        const int lim = std::min (harmonics, (int) (0.5f / std::max (effInc, 1.0e-5f)));
        for (int n = 1; n < lim; ++n) { const float s = c2 * b - a; a = b; b = s; y += amp[n] * s; }
        return y;
    }
public:
    void prepare (double r) override { sr = r; wt = &Wavetables::get(); }
    void start (const NoteInfo& n, const float* p, double hz) override
    {
        rng.seed (n.seed); decayScale = n.decayScale; t = 0; first = true;
        std::copy (p, p + Syn::count, P);
        for (int u = 0; u < kUni; ++u) { for (int k = 0; k < kOsc; ++k) wrapAt[u][k] = -1, osc[u][k] = { wrap01 (o (k, Phase) + (u > 0 ? rng.uni() : 0.0f)), 0, 0 }; }
        for (int k = 0; k < kOsc; ++k) env[k].start (o (k, Time) * decayScale, sr);
        nEnv.start (P[Syn::noiseTime] * decayScale, sr); pEnv = 1; subPh = 0; subEnv = 1;
        clapsLeft = (int) P[Syn::claps] - 1; clapT = 0.011 * sr; clapEnv = 1; clapK = t60Coeff (0.012, sr);
        for (int c = 0; c < 2; ++c) { nf[c].reset(); sat[c].reset(); dc[c] = {}; dc[c].set (sr); }
        control (p, hz);
    }
    void control (const float* p, double hz) override
    {
        std::copy (p, p + Syn::count, P); hz0 = hz; pK = t60Coeff (P[Syn::pitchTime] * 1.4, sr);
        uni = (int) P[Syn::unison]; const float pitch = std::exp2 (P[Syn::pitchAmt] * pEnv / 12.0f);
        for (int u = 0; u < uni; ++u)
        {
            const float x = uni > 1 ? 2.0f * (float) u / (float) (uni - 1) - 1.0f : 0.0f, a = 0.7853982f * (1 + 0.8f * x), g = 1.41421f / std::sqrt ((float) uni);
            uL[u] = std::cos (a) * g; uR[u] = std::sin (a) * g;
            for (int k = 0; k < kOsc; ++k)
            {
                inc[u][k] = clamp ((float) (hz / sr) * pitch * o (k, Ratio) * std::exp2 ((o (k, Fine) + x * P[Syn::detune]) / 1200.0f), 0.0f, 0.45f);
                if (first) incNow[u][k] = inc[u][k];
                step[u][k] = (inc[u][k] - incNow[u][k]) / kControlInterval;
            }
        }
        first = false;
        for (int k = 0; k < kOsc; ++k) used[k] = o (k, Level) > 0;
        for (int pass = 0; pass < 3; ++pass) for (int k = 0; k < kOsc; ++k) if (used[k] && o (k, Input) > 0 && o (k, Pm) + o (k, Fm) + o (k, Am) + o (k, Rm) + o (k, Sync) > 0) used[(int) o (k, Input) - 1] = true;
        const float morph = P[Syn::morph], tilt = 1.0f - 2.0f * P[Syn::tilt] + 0.8f; float e = 0;
        for (int n = 0; n < 16; ++n)
        {
            const float target = std::exp (-0.5f * std::pow (((float) n - 1.0f - 11.0f * morph) / 1.6f, 2.0f)) + (n == 0 ? 0.4f : 0.0f); // a moving formant
            amp[n] = lerp (P[Syn::h1 + n], target, morph) * std::pow ((float) n + 1, -std::max (0.0f, tilt - 0.8f) + std::max (0.0f, 0.8f - tilt)); e += amp[n] * amp[n];
        }
        const float g = 0.85f / std::sqrt (std::max (e, 1.0e-5f)); for (float& a : amp) a *= g;
        for (auto& f : nf) f.set (P[Syn::noiseTone], 0.9f, sr);
    }
    void render (float* L, float* R, int n) override
    {
        const float drive = 1 + P[Syn::drive] * P[Syn::drive] * 20, comp = 0.8f / std::pow (drive, 0.55f);
        float lv[kOsc], fm[kOsc], pm[kOsc], am[kOsc], rm[kOsc], fb[kOsc]; int in[kOsc], ty[kOsc]; bool sy[kOsc];
        for (int k = 0; k < kOsc; ++k) { lv[k] = o (k, Level); fm[k] = o (k, Fm) * o (k, Fm) * 8; pm[k] = o (k, Pm) * o (k, Pm) * 2; am[k] = o (k, Am); rm[k] = o (k, Rm); fb[k] = o (k, Fb) * 0.25f; in[k] = (int) o (k, Input) - 1; ty[k] = (int) o (k, W); sy[k] = in[k] >= 0 && in[k] != k && o (k, Sync) > 0.5f; }
        for (int i = 0; i < n; ++i, t += 1.0)
        {
            float ev[kOsc]; for (int k = 0; k < kOsc; ++k) ev[k] = env[k].tick();
            pEnv *= pK; const float pos = clamp (P[Syn::table] + P[Syn::tableEnv] * ev[0], 0.0f, 1.0f);
            float l = 0, r = 0;
            for (int u = 0; u < uni; ++u)
            {
                float m = 0; float wrapped[kOsc]; for (int k = 0; k < kOsc; ++k) { wrapped[k] = wrapAt[u][k]; wrapAt[u][k] = -1; }
                for (int k = kOsc - 1; k >= 0; --k)
                {
                    if (! used[k]) continue;
                    Osc& s = osc[u][k]; incNow[u][k] += step[u][k];
                    const float mod = in[k] >= 0 ? osc[u][in[k]].out : 0.0f, base = incNow[u][k], d = base * (1 + fm[k] * mod);
                    const float width = std::min (0.45f, base * (1 + 0.5f * fm[k] + 3.0f * (in[k] >= 0 ? pm[k] : 0.0f)));
                    const float off = pm[k] * mod + fb[k] * 0.5f * (s.out + s.prev);
                    float y; const float w0 = sy[k] ? wrapped[in[k]] : -1.0f; // hard sync: restart when the Mod Input oscillator completes a cycle
                    if (sy[k] && w0 >= 0) { const float a = wave (ty[k], s.ph + off, width, pos); s.ph = w0 * base; y = wave (ty[k], s.ph + off, width, pos); y -= 0.5f * (y - a) * (1 - w0) * (1 - w0); }
                    else y = wave (ty[k], s.ph + off, width, pos);
                    s.ph += d; if (s.ph >= 1.0f || s.ph < 0) { if (s.ph >= 1.0f) wrapAt[u][k] = clamp ((s.ph - 1.0f) / std::max (d, 1.0e-6f), 0.0f, 1.0f); s.ph = wrap01 (s.ph); }
                    y *= 1 - am[k] + am[k] * (0.5f + 0.5f * mod); y = lerp (y, y * mod, rm[k]);
                    s.prev = s.out; s.out = y * ev[k]; m += s.out * lv[k];
                }
                l += m * uL[u]; r += m * uR[u];
            }
            if (P[Syn::sub] > 0) { subPh = wrap01 (subPh + incNow[0][0] * 0.5f); const float s = sinTurns (subPh) * P[Syn::sub] * ev[0]; l += s; r += s; }
            float ne = nEnv.tick();
            if (P[Syn::claps] > 1.5f)
            {
                if (clapsLeft > 0) { ne *= 0.5f; if ((clapT -= 1.0) <= 0) { --clapsLeft; clapT += (0.009 + 0.004 * rng.uni()) * sr; clapEnv = 0.4f + 0.3f * rng.uni(); } }
                clapEnv *= clapK; ne = std::max (ne, clapEnv);
            }
            const float ng = P[Syn::noise] * ne * 1.6f;
            if (ng > 1.0e-6f) { l += nf[0].band (rng.bi()) * ng; r += nf[1].band (rng.bi()) * ng; }
            L[i] = dc[0].tick (sat[0].tick (l * drive) * comp); R[i] = dc[1].tick (sat[1].tick (r * drive) * comp);
        }
    }
};
std::unique_ptr<EngineVoice> makeSynthPercussion() { return std::make_unique<SynthPercussionEngine>(); }
}
