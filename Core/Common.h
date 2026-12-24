#pragma once
// Shared maths, deterministic RNG and denormal protection. No JUCE here: the
// whole DSP core builds and tests without a GUI or plug-in framework.
#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <cmath>
#include <cstdint>
#include <vector>
#if defined(__SSE2__) || defined(_M_X64)
 #include <immintrin.h>
#endif

namespace fx
{
constexpr int kNumEngines = 6, kMaxVoices = 16, kVoiceSlots = 24; // 8 extra slots only fade stolen voices
constexpr int kControlInterval = 32;                              // control tick, on the engine's own sample grid
constexpr double kPi = 3.14159265358979323846;

template <class T> inline T clamp (T x, T lo, T hi) { return x < lo ? lo : (x > hi ? hi : x); }
inline float lerp (float a, float b, float t) { return a + (b - a) * t; }
inline float dbToGain (float db) { return db <= -59.9f ? 0.0f : std::pow (10.0f, db * 0.05f); }
inline double noteToHz (double n) { return 440.0 * std::exp2 ((n - 69.0) / 12.0); }
// Per-sample multiplier that decays by 60 dB in t60 seconds.
inline float t60Coeff (double t60, double sr) { return (float) std::exp (-6.907755 / (std::max (1.0e-4, t60) * sr)); }

// sin (2 pi x), x in turns; branch-free, error < 5e-6, vectorises.
inline float sinTurns (float x)
{
    x -= 0.25f;
    x -= (float) (int32_t) (x + (x >= 0 ? 0.5f : -0.5f));
    const float z = 6.2831853f * (0.25f - std::fabs (x)), q = z * z;
    return z * (1.0f + q * (-0.16666667f + q * (0.0083333310f + q * (-0.00019840874f + q * 2.7525562e-6f))));
}

// 2^x for |x| < 120, relative error < 5e-6: cheap enough for per-sample pitch.
inline float fastExp2 (float x)
{
    x = clamp (x, -120.0f, 120.0f); const float fl = std::floor (x), f = x - fl;
    const float p = 1.0f + f * (0.69314718f + f * (0.24022651f + f * (0.05550410f + f * (0.00961813f + f * (0.00133336f + f * 0.00015404f)))));
    return p * std::bit_cast<float> ((int32_t) (fl + 127.0f) << 23);
}
inline float wrap01 (float x) { return x - std::floor (x); }

inline uint64_t mix64 (uint64_t z)
{
    z += 0x9e3779b97f4a7c15ull;
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ull;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebull;
    return z ^ (z >> 31);
}
template <class... A> inline uint64_t hashOf (uint64_t h, A... a) { ((h = mix64 (h ^ mix64 ((uint64_t) a))), ...); return h; }
inline float hash01 (uint64_t h) { return (float) (h >> 40) * (1.0f / 16777216.0f); }

// Small deterministic generator: identical sequences on every platform.
struct Rng
{
    uint32_t s = 0x1234567u;
    void seed (uint64_t v) { s = (uint32_t) (mix64 (v) >> 32) | 1u; }
    uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    float uni() { return (float) (next() >> 8) * (1.0f / 16777216.0f); }
    float bi()  { return uni() * 2.0f - 1.0f; }
};

struct ScopedFlushDenormals
{
   #if defined(__SSE2__) || defined(_M_X64)
    unsigned old = _mm_getcsr();
    ScopedFlushDenormals()  { _mm_setcsr (old | 0x8040); }
    ~ScopedFlushDenormals() { _mm_setcsr (old); }
   #elif defined(__aarch64__) && (defined(__GNUC__) || defined(__clang__))
    uint64_t old;
    ScopedFlushDenormals()  { asm volatile ("mrs %0, fpcr" : "=r" (old)); asm volatile ("msr fpcr, %0" :: "r" (old | (1ull << 24))); }
    ~ScopedFlushDenormals() { asm volatile ("msr fpcr, %0" :: "r" (old)); }
   #endif
};
}
