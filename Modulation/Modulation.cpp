#include "Modulation.h"
namespace fx
{
const char* sourceName (int s)
{
    static const char* n[] { "None","LFO 1","LFO 2","LFO 3","LFO 4","ADSR 1","ADSR 2","ADSR 3","ADSR 4","ADSR 5","ADSR 6","Decay 1","Decay 2","Decay 3","Decay 4","Decay 5","Decay 6","Random 1","Random 2","Random 3","Random 4","Sample & Hold","Step Sequencer","Velocity","Aftertouch","Mod Wheel","Key Tracking","Envelope Follower","Clock","Generative","Voice Random" };
    return n[clamp (s, 0, Src::count - 1)];
}
bool isModDestination (int i)
{
    const auto& d = paramDefs()[(size_t) i]; if (d.kind != Kind::Float) return false;
    if (d.group < 0) return i == Glo::uniDetune || i == Glo::glide || i == Glo::variation || i >= Glo::evoAmount;
    return d.group <= 12 || i == morphIdx (Mor::x) || i == morphIdx (Mor::y);
}
const std::vector<ParamMap>& paramMaps()
{
    static const auto m = [] { std::vector<ParamMap> v; for (auto& d : paramDefs()) v.push_back ({ d.min, d.max - d.min, d.kind == Kind::Float && d.centre > d.min && d.centre < d.max && d.centre != 0 ? std::log (0.5f) / std::log ((d.centre - d.min) / (d.max - d.min)) : 1.0f }); return v; }();
    return m;
}
static bool bipolar (int s) { return s <= Src::Lfo1 + 3 || (s >= Src::Random1 && s <= Src::Steps) || s == Src::KeyTrack || s == Src::Generative || s == Src::VoiceRandom; }
float modValue (const ActiveMod& a, const float* s)
{
    float v = s[a.source]; if (a.unipolar && bipolar (a.source)) v = 0.5f + 0.5f * v;
    if (a.via > 0) v *= bipolar (a.via) ? 0.5f + 0.5f * s[a.via] : s[a.via];
    return v * a.amount;
}
void ModTable::build (const std::array<std::atomic<Connection>, kConnections>& c, const float* P)
{
    numGlobal = numVoice = 0; voiceMask = 0;
    for (int i = 0; i < kConnections; ++i)
    {
        const auto k = c[(size_t) i].load (std::memory_order_relaxed); const float amt = P[modIdx (Mod::amt1 + i)];
        if (! k.used() || k.source >= Src::count || k.via >= Src::count || k.dest >= kNumParams || std::fabs (amt) < 1.0e-5f) continue;
        const int d = k.dest; ActiveMod a { k.source, k.via, d, -1, amt, (k.flags & Connection::Unipolar) != 0 };
        for (int e = 0; e < kNumEngines; ++e) if (d >= engineBase (e) && d < engineBase (e) + Com::count + kEngineCounts[(size_t) e]) a.engine = e;
        // Cuts, sends and inserts live on the channel, after the voices are summed.
        const bool bus = a.engine < 0 || (d >= commonIdx (a.engine, Com::loCut) && d < commonIdx (a.engine, Com::count));
        if (! bus && (isVoiceSource (a.source) || isVoiceSource (a.via))) { voice[(size_t) numVoice++] = a; voiceMask |= 1u << a.engine; } else global[(size_t) numGlobal++] = a;
    }
}
static constexpr double kBeats[] { 0, 32, 16, 8, 4, 2, 1.5, 1, 2.0 / 3, .75, .5, 1.0 / 3, .25, 1.0 / 6, .125 };
static float sh (uint64_t seed, int which, double p) { return hash01 (hashOf (seed, 900 + which, (int64_t) std::floor (p))) * 2 - 1; }
static float glideRandom (uint64_t seed, int which, double p, float smooth)
{ const double f = p - std::floor (p); const float a = sh (seed, which, p), b = sh (seed, which, p + 1), w = smooth < 0.01f ? 0.0f : clamp ((float) (f - (1 - smooth)) / smooth, 0.0f, 1.0f); return lerp (a, b, w * w * (3 - 2 * w)); }
void GlobalModulators::tick (const float* P, bool run, double beat, double bpt, double spt, uint64_t seed, float follower, float wheel, float pressure, float* o)
{
    free += bpt; const double b = run ? beat : free; const float* M = P + modIdx (0);
    for (int k = 0; k < 4; ++k)
    {
        const float* q = M + Mod::shape1 + k * (Mod::shape2 - Mod::shape1); const int sync = (int) q[1]; auto& acc = phase[(size_t) k]; double p;
        if (sync > 0) p = b / kBeats[sync]; else { p = acc; acc += q[2] * spt; }
        p += q[3]; const float x = (float) (p - std::floor (p)); float v = 0;
        switch ((int) q[0])
        {
            case 0: v = sinTurns (x); break;
            case 1: v = 1 - 4 * std::fabs (wrap01 (x + 0.25f) - 0.5f); break;
            case 2: v = 2 * x - 1; break;
            case 3: v = 1 - 2 * x; break;
            case 4: v = x < 0.5f ? 1.0f : -1.0f; break;
            case 5: v = x < 0.2f ? 1.0f : -1.0f; break;
            case 6: v = glideRandom (seed, k, p, 1); break;
            case 7: v = sh (seed, 10 + k, p); break;
            default: { const float t = x * 16; const int i = (int) t & 15; v = lerp (M[Mod::c1 + i], M[Mod::c1 + ((i + 1) & 15)], t - std::floor (t)); } break;
        }
        o[Src::Lfo1 + k] = v;
    }
    for (int k = 0; k < 4; ++k) { const float* q = M + Mod::rrate1 + 2 * k; o[Src::Random1 + k] = glideRandom (seed, 20 + k, b / kBeats[(int) q[0] + 1], q[1]); }
    o[Src::SampleHold] = sh (seed, 30, b / kBeats[(int) M[Mod::shRate] + 1]);
    { const double p = b / kBeats[(int) M[Mod::stepRate] + 1]; const int n = (int) M[Mod::stepLen]; const auto i = (int64_t) std::floor (p + 1.0e-9); o[Src::Steps] = M[Mod::s1 + (int) (i % n)]; }
    { const double p = b / kBeats[(int) M[Mod::clkRate] + 1]; const float f = (float) (p - std::floor (p)); o[Src::Clock] = std::max (0.0f, 1.0f - f / std::max (0.02f, M[Mod::clkWidth])); }
    { // a motif of eight values; each cycle some of them change for good
        const double p = b / kBeats[(int) M[Mod::genRate] + 1]; const auto i = (int64_t) std::floor (p + 1.0e-9), cyc = i / 8; const int st = (int) (i % 8); int64_t from = 0;
        for (int64_t c = cyc; c > std::max<int64_t> (0, cyc - 24); --c) if (hash01 (hashOf (seed, 960, st, c)) < M[Mod::genChange]) { from = c; break; }
        o[Src::Generative] = hash01 (hashOf (seed, 970, st, from)) * 2 - 1;
    }
    o[Src::Follower] = clamp (follower * 2.0f, 0.0f, 1.0f); o[Src::Wheel] = wheel; o[Src::Aftertouch] = pressure; o[Src::None] = 0;
}
void VoiceModulators::start (const float* P, float v, int note, uint64_t seed, double tickRate)
{
    rate = tickRate; vel = v; key = clamp ((float) (note - 60) / 48.0f, -1.0f, 1.0f); rnd = hash01 (hashOf (seed, 333)) * 2 - 1; const float* M = P + modIdx (0);
    for (int k = 0; k < 6; ++k) { const float* q = M + Mod::a1 + 4 * k; auto& a = adsr[(size_t) k]; a.prepare (tickRate); a.set (q[0], q[1], q[2], q[3]); a.start(); if (q[0] < 0.001f) { a.v = 1; a.stage = Adsr::Decay; } dec[(size_t) k] = 1; }
}
void VoiceModulators::tick (const float* P, float pressure, float* o)
{
    const float* M = P + modIdx (0);
    for (int k = 0; k < 6; ++k) { const float* q = M + Mod::a1 + 4 * k; auto& a = adsr[(size_t) k]; o[Src::Adsr1 + k] = a.v; a.set (q[0], q[1], q[2], q[3]); a.tick(); }
    for (int k = 0; k < 6; ++k) { const float* q = M + Mod::d1 + 2 * k; float& d = dec[(size_t) k]; o[Src::Decay1 + k] = std::pow (d, 0.35f + 2.0f * q[1]); d *= t60Coeff (q[0] * 1.5, rate); }
    o[Src::Velocity] = vel; o[Src::KeyTrack] = key; o[Src::VoiceRandom] = rnd; o[Src::Aftertouch] = pressure;
}
}
