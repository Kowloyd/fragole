#pragma once
#include "Patterns.h"
#include "../Core/Parameters.h"
namespace fx
{
struct SeqEvent { int offset = 0, track = 0; float note = 60, velocity = 1, pan = 0, decay = 1; int gate = 0; uint64_t seed = 0; };
struct SeqEventList { std::array<SeqEvent, 128> e; int n = 0; void add (const SeqEvent& v) { if (n < (int) e.size()) e[(size_t) n++] = v; } };

// Stateless in time: every trigger is a pure function of song position, patterns and
// seed. Loops, jumps and rewinds therefore always reproduce, with no drift.
class Sequencer
{
public:
    explicit Sequencer (const PatternBank& b) : bank (b) {}
    // Emits every trigger with position in [from, to) beats.
    void process (double from, double to, double beatsPerSample, const float* params, SeqEventList& out, double barBeats = 4) const;
    static Step evolved (Step original, int track, int step, int64_t epoch, uint64_t seed, const float* params, float extra);
    struct Place { int section = -1; double start = 0, end = 0, local = 0; int bar = 0; };
    Place locate (double beat, double barBeats = 4) const;                      // where the arrangement is; section -1 when it is empty
    int stepAt (int track, int pattern, double beat, double barBeats = 4, int fit = 0) const; // for the GUI playhead
    // Nearest step to a position, and where that step sounds. For recording.
    struct Snap { int pattern = 0, step = 0; double beat = 0; };
    Snap nearest (int track, double beat, double barBeats, const float* params) const;
private:
    void track (int t, int pattern, double from, double to, double origin, double bps, const float* params, float evolve, SeqEventList& out, double barBeats) const;
    static double phraseBeats (const TrackHeader&, double barBeats, int fit); // how often the pattern restarts from step 1; 0 = never
    static int mapStep (int64_t index, const TrackHeader&, uint64_t seed, int track);
    const PatternBank& bank;
};
}
