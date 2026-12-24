#include "Voice.h"
namespace fx
{
void Voice::prepare (double r) { sr = r; active = false; for (int e = 0; e < kNumEngines; ++e) { auto& s = slot[(size_t) e]; if (! s.dsp) s.dsp = createEngineVoice (e); s.dsp->prepare (r); s.amp.prepare (r); s.on = false; s.al.set (6500, 0.7f, r); s.ar.set (6500, 0.7f, r); }
    airFast = t60Coeff (0.4, r); airHold = t60Coeff (0.28, r); airSmooth = 1.0f - (float) std::exp (-1.0 / (0.0012 * r)); airSlow = 1.0f - (float) std::exp (-1.0 / (0.08 * r)); }

const float* Voice::view (int e, const float* P)
{
    const float* base = P + engineBase (e); if (info.mods == nullptr || ! (info.mods->voiceMask >> e & 1)) return base;
    auto& o = overlay[(size_t) e]; const int n = Com::count + kEngineCounts[(size_t) e]; std::copy (base, base + n, o.begin()); const auto& maps = paramMaps();
    for (int i = 0; i < info.mods->numVoice; ++i) { const auto& m = info.mods->voice[(size_t) i]; if (m.engine != e) continue; float& v = o[(size_t) (m.dest - engineBase (e))]; const auto& k = maps[(size_t) m.dest]; v = k.value (k.norm (v) + modValue (m, src.data())); }
    return o.data();
}
double Voice::hzFor (const float* P, const float* c) const
{
    return noteToHz (60.0 + (current - 60.0) * c[Com::keyTrack] + c[Com::tune] + (c[Com::fine] + info.detune) * 0.01 + varTune + perf->bend * P[Glo::bendRange]);
}
void Voice::gains (int e, const float* P, const float* c, bool snap)
{
    auto& s = slot[(size_t) e];
    bool solo = false; for (int k = 0; k < kNumEngines; ++k) solo |= P[commonIdx (k, Com::solo)] > 0.5f;
    const bool audible = c[Com::on] > 0.5f && c[Com::mute] < 0.5f && (! solo || c[Com::solo] > 0.5f);
    const float g = audible ? dbToGain (c[Com::volume]) * s.velGain * varGain * info.gain : 0.0f, a = 0.7853982f * (1 + clamp (c[Com::pan] + info.pan, -1.0f, 1.0f));
    const float l = g * 1.41421f * std::cos (a), r = g * 1.41421f * std::sin (a);
    if (snap) { s.gl = l; s.gr = r; s.dl = s.dr = 0; } else { s.dl = (l - s.gl) / kControlInterval; s.dr = (r - s.gr) / kControlInterval; }
    if (snap) { s.air = c[Com::air]; s.dAir = 0; } else s.dAir = (c[Com::air] - s.air) / kControlInterval;
    s.filter = (int) c[Com::filter];
    if (s.filter > 0)
    {
        const float press = std::max (perf->pressure, perf->poly[(size_t) clamp (note, 0, 127)]);
        const double hz = c[Com::cutoff] * std::exp2 (5.0 * (c[Com::filterVel] * (info.velocity - 0.5f) + c[Com::filterMod] * perf->wheel + c[Com::filterAT] * press));
        s.fl.set (hz, c[Com::reso], sr); s.fr.set (hz, c[Com::reso], sr);
    }
}
void Voice::start (const VoiceStart& v, const float* P, uint64_t a, const Performance& pf)
{
    info = v; perf = &pf; age = a; note = v.note; target = v.pitch; current = v.glideFrom; gate = v.gate; active = false; held = true; sustained = fading = false; fromKeys = v.gate < 0; level = 0;
    Rng r; r.seed (hashOf (v.seed, 1)); const float var = P[Glo::variation]; varTune = r.bi() * var * 0.35f; varGain = dbToGain (r.bi() * var * 2.5f);
    const float press0 = std::max (pf.pressure, pf.poly[(size_t) clamp (v.note, 0, 127)]);
    if (v.sources != nullptr) std::copy (v.sources, v.sources + Src::count, src.begin());
    vmods.start (P, v.velocity, v.note, v.seed, sr / kControlInterval); vmods.tick (P, press0, src.data());
    for (int e = 0; e < kNumEngines; ++e)
    {
        auto& s = slot[(size_t) e]; const float* c = view (e, P);
        s.on = (v.engineMask >> e & 1) && c[Com::on] > 0.5f && (! fromKeys || (v.note >= (int) c[Com::keyLow] && v.note <= (int) c[Com::keyHigh]));
        if (! s.on) continue;
        active = true; s.quiet = 0; s.tickPeak = 1; s.velGain = lerp (1.0f, v.velocity * v.velocity, c[Com::velSens]);
        s.fl.reset(); s.fr.reset(); s.al.reset(); s.ar.reset(); s.fast = s.slow = s.hold = s.hiss = 0; s.noise.seed (hashOf (v.seed, 70 + e)); s.amp.set (c[Com::attack], c[Com::decay] * v.decay, c[Com::sustain], c[Com::release]); s.amp.oneShot = c[Com::oneShot] > 0.5f; s.amp.start(); gains (e, P, c, true);
        s.dsp->start ({ v.velocity, hashOf (v.seed, 50 + e), v.bpm, v.decay * (1.0f + 0.25f * var * r.bi()) }, c + Com::count, hzFor (P, c));
    }
}
void Voice::control (const float* P, const Performance& pf)
{
    if (info.sources != nullptr) for (int i = 0; i < Src::count; ++i) if (! isVoiceSource (i)) src[(size_t) i] = info.sources[i];
    vmods.tick (P, std::max (pf.pressure, pf.poly[(size_t) clamp (note, 0, 127)]), src.data());
    level = 0; const float glide = P[Glo::glide]; current = glide < 0.001f ? target : current + (target - current) * (1.0f - std::exp (-4.0f * kControlInterval / (float) (glide * sr)));
    for (int e = 0; e < kNumEngines; ++e)
    {
        auto& s = slot[(size_t) e]; if (! s.on) continue; const float* c = view (e, P);
        s.amp.set (c[Com::attack], c[Com::decay] * info.decay, c[Com::sustain], c[Com::release]); gains (e, P, c, false); s.dsp->control (c + Com::count, hzFor (P, c));
        s.quiet = s.tickPeak < 2.0e-5f ? s.quiet + kControlInterval : 0; level = std::max (level, s.tickPeak); s.tickPeak = 0; // judged on the control grid only
        if (s.quiet > (int) (0.4 * sr) && s.dsp->diesNaturally (c + Com::count)) s.on = false;
    }
    if (gate >= 0 && (gate -= kControlInterval) < 0) release (P);
    active = std::any_of (slot.begin(), slot.end(), [] (const Slot& s) { return s.on; });
}
void Voice::release (const float* P)
{
    held = sustained = false; vmods.release();
    for (int e = 0; e < kNumEngines; ++e) { auto& s = slot[(size_t) e]; if (s.on && P[commonIdx (e, Com::oneShot)] < 0.5f) { s.amp.release(); s.dsp->release(); } }
}
void Voice::render (float* const* bus, int n, int offset, std::array<float, 6>& peaks)
{
    for (int e = 0; e < kNumEngines; ++e)
    {
        auto& s = slot[(size_t) e]; if (! s.on) continue;
        s.dsp->render (tl, tr, n); float pk = 0; float* L = bus[2 * e] + offset; float* R = bus[2 * e + 1] + offset;
        for (int i = 0; i < n; ++i)
        {
            float l = tl[i], r = tr[i];
            if (s.filter > 0) { s.fl.tick (l); s.fr.tick (r); if (s.filter == 1) { l = s.fl.lp; r = s.fr.lp; } else if (s.filter == 2) { l = s.fl.bp * s.fl.k; r = s.fr.bp * s.fr.k; } else { l = s.fl.hp; r = s.fr.hp; } }
            if (s.air > 1.0e-4f || s.dAir > 0) // Air: the signal's own top end, driven, plus hiss that follows its attacks
            {
                const float m = 0.5f * (std::fabs (l) + std::fabs (r)); s.fast = std::max (m, s.fast * airFast); s.slow += airSlow * (s.fast - s.slow);
                // Triggered by attacks, then a smooth decay of its own. Following the level directly would copy every
                // cycle of a bass note into the hiss (a bit-crush-like rattle) and leave steady wind under long sounds.
                s.hold = std::max (s.fast - 1.25f * s.slow, s.hold * airHold); s.hiss += airSmooth * (s.hold - s.hiss);
                const float hiss = s.hiss * 1.1f, g = s.air * 1.6f;
                const float hl = s.al.high (l * 1.5f + s.noise.bi() * hiss), hr = s.ar.high (r * 1.5f + s.noise.bi() * hiss);
                l += g * hl / (1.0f + std::fabs (hl)); r += g * hr / (1.0f + std::fabs (hr));
            }
            s.air += s.dAir;
            const float a = s.amp.tick(); l *= a * s.gl; r *= a * s.gr; s.gl += s.dl; s.gr += s.dr; pk = std::max (pk, std::fabs (l) + std::fabs (r)); L[i] += l; R[i] += r;
        }
        if (! (pk < 1.0e6f)) { s.on = false; for (int i = 0; i < n; ++i) L[i] = R[i] = 0; continue; } // a non-finite voice can never reach the output
        s.tickPeak = std::max (s.tickPeak, pk); peaks[(size_t) e] = std::max (peaks[(size_t) e], 0.5f * pk);
        if (! s.amp.active()) s.on = false;
    }
}
}
