#pragma once
// Complete instrument state as versioned, human-readable text.
#include "Instrument.h"
namespace fx
{
constexpr int kStateVersion = 1;
struct LoadReport { bool ok = false; int version = 0, unknown = 0; std::string error; };
struct State // plain values, safe to build on any thread
{
    std::vector<float> params; struct Pat { int track, pattern; TrackHeader head; std::array<Step, kSteps> steps; }; std::vector<Pat> patterns; std::array<Section, kSections> sections {}; std::array<Connection, kConnections> mods {}; std::array<std::vector<float>, 4> scenes;
    State();
    static State capture (const Instrument&);
    int channel = -1; enum Contents { All, Sound, Rhythm, Channel } contents = All; // what the text holds; decides how it is applied
    std::string toText() const;
    LoadReport fromText (std::string_view);                    // unknown IDs are skipped and counted, missing ones keep defaults
    void applyPatterns (PatternBank&) const;
    void applyModulation (Instrument&) const;                  // connections and morph scenes
    void apply (Instrument&) const;
};
// A file holds one kind of thing. Loading a sound can never change the rhythm, and the reverse.
struct FactoryPreset { const char* name; const char* category; const char* settings; const char* mods = ""; uint32_t characters = 0, engines = 0; uint64_t seed = 0; }; // mods: "source,destination,amount ..."; seed > 0: a recipe for designSound, then `settings` on top
struct FactoryRhythm { const char* name; const char* category; const char* settings; uint64_t seed; const char* grid = nullptr; }; // grid: a hand-written pattern, otherwise generated
const std::vector<FactoryPreset>& factoryPresets();
const std::vector<FactoryPreset>& factoryRecipes();          // the generated part of the bank
const std::vector<FactoryRhythm>& factoryRhythms();
State buildSound (const FactoryPreset&);
State buildRhythm (const FactoryRhythm&);
State withSound (const State& current, const State& sound);                  // locked channels keep theirs
State withRhythm (const State& current, const State& rhythm);
State withChannel (const State& current, const State& sound, int engine);    // tone only: mixer, sends and key zone stay
std::vector<int> presetsForChannel (int engine);                             // factory sounds that use this engine
GenSettings genSettings (const Instrument&);
}
