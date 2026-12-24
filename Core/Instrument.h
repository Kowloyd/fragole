#pragma once
// The complete instrument without any plug-in framework. Threading contract:
//   audio thread:  process()               no locks, no allocation
//   any thread:    setParam/param, patterns()   lock-free atomics
//   not while processing: prepare(), reset()
#include "Voice.h"
#include "../DSP/Limiter.h"
#include "../DSP/Reverb.h"
#include "../DSP/Delay.h"
#include "../DSP/Insert.h"
#include "../DSP/Master.h"
#include "../Sequencer/Sequencer.h"
namespace fx
{
struct MidiEvent { enum Type { NoteOn, NoteOff, Bend, Wheel, Pressure, PolyPressure, Sustain, AllOff } type = NoteOn; int offset = 0, note = 60; float value = 0; };
struct HostTransport { bool valid = false, playing = false; double ppq = 0, bpm = 120; Meter meter {}; double barStart = 0; }; // barStart: position of the current bar line

class Instrument
{
public:
    static constexpr int kOutputs = 2 + 2 * kNumEngines; // main L/R, then six individual stereo pairs
    Instrument();
    void prepare (double sampleRate, int maxBlock);
    void reset();
    // `out` holds kOutputs channel pointers; individual outputs may be null.
    void process (const MidiEvent* events, int numEvents, float* const* out, int n, const HostTransport& host = {});

    void setParam (int i, float v) { target[(size_t) i].store (paramDefs()[(size_t) i].sanitise (v), std::memory_order_relaxed); }
    float param (int i) const { return target[(size_t) i].load (std::memory_order_relaxed); }
    void resetParams();
    PatternBank& patterns() { return bank; }
    const PatternBank& patterns() const { return bank; }
    // Modulation connections (amounts are ordinary parameters, so hosts can automate them).
    Connection connection (int i) const { return conns[(size_t) i].load (std::memory_order_relaxed); }
    void setConnection (int i, Connection c) { conns[(size_t) i].store (c, std::memory_order_relaxed); }
    // Morph scenes hold parameter values. Empty scenes take no part.
    static constexpr int kScenes = 4;
    void storeScene (int s, const std::vector<float>& values); void clearScene (int s) { sceneUsed[(size_t) s] = false; ++sceneEdits; }
    bool sceneFilled (int s) const { return sceneUsed[(size_t) s]; }
    std::vector<float> scene (int s) const;
    Meter meter() const { return { meters.num, meters.den }; }
    // Live recording: played keys sound the armed track's engine and are written to its nearest step. -1 = off.
    void armRecording (int track) { recordTrack = track; }
    int recordingTrack() const { return recordTrack; }
    int recordedHits() const { return recorded; }
    void restartRhythm() { restart = true; }                    // next block starts at beat 1 (own clock only; a host keeps its position)
    const Sequencer& sequencer() const { return seq; }
    int latency() const { return Limiter::latencyFor (sr); }

    struct Meters { std::array<std::atomic<float>, 6> engine {}; std::atomic<float> left { 0 }, right { 0 }, reduction { 1 }; std::atomic<int> voices { 0 }; std::atomic<double> beat { -1 }; std::array<std::atomic<float>, Src::count> source {}; std::atomic<float> glue { 1 }; std::array<std::atomic<float>, 4096> scope {}; std::atomic<int> scopePos { 0 }; std::atomic<int> num { 4 }, den { 4 }; std::atomic<float> morphX { 0 }, morphY { 0 }; } meters;
private:
    void tick();
    void handle (const MidiEvent&);
    void trigger (VoiceStart, bool keys);
    Voice& allocate (int note);
    void updateTransport (const HostTransport&);

    std::array<std::atomic<float>, (size_t) kNumParams> target {}; std::array<float, (size_t) kNumParams> cur {}; std::vector<uint8_t> smooth; std::vector<Scope> scopes;
    std::array<Voice, kVoiceSlots> voices; Performance perf; PatternBank bank; Sequencer seq { bank }; Limiter limiter;
    std::vector<float> busData; std::array<float*, 14> bus {}; int maxN = 0; // six engine pairs + effect return
    std::atomic<int> recordTrack { -1 }, recorded { 0 }; double playedUntil = -1; double speed = 1; int64_t speedBar = -1; double barBeats = 4, origin = 0; double sr = 48000, ppq0 = 0, bps = 0, bpm = 120; int64_t ppqSamples = 0; bool running = false; std::atomic<bool> restart { false }; int grid = 0; uint64_t age = 0, noteCount = 0; float kSmooth = 1, masterGain = 1;
    // Channel strip Lo Cut / Hi Cut, 24 dB per octave Butterworth, on each engine's bus.
    struct Cut { Svf hp[2][2], lp[2][2]; bool on = false; void reset() { *this = {}; } };
    void cutBus (int engine, int offset, int n, float& peak);
    std::array<Cut, 6> cuts;
    void effects (int offset, int n);
    void morph (float x, float y);
    std::array<std::atomic<Connection>, kConnections> conns {}; ModTable mods; GlobalModulators lfos; std::array<float, Src::count> sources {}; float follow = 0;
    std::array<std::vector<std::atomic<float>>, kScenes> scenes; std::array<std::atomic<bool>, kScenes> sceneUsed {}; std::atomic<int> sceneEdits { 0 };
    std::vector<float> morphed; std::array<float, 4> lastWeights {}; int lastEdits = -1, discreteScene = -1; int64_t lastBar = -1; double freeBeat = 0;
    void channelBus (int engine, int offset, int n, float& peak); // incoming routes, inserts, feedback, cuts, then on to the next channel
    static constexpr int kRouteDelay = kControlInterval * 2;           // backward routes: fixed, so block size never matters
    std::array<std::array<float, 2 * kRouteDelay>, 12> routeRing {}; int64_t routePos = 0; std::array<Feedback, kNumEngines> feedback; Master masterBus;
    std::array<std::array<Insert, 2>, kNumEngines> inserts; std::array<float, (size_t) kNumParams> base {};
    Reverb reverb; Delay delay; int fxQuiet = 0; float fxPeak = 0; bool fxAwake = false, sendSnap = true; std::array<float, 12> send {}; float revGain = 1, dlyGain = 1;
    SeqEventList pending; int pendingAt = 0; bool sustain = false; std::array<uint8_t, 128> stack {}; int stackSize = 0; float lastPitch = 60; bool snap = true;
};
}
