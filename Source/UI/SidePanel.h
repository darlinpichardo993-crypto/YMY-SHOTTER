#pragma once
#include "Style.h"
#include "../PluginProcessor.h"

/** PRESETS (quick values + big knob), EDIT (every parameter) and MORE (region actions). */
class SidePanel : public juce::Component
{
public:
    SidePanel (ToneDrawProcessor&, int& effect, std::function<double()> grid);
    void refresh();
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    std::function<void()> onChange;
private:
    td::EffectRegion* target() const;
    std::array<float, td::numParams> values() const;
    void setValue (int index, float v, bool newUndoStep);
    ToneDrawProcessor& proc;
    int& effect;
    std::function<double()> grid;
    int tab = 0;
    float dragStart = 0;
    bool knobDrag = false;
    juce::OwnedArray<juce::Slider> sliders;
    juce::StringArray names;
};
