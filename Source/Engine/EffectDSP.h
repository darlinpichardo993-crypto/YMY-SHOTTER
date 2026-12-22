#pragma once
#include "AudioBuffers.h"
#include "EffectRegion.h"
#include <juce_dsp/juce_dsp.h>
#include <vector>

namespace td
{
/** Everything a voice needs to render one stereo sample. */
struct Frame
{
    double sr = 48000, bpm = 120;
    int64_t n = 0;                 // stream index of the sample being rendered
    int64_t tl = 0;                // timeline position of that sample
    int64_t start = 0, end = 0;    // region limits, timeline samples
    float env = 0;                 // region envelope 0..1 (0 outside)
    float dry[2] {};
    const History* history = nullptr;
    const CaptureBuffer* capture = nullptr;
};

struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1[2] {}, z2[2] {};
    void set (int kind, double sr, double hz, double q, double gainDb = 0);  // 0 LP, 1 HP, 2 low shelf
    float tick (int c, float x)
    {
        const float y = b0 * x + z1[c];
        z1[c] = b1 * x - a1 * y + z2[c] + 1.0e-20f;
        z2[c] = b2 * x - a2 * y;
        return y;
    }
    void reset() { z1[0] = z1[1] = z2[0] = z2[1] = 0; }
};

/** tanh saturation with first-order antiderivative anti-aliasing. */
struct Saturator
{
    float x1[2] {};
    static double F (double x) { const double a = std::abs (x); return a + std::log1p (std::exp (-2.0 * a)) - 0.69314718056; }
    float tick (int c, float x)
    {
        const double d = (double) x - x1[c];
        const float y = std::abs (d) < 1.0e-4 ? std::tanh (0.5f * (x + x1[c])) : (float) ((F (x) - F (x1[c])) / d);
        x1[c] = x;
        return y;
    }
    void reset() { x1[0] = x1[1] = 0; }
};

class Voice
{
public:
    virtual ~Voice() = default;
    virtual void prepare (double sr, int fftOrder) = 0;
    virtual void reset() = 0;
    /** Adds into / replaces io (the running signal). Returns false once a tail has died. */
    virtual void process (const Frame&, const EffectRegion&, float mix, float* io) = 0;
    virtual bool hasTail() const { return false; }
    uint32_t regionId = 0;
    EffectRegion last;             // kept so tails survive region deletion
};

std::unique_ptr<Voice> createVoice (EffectType);
}
