#include "StateManager.h"
#include <cmath>

namespace td::StateManager
{
juce::ValueTree toTree (const std::vector<EffectRegion>& list)
{
    juce::ValueTree root ("REGIONS");
    for (auto& r : list)
    {
        juce::ValueTree v ("R");
        v.setProperty ("id", (int) r.id, nullptr);
        v.setProperty ("type", (int) r.type, nullptr);
        v.setProperty ("start", r.start, nullptr);
        v.setProperty ("end", r.end, nullptr);
        v.setProperty ("mix", r.mix, nullptr);
        v.setProperty ("fadeIn", r.fadeIn, nullptr);
        v.setProperty ("fadeOut", r.fadeOut, nullptr);
        v.setProperty ("enabled", r.enabled, nullptr);
        for (int i = 0; i < numParams; ++i) v.setProperty (juce::Identifier ("p" + juce::String (i)), r.p[(size_t) i], nullptr);
        root.appendChild (v, nullptr);
    }
    return root;
}

std::vector<EffectRegion> fromTree (const juce::ValueTree& root)
{
    std::vector<EffectRegion> out;
    for (auto v : root)
    {
        const int type = v.getProperty ("type", -1);
        EffectRegion r;
        r.id = (uint32_t) (int) v.getProperty ("id", 0);
        r.start = v.getProperty ("start", 0.0);
        r.end = v.getProperty ("end", 0.0);
        if (type < 0 || type >= numEffects || r.id == 0 || ! std::isfinite (r.start) || ! (r.end > r.start)) continue;
        r.type = (EffectType) type;
        r.mix = v.getProperty ("mix", 1.0f);
        r.fadeIn = v.getProperty ("fadeIn", 0.005f);
        r.fadeOut = v.getProperty ("fadeOut", 0.005f);
        r.enabled = v.getProperty ("enabled", true);
        const auto def = defaultParams (r.type);
        for (int i = 0; i < numParams; ++i)
            r.p[(size_t) i] = v.getProperty (juce::Identifier ("p" + juce::String (i)), def[(size_t) i]);
        out.push_back (r);
    }
    return out;
}
}
