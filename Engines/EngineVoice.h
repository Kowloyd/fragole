#pragma once
#include "../Core/Parameters.h"
#include <memory>
namespace fx
{
// What a note tells an engine. All randomness derives from `seed`.
struct NoteInfo { float velocity = 1; uint64_t seed = 1; double bpm = 120; float decayScale = 1; };

// Contract: prepare() may allocate; start/control/render never do. control() runs
// every kControlInterval samples with `p` pointing at the engine's own parameters.
// render() overwrites L/R. No engine knows about voices, MIDI, the host or the GUI.
class EngineVoice
{
public:
    virtual ~EngineVoice() = default;
    virtual void prepare (double sampleRate) = 0;
    virtual void start (const NoteInfo&, const float* p, double hz) = 0;
    virtual void control (const float* p, double hz) = 0;
    virtual void render (float* L, float* R, int n) = 0;
    virtual void release() {}                              // note-off (e.g. stop bowing)
    virtual bool diesNaturally (const float*) const { return true; } // voice may be freed after silence
};
std::unique_ptr<EngineVoice> createEngineVoice (int engine);
}
