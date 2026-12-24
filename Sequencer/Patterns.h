#pragma once
// Pattern storage. A step and a track header are 8-byte trivially-copyable values held
// in lock-free atomics: the GUI writes, the audio thread reads, nobody waits.
#include "../Core/Common.h"
#include <memory>
namespace fx
{
constexpr int kSteps = 32, kPatterns = 128, kSections = 32;
struct Step
{
    enum Flags : uint8_t { On = 1, Flam = 2, Ghost = 4 };
    uint8_t flags = 0, velocity = 100, probability = 100, ratchetCond = 1; // ratchet 1..8 low nibble, condition high nibble
    int8_t pitch = 0, pan = 0, micro = 0, decay = 0;                      // semitones, %, % of a step, %
    bool on() const { return flags & On; }
    int ratchet() const { return clamp ((int) (ratchetCond & 15), 1, 8); }
    int condition() const { return ratchetCond >> 4; }
    void setRatchet (int r) { ratchetCond = (uint8_t) ((ratchetCond & 0xf0) | clamp (r, 1, 8)); }
    void setCondition (int c) { ratchetCond = (uint8_t) ((ratchetCond & 15) | (clamp (c, 0, 11) << 4)); }
    bool operator== (const Step&) const = default;
};
struct TrackHeader
{
    enum Dir : uint8_t { Forward, Reverse, PingPong, Random };
    uint8_t length = 16, division = 12, swing = 0, direction = 0, rotation = 0, gate = 50, resetBars = 0, spare1 = 0; // resetBars: return to step 1 every N bars, so odd lengths meet the others again
    // division 12 = 1/16
    bool operator== (const TrackHeader&) const = default;
};
struct Section // one arrangement block; pattern 0 = keep the track's own pattern, 255 = track silent
{
    uint8_t type = 0, bars = 0, repeats = 1, evolve = 0, spare[4] {}; std::array<uint8_t, 6> pattern {}; uint8_t pad[2] {};
};
static_assert (sizeof (Step) == 8 && sizeof (TrackHeader) == 8 && std::atomic<Step>::is_always_lock_free);

constexpr int kDivisions = 21;                                              // 1/1 .. 1/64, each straight, triplet, dotted
// Gate byte: 1..100 = percent of one step, above that = whole steps (101 = 2 steps, 131 = 32 steps).
inline double gateSteps (int g) { return g <= 100 ? std::max (1, g) * 0.01 : (double) (g - 99); }
inline double divisionBeats (int d) { d = clamp (d, 0, kDivisions - 1); static constexpr double m[] { 1.0, 2.0 / 3.0, 1.5 }; return 4.0 / (1 << (d / 3)) * m[d % 3]; }
const char* divisionName (int d);
const char* conditionName (int c);
const char* sectionName (int t);

class PatternBank
{
public:
    Step step (int t, int p, int s) const { return data->steps[idx (t, p)][(size_t) s].load (std::memory_order_relaxed); }
    void setStep (int t, int p, int s, Step v) { data->steps[idx (t, p)][(size_t) s].store (v, std::memory_order_relaxed); }
    TrackHeader header (int t, int p) const { return data->heads[idx (t, p)].load (std::memory_order_relaxed); }
    void setHeader (int t, int p, TrackHeader h) { data->heads[idx (t, p)].store (h, std::memory_order_relaxed); }
    Section section (int i) const { Section s; auto* b = reinterpret_cast<unsigned char*> (&s); for (size_t k = 0; k < 2; ++k) { const auto v = data->sect[(size_t) i][k].load (std::memory_order_relaxed); std::copy_n (reinterpret_cast<const unsigned char*> (&v), 8, b + 8 * k); } return s; }
    void setSection (int i, const Section& s) { const auto* b = reinterpret_cast<const unsigned char*> (&s); for (size_t k = 0; k < 2; ++k) { uint64_t v; std::copy_n (b + 8 * k, 8, reinterpret_cast<unsigned char*> (&v)); data->sect[(size_t) i][k].store (v, std::memory_order_relaxed); } }
    bool isDefault (int t, int p) const { if (! (header (t, p) == TrackHeader {})) return false; for (int s = 0; s < kSteps; ++s) if (! (step (t, p, s) == Step {})) return false; return true; }
    void clear() { for (int t = 0; t < 6; ++t) for (int p = 0; p < kPatterns; ++p) clearPattern (t, p); for (int i = 0; i < kSections; ++i) setSection (i, {}); }
    void clearPattern (int t, int p) { setHeader (t, p, {}); for (int s = 0; s < kSteps; ++s) setStep (t, p, s, {}); }
    void rotate (int t, int p, int by);
    void euclid (int t, int p, int hits, int length, int rotation, int velocity);
private:
    static size_t idx (int t, int p) { return (size_t) (clamp (t, 0, 5) * kPatterns + clamp (p, 0, kPatterns - 1)); }
    struct Data { std::array<std::array<std::atomic<Step>, kSteps>, 6 * kPatterns> steps {}; std::array<std::atomic<TrackHeader>, 6 * kPatterns> heads {}; std::array<std::array<std::atomic<uint64_t>, 2>, kSections> sect {}; };
    std::unique_ptr<Data> data = std::make_unique<Data>();
};
static_assert (sizeof (Section) == 16);

// Time signatures. A beat is always a quarter note, as in every host.
struct Meter { int num = 4, den = 4; double beats() const { return 4.0 * num / den; } int steps() const { return std::max (1, (int) std::lround (beats() * 4)); } bool operator== (const Meter&) const = default; };
Meter meterFromIndex (int);
// Strength of a 1/16 position inside the bar: 1 downbeat, 0.8 group start, 0.62 beat, 0.42 eighth, 0.2 sixteenth.
// Groups: 5/8 = 3+2, 7/8 = 2+2+3, 6/8 = 3+3, 9/8 = 3+3+3, 11/8 = 3+3+3+2.
float metricStrength (int step, Meter);
struct GenSettings { float complexity = .5f, density = .45f, groove = .3f, randomness = .3f, stability = .7f, variation = .3f, syncopation = .3f, repetition = .6f, humanize = .2f, polymeter = 0, triplets = 0; Meter meter {}; };
// Deterministic: same seed + settings = same pattern on every machine.
void generatePattern (PatternBank&, int track, int pattern, uint64_t seed, const GenSettings&);
}
