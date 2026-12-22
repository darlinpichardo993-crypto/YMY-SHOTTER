#pragma once
#include "EffectDSP.h"

namespace td
{
struct EffectControls          // automatable, per effect type
{
    std::array<float, numEffects> mix { 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 };
    std::array<bool, numEffects> on { true, true, true, true, true, true, true, true, true, true, true };
};

/** Pre-allocated voice pool: each overlapping region gets an independent instance. */
class EffectManager
{
public:
    static constexpr int voicesPerType = 4;
    void prepare (double sr, int fftOrder);
    void reset();
    /** Renders one sample. Returns a bit mask of the effect types currently sounding. */
    uint32_t process (Frame&, const RegionSet&, const EffectControls&, float* io);
private:
    std::array<std::array<std::unique_ptr<Voice>, voicesPerType>, numEffects> voices;
};
}
