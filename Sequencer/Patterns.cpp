#include "Patterns.h"
namespace fx
{
const char* divisionName (int d)
{ static const char* n[] { "1/1","1/1T","1/1.","1/2","1/2T","1/2.","1/4","1/4T","1/4.","1/8","1/8T","1/8.","1/16","1/16T","1/16.","1/32","1/32T","1/32.","1/64","1/64T","1/64." }; return n[clamp (d, 0, kDivisions - 1)]; }
const char* conditionName (int c)
{ static const char* n[] { "Always","1:2","2:2","1:3","2:3","3:3","1:4","2:4","3:4","4:4","First","Not 1st" }; return n[clamp (c, 0, 11)]; }
const char* sectionName (int t) { static const char* n[] { "Intro","Main","Variation","Breakdown","Transition","Outro" }; return n[clamp (t, 0, 5)]; }

void PatternBank::rotate (int t, int p, int by)
{
    const int len = header (t, p).length; std::array<Step, kSteps> a; for (int s = 0; s < len; ++s) a[(size_t) s] = step (t, p, s);
    for (int s = 0; s < len; ++s) setStep (t, p, ((s + by) % len + len) % len, a[(size_t) s]);
}
void PatternBank::euclid (int t, int p, int hits, int length, int rotation, int velocity)
{
    length = clamp (length, 1, kSteps); hits = clamp (hits, 0, length);
    auto h = header (t, p); h.length = (uint8_t) length; setHeader (t, p, h);
    for (int s = 0; s < kSteps; ++s)
    {
        Step st = step (t, p, s); const int k = ((s - rotation) % length + length) % length;
        const bool on = s < length && (k * hits) % length < hits;
        st.flags = on ? Step::On : 0; if (on) st.velocity = (uint8_t) clamp (velocity - (k == 0 ? 0 : 18), 1, 127); setStep (t, p, s, st);
    }
}
Meter meterFromIndex (int i) { static constexpr Meter m[] { { 4, 4 }, { 2, 4 }, { 3, 4 }, { 5, 4 }, { 6, 4 }, { 7, 4 }, { 3, 8 }, { 5, 8 }, { 6, 8 }, { 7, 8 }, { 9, 8 }, { 11, 8 }, { 12, 8 } }; return m[clamp (i, 0, 12)]; }
float metricStrength (int s, Meter m)
{
    const int bar = m.steps(); s = ((s % bar) + bar) % bar; if (s == 0) return 1.0f;
    if (m.den >= 8)
    {
        int left = m.num, at = 0; const int unit = 16 / m.den; if (unit < 1) return 0.42f;
        while (left > 0) { const int g = m.num % 3 == 0 ? 3 : (m.num == 5 || m.num == 11 ? std::min (3, left) : (left > 3 ? 2 : left)); if (s == at * unit) return 0.8f; at += g; left -= g; }
        return s % unit == 0 ? 0.42f : 0.2f;
    }
    if (m.num % 2 == 0 && s == bar / 2) return 0.8f;
    return s % 4 == 0 ? 0.62f : s % 2 == 0 ? 0.42f : 0.2f;
}
static float metric (int s, int perBeat) // strength of a grid position, 1 = downbeat
{
    const int bar = perBeat * 4; if (s % bar == 0) return 1.0f;
    if (s % (perBeat * 2) == 0) return 0.8f;
    if (s % perBeat == 0) return 0.62f;
    if (perBeat % 2 == 0 && s % (perBeat / 2) == 0) return 0.42f;
    return 0.2f;
}
void generatePattern (PatternBank& bank, int track, int pattern, uint64_t seed, const GenSettings& g)
{
    Rng r; r.seed (hashOf (seed, 1000 + track, pattern));
    //                               impact reson grain glitch synth texture
    static const float dens[]   { 0.55f, 0.38f, 0.75f, 0.55f, 0.95f, 0.10f };   // how busy each role is
    static const float strong[] { 1.00f, 0.60f, 0.45f, 0.30f, 0.45f, 1.00f };   // pull towards strong beats
    TrackHeader h; int perBeat = 4;
    h.length = track == 5 ? 32 : 16;
    if (r.uni() < g.polymeter && track != 0 && track != 5) { h.resetBars = 4; static const uint8_t poly[] { 12, 14, 20, 24, 10, 28, 18 }; h.length = poly[(int) (r.uni() * 6.99f)]; }
    else if (r.uni() < 0.35f + 0.4f * g.variation) h.length = 32;
    if ((track == 2 || track == 3) && r.uni() < g.triplets) { h.division = 13; perBeat = 6; h.length = (uint8_t) (h.length >= 24 ? 24 : 12); }
    h.swing = perBeat == 4 ? (uint8_t) (g.groove * 55.0f) : 0; h.gate = track == 5 ? 119 : track == 1 ? 104 : 60;
    const bool common = g.meter == Meter {}; const int barSteps = g.meter.steps(); // other time signatures: whole bars of straight sixteenths
    if (! common)
    {
        const bool poly = h.resetBars > 0; if (! poly) { int bars = std::max (1, kSteps / barSteps); if (bars > 2) bars &= ~1; if (track != 5 && bars > 1 && r.uni() < 0.35f) bars /= 2; h.length = (uint8_t) std::min (kSteps, bars * barSteps); }
        if (h.division == 13) h.division = 12;
        perBeat = 4; if (g.meter.den == 8) h.swing = 0;
    }
    auto strength = [&] (int s) { return common ? metric (s, perBeat) : metricStrength (s, g.meter); };
    const int len = h.length, cell = ! common ? std::min ((int) h.length, barSteps) : len % 16 == 0 ? 8 : (len % 12 == 0 ? 12 : len);

    std::array<float, kSteps> score {};
    for (int s = 0; s < len; ++s)
    {
        const float m = strength (s), sync = g.syncopation * (1 - m) * 0.55f, pull = strong[track];
        const bool back = track == 4 && (common ? s % (perBeat * 2) == perBeat : m > 0.7f && m < 0.9f);                                                 // backbeat belongs to the synth
        const float r1 = r.uni(), r2 = r.uni(); // one draw per statement: the order inside an expression differs between compilers
        score[(size_t) s] = (pull >= 0 ? m * pull : (1 - m) * -pull) + sync * (0.4f + r1) + (back ? 0.6f : 0.0f) + (0.12f + g.randomness * 0.9f) * r2;
    }
    for (int s = cell; s < len; ++s) if (r.uni() < g.repetition) score[(size_t) s] = lerp (score[(size_t) (s % cell)], score[(size_t) s], g.variation * 0.5f);
    // Every engine must be able to carry the metre alone, because a sound may use only one.
    if (track == 0 || r.uni() < 0.35f + 0.65f * g.stability) score[0] += 2.0f;
    if (len >= 2 * barSteps) for (int b = barSteps; b < len; b += barSteps) if (r.uni() < g.stability) score[(size_t) b] += 1.2f;
    int hits = clamp ((int) std::lround ((float) len * clamp (g.density * dens[track] * 1.15f, 0.0f, 0.95f)), g.density > 0.01f ? 1 : 0, len);
    std::array<int, kSteps> order {}; for (int s = 0; s < len; ++s) order[(size_t) s] = s;
    std::sort (order.begin(), order.begin() + len, [&] (int a, int b) { const float x = score[(size_t) a], y = score[(size_t) b]; return x != y ? x > y : a < b; });
    std::array<Step, kSteps> out {};
    // Percussion only: generated patterns never contain pitch steps, so they cannot turn into tunes.
    const bool hatLike = track >= 2 && track <= 4;
    for (int i = 0; i < hits; ++i)
    {
        const int s = order[(size_t) i]; Step& st = out[(size_t) s]; const float m = strength (s);
        st.flags = Step::On; const float v1 = r.bi(), v2 = r.bi(); float vel = 62 + 50 * m + g.groove * 18 * ((s % perBeat) == perBeat / 2 ? 1.0f : -0.3f) + 26 * g.humanize * v1 + 14 * v2 * g.randomness;
        if (m < 0.3f && r.uni() < 0.25f + 0.3f * g.groove) { st.flags |= Step::Ghost; }
        st.velocity = (uint8_t) clamp ((int) vel, 18, 127);
        if (m < 0.5f) st.probability = (uint8_t) (100 - (int) (r.uni() * 60 * (1 - g.stability)));
        if (m < 0.7f && r.uni() < g.complexity * (track == 3 || track == 2 ? 0.35f : 0.14f)) { static const int rat[] { 2, 2, 4, 3, 2, 4 }; st.setRatchet (rat[(int) (r.uni() * 5.99f)]); }
        if (r.uni() < g.complexity * g.variation * 0.35f && m < 0.6f) st.setCondition (1 + (int) (r.uni() * 8.9f));
        if (track < 2 && r.uni() < g.complexity * g.humanize * 0.25f) st.flags |= Step::Flam;
        if (hatLike) st.decay = (int8_t) (g.variation * 60 * r.bi());                        // open / closed variation instead of melody
        if (track != 0) st.pan = (int8_t) (r.bi() * 45);
        st.micro = (int8_t) (g.humanize * 9 * r.bi() * (s == 0 ? 0.0f : 1.0f));
    }
    bank.setHeader (track, pattern, h); for (int s = 0; s < kSteps; ++s) bank.setStep (track, pattern, s, out[(size_t) s]);
}
}
