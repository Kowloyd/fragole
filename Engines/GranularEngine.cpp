// ENGINE 3: a cloud of procedurally synthesised grains. No buffer is ever read:
// "position" is a location along each source's timbre axis, not a sample offset.
#include "Engines.h"
#include "../DSP/Filters.h"
namespace fx
{
class GranularEngine final : public EngineVoice
{
    static constexpr int kGrains = 40;
    struct Grain
    {
        int pos = 0, len = 0, src = 0, wait = 0; bool on = false, rev = false;
        float ph = 0, ph2 = 0, inc = 0, inc2 = 0, idx = 0, gl = 0, gr = 0, shape = 0, k = 0, env = 1, x = 0, y = 0, c = 0, s = 0; Svf f; Rng rng;
    };
    std::array<Grain, kGrains> grains; double sr = 48000, next = 0, bpm = 120; uint64_t seed = 1; uint32_t count = 0; Rng rng;
    float P[Grn::count] {}; double hz0 = 261; float bounce = 1, norm = 1; bool first = true; // the first grain marks the beat: on time and forwards

    void spawn (int offset, float amp)
    {
        Grain* g = nullptr; for (auto& c : grains) if (! c.on) { g = &c; break; }
        if (g == nullptr) return;                                   // pool is the hard CPU ceiling
        Rng r; r.seed (P[Grn::freeze] > 0.5f ? hashOf (seed, 5, count % 6) : hashOf (seed, 9, count)); ++count;
        *g = {}; g->on = true; g->wait = offset; g->rng = r;
        g->src = r.uni() < P[Grn::sourceMix] ? (int) (r.uni() * 5.999f) : (int) P[Grn::source];
        const float pos = clamp (P[Grn::position] + P[Grn::posRnd] * r.bi() * 0.6f, 0.0f, 1.0f);
        const double semis = P[Grn::pitch] + P[Grn::pitchRnd] * r.bi();
        const double hz = clamp (hz0 * std::exp2 (semis / 12.0), 16.0, sr * 0.4);
        g->len = std::max (24, (int) (P[Grn::size] * (1.0f + P[Grn::scatter] * 0.8f * r.bi()) * sr));
        g->inc = (float) (hz / sr); g->shape = P[Grn::shape]; g->rev = r.uni() < P[Grn::reverse] && ! first;
        g->k = t60Coeff (g->len / sr, sr); g->env = 1;
        const float pan = clamp (P[Grn::grainPan] + P[Grn::spread] * r.bi(), -1.0f, 1.0f), a = 0.7853982f * (1 + pan);
        amp *= norm * (1.0f - P[Grn::scatter] * 0.6f * r.uni());
        const float m = P[Grn::mod];
        switch (g->src)
        {
            case 0: g->idx = pos * 1.6f; g->inc2 = g->inc * (1.0f + m * 0.02f); break;          // phase-distorted oscillator
            case 1: g->f.set (hz * std::exp2 (pos * 5.0), 1.0f + 9.0f * m, sr); amp *= 2.2f; break;
            case 2: g->inc2 = g->inc * (1.0f + std::floor (pos * 7.0f) * 0.7071f + 0.41f); g->idx = 0.05f + m * 1.1f; break;
            case 3: { // two-mode struck resonator
                const double f2 = hz * (1.0 + pos * 4.0), w = 2 * kPi * std::min (f2, sr * 0.45) / sr, q = std::exp (-6.9 / std::max (1.0, g->len * 0.9));
                g->c = (float) (q * std::cos (w)); g->s = (float) (q * std::sin (w)); g->x = 1; g->idx = 0.6f; g->inc2 = g->inc * 2.756f; } break;
            case 4: g->f.set (hz * std::exp2 (1.0 + pos * 5.0), 2.0f, sr); g->k = t60Coeff (std::min (0.012, g->len / sr), sr); amp *= 2.6f; break;
            default: g->f.set (hz * std::exp2 (pos * 5.0), 3.0f + 14.0f * m, sr); amp *= 9.0f; break;
        }
        g->gl = amp * std::cos (a) * 1.2f; g->gr = amp * std::sin (a) * 1.2f;
    }
    double interval()
    {
        static const double divs[] { 0, 1, 0.5, 1.0 / 3, 0.25, 1.0 / 6, 0.125 };
        const int sync = (int) P[Grn::sync];
        double d = sync > 0 ? divs[sync] * 60.0 / bpm * sr : sr / P[Grn::density];
        const int dist = (int) P[Grn::distrib];
        if (dist == 2) { d *= 4.0 * bounce; bounce *= 0.86f; if (d < 0.004 * sr) bounce = 1; }
        else if (dist == 1 && sync == 0) d *= -std::log (1.0 - 0.98 * rng.uni());                  // Poisson process
        else if (dist == 1) while (rng.uni() < 0.45f) d += divs[sync] * 60.0 / bpm * sr;           // stochastic but on the grid
        if (rng.uni() < P[Grn::cluster] * 0.85f && sync == 0) d *= 0.08;
        else if (sync == 0) d *= 1.0 + P[Grn::cluster] * 1.5;
        return std::max (d, sr * 0.0005);
    }
public:
    void prepare (double r) override { sr = r; }
    void start (const NoteInfo& n, const float* p, double hz) override
    { for (auto& g : grains) g.on = false; seed = n.seed; rng.seed (n.seed); count = 0; next = 0; first = true; bounce = 1; bpm = n.bpm; control (p, hz); }
    void control (const float* p, double hz) override
    {
        std::copy (p, p + Grn::count, P); hz0 = hz;
        const float overlap = P[Grn::density] * P[Grn::size] * P[Grn::cloud];
        norm = 0.8f / std::sqrt (std::max (1.0f, overlap));
    }
    bool diesNaturally (const float*) const override { return false; }
    void render (float* L, float* R, int n) override
    {
        std::fill (L, L + n, 0.0f); std::fill (R, R + n, 0.0f);
        // Render exactly up to the next grain, then start it. The set of free grains is then the same for
        // every host block size, also when the pool is full.
        for (int done = 0; done < n;)
        {
            while (next < 1.0)
            {
                const float amp = (int) P[Grn::distrib] == 2 ? std::sqrt (bounce) : 1.0f;
                for (int c = 0; c < (int) P[Grn::cloud]; ++c) spawn (first && c == 0 ? 0 : (int) (P[Grn::spray] * rng.uni() * 0.08 * sr), first ? amp * 1.3f : amp);
                first = false; next += interval();
            }
            const int m = (int) std::min ((double) (n - done), next); draw (L + done, R + done, m); next -= m; done += m;
        }
    }
    void draw (float* L, float* R, int n)
    {
        for (auto& g : grains)
        {
            if (! g.on) continue;
            int i = 0; if (g.wait >= n) { g.wait -= n; continue; } i = g.wait; g.wait = 0;
            const float il = 1.0f / (float) g.len, edge = (float) std::max (8.0, 0.0004 * sr);
            for (; i < n; ++i)
            {
                if (g.pos >= g.len) { g.on = false; break; }
                const float x = (float) g.pos * il; ++g.pos;
                const float fadeIn = std::min (1.0f, (float) g.pos / edge), fadeOut = std::min (1.0f, (float) (g.len - g.pos) / edge);
                float perc = g.env; g.env *= g.k; if (g.rev) perc = 0.001f / std::max (g.env, 0.001f); // time-reversed exponential
                const float e = lerp (perc, 0.5f - 0.5f * sinTurns (x + 0.25f), g.shape) * fadeIn * fadeOut;
                float o = 0;
                switch (g.src)
                {
                    case 0: o = sinTurns (g.ph + g.idx * 0.35f * sinTurns (g.ph2)); g.ph = wrap01 (g.ph + g.inc); g.ph2 = wrap01 (g.ph2 + g.inc2); break;
                    case 1: o = g.f.band (g.rng.bi()); break;
                    case 2: o = sinTurns (g.ph + g.idx * e * sinTurns (g.ph2)); g.ph = wrap01 (g.ph + g.inc); g.ph2 = wrap01 (g.ph2 + g.inc2); break;
                    case 3: { const float nx = g.c * g.x - g.s * g.y; g.y = g.s * g.x + g.c * g.y; g.x = nx; o = 0.7f * g.y + 0.4f * sinTurns (g.ph); g.ph = wrap01 (g.ph + g.inc); } break;
                    case 4: o = g.f.band (g.rng.bi()); break;
                    default: o = g.f.band (g.pos == 1 ? 1.0f : 0.0f); break;
                }
                // Impulse grains start at pos 1, so they bypass the fade-in that would mute their click.
                const float v = o * (g.src == 5 ? fadeOut * (g.rev ? e : 1.0f) : e); L[i] += v * g.gl; R[i] += v * g.gr;
            }
        }
    }
};
std::unique_ptr<EngineVoice> makeGranular() { return std::make_unique<GranularEngine>(); }
}
