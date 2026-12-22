#pragma once
#include "RegionManager.h"
#include <juce_data_structures/juce_data_structures.h>

namespace td::StateManager
{
juce::ValueTree toTree (const std::vector<EffectRegion>&);
std::vector<EffectRegion> fromTree (const juce::ValueTree&);
}
