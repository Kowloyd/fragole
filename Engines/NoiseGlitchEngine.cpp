// ENGINE 4: ten stochastic sources through a digital destruction chain, with burst
// retriggering, a stutter buffer and a seeded glitch sequencer.
#include "Engines.h"
#include "../DSP/Envelope.h"
#include "../DSP/Noise.h"
#include "../DSP/Shapers.h"
namespace fx
{
class NoiseGlitchEngine final : public EngineVoice
{
    struct Src { PinkNoise pink; BrownNoise brown; Svf f; float ph = 0, v = 0, env = 0, k = 0.99f, target = 0; };
    struct Chan { Rng rng; Src a, b; AdaaFold fold; AdaaTanh sat; FrequencyShifter shift; float hold = 0, ringPh = 0; double cnt = 0; DcBlock dc; std::vector<float> buf; };
    Chan ch[2]; double sr = 48000; float P[Gli::count] {}; double hzRatio = 1;
    float life = 1, lifeK = 1, env = 0, envK = 0, tEnv = 0, tK = 0; int burstsLeft = 0; double nextBurst = 0, burstGap = 0; float burstAmp = 1;
    int stutPos = 0, stutLen = 100; bool replay = false; double glTime = 0; float glTone = 1, glAmp = 1, glRate = 0, glAmpS = 1; Rng ctl; float decayScale = 1; float brownLeak = 0.01f, wrate = 1;

