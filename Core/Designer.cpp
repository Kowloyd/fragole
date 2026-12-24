#include "Designer.h"
namespace fx
{
const char* characterName (int i) { static const char* n[] { "Organic", "Metallic", "Wooden", "Glass", "Mechanical", "Electronic", "Cinematic", "Chaotic", "Dark", "Bright", "Resonant", "Noisy" }; return n[clamp (i, 0, kCharacters - 1)]; }
namespace
{
struct Builder
{
    State s; Rng r; const DesignSettings& d; uint32_t c; float spread;
    Builder (const DesignSettings& q, uint32_t chars) : d (q), c (chars), spread (0.25f + 0.75f * q.random) { r.seed (hashOf (q.seed, 4001)); s.contents = State::Sound; }

    // Strength of a character, 0..1.
    float is (uint32_t bit) const { return (c & bit) != 0 ? 0.5f + 0.5f * d.blend : 0.0f; }
    // A value near `ideal`, inside [lo, hi].
    float around (float lo, float ideal, float hi) { const float x = r.bi() * spread; return clamp (ideal + (x < 0 ? (ideal - lo) : (hi - ideal)) * x, lo, hi); }
    float nearLog (float lo, float ideal, float hi) { return std::exp (around (std::log (lo), std::log (ideal), std::log (hi))); }
    int pick (std::initializer_list<int> v) { return *(v.begin() + (int) (r.uni() * ((float) v.size() - 0.001f))); }
    bool chance (float p) { return r.uni() < p; }
    void set (int index, float v) { s.params[(size_t) index] = paramDefs()[(size_t) index].sanitise (v); }
    void x (int e, int p, float v) { set (engineIdx (e, p), v); }
    void com (int e, int p, float v) { set (commonIdx (e, p), v); }
    void wire (int source, int dest, float amount)
    {
        for (int i = 0; i < kConnections; ++i) if (! s.mods[(size_t) i].used())
        { Connection k; k.source = (uint8_t) source; k.dest = (uint16_t) dest; s.mods[(size_t) i] = k; set (modIdx (Mod::amt1 + i), amount); return; }
    }
    float bright() const { return clamp (d.brightness + 0.35f * is (Character::Bright) + 0.15f * is (Character::Glass) - 0.4f * is (Character::Dark) - 0.1f * is (Character::Wooden), 0.02f, 1.0f); }
    float ring() const { return clamp (d.resonance + 0.4f * is (Character::Resonant) + 0.15f * is (Character::Metallic) - 0.25f * is (Character::Noisy) - 0.2f * is (Character::Wooden), 0.0f, 1.0f); }
    float length() const { return clamp (d.decay + 0.3f * is (Character::Cinematic) + 0.2f * is (Character::Resonant) - 0.15f * is (Character::Electronic), 0.0f, 1.0f); }
    float dirt() const { return clamp (0.15f + 0.4f * is (Character::Chaotic) + 0.25f * is (Character::Mechanical) + 0.15f * is (Character::Electronic) - 0.2f * is (Character::Organic), 0.0f, 1.0f); }

