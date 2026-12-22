#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "../Engine/AudioBuffers.h"
#include "../Engine/EffectRegion.h"

namespace ui
{
using td::effectName;
using td::WaveformData;
}

namespace ui
{
const juce::Colour bg { 0xff0a1224 }, panel { 0xff0d1629 }, deep { 0xff060b16 }, line { 0xff1f2c47 },
                   yellow { 0xfff6cf2f }, blue { 0xff3d8df5 }, text { 0xffdde3ee }, dim { 0xff7d8aa5 };

inline juce::Colour effectColour (int t) { return (t == 1 || t == 2 || t == 6) ? yellow : blue; }
inline juce::Font font (float h, bool bold = false) { return juce::Font (juce::FontOptions (h, bold ? juce::Font::bold : juce::Font::plain)); }

inline void box (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour fill, juce::Colour edge, float radius = 12, float w = 1.2f)
{
    g.setColour (fill); g.fillRoundedRectangle (r, radius);
    g.setColour (edge); g.drawRoundedRectangle (r, radius, w);
}
inline void label (juce::Graphics& g, const juce::String& s, juce::Rectangle<float> r, float h, juce::Colour c,
                   bool bold = false, juce::Justification j = juce::Justification::centred)
{
    g.setColour (c); g.setFont (font (h, bold)); g.drawText (s, r, j, false);
}
inline void arc (juce::Graphics& g, juce::Point<float> c, float radius, float amount, float width, juce::Colour col)
{
    const float a0 = -2.36f, a1 = 2.36f;
    juce::Path back, front;
    back.addCentredArc (c.x, c.y, radius, radius, 0, a0, a1, true);
    front.addCentredArc (c.x, c.y, radius, radius, 0, a0, a0 + (a1 - a0) * juce::jlimit (0.0f, 1.0f, amount), true);
    juce::PathStrokeType stroke (width, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
    g.setColour (juce::Colour (0xff283248)); g.strokePath (back, stroke);
    g.setColour (col); g.strokePath (front, stroke);
}

struct LookAndFeel : juce::LookAndFeel_V4
{
    LookAndFeel()
    {
        setColour (juce::PopupMenu::backgroundColourId, panel);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, line);
        setColour (juce::Slider::textBoxTextColourId, text);
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    }
    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float, juce::Slider& s) override
    {
        const auto r = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (5);
        const float radius = juce::jmin (r.getWidth(), r.getHeight()) / 2;
        g.setColour (deep); g.fillEllipse (juce::Rectangle<float> (radius * 1.5f, radius * 1.5f).withCentre (r.getCentre()));
        arc (g, r.getCentre(), radius, pos, 5, s.findColour (juce::Slider::rotarySliderFillColourId));
    }
    void drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float,
                           juce::Slider::SliderStyle, juce::Slider&) override
    {
        const float cy = (float) y + (float) h / 2;
        g.setColour (line);   g.fillRoundedRectangle ((float) x, cy - 3, (float) w, 6, 3);
        g.setColour (dim);    g.fillRoundedRectangle ((float) x, cy - 3, pos - (float) x, 6, 3);
        g.setColour (text);   g.fillEllipse (pos - 9, cy - 9, 18, 18);
    }
};
}