    float source (int type, Src& s, Rng& r, float rate)
    {
        const float w = r.bi();
        switch (type)
        {
            case 0: return 0.7f * w;
            case 1: return s.pink.tick (w);
            case 2: return s.brown.tick (w, brownLeak);
            case 3: s.f.tick (w); return lerp (s.f.lp, s.f.hp, P[Gli::width]) * 1.1f;                 // coloured: tilts from dark to bright around Tone
            case 4: return s.f.band (w) * (1.2f + 2.0f * (1 - P[Gli::width]));                // band-limited
            case 5: s.ph += rate; if (s.ph >= 1) { s.ph -= 1; s.v = -s.v; return s.v = s.v >= 0 ? 1.0f : -1.0f; } return 0;
            case 6: s.ph -= rate; if (s.ph <= 0) { s.ph += 0.2f + 1.8f * r.uni(); s.target = s.target > 0 ? 0.0f : 0.4f + 0.4f * r.uni(); } return s.target - 0.25f;
            case 7: // electrical burst: short arcs of buzzing clipped noise
                if (r.uni() < rate * 0.35f) { s.env = 1; s.k = t60Coeff (0.004 + 0.05 * r.uni(), sr); s.target = 0.004f + 0.03f * r.uni(); }
                s.env *= s.k; s.ph = wrap01 (s.ph + s.target * wrate); return s.env * clamp (3.0f * (s.ph - 0.5f) + w, -1.0f, 1.0f);
            case 8: { float x = 0; if (s.ph >= 1) { s.ph = 0; x = 1; } else if (r.uni() < rate) { const float sign = r.next() & 1 ? 1.0f : -1.0f; x = sign * std::pow (r.uni(), 3.0f); } return s.f.band (x * 7.0f) + x; }
            default: // Gendy-like stochastic wave: random breakpoints joined by lines
                s.ph += rate * 8.0f; if (s.ph >= 1) { s.ph -= std::floor (s.ph); s.v = s.target; s.target = clamp (s.target + 0.9f * r.bi(), -1.0f, 1.0f); } return lerp (s.v, s.target, s.ph);
        }
    }
    // Nearest straight rate, 1/4 to 1/128: triplets inside a burst blur the beat.
    float inTempo (float hz) const { static constexpr float per[] { 1, 2, 4, 8, 16, 32 }; const float beat = (float) bpm / 60.0f; float best = beat, d = 1.0e9f; for (float q : per) { const float e = std::fabs (std::log2 (hz / (beat * q))); if (e < d) { d = e; best = beat * q; } } return best; }
    double bpm = 120;
    void hit() { env = std::max (env, burstAmp); tEnv = burstAmp; }
public:
    void prepare (double r) override { sr = r; for (auto& c : ch) { c.buf.assign ((size_t) (0.26 * r) + 8, 0.0f); c.dc.set (r); } wrate = (float) (48000.0 / r); }
    void start (const NoteInfo& n, const float* p, double hz) override
    {
        for (int i = 0; i < 2; ++i) { auto& c = ch[i]; auto b = std::move (c.buf); c = Chan {}; c.buf = std::move (b); c.rng.seed (hashOf (n.seed, i)); c.dc.set (sr); c.a.v = c.b.v = 1; for (auto* q : { &c.a, &c.b }) { q->env = 1; q->k = t60Coeff (0.03, sr); q->target = 0.018f; q->ph = 1; } }
        bpm = n.bpm; ctl.seed (hashOf (n.seed, 3)); env = tEnv = 0; burstAmp = life = 1; decayScale = n.decayScale; stutPos = 0; replay = false; glTime = -1; glTone = glAmp = glAmpS = 1; glRate = 0;
        control (p, hz); hit(); burstsLeft = (int) P[Gli::burst] - 1; burstGap = sr / P[Gli::burstRate]; nextBurst = burstGap;
    }
    void control (const float* p, double hz) override
    {
        std::copy (p, p + Gli::count, P); if (P[Gli::sync] > 0.5f) { P[Gli::burstRate] = inTempo (P[Gli::burstRate]); P[Gli::glitchRate] = inTempo (P[Gli::glitchRate]); P[Gli::stutTime] = 1.0f / inTempo (1.0f / P[Gli::stutTime]); }
        hzRatio = hz / 261.6256;
        envK = t60Coeff (P[Gli::bodyTime] * decayScale, sr); tK = t60Coeff (0.008, sr); lifeK = t60Coeff (0.4 + 3.0 * P[Gli::bodyTime] * decayScale, sr);
        const double tone = P[Gli::tone] * hzRatio * glTone; const float q = 0.6f + 12.0f * (1 - P[Gli::width]) * (1 - P[Gli::width]);
        for (auto& c : ch) { c.a.f.set (tone, P[Gli::sourceA] == 3 ? 0.7f : q, sr); c.b.f.set (tone, P[Gli::sourceB] == 3 ? 0.7f : q, sr); }
        brownLeak = 1.0f - (float) std::exp (-2 * kPi * 60.0 / sr);
    }
    bool diesNaturally (const float*) const override { return burstsLeft <= 0; }
    void render (float* L, float* R, int n) override
    {
        const float bits = P[Gli::bits], q = std::exp2 (bits - 1.0f), foldAmt = P[Gli::fold], dist = P[Gli::dist], ring = P[Gli::ring], stereo = P[Gli::stereo];
        const float rate = std::min (0.5f, (float) (P[Gli::rate] * hzRatio / sr)), shiftInc = (float) (P[Gli::shift] / sr), ringInc = (float) (P[Gli::ringFreq] * hzRatio / sr);
        const float drive = 1 + dist * dist * 30, comp = 1.0f / std::pow (drive, 0.6f), sm = 1.0f - std::exp (-1.0f / (0.0008f * (float) sr));
        for (int i = 0; i < n; ++i)
        {
            if (burstsLeft > 0 && (nextBurst -= 1.0) <= 0)
            { --burstsLeft; burstGap = clamp (burstGap * (1.0 - 0.22 * P[Gli::burstAccel]), 0.002 * sr, 1.0 * sr); nextBurst += P[Gli::sync] > 0.5f ? sr / inTempo ((float) (sr / burstGap)) : burstGap; burstAmp = 0.55f + 0.45f * ctl.uni(); hit(); }
            if (glTime < 0) glTime = sr / P[Gli::glitchRate]; // the first step is never muted: it is the beat
            if (P[Gli::glitch] > 0 && (glTime -= 1.0) <= 0)
            {
                glTime += sr / P[Gli::glitchRate]; const float g = P[Gli::glitch];
                glTone = ctl.uni() < g ? std::exp2 (3.0f * ctl.bi() * g) : 1.0f; glAmp = ctl.uni() < g * 0.55f ? 0.0f : 1.0f; glRate = ctl.uni() < g * 0.5f ? 0.9f * ctl.uni() : 0.0f;
                if (ctl.uni() < g * 0.4f) { env = std::max (env, life); tEnv = life; }     // re-hits fade with the event, so it always ends
            }
            else if (P[Gli::glitch] <= 0) { glTone = glAmp = 1; glRate = 0; }
            glAmpS += sm * (glAmp - glAmpS); env *= envK; life *= lifeK; tEnv *= tK;
            if (stutPos >= stutLen) { stutPos = 0; stutLen = clamp ((int) (P[Gli::stutTime] * sr), 32, (int) ch[0].buf.size() - 1); replay = ctl.uni() < P[Gli::stutter]; }
            const float rr = std::max (P[Gli::srate], glRate), holdN = (float) (std::pow (120.0f, rr) * sr / 48000.0);
            float out[2];
            for (int c = 0; c < 2; ++c)
            {
                auto& s = ch[c];
                float x = lerp (source ((int) P[Gli::sourceA], s.a, s.rng, rate), source ((int) P[Gli::sourceB], s.b, s.rng, rate), P[Gli::mix]);
                x = x * env + s.rng.bi() * tEnv * tEnv * P[Gli::transient] * 1.1f;
                if (rr > 0.001f) { if ((s.cnt += 1.0) >= holdN) { s.cnt -= holdN; if (s.cnt > holdN) s.cnt = 0; s.hold = x; } x = s.hold; }
                if (bits < 15.9f) x = std::round (x * q) / q;
                if (foldAmt > 0) x = lerp (x, s.fold.tick (x * (1.0 + 9.0 * foldAmt)), std::min (1.0f, foldAmt * 4));
                if (ring > 0) { s.ringPh = wrap01 (s.ringPh + ringInc); x = lerp (x, x * 1.4f * sinTurns (s.ringPh), ring); }
                if (std::fabs (shiftInc) > 1.0e-7f) x = s.shift.tick (x, c == 0 ? shiftInc : shiftInc * (1 + 0.03f * stereo));
                if (dist > 0) x = s.sat.tick (x * drive) * comp;
                auto& cell = s.buf[(size_t) std::min (stutPos, (int) s.buf.size() - 1)];
                if (replay) { const float w = std::min (1.0f, (float) std::min (stutPos, stutLen - stutPos) / 24.0f); x = lerp (x * 0.0f, cell, w); } else cell = x;
                out[c] = s.dc.tick (x * glAmpS);
            }
            ++stutPos;
            const float m = 0.5f * (out[0] + out[1]), sd = 0.5f * (out[0] - out[1]) * stereo * 1.0f; const float mg = 1.0f + 0.41f * (1 - stereo);
            L[i] = m * mg + sd; R[i] = m * mg - sd;
        }
    }
};
std::unique_ptr<EngineVoice> makeNoiseGlitch() { return std::make_unique<NoiseGlitchEngine>(); }
}
