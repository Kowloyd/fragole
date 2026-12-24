#include "Instrument.h"
namespace fx
{
Instrument::Instrument() { for (auto& v : scenes) { std::vector<std::atomic<float>> f ((size_t) kNumParams); v.swap (f); } morphed.assign ((size_t) kNumParams, 0.0f); (void) paramMaps(); resetParams(); smooth.resize ((size_t) kNumParams); for (size_t i = 0; i < smooth.size(); ++i) smooth[i] = ! paramDefs()[i].discrete(); for (int i = 0; i < kNumParams; ++i) scopes.push_back (scopeOf (i)); }
void Instrument::resetParams() { for (int i = 0; i < kNumParams; ++i) setParam (i, paramDefs()[(size_t) i].def); }

void Instrument::prepare (double r, int maxBlock)
{
    sr = r; maxN = std::max (1, maxBlock); busData.assign ((size_t) maxN * 14, 0.0f); for (int i = 0; i < 14; ++i) bus[(size_t) i] = busData.data() + i * maxN;
    for (auto& v : voices) v.prepare (r);
    for (auto& e : inserts) for (auto& i : e) i.prepare (r);
    for (auto& f : feedback) f.prepare (r);
    masterBus.prepare (r); reverb.prepare (r); delay.prepare (r); limiter.prepare (r); kSmooth = 1.0f - (float) std::exp (-kControlInterval / (0.012 * r)); reset();
}
void Instrument::reset()
{
    for (auto& v : voices) v.kill();
    limiter.reset(); for (auto& c : cuts) c.reset();
    for (auto& f : feedback) f.reset();
    for (auto& r : routeRing) r.fill (0);
    routePos = 0; masterBus.reset();
    reverb.reset(); delay.reset(); fxAwake = false; fxQuiet = 0; sendSnap = true;
    for (auto& e : inserts) for (auto& i : e) i.reset();
    lfos.reset(); sources.fill (0); follow = 0; freeBeat = 0; lastEdits = discreteScene = -1; lastBar = -1; mods.numGlobal = mods.numVoice = 0; mods.voiceMask = 0;
    perf = {}; grid = 0; age = noteCount = 0; running = sustain = false; stackSize = 0; pending.n = pendingAt = 0; ppq0 = 0; ppqSamples = 0; snap = true; lastPitch = 60; meters.beat = -1.0;
}
Voice& Instrument::allocate (int note)
{
    int sounding = 0; for (auto& v : voices) sounding += v.active && ! v.fading;
    if (sounding >= (int) cur[Glo::polyphony])
    {
        // Released voices go first, then the chosen priority decides.
        Voice* best = nullptr; double bestScore = 1.0e30; int low = 999; const int mode = (int) cur[Glo::priority];
        if (mode == 2) for (auto& v : voices) if (v.active && ! v.fading) low = std::min (low, v.note);
        for (auto& v : voices)
        {
            if (! v.active || v.fading) continue;
            double s = mode == 1 ? (double) v.level * 1.0e6 : (double) v.age; if (v.held && mode != 1) s += 1.0e12;
            if (mode == 2 && v.note == low && note >= low) s += 1.0e15;
            if (s < bestScore) { bestScore = s; best = &v; }
        }
        if (best != nullptr) best->fade();
    }
    Voice* oldest = nullptr;
    for (auto& v : voices) { if (! v.active) return v; if (v.fading && (oldest == nullptr || v.age < oldest->age)) oldest = &v; }
    return oldest != nullptr ? *oldest : voices[0];
}
void Instrument::trigger (VoiceStart s, bool keys)
{
    s.bpm = bpm; s.mods = &mods; s.sources = sources.data(); const int mode = (int) cur[Glo::voiceMode]; const float from = lastPitch;
    if (keys) { s.glideFrom = cur[Glo::glide] > 0.001f ? from : s.pitch; lastPitch = s.pitch; } else s.glideFrom = s.pitch;
    if (keys && mode == 1) for (auto& v : voices) if (v.active && v.fromKeys && ! v.fading) v.fade();
    const int n = keys && mode == 2 ? (int) cur[Glo::uniVoices] : 1;
    for (int k = 0; k < n; ++k)
    {
        VoiceStart u = s; if (n > 1) { const float x = 2.0f * (float) k / (float) (n - 1) - 1; u.detune = x * cur[Glo::uniDetune]; u.pan = clamp (s.pan + 0.7f * x, -1.0f, 1.0f); u.gain = 1.0f / std::sqrt ((float) n); u.seed = hashOf (s.seed, k); }
        allocate (s.note).start (u, cur.data(), ++age, perf);
    }
}
void Instrument::handle (const MidiEvent& e)
{
    switch (e.type)
    {
        case MidiEvent::NoteOn:
        {
            stackSize = (int) (std::remove (stack.begin(), stack.begin() + stackSize, (uint8_t) e.note) - stack.begin()); stack[(size_t) std::min (stackSize++, 127)] = (uint8_t) e.note; stackSize = std::min (stackSize, 128);
            VoiceStart s; s.note = e.note; s.pitch = (float) e.note; s.velocity = clamp (e.value, 0.0f, 1.0f); s.seed = hashOf ((uint64_t) cur[Glo::seed], 7, ++noteCount);
            if (const int t = recordTrack; t >= 0 && t < kNumEngines)
            {
                s.engineMask = 1 << t; // hear only what is being recorded
                if (running)
                {
                    const auto q = seq.nearest (t, (ppq0 + (double) ppqSamples * bps) * speed, barBeats, cur.data()); Step st = bank.step (t, q.pattern, q.step); if (! st.on()) st = Step {};
                    st.flags = (uint8_t) ((st.flags | Step::On) & ~Step::Ghost); st.velocity = (uint8_t) clamp ((int) std::lround (s.velocity * 127), 1, 127); bank.setStep (t, q.pattern, q.step, st); playedUntil = q.beat + 1.0e-4; ++recorded;
                }
            }
            trigger (s, true); break;
        }
        case MidiEvent::NoteOff:
            stackSize = (int) (std::remove (stack.begin(), stack.begin() + stackSize, (uint8_t) e.note) - stack.begin());
            for (auto& v : voices) if (v.active && v.fromKeys && v.held && v.note == e.note)
            {
                if ((int) cur[Glo::voiceMode] == 1 && stackSize > 0) { const int n = stack[(size_t) stackSize - 1]; v.retarget (n, (float) n); lastPitch = (float) n; } // fall back to the key still held
                else if (sustain) { v.sustained = true; }
                else v.release (cur.data());
            }
            break;
        case MidiEvent::Sustain: sustain = e.value >= 0.5f; if (! sustain) for (auto& v : voices) if (v.active && v.sustained) v.release (cur.data()); break;
        case MidiEvent::Bend: perf.bend = e.value; break;
        case MidiEvent::Wheel: perf.wheel = e.value; break;
        case MidiEvent::Pressure: perf.pressure = e.value; break;
        case MidiEvent::PolyPressure: perf.poly[(size_t) clamp (e.note, 0, 127)] = e.value; break;
        case MidiEvent::AllOff: stackSize = 0; sustain = false; for (auto& v : voices) if (v.active) v.fade(); break;
    }
}
void Instrument::updateTransport (const HostTransport& h)
{
    const bool host = target[Glo::hostSync].load (std::memory_order_relaxed) > 0.5f && h.valid;
    const bool local = target[Glo::seqRun].load (std::memory_order_relaxed) > 0.5f, run = local || (host && h.playing);
    const double tempo = host && h.bpm > 1 ? h.bpm : (double) target[Glo::tempo].load (std::memory_order_relaxed), at = ppq0 + (double) ppqSamples * bps;
    // Hosts report loop points as 3e-15 or -1e-10; without snapping, the downbeat would be skipped.
    const auto snapped = [] (double b) { const double q = std::round (b * 192.0) / 192.0; return std::fabs (q - b) < 1.0e-5 ? q : b; };
    // Time signature: the host's while following it, otherwise our own. Positions count from a bar line,
    // so a signature change in the middle of a song keeps every pattern on the host's bars.
    const Meter m = host && h.meter.num > 0 && h.meter.den > 0 ? h.meter : meterFromIndex ((int) target[Glo::meter].load (std::memory_order_relaxed)); const double newBar = m.beats(); bool moved = false;
    if (newBar != barBeats) { barBeats = newBar; moved = true; } meters.num = m.num; meters.den = m.den;
    if (host && h.playing) { double o = std::fmod (snapped (h.barStart), barBeats); if (o < 0) o += barBeats; if (barBeats - o < 1.0e-6) o = 0; if (std::fabs (o - origin) > 1.0e-6) { origin = o; moved = true; } } else origin = 0;
    const double hostPos = snapped (h.ppq) - origin;
    if (run != running) { running = run; ppq0 = host && h.playing ? hostPos : 0; ppqSamples = 0; grid = 0; speedBar = -1; playedUntil = -1; pending.n = pendingAt = 0; if (! run) meters.beat = -1.0; }
    else if ((restart.exchange (false) || moved) && run && ! (host && h.playing)) { ppq0 = 0; ppqSamples = 0; grid = 0; speedBar = -1; playedUntil = -1; pending.n = pendingAt = 0; }
    else if (run && host && h.playing && (moved || std::fabs (at - hostPos) > 0.003)) { ppq0 = hostPos; ppqSamples = 0; grid = 0; speedBar = -1; playedUntil = -1; pending.n = pendingAt = 0; } // loop or locate
    else if (tempo != bpm) { ppq0 = at; ppqSamples = 0; }
    bpm = tempo; bps = tempo / (60.0 * sr);
}
void Instrument::storeScene (int s, const std::vector<float>& v)
{
    auto& dst = scenes[(size_t) s]; for (int i = 0; i < kNumParams; ++i) dst[(size_t) i].store (v[(size_t) i], std::memory_order_relaxed);
    sceneUsed[(size_t) s] = true; ++sceneEdits;
}
std::vector<float> Instrument::scene (int s) const { std::vector<float> v; if (sceneFilled (s)) for (auto& a : scenes[(size_t) s]) v.push_back (a.load (std::memory_order_relaxed)); return v; }
// Blends the filled scenes. Continuous values move in knob space; an engine that is off in a scene
// fades by volume; switches and choices follow the nearest scene, on a bar line while playing.
void Instrument::morph (float x, float y)
{
    std::array<float, 4> w { (1 - x) * (1 - y), x * (1 - y), x * y, (1 - x) * y }; float sum = 0; for (int s = 0; s < 4; ++s) { if (! sceneUsed[(size_t) s]) w[(size_t) s] = 0; sum += w[(size_t) s]; }
    if (sum < 1.0e-4f) { sum = 0; for (int s = 0; s < 4; ++s) if (sceneUsed[(size_t) s]) { w[(size_t) s] = 1; sum += 1; } if (sum == 0) { discreteScene = -1; return; } }
    for (float& v : w) v /= sum;
    const int near = (int) (std::max_element (w.begin(), w.end()) - w.begin()); const auto bar = running ? (int64_t) std::floor ((ppq0 + (double) ppqSamples * bps) / barBeats + 1.0e-6) : 0; const int edits = sceneEdits;
    if (discreteScene < 0 || ! running || bar != lastBar || ! sceneUsed[(size_t) discreteScene]) { if (discreteScene != near) lastEdits = -1; discreteScene = near; }
    lastBar = bar; if (w == lastWeights && edits == lastEdits) return; // nothing moved: keep the blended values
    lastWeights = w; lastEdits = edits; const auto& maps = paramMaps(); const auto& defs = paramDefs();
    auto at = [this] (int s, int i) { return scenes[(size_t) s][(size_t) i].load (std::memory_order_relaxed); };
    for (int i = 0; i < kNumParams; ++i)
    {
        const auto u = (size_t) i; if (! smooth[u]) { morphed[u] = at (discreteScene, i); continue; }
        const int g = defs[u].group; const bool vol = g >= 0 && g < 6 && i == commonIdx (g, Com::volume); float n = 0;
        for (int s = 0; s < 4; ++s) if (w[(size_t) s] > 0) n += w[(size_t) s] * (vol && at (s, commonIdx (g, Com::on)) < 0.5f ? 0.0f : maps[u].norm (at (s, i)));
        morphed[u] = maps[u].value (n);
    }
    for (int e = 0; e < kNumEngines; ++e) { bool any = false; for (int s = 0; s < 4; ++s) any |= w[(size_t) s] > 0.02f && at (s, commonIdx (e, Com::on)) > 0.5f; morphed[(size_t) commonIdx (e, Com::on)] = any; }
}
void Instrument::tick()
{
    const double now = running ? ppq0 + (double) ppqSamples * bps : freeBeat; freeBeat += kControlInterval * bps;
    float mx = target[(size_t) morphIdx (Mor::x)].load (std::memory_order_relaxed), my = target[(size_t) morphIdx (Mor::y)].load (std::memory_order_relaxed); const float depth = target[(size_t) morphIdx (Mor::amount)].load (std::memory_order_relaxed), wander = target[(size_t) morphIdx (Mor::wander)].load (std::memory_order_relaxed);
    if (depth > 0)
    {
        if (wander > 0) { static constexpr double beats[] { 32, 16, 8, 4, 2, 1.5, 1, 2.0 / 3, .75, .5, 1.0 / 3, .25, 1.0 / 6, .125 }; const double p = now / beats[(int) target[(size_t) morphIdx (Mor::wanderRate)].load (std::memory_order_relaxed)], f = p - std::floor (p); const float u = (float) (f * f * (3 - 2 * f)); auto r = [&] (int k) { const auto c = (int64_t) std::floor (p); return lerp (hash01 (hashOf (4040, k, c)), hash01 (hashOf (4040, k, c + 1)), u); }; mx = lerp (mx, r (1), wander); my = lerp (my, r (2), wander); }
        for (int i = 0; i < mods.numGlobal; ++i) { const auto& m = mods.global[(size_t) i]; if (m.dest == morphIdx (Mor::x)) mx += modValue (m, sources.data()); else if (m.dest == morphIdx (Mor::y)) my += modValue (m, sources.data()); }
        mx = clamp (mx, 0.0f, 1.0f); my = clamp (my, 0.0f, 1.0f); morph (mx, my);
    }
    meters.morphX = mx; meters.morphY = my; const bool morphing = depth > 0 && discreteScene >= 0, moveRhythm = target[(size_t) morphIdx (Mor::rhythm)].load (std::memory_order_relaxed) > 0.5f;
    for (size_t i = 0; i < base.size(); ++i)
    {
        float t = target[i].load (std::memory_order_relaxed);
        if (morphing && (scopes[i] == Scope::Sound || (moveRhythm && scopes[i] == Scope::Rhythm && i != Glo::tempo && i != Glo::seed))) t = smooth[i] ? t + depth * (morphed[i] - t) : (depth >= 0.5f ? morphed[i] : t);
        base[i] = snap || ! smooth[i] || std::fabs (t - base[i]) < 1.0e-6f ? t : base[i] + kSmooth * (t - base[i]);
    }
    cur = base; mods.build (conns, cur.data());
    lfos.tick (cur.data(), running, now, kControlInterval * bps, kControlInterval / sr, (uint64_t) cur[Glo::seed] + 1, follow, perf.wheel, perf.pressure, sources.data());
    const auto& maps = paramMaps();
    for (int i = 0; i < mods.numGlobal; ++i) { const auto& m = mods.global[(size_t) i]; if (m.dest >= morphIdx (0)) continue; float& v = cur[(size_t) m.dest]; const auto& k = maps[(size_t) m.dest]; v = k.value (k.norm (v) + modValue (m, sources.data())); }
    snap = false; cur[Glo::tempo] = (float) bpm;
    const Voice* newest = nullptr; for (auto& v : voices) if (v.active) { v.control (cur.data(), perf); if (newest == nullptr || v.age > newest->age) newest = &v; }
    for (int i = 0; i < Src::count; ++i) if (isVoiceSource (i)) sources[(size_t) i] = newest != nullptr ? newest->sources()[i] : i == Src::Aftertouch ? perf.pressure : 0.0f; // channel-level targets follow the newest note
    for (int i = 0; i < Src::count; ++i) meters.source[(size_t) i].store (sources[(size_t) i], std::memory_order_relaxed);
    for (int e = 0; e < kNumEngines; ++e) for (int k = 0; k < 2; ++k) { const float* q = cur.data() + commonIdx (e, k ? Com::ins2Type : Com::ins1Type); inserts[(size_t) e][(size_t) k].set ((int) q[0], q[1], q[2], q[3], bps); }
    for (int e = 0; e < kNumEngines; ++e)
    {
        auto& c = cuts[(size_t) e]; const float lo = cur[(size_t) commonIdx (e, Com::loCut)], hi = cur[(size_t) commonIdx (e, Com::hiCut)];
        c.on |= lo > 20.5f || hi < 19900.0f;            // fully open costs nothing; once used it stays in, so opening it never clicks
        if (! c.on) continue;
        for (int ch = 0; ch < 2; ++ch) for (int k = 0; k < 2; ++k) { const float q = k == 0 ? 0.5412f : 1.3066f; c.hp[ch][k].set (lo, q, sr); c.lp[ch][k].set (hi, q, sr); }
    }
    {
        const float* f = cur.data() + fxIdx (0); static constexpr float beats[] { 0, 2, 1.5f, 1, 2.0f / 3, .75f, .5f, 1.0f / 3, .375f, .25f, 1.0f / 6, .125f };
        reverb.set ({ (int) f[Eff::revMode], f[Eff::revSize], f[Eff::revDecay], f[Eff::revPre], f[Eff::revDiff], f[Eff::revDamp], f[Eff::revMod], f[Eff::revWidth], f[Eff::revFreeze] > 0.5f });
        const int sy = (int) f[Eff::dlySync]; delay.set ({ (int) f[Eff::dlyMode], sy == 0 ? f[Eff::dlyTime] : std::min (2.0f, beats[sy] * 60.0f / (float) bpm), f[Eff::dlyFb], f[Eff::dlyTone], f[Eff::dlyMod], f[Eff::dlyDiff], f[Eff::dlyWidth] });
    }
    // Effects wake and sleep only on the control grid, so block size can never change the result.
    { bool feed = false; for (int e = 0; e < kNumEngines; ++e) for (int k = 0; k < 2; ++k) { const float t = cur[(size_t) commonIdx (e, k ? Com::sendDly : Com::sendRev)]; float& g = send[(size_t) (2 * e + k)]; if (t < 1.0e-5f && g < 1.0e-5f) g = 0; feed |= t > 0; }
      if (feed && newest != nullptr) { fxAwake = true; fxQuiet = 0; } else if (fxAwake) { fxQuiet = fxPeak > 2.0e-6f ? 0 : fxQuiet + kControlInterval; if (fxQuiet > (int) (4.5 * sr)) { fxAwake = false; reverb.reset(); delay.reset(); } } fxPeak = 0; }
    pending.n = pendingAt = 0;
    if (running)
    {
        const double a = ppq0 + (double) ppqSamples * bps, b = ppq0 + (double) (ppqSamples + kControlInterval) * bps;
        // Half and double time: the patterns run on a scaled position, so they stay on the bar lines. Effects keep
        // the song's tempo. A change waits for the next bar line.
        const auto barNow = (int64_t) std::floor (a / barBeats + 1.0e-6); if (barNow != speedBar) { speed = std::exp2 ((double) cur[Glo::speed] - 1.0); speedBar = barNow; }
        cur[Glo::speed] = (float) (std::log2 (speed) + 1.0); seq.process (a * speed, b * speed, bps * speed, cur.data(), pending, barBeats);
        // A key that already sounded a step must not hear it again from the pattern.
        if (const int t = recordTrack; t >= 0 && a * speed < playedUntil) { int k = 0; for (int i = 0; i < pending.n; ++i) { const auto& e = pending.e[(size_t) i]; if (e.track != t || a * speed + e.offset * bps * speed > playedUntil) pending.e[(size_t) k++] = e; } pending.n = k; }
        for (int i = 1; i < pending.n; ++i) // insertion sort: std::stable_sort would allocate
        { const auto e = pending.e[(size_t) i]; int j = i; for (; j > 0 && pending.e[(size_t) j - 1].offset > e.offset; --j) pending.e[(size_t) j] = pending.e[(size_t) j - 1]; pending.e[(size_t) j] = e; }
        meters.beat = a * speed;
    }
}
void Instrument::cutBus (int e, int at, int n, float& peak)
{
    auto& c = cuts[(size_t) e];
    for (int ch = 0; ch < 2; ++ch)
    {
        float* x = bus[(size_t) (2 * e + ch)] + at;
        if (c.on) for (int i = 0; i < n; ++i) x[i] = c.lp[ch][1].low (c.lp[ch][0].low (c.hp[ch][1].high (c.hp[ch][0].high (x[i]))));
        for (int i = 0; i < n; ++i) peak = std::max (peak, std::fabs (x[i]));
    }
}
void Instrument::effects (int at, int n)
{
    // Post-fader sends: engine buses already carry volume, pan, mute and cuts. Returns always go to the main output.
    float sl[2][kControlInterval] {}, dl[2][kControlInterval] {}; const float k = 1.0f - std::exp (-1.0f / (0.008f * (float) sr));
    for (int e = 0; e < kNumEngines; ++e)
    {
        const float tr = cur[(size_t) commonIdx (e, Com::sendRev)], td = cur[(size_t) commonIdx (e, Com::sendDly)]; float& gr = send[(size_t) (2 * e)]; float& gd = send[(size_t) (2 * e + 1)];
        if (sendSnap) { gr = tr; gd = td; }                      // first block after reset: no fade-in on the first hit
        if (tr + td + gr + gd <= 0) continue;
        const float* a = bus[(size_t) (2 * e)] + at; const float* b = bus[(size_t) (2 * e + 1)] + at;
        for (int i = 0; i < n; ++i) { gr += k * (tr - gr); gd += k * (td - gd); sl[0][i] += a[i] * gr; sl[1][i] += b[i] * gr; dl[0][i] += a[i] * gd; dl[1][i] += b[i] * gd; }
    }
    sendSnap = false;
    if (! fxAwake) return;                                       // unused effects cost nothing
    float ol[2][kControlInterval] {}; delay.process (dl[0], dl[1], ol[0], ol[1], n);
    const float toRev = cur[(size_t) fxIdx (Eff::dlyRev)], gl = dbToGain (cur[(size_t) fxIdx (Eff::dlyLevel)]), gv = dbToGain (cur[(size_t) fxIdx (Eff::revLevel)]);
    for (int i = 0; i < n; ++i) for (int c = 0; c < 2; ++c) sl[c][i] += ol[c][i] * toRev;
    float rl[2][kControlInterval] {}; reverb.process (sl[0], sl[1], rl[0], rl[1], n); float wet = 0;
    for (int i = 0; i < n; ++i) { dlyGain += k * (gl - dlyGain); revGain += k * (gv - revGain); const float a = ol[0][i] * dlyGain + rl[0][i] * revGain, b = ol[1][i] * dlyGain + rl[1][i] * revGain; bus[12][at + i] = a; bus[13][at + i] = b; wet = std::max (wet, std::fabs (ol[0][i]) + std::fabs (ol[1][i]) + std::fabs (rl[0][i]) + std::fabs (rl[1][i])); }
    if (! (wet < 1.0e4f)) { reverb.reset(); delay.reset(); for (int i = 0; i < n; ++i) bus[12][at + i] = bus[13][at + i] = 0; }
    fxPeak = std::max (fxPeak, wet);
}
void Instrument::channelBus (int e, int at, int n, float& peak)
{
    float* L = bus[(size_t) (2 * e)] + at; float* R = bus[(size_t) (2 * e + 1)] + at; constexpr int N = 2 * kRouteDelay;
    // Audio that a later channel sent back here, two control intervals ago.
    for (int c = 0; c < 2; ++c) { auto& ring = routeRing[(size_t) (2 * e + c)]; float* x = c ? R : L; for (int i = 0; i < n; ++i) { float& cell = ring[(size_t) ((routePos + i) % N)]; x[i] += cell; cell = 0; } }
    const double beat = running ? ppq0 + (double) ppqSamples * bps : freeBeat + grid * bps; for (auto& ins : inserts[(size_t) e]) ins.process (L, R, n, beat);
    const float* q = cur.data() + commonIdx (e, 0); feedback[(size_t) e].add (L, R, n, q[Com::fbAmt], q[Com::fbTime]); cutBus (e, at, n, peak);
    const int to = (int) q[Com::route] - 1; if (to < 0 || to == e) return;
    // Routed channels are heard through their target only, so their own sends and output stay empty.
    if (to > e) for (int i = 0; i < n; ++i) { bus[(size_t) (2 * to)][at + i] += L[i]; bus[(size_t) (2 * to + 1)][at + i] += R[i]; }
    else for (int i = 0; i < n; ++i) { routeRing[(size_t) (2 * to)][(size_t) ((routePos + i + kRouteDelay) % N)] += std::tanh (L[i]); routeRing[(size_t) (2 * to + 1)][(size_t) ((routePos + i + kRouteDelay) % N)] += std::tanh (R[i]); }
    std::fill (L, L + n, 0.0f); std::fill (R, R + n, 0.0f);
}
void Instrument::process (const MidiEvent* ev, int numEv, float* const* out, int n, const HostTransport& host)
{
    const ScopedFlushDenormals noDenormals; int done = 0, ei = 0; std::array<float, 6> peaks {}, voicePeaks {}; float pl = 0, pr = 0; updateTransport (host);
    while (done < n)
    {
        const int len = std::min (n - done, maxN);            // hosts may exceed the promised block size
        for (auto* b : bus) std::fill (b, b + len, 0.0f);
        int pos = 0;
        while (pos < len)
        {
            if (grid == 0) tick();
            while (ei < numEv && ev[ei].offset <= done + pos) handle (ev[ei++]);
            while (pendingAt < pending.n && pending.e[(size_t) pendingAt].offset <= grid)
            { const auto& e = pending.e[(size_t) pendingAt++]; VoiceStart s; s.note = clamp ((int) e.note, 0, 127); s.pitch = e.note; s.velocity = e.velocity; s.pan = e.pan; s.decay = e.decay; s.gate = e.gate; s.engineMask = 1 << e.track; s.seed = e.seed; trigger (s, false); }
            int seg = std::min (len - pos, kControlInterval - grid);
            if (ei < numEv) seg = std::min (seg, ev[ei].offset - done - pos);
            if (pendingAt < pending.n) seg = std::min (seg, std::min (kControlInterval, pending.e[(size_t) pendingAt].offset) - grid);
            seg = std::max (seg, 1);
            for (auto& v : voices) if (v.active) v.render (bus.data(), seg, pos, voicePeaks);
            for (int e = 0; e < kNumEngines; ++e) channelBus (e, pos, seg, peaks[(size_t) e]);
            routePos += seg;
            effects (pos, seg);
            {
                const int fs = (int) cur[(size_t) modIdx (Mod::folSrc)]; const float at = 1.0f - std::exp (-1.0f / (cur[(size_t) modIdx (Mod::folAtt)] * (float) sr)), re = 1.0f - std::exp (-1.0f / (cur[(size_t) modIdx (Mod::folRel)] * (float) sr));
                for (int i = pos; i < pos + seg; ++i) { float v = 0; if (fs > 0) v = std::max (std::fabs (bus[(size_t) (2 * fs - 2)][i]), std::fabs (bus[(size_t) (2 * fs - 1)][i])); else for (size_t b = 0; b < 12; b += 2) v += std::max (std::fabs (bus[b][i]), std::fabs (bus[b + 1][i])); follow += (v > follow ? at : re) * (v - follow); }
            }
            pos += seg; grid = (grid + seg) % kControlInterval; if (running) ppqSamples += seg;
        }
        float* L = out[0] + done; float* R = out[1] + done; std::fill (L, L + len, 0.0f); std::fill (R, R + len, 0.0f);
        for (int e = 0; e < kNumEngines; ++e)
        {
            float* ol = out[2 + 2 * e]; float* orr = out[3 + 2 * e]; const float* a = bus[(size_t) (2 * e)]; const float* b = bus[(size_t) (2 * e + 1)];
            const bool indiv = cur[(size_t) commonIdx (e, Com::output)] > 0.5f && ol != nullptr && orr != nullptr;
            if (ol != nullptr && orr != nullptr) for (int i = 0; i < len; ++i) { ol[done + i] = indiv ? a[i] : 0.0f; orr[done + i] = indiv ? b[i] : 0.0f; }
            if (! indiv) for (int i = 0; i < len; ++i) { L[i] += a[i]; R[i] += b[i]; }
        }
        for (int i = 0; i < len; ++i) { L[i] += bus[12][i]; R[i] += bus[13][i]; }
        { auto v = [this] (int p) { return target[(size_t) masterIdx (p)].load (std::memory_order_relaxed); }; masterBus.set ({ v (Mst::loGain), v (Mst::loFreq), v (Mst::midGain), v (Mst::midFreq), v (Mst::midQ), v (Mst::hiGain), v (Mst::hiFreq), v (Mst::width), v (Mst::monoBelow), v (Mst::glue) }); masterBus.process (L, R, len); }
        const float mg = dbToGain (target[Glo::master].load (std::memory_order_relaxed)), k = 1.0f - std::exp (-1.0f / (0.01f * (float) sr));
        for (int i = 0; i < len; ++i) { masterGain += k * (mg - masterGain); L[i] *= masterGain; R[i] *= masterGain; }
        limiter.process (L, R, len, cur[Glo::limiter] > 0.5f);
        { int w = meters.scopePos.load (std::memory_order_relaxed); for (int i = 0; i < len; ++i) { meters.scope[(size_t) w].store (0.5f * (L[i] + R[i]), std::memory_order_relaxed); w = (w + 1) & 4095; } meters.scopePos.store (w, std::memory_order_release); meters.glue = masterBus.reduction(); }
        for (int i = 0; i < len; ++i) { pl = std::max (pl, std::fabs (L[i])); pr = std::max (pr, std::fabs (R[i])); }
        done += len;
    }
    int count = 0; for (auto& v : voices) count += v.active && ! v.fading;
    auto meter = [] (std::atomic<float>& m, float v) { m.store (std::max (v, m.load (std::memory_order_relaxed) * 0.94f), std::memory_order_relaxed); };
    for (size_t e = 0; e < 6; ++e) meter (meters.engine[e], peaks[e]);
    meter (meters.left, pl); meter (meters.right, pr); meters.reduction = limiter.reduction; meters.voices = count;
}
}
