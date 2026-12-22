#pragma once
#include <array>
#include <cstdint>

namespace td
{
enum class EffectType : int { Throw = 0, Reverse, Stutter, Tape, Demon, Doubler, Phone };
constexpr int numEffects  = 7;
constexpr int maxRegions  = 64;
constexpr int numParams   = 6;

inline const char* effectName (int t)
{
    static const char* n[] = { "THROW", "REVERSE", "STUTTER", "TAPE", "DEMON", "DOUBLER", "PHONE" };
    return n[t];
}

/*  Parameter slots (p[0..5]) per effect
    Throw   : division 0..4, feedback, pingpong 0/1, low-pass Hz, high-pass Hz, free time ms (0 = sync)
    Reverse : length in beats, gain dB, fade-in 0..1, fade-out 0..1
    Stutter : division 0..4 (4 = build), gate, pattern 0..3, pitch semitones, mode (0 loop, 1 retrigger)
    Tape    : mode (0 stop, 1 start, 2 half), ramp seconds
    Demon   : pitch semitones, formant semitones, saturation, low shelf dB, sub level
    Doubler : left ms, right ms, detune cents, width, modulation, timing variation
    Phone   : high-pass Hz, low-pass Hz, drive, resonance Q                                    */
inline std::array<float, numParams> defaultParams (EffectType t)
{
    switch (t)
    {
        case EffectType::Throw:   return { 0, 0.45f, 1, 5000, 250, 0 };
        case EffectType::Reverse: return { 1, 0, 0.8f, 0.05f, 0, 0 };
        case EffectType::Stutter: return { 1, 0.9f, 0, 0, 0, 0 };
        case EffectType::Tape:    return { 2, 0.6f, 0, 0, 0, 0 };
        case EffectType::Demon:   return { -12, -4, 0.3f, 3, 0.2f, 0 };
        case EffectType::Doubler: return { 12, 19, 9, 1, 0.3f, 0.3f };
        case EffectType::Phone:   return { 350, 3200, 0.3f, 1.2f, 0, 0 };
    }
    return {};
}

/** Plain data, so it can cross threads by value. Times are seconds on the host timeline. */
struct EffectRegion
{
    uint32_t id = 0;
    EffectType type = EffectType::Stutter;
    double start = 0, end = 0;
    float mix = 1.0f, fadeIn = 0.005f, fadeOut = 0.005f;
    bool enabled = true;
    std::array<float, numParams> p {};
};

struct RegionSet
{
    std::array<EffectRegion, maxRegions> items {};
    int count = 0;
};
}
