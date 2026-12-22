#pragma once
#include "Style.h"
#include "../PluginProcessor.h"

/** Waveform, ruler, tools, region drawing, lanes and overview. */
class Timeline : public juce::Component
{
public:
    enum Tool { pencil, arrow, mover, eraser };
    Timeline (ToneDrawProcessor&, int& effect);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override { drag = none; }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void follow();
    double grid() const { return 30.0 / proc.engine.position().bpm.load(); }   // 1/8 note
    std::function<void()> onChange;
private:
    enum Drag { none, createEnd, left, right, body, overview };
    float xOf (double t) const;
    double timeAt (float x) const;
    double snapped (double t) const;
    ToneDrawProcessor& proc;
    int& effect;
    Tool tool = pencil;
    bool snap = false, undoPushed = false;
    double viewStart = 0, viewLen = 8, anchor = 0, grabOffset = 0;
    Drag drag = none;
    const juce::Rectangle<float> wave { 17, 112, 1117, 278 }, strip { 67, 468, 1050, 68 };
};
