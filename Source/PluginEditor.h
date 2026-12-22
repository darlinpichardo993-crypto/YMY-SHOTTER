#pragma once
#include "UI/SidePanel.h"
#include "UI/Timeline.h"

/** Laid out on a 1655 x 950 design canvas and scaled to the window. */
class ToneDrawEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit ToneDrawEditor (ToneDrawProcessor&);
    ~ToneDrawEditor() override;
    void paint (juce::Graphics& g) override { g.fillAll (ui::bg); }
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;
private:
    struct Card : juce::Component
    {
        Card (ToneDrawEditor&, int);
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        ToneDrawEditor& owner;
        int type;
        juce::Slider mix { juce::Slider::RotaryVerticalDrag, juce::Slider::NoTextBox };
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attach;
    };
    struct Canvas : juce::Component
    {
        explicit Canvas (ToneDrawEditor& e) : owner (e) {}
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        ToneDrawEditor& owner;
    };
    void timerCallback() override;
    void changed();
    void setScale (float);

    ToneDrawProcessor& proc;
    ui::LookAndFeel look;
    int effect = 2;
    Canvas canvas { *this };
    Timeline timeline;
    SidePanel side;
    juce::OwnedArray<Card> cards;
    juce::Slider input { juce::Slider::LinearHorizontal, juce::Slider::NoTextBox },
                 output { juce::Slider::RotaryVerticalDrag, juce::Slider::NoTextBox };
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> inAttach, outAttach;
};