    void channel (int e, bool lead)
    {
        com (e, Com::on, 1); com (e, Com::volume, lead ? around (-7, -5, -3) : around (-14, -10, -7)); com (e, Com::attack, 0); com (e, Com::air, clamp (around (0, 0.25f + 0.4f * bright(), 0.9f), 0.0f, 1.0f));
        com (e, Com::pan, lead ? 0.0f : r.bi() * 0.35f);
        // Fragments sit above a bass and a kick; only a kick keeps the bottom.
        com (e, Com::loCut, d.kick && e == 0 ? 20.0f : nearLog (120, 260 + 500 * bright(), 1800));
        if (c & Character::Dark) com (e, Com::hiCut, nearLog (2500, 5500, 11000));
        const float space = clamp (0.12f + 0.4f * is (Character::Cinematic) + 0.12f * is (Character::Resonant), 0.0f, 0.6f);
        com (e, Com::sendRev, around (0, space, 0.75f)); if (chance (0.25f + 0.35f * d.complexity)) com (e, Com::sendDly, around (0.08f, 0.22f, 0.45f));
        if (chance (0.2f + 0.5f * d.complexity * (0.4f + dirt())))
        {
            const bool rough = dirt() > 0.4f; const int type = rough ? pick ({ 1, 3, 4, 5, 6, 7, 12 }) : pick ({ 1, 2, 7, 9, 10, 11 });
            com (e, Com::ins1Type, (float) type); com (e, Com::ins1A, around (0.15f, type == 7 ? 0.58f : 0.45f, 0.85f)); com (e, Com::ins1B, around (0.1f, 0.5f, 0.9f)); com (e, Com::ins1Mix, around (0.3f, rough ? 0.65f : 0.8f, 1));
        }
        wire (Src::Random1 + (e & 3), commonIdx (e, Com::pan), around (0.1f, 0.3f, 0.6f));
    }
    void impact (bool lead)
    {
        channel (0, lead); const float b = bright();
        if (d.kick)
        {
            com (0, Com::tune, around (-36, -30, -22)); x (0, Imp::sub, around (0.3f, 0.55f, 0.8f)); x (0, Imp::body, around (0.6f, 0.8f, 1)); x (0, Imp::bodyTime, nearLog (0.2f, 0.4f + 1.6f * length(), 3)); x (0, Imp::subTime, nearLog (0.3f, 0.6f + 2.2f * length(), 4)); x (0, Imp::pitchStart, around (12, 30, 50)); x (0, Imp::pitchTime, nearLog (0.03f, 0.07f, 0.16f));
        }
        else
        {
            com (0, Com::tune, around (-2, 9, 24)); x (0, Imp::sub, 0); x (0, Imp::body, around (0.15f, 0.4f, 0.7f)); x (0, Imp::bodyTime, nearLog (0.025f, 0.07f + 0.15f * length(), 0.4f)); x (0, Imp::pitchStart, around (4, 18, 40)); x (0, Imp::pitchTime, nearLog (0.004f, 0.012f, 0.04f));
        }
        x (0, Imp::wave, around (0, is (Character::Electronic) * 2, 3)); x (0, Imp::osc2, around (0, 0.3f * is (Character::Metallic), 0.6f)); x (0, Imp::osc2Ratio, around (1.3f, 2.4f, 5)); x (0, Imp::transient, around (0.4f, 0.8f, 1)); x (0, Imp::transTone, nearLog (900, 1800 + 5000 * b, 11000)); x (0, Imp::transTime, nearLog (0.004f, 0.014f, 0.05f));
        x (0, Imp::noise, around (0, 0.2f + 0.5f * is (Character::Noisy), 0.9f)); x (0, Imp::noiseTime, nearLog (0.01f, 0.05f + 0.2f * length(), 0.6f)); x (0, Imp::resonance, around (0, ring() * 0.7f, 0.9f)); x (0, Imp::damping, around (0.2f, 0.7f - 0.4f * length(), 0.95f)); x (0, Imp::drive, around (0, dirt(), 0.85f)); x (0, Imp::bright, around (0.4f, b, 1)); x (0, Imp::punch, around (0, 0.4f, 0.9f));
        wire (Src::VoiceRandom, engineIdx (0, Imp::transTone), around (0.1f, 0.25f, 0.45f));
    }
    void resonator (bool lead)
    {
        channel (1, lead); const float b = bright(); int m1, m2; float tonal;
        if (c & Character::Wooden) { m1 = pick ({ 9, 10, 11, 12, 9 }); m2 = pick ({ 9, 12, 16, 26 }); tonal = 0.5f; }
        else if (c & Character::Glass) { m1 = pick ({ 16, 17, 15 }); m2 = pick ({ 16, 17, 6 }); tonal = 0.1f; }
        else if (c & Character::Mechanical) { m1 = pick ({ 18, 19, 21, 22 }); m2 = pick ({ 3, 6, 20, 21 }); tonal = 0.15f; }
        else if (c & Character::Metallic) { m1 = pick ({ 1, 3, 6, 7, 8 }); m2 = pick ({ 3, 7, 19, 22 }); tonal = 0.08f; }
        else if (c & Character::Organic) { m1 = pick ({ 23, 25, 26, 27, 10 }); m2 = pick ({ 9, 16, 25, 26 }); tonal = 0.65f; }
        else { m1 = pick ({ 3, 7, 9, 16, 20, 22, 25, 26 }); m2 = pick ({ 7, 9, 16, 21, 26 }); tonal = 0.25f; }
        x (1, Res::model1, (float) m1); x (1, Res::model2, (float) m2); x (1, Res::level2, chance (0.35f + 0.5f * d.complexity) ? around (0.2f, 0.5f, 0.85f) : 0.0f); x (1, Res::tune2, std::round (around (-14, 3, 19)));
        // Metal and glass never get fully tonal: pitched ringing metal is a bell, and this bank has no bells.
        x (1, Res::tonal, clamp (around (0, tonal, tonal + 0.12f), 0.0f, 0.75f));
        const bool scrape = (c & (Character::Mechanical | Character::Organic)) != 0 && chance (0.22f); x (1, Res::exciter, (float) (scrape ? 4 : pick ({ 0, 2, 5, 5, 2 }))); x (1, Res::excTime, scrape ? around (0.2f, 0.4f, 0.7f) : around (0, 0.08f + 0.2f * (1 - b), 0.35f)); x (1, Res::excHard, around (0.35f, 0.45f + 0.55f * b, 1));
        if (scrape) { com (1, Com::oneShot, 0); com (1, Com::release, around (0.06f, 0.18f, 0.5f)); }
        x (1, Res::ring, nearLog (0.12f, 0.25f + 1.1f * length() * (0.4f + ring()), 2.2f)); x (1, Res::damping, around (0.1f, 0.6f - 0.4f * ring(), 0.9f)); x (1, Res::material, around (0.2f, 0.35f + 0.4f * is (Character::Metallic), 1)); x (1, Res::bright, around (0.3f, b, 1)); x (1, Res::density, around (0.3f, 0.4f + 0.5f * d.density, 1)); x (1, Res::strike, around (0.05f, 0.3f, 0.95f)); x (1, Res::stiffness, around (0, 0.2f * is (Character::Metallic), 0.6f)); x (1, Res::distrib, around (-0.5f, 0.1f, 0.7f)); x (1, Res::inharm, around (0.7f, 1 + 0.4f * is (Character::Chaotic), 1.9f)); x (1, Res::spread, around (0.3f, 0.7f, 1)); x (1, Res::resonance, around (0.1f, ring(), 0.9f));
        com (1, Com::tune, std::round (around (-9, 2 + 8 * (b - 0.5f), 14)));
        wire (Src::VoiceRandom, engineIdx (1, Res::strike), around (0.1f, 0.35f, 0.6f)); wire (Src::Velocity, engineIdx (1, Res::bright), around (0.05f, 0.2f, 0.35f));
    }
    void granular (bool lead)
    {
        channel (2, lead); const float b = bright(); com (2, Com::decay, nearLog (0.06f, 0.15f + 1.8f * length() * length(), 4));
        x (2, Grn::source, (float) ((c & Character::Noisy) ? pick ({ 1, 1, 4 }) : (c & (Character::Metallic | Character::Glass)) ? pick ({ 3, 4, 5, 2 }) : (c & Character::Electronic) ? pick ({ 2, 5, 4 }) : pick ({ 1, 4, 4, 5 }))); x (2, Grn::sourceMix, chance (d.complexity) ? around (0, 0.3f, 0.7f) : 0.0f);
        x (2, Grn::size, nearLog (0.004f, 0.01f + 0.02f * length(), 0.06f)); x (2, Grn::density, nearLog (7, 15 + 90 * d.density * d.density, 170)); x (2, Grn::position, around (0.2f, 0.3f + 0.5f * b, 0.95f)); x (2, Grn::posRnd, around (0.3f, 0.7f, 1)); x (2, Grn::pitch, around (2, 10 + 22 * b, 34)); x (2, Grn::pitchRnd, around (6, 15, 30)); // wide random pitch: texture, not tune
        x (2, Grn::spread, around (0.5f, 0.9f, 1)); x (2, Grn::shape, around (0, 0.15f, 0.5f)); x (2, Grn::cluster, around (0, 0.3f + 0.5f * is (Character::Chaotic), 0.9f)); x (2, Grn::scatter, around (0.2f, 0.6f, 1)); x (2, Grn::spray, around (0, 0.1f, 0.3f)); x (2, Grn::mod, around (0, 0.1f + 0.4f * is (Character::Electronic), 0.8f));
        x (2, Grn::distrib, chance (0.15f) ? 2.0f : 1.0f); x (2, Grn::sync, chance (0.6f) ? (float) pick ({ 4, 6, 6 }) : 0.0f); if (chance (0.15f + 0.2f * is (Character::Cinematic))) x (2, Grn::reverse, around (0.2f, 0.5f, 0.8f));
        wire (Src::Random1, engineIdx (2, Grn::position), around (0.1f, 0.3f, 0.5f));
    }
    void glitch (bool lead)
    {
        channel (3, lead); const float b = bright();
        // Sources that start with an event on the beat: bursts, crackle, impulses, pulses.
        const int a = (c & Character::Noisy) ? pick ({ 4, 7, 9 }) : (c & Character::Mechanical) ? pick ({ 5, 6, 8 }) : pick ({ 5, 6, 7, 8, 9 }); x (3, Gli::sourceA, (float) a); x (3, Gli::sourceB, (float) pick ({ 5, 6, 7, 8 })); x (3, Gli::mix, around (0.1f, 0.4f, 0.75f));
        x (3, Gli::tone, nearLog (700, 1200 + 7000 * b, 12000)); x (3, Gli::width, around (0.3f, 0.6f, 1)); x (3, Gli::rate, nearLog (50, 90 + 700 * d.density, 1600)); x (3, Gli::bodyTime, nearLog (0.012f, 0.04f + 0.35f * length() * length(), 0.7f)); x (3, Gli::transient, around (0.4f, 0.7f, 1));
        if (chance (0.25f + 0.5f * d.complexity)) { x (3, Gli::burst, (float) pick ({ 2, 3, 4, 4, 6, 8 })); x (3, Gli::burstRate, (float) pick ({ 8, 16, 16, 32 })); if (chance (0.2f)) x (3, Gli::burstAccel, around (-0.3f, 0.2f, 0.5f)); }
        if (chance (0.15f + 0.4f * dirt())) x (3, Gli::bits, around (4, 7, 11)); if (chance (0.4f * dirt())) x (3, Gli::srate, around (0.05f, 0.25f, 0.6f)); if (chance (0.3f + 0.3f * is (Character::Metallic))) { x (3, Gli::ring, around (0.3f, 0.6f, 1)); x (3, Gli::ringFreq, nearLog (700, 2600, 7000)); }
        if (chance (0.3f)) x (3, Gli::shift, around (-900, 250, 1300)); if (chance (0.3f * dirt())) x (3, Gli::fold, around (0.1f, 0.35f, 0.7f)); x (3, Gli::dist, around (0, 0.6f * dirt(), 0.8f)); if (chance (0.5f * is (Character::Chaotic) + 0.1f)) { x (3, Gli::glitch, around (0.2f, 0.45f, 0.8f)); x (3, Gli::glitchRate, (float) pick ({ 8, 16, 32 })); } if (chance (0.4f * is (Character::Chaotic))) x (3, Gli::stutter, around (0.2f, 0.5f, 0.9f));
        x (3, Gli::stereo, around (0.3f, 0.7f, 1)); wire (Src::Random1 + 2, engineIdx (3, Gli::tone), around (0.08f, 0.2f, 0.4f));
    }
    void synth (bool lead)
    {
        channel (4, lead); const float b = bright(), tail = 0.03f + 0.35f * length() * length();
        // Clusters of inharmonic ratios with short decays: struck, not sung.
        x (4, Syn::level1, around (0.3f, 0.6f, 0.9f)); x (4, Syn::ratio1, nearLog (1.7f, 2.5f + 6 * b, 14)); x (4, Syn::time1, nearLog (0.015f, tail, 0.6f)); x (4, Syn::input1, 2); x (4, Syn::pm1, around (0.4f, 0.7f, 1)); x (4, Syn::ratio2, nearLog (1.3f, 5.3f, 17)); x (4, Syn::time2, nearLog (0.01f, tail * 0.8f, 0.5f)); x (4, Syn::fb2, around (0.2f, 0.5f + 0.4f * is (Character::Noisy), 1));
        if (chance (0.3f + 0.5f * d.complexity)) { x (4, Syn::input2, 3); x (4, Syn::pm2, around (0.3f, 0.6f, 0.9f)); x (4, Syn::ratio3, nearLog (0.4f, 3.7f, 19)); x (4, Syn::time3, nearLog (0.01f, tail, 0.5f)); }
        if (chance (0.25f)) { x (4, Syn::level4, around (0.2f, 0.4f, 0.6f)); x (4, Syn::ratio4, nearLog (2, 7.1f, 21)); x (4, Syn::time4, nearLog (0.01f, tail * 0.6f, 0.3f)); }
        if (c & Character::Electronic) x (4, Syn::wave1, (float) pick ({ 0, 2, 3, 4 }));
        if (chance (0.25f)) x (4, Syn::rm1, around (0.3f, 0.6f, 1)); if (chance (0.2f)) { x (4, Syn::wave1, 4); x (4, Syn::table, around (0.1f, 0.6f, 1)); x (4, Syn::tableEnv, around (-0.8f, 0, 0.8f)); }
        x (4, Syn::pitchAmt, around (-18, 8, 40)); x (4, Syn::pitchTime, nearLog (0.006f, 0.02f, 0.12f)); x (4, Syn::noise, around (0, 0.35f + 0.5f * is (Character::Noisy), 1)); x (4, Syn::noiseTone, nearLog (900, 2200 + 8000 * b, 14000)); x (4, Syn::noiseTime, nearLog (0.012f, 0.04f + 0.15f * length(), 0.35f)); x (4, Syn::drive, around (0, 0.6f * dirt(), 0.7f)); if (chance (0.2f)) x (4, Syn::claps, (float) pick ({ 2, 3 })); if (chance (0.3f)) { x (4, Syn::unison, 3); x (4, Syn::detune, around (30, 80, 100)); }
        wire (Src::VoiceRandom, engineIdx (4, Syn::ratio2), around (0.05f, 0.15f, 0.3f));
    }
    void texture (bool lead)
    {
        // Rhythmic beds from drone and feedback only. The noise generators sound like wind, so they are never chosen here.
        channel (5, lead); com (5, Com::oneShot, 1); com (5, Com::attack, around (0, 0.004f, 0.02f)); com (5, Com::decay, nearLog (0.15f, 0.4f + 2.5f * length(), 6)); com (5, Com::sustain, 0); com (5, Com::release, around (0.1f, 0.3f, 1)); com (5, Com::tune, std::round (around (-24, -10, 12)));
        x (5, Tex::sourceA, (float) pick ({ 3, 6, 6, 0 })); x (5, Tex::sourceB, (float) pick ({ 3, 6, 0 })); x (5, Tex::mix, around (0.1f, 0.4f, 0.8f)); x (5, Tex::harmonicity, around (0, 0.05f, 0.2f)); x (5, Tex::specSpread, around (0.3f, 0.7f, 1)); x (5, Tex::density, around (0.4f, 0.5f + 0.5f * d.density, 1)); x (5, Tex::bright, around (0.2f, bright(), 0.95f)); x (5, Tex::resonance, around (0.1f, 0.2f + 0.3f * ring(), 0.6f)); x (5, Tex::motion, around (0.2f, 0.6f, 1)); x (5, Tex::motionRate, nearLog (1, 5, 16)); x (5, Tex::modDepth, around (0.1f, 0.4f, 0.8f)); x (5, Tex::length, nearLog (0.4f, 1 + 4 * length(), 9)); x (5, Tex::drift, around (0.2f, 0.6f, 1)); x (5, Tex::width, around (0.5f, 0.9f, 1));
    }
    void space()
    {
        auto f = [this] (int p, float v) { set (fxIdx (p), v); };
        f (Eff::revMode, (float) ((c & Character::Cinematic) ? pick ({ 2, 2, 1, 6 }) : (c & (Character::Metallic | Character::Glass)) ? pick ({ 3, 3, 1, 4 }) : pick ({ 0, 1, 3 }))); f (Eff::revSize, around (0.2f, 0.3f + 0.5f * length(), 1)); f (Eff::revDecay, nearLog (0.4f, 0.8f + 4 * length() * length(), 8)); f (Eff::revDamp, around (0.1f, 0.7f - 0.5f * bright(), 0.9f));
        const int mode = pick ({ 0, 1, 1, 2, 3, 5, 6 }); f (Eff::dlyMode, (float) mode); f (Eff::dlySync, (float) (mode == 5 ? 1 : pick ({ 3, 6, 6, 9 }))); f (Eff::dlyFb, around (0.15f, 0.38f, 0.65f)); f (Eff::dlyTone, nearLog (2000, 3000 + 6000 * bright(), 14000)); // straight divisions only
    }
};
}
static State merge (const State& cur, const State& made, float amount, const ParamLocks& locks)
{
    if (amount <= 0) return cur;
    State r = cur; r.contents = State::All; const auto& maps = paramMaps(); const auto& defs = paramDefs(); amount = clamp (amount, 0.0f, 1.0f);
    for (int i = 0; i < kNumParams; ++i)
    {
        const auto u = (size_t) i; const int g = defs[u].group; if (scopeOf (i) != Scope::Sound || (i < (int) locks.size() && locks[u])) continue;
        if (g >= 0 && g < 6 && cur.params[(size_t) commonIdx (g, Com::lock)] > 0.5f) continue;
        // A channel that was silent has nothing to blend with.
        const bool fresh = g >= 0 && g < 6 && cur.params[(size_t) commonIdx (g, Com::on)] < 0.5f;
        if (defs[u].discrete()) { if (amount >= 0.5f || fresh) r.params[u] = made.params[u]; }
        else r.params[u] = fresh ? made.params[u] : maps[u].value (lerp (maps[u].norm (cur.params[u]), maps[u].norm (made.params[u]), amount));
    }
    if (amount >= 0.5f) r.mods = made.mods;
    bool any = false; for (int e = 0; e < kNumEngines; ++e) any |= r.params[(size_t) commonIdx (e, Com::on)] > 0.5f; if (! any) return cur;
    return r;
}
State designSound (const State& cur, const DesignSettings& in, const ParamLocks& locks)
{
    Rng r; r.seed (hashOf (in.seed, 4000)); uint32_t c = in.characters; while (c == 0) c = (1u << (int) (r.uni() * 11.99f)) | (1u << (int) (r.uni() * 11.99f));
    // Which engines suit which character. Order: impact, resonator, granular, glitch, synth, texture.
    static constexpr float fit[kCharacters][6] { { .3f, 1, .6f, .1f, .1f, .1f }, { .1f, 1, .5f, .3f, .6f, .2f }, { .3f, 1, .4f, .1f, .1f, 0 }, { .1f, .9f, .9f, .1f, .5f, .1f }, { .2f, .8f, .3f, 1, .3f, .3f }, { .4f, .1f, .4f, .8f, 1, .2f }, { .8f, .7f, .5f, .2f, .3f, .7f }, { .2f, .3f, .8f, 1, .7f, .4f }, { .5f, .6f, .3f, .4f, .4f, .6f }, { .3f, .5f, .9f, .6f, .7f, .1f }, { .2f, 1, .3f, .1f, .3f, .6f }, { .3f, .2f, 1, 1, .6f, 0 } };
    std::array<float, 6> w {}; for (int k = 0; k < kCharacters; ++k) if (c >> k & 1) for (size_t e = 0; e < 6; ++e) w[e] += fit[k][e];
    uint32_t mask = in.engines & 63; int lead = -1;
    if (in.kick) mask |= 1;
    if (in.engines == 0)
    {
        const int want = 1 + (int) std::lround (r.uni() * 0.6f + in.complexity * 2.0f);
        for (int n = 0; n < want; ++n) { float best = -1; int at = 0; for (int e = 0; e < 6; ++e) if (! (mask >> e & 1)) { const float v = w[(size_t) e] * (0.5f + r.uni()); if (v > best) { best = v; at = e; } } mask |= 1u << at; if (lead < 0) lead = at; }
    }
    if (in.kick) lead = 0;
    if (lead < 0) for (int e = 0; e < 6; ++e) if ((mask >> e & 1) && (lead < 0 || w[(size_t) e] > w[(size_t) lead])) lead = e;
    Builder b (in, c); for (int e = 0; e < 6; ++e) b.com (e, Com::on, 0);
    if (mask & 1) b.impact (lead == 0);
    if (mask & 2) b.resonator (lead == 1);
    if (mask & 4) b.granular (lead == 2);
    if (mask & 8) b.glitch (lead == 3);
    if (mask & 16) b.synth (lead == 4);
    if (mask & 32) b.texture (lead == 5);
    b.space();
    return merge (cur, b.s, in.amount, locks);
}
State varySound (const State& cur, float amount, uint64_t seed, const ParamLocks& locks)
{
    State made = cur; Rng r; r.seed (hashOf (seed, 4100)); const auto& maps = paramMaps(); const auto& defs = paramDefs();
    for (int i = 0; i < kNumParams; ++i)
    {
        const auto u = (size_t) i; const int g = defs[u].group; const float move = r.bi(); if (scopeOf (i) != Scope::Sound || defs[u].discrete() || g >= 13) continue;
        float scale = 0.3f;
        if (g >= 0 && g < 6)
        {
            const int c = i - engineBase (g); if (cur.params[(size_t) commonIdx (g, Com::on)] < 0.5f) continue;
            if (c == Com::fine || c == Com::attack || c == Com::volume) continue; // loudness, tuning and timing stay put
            if (c == Com::tune || c == Com::loCut || c == Com::hiCut) scale = 0.05f;
            if (g == 1 && i == engineIdx (1, Res::tonal)) scale = 0.06f;
        }
        else if (g == 12) scale = 0.12f; else if (g < 0) continue;
        if (r.uni() < 0.55f) made.params[u] = maps[u].value (maps[u].norm (cur.params[u]) + move * scale);
    }
    return merge (cur, made, amount, locks);
}
State randomRhythm (const State& cur, float amount, float complexity, uint64_t seed)
{
    State r = cur; r.contents = State::All; Rng q; q.seed (hashOf (seed, 4200)); auto g = [&] (int p) -> float& { return r.params[(size_t) p]; };
    auto toward = [&] (int p, float v) { g (p) = lerp (g (p), clamp (v, 0.0f, 1.0f), amount); };
    toward (Glo::genDensity, 0.3f + 0.6f * q.uni()); toward (Glo::genComplex, complexity * (0.5f + q.uni())); toward (Glo::genRandom, 0.1f + 0.6f * q.uni()); toward (Glo::genStable, 1 - 0.7f * q.uni() * (0.4f + complexity)); toward (Glo::genVary, q.uni()); toward (Glo::genSync, q.uni()); toward (Glo::genRepeat, 0.3f + 0.6f * q.uni());
    GenSettings s; s.complexity = g (Glo::genComplex); s.density = g (Glo::genDensity); s.groove = g (Glo::genGroove); s.randomness = g (Glo::genRandom); s.stability = g (Glo::genStable); s.variation = g (Glo::genVary); s.syncopation = g (Glo::genSync); s.repetition = g (Glo::genRepeat); s.humanize = g (Glo::genHuman); s.polymeter = g (Glo::genPoly); s.triplets = g (Glo::genTrip); s.meter = meterFromIndex ((int) g (Glo::meter));
    PatternBank b; r.applyPatterns (b);
    for (int t = 0; t < kNumEngines; ++t) if (g (trackIdx (t, Trk::lock)) < 0.5f) generatePattern (b, t, (int) g (trackIdx (t, Trk::pattern)) - 1, hashOf (seed, 4300), s);
    r.patterns.clear(); for (int t = 0; t < 6; ++t) for (int p = 0; p < kPatterns; ++p) if (! b.isDefault (t, p)) { State::Pat k { t, p, b.header (t, p), {} }; for (int i = 0; i < kSteps; ++i) k.steps[(size_t) i] = b.step (t, p, i); r.patterns.push_back (k); }
    return r;
}
State randomEverything (const State& cur, DesignSettings d, const ParamLocks& locks) { return randomRhythm (designSound (cur, d, locks), d.amount, d.complexity, d.seed); }
}
