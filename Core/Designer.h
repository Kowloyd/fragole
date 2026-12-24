#pragma once
// Sound design by rule, not by dice: characters steer which engines play and where every
// control may land. Same settings and seed always give the same sound.
#include "State.h"
namespace fx
{
struct Character { enum : uint32_t { Organic = 1, Metallic = 2, Wooden = 4, Glass = 8, Mechanical = 16, Electronic = 32, Cinematic = 64, Chaotic = 128, Dark = 256, Bright = 512, Resonant = 1024, Noisy = 2048 }; };
constexpr int kCharacters = 12;
const char* characterName (int index);
struct DesignSettings
{
    uint32_t characters = 0;       // bit set; 0 = the seed picks two
    uint32_t engines = 0;          // bit set; 0 = the characters pick
    float amount = 1;              // 0 keeps the current sound, 1 replaces it
    float blend = 0.5f;            // how strongly the characters pull
    float random = 0.5f;           // spread around the ideal
    float complexity = 0.5f, brightness = 0.5f, resonance = 0.35f, density = 0.5f, decay = 0.4f;
    bool kick = false;             // allow a sub and body: off gives fragments
    uint64_t seed = 1;
};
using ParamLocks = std::vector<uint8_t>;          // one flag per parameter; empty = nothing locked
State designSound (const State& current, const DesignSettings&, const ParamLocks& = {});
State varySound (const State& current, float amount, uint64_t seed, const ParamLocks& = {});  // small moves around the current sound
State randomRhythm (const State& current, float amount, float complexity, uint64_t seed);     // locked tracks stay
State randomEverything (const State& current, DesignSettings, const ParamLocks& = {});
}
