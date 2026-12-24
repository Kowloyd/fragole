#pragma once
// Modulation: 30 sources, 32 connections. Global sources run once per control tick; voice
// sources (envelopes, velocity, key, aftertouch, voice random) run inside every voice.
#include "../Core/Parameters.h"
#include "../DSP/Envelope.h"
namespace fx
{
constexpr int kConnections = 32;
struct Src { enum : int { None, Lfo1, Adsr1 = 5, Decay1 = 11, Random1 = 17, SampleHold = 21, Steps, Velocity, Aftertouch, Wheel, KeyTrack, Follower, Clock, Generative, VoiceRandom, count }; };
const char* sourceName (int);
inline bool isVoiceSource (int s) { return (s >= Src::Adsr1 && s < Src::Random1) || s == Src::Velocity || s == Src::Aftertouch || s == Src::KeyTrack || s == Src::VoiceRandom; }
bool isModDestination (int param);

struct Connection { enum Flags : uint8_t { Unipolar = 1 }; uint8_t source = 0, via = 0, flags = 0, pad = 0; uint16_t dest = 0xffff, pad2 = 0; bool used() const { return source != 0 && dest != 0xffff; } bool operator== (const Connection&) const = default; };
static_assert (sizeof (Connection) == 8 && std::atomic<Connection>::is_always_lock_free);

// Knob-position arithmetic, so a modulation of 10 % feels the same at 50 Hz and at 5 kHz.
struct ParamMap { float min, range, skew; float norm (float v) const { const float x = clamp ((v - min) / range, 0.0f, 1.0f); return skew == 1 ? x : std::pow (x, skew); } float value (float n) const { n = clamp (n, 0.0f, 1.0f); return min + range * (skew == 1 ? n : std::pow (n, 1.0f / skew)); } };
const std::vector<ParamMap>& paramMaps();

struct ActiveMod { int source, via, dest, engine; float amount; bool unipolar; };
float modValue (const ActiveMod&, const float* sources);
struct ModTable { std::array<ActiveMod, kConnections> global {}, voice {}; int numGlobal = 0, numVoice = 0; uint32_t voiceMask = 0; void build (const std::array<std::atomic<Connection>, kConnections>&, const float* params); };

class GlobalModulators
{
public:
    void reset() { phase.fill (0); free = 0; }
    void tick (const float* P, bool running, double beat, double beatsPerTick, double secondsPerTick, uint64_t seed, float follower, float wheel, float pressure, float* out);
private:
    std::array<double, 4> phase {}; double free = 0;
};
class VoiceModulators
{
public:
    void start (const float* P, float velocity, int note, uint64_t seed, double tickRate);
    void release() { for (auto& a : adsr) a.release(); }
    void tick (const float* P, float pressure, float* out);
private:
    std::array<Adsr, 6> adsr; std::array<float, 6> dec {}; float vel = 1, key = 0, rnd = 0; double rate = 1500;
};
constexpr int modIdx (int p) { return fxIdx (Eff::count) + p; }
constexpr int morphIdx (int p) { return modIdx (Mod::count) + p; }
}
