#pragma once
#include "../Engines/EngineVoice.h"
#include "../DSP/Envelope.h"
#include "../DSP/Filters.h"
#include "../Modulation/Modulation.h"
namespace fx
{
struct Performance { float bend = 0, wheel = 0, pressure = 0; std::array<float, 128> poly {}; };
struct VoiceStart { int note = 60; float pitch = 60, glideFrom = 60, velocity = 1, pan = 0, decay = 1, detune = 0, gain = 1; int engineMask = 63, gate = -1; uint64_t seed = 1; double bpm = 120; const ModTable* mods = nullptr; const float* sources = nullptr; };

// One note. Owns one instance of each engine plus its amp envelope, filter and gains.
class Voice
{
public:
    void prepare (double sampleRate);
    void start (const VoiceStart&, const float* params, uint64_t age, const Performance&);
    void control (const float* params, const Performance&);
    void render (float* const* bus, int n, int offset, std::array<float, 6>& peaks);   // adds into 6 stereo engine buses
    void release (const float* params);
    const float* sources() const { return src.data(); }
    void fade() { for (auto& s : slot) s.amp.fadeOut (0.004); fading = true; }
    void retarget (int n, float pitch) { note = n; target = pitch; }
    void kill() { active = false; }

    bool active = false, held = false, sustained = false, fading = false, fromKeys = false; int note = 60; uint64_t age = 0; float level = 0, target = 60, current = 60;
private:
    struct Slot { std::unique_ptr<EngineVoice> dsp; Adsr amp; Svf fl, fr; bool on = false; int filter = 0; float gl = 0, gr = 0, dl = 0, dr = 0, velGain = 1; int quiet = 0; float tickPeak = 0; Svf al, ar; Rng noise; float air = 0, dAir = 0, fast = 0, slow = 0, hold = 0, hiss = 0; };
    static constexpr int kBlock = Com::count + *std::max_element (kEngineCounts.begin(), kEngineCounts.end());
    const float* view (int e, const float* params);                          // this voice's modulated copy of an engine's parameters
    void gains (int e, const float* params, const float* block, bool snap);
    double hzFor (const float* params, const float* block) const;
    VoiceModulators vmods; std::array<float, Src::count> src {}; std::array<std::array<float, kBlock>, kNumEngines> overlay {};
    std::array<Slot, kNumEngines> slot; VoiceStart info; Performance const* perf = nullptr; double sr = 48000; int gate = -1; float airFast = 0, airSlow = 0, airHold = 0, airSmooth = 0, varTune = 0, varGain = 1;
    float tl[kControlInterval] {}, tr[kControlInterval] {};
};
}
