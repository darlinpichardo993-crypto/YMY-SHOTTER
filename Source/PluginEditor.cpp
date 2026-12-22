#include "PluginEditor.h"
using namespace ui;

ToneDrawEditor::Card::Card (ToneDrawEditor& e, int t) : owner (e), type (t)
{
    mix.setColour (juce::Slider::rotarySliderFillColourId, effectColour (t));
    addAndMakeVisible (mix);
    mix.setBounds (10, 36, 56, 56);
    attach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (owner.proc.params, "mix" + juce::String (t), mix);
}

void ToneDrawEditor::Card::paint (juce::Graphics& g)
{
    const bool sel = owner.effect == type;
    box (g, getLocalBounds().toFloat().reduced (1.5f), panel.brighter (0.04f), sel ? yellow : line, 14, sel ? 2.5f : 1.0f);
    const auto& p = owner.proc.drafts[(size_t) type];
    auto* r = owner.proc.engine.regionManager().find (owner.proc.engine.regionManager().selected);
    const auto& v = r != nullptr && (int) r->type == type ? r->p : p;
    static const char* divT[] = { "1/4", "1/8", "1/8.", "1/16", "1/16." };
    static const char* divS[] = { "1/4", "1/8", "1/16", "1/32", "BUILD" };
    static const char* tape[] = { "STOP", "START", "HALF" };
    juce::String sub;
    switch (type)
    {
        case 0:  sub = divT[juce::jlimit (0, 4, (int) v[0])]; break;
        case 1:  sub = juce::String ((double) v[0]) + " T"; break;
        case 2:  sub = divS[juce::jlimit (0, 4, (int) v[0])]; break;
        case 3:  sub = tape[juce::jlimit (0, 2, (int) v[0])]; break;
        case 4:  sub = juce::String (v[0], 1); break;
        case 5:  sub = juce::String (v[0], 0) + "ms"; break;
        case 7:  sub = "WET " + juce::String (v[4] * 100.0f, 0) + "%"; break;
        case 8:  sub = "RISE " + juce::String (v[4], 1) + "x"; break;
        case 9:  sub = v[0] < 0.5f ? "NOISE" : v[0] < 1.5f ? "TONE" : "HYBRID"; break;
        case 10: { static const char* glitch[] = { "1/4", "1/8", "1/16", "1/32" }; sub = glitch[juce::jlimit (0, 3, (int) v[0])]; break; }
        default: sub = v[0] >= 600 ? "MEGA" : v[0] >= 450 ? "RADIO" : "LOW"; break;
    }
    label (g, effectName (type), { 14, 8, 150, 20 }, 17, text, true, juce::Justification::centredLeft);
    label (g, sub, { 14, 27, 150, 18 }, 15, dim, false, juce::Justification::centredLeft);
    const bool on = owner.proc.params.getRawParameterValue ("on" + juce::String (type))->load() > 0.5f;
    g.setColour (on ? effectColour (type) : line);
    g.fillEllipse ((float) getWidth() - 27, 11, 15, 15);
    label (g, "MIX", { 78, 45, 70, 18 }, 13, dim, false, juce::Justification::centredLeft);
    label (g, juce::String (juce::roundToInt (mix.getValue() * 100)) + "%", { 78, 64, 78, 22 }, 18, text, false, juce::Justification::centredLeft);
}

void ToneDrawEditor::Card::mouseDown (const juce::MouseEvent& e)
{
    if (e.position.x > (float) getWidth() - 50 && e.position.y < 55)
    {
        if (auto* p = owner.proc.params.getParameter ("on" + juce::String (type)))
            p->setValueNotifyingHost (p->getValue() > 0.5f ? 0.0f : 1.0f);
    }
    else
    {
        owner.effect = type;
        auto& rm = owner.proc.engine.regionManager();
        if (auto* r = rm.find (rm.selected)) if ((int) r->type != type) rm.selected = 0;
    }
    owner.changed();
}

void ToneDrawEditor::Canvas::paint (juce::Graphics& g)
{
    g.fillAll (bg);
    box (g, { 8, 10, 1640, 910 }, juce::Colour (0xff0b1427), line, 24);
    label (g, "YMY", { 42, 24, 180, 60 }, 56, yellow, true, juce::Justification::centredLeft);
    g.setColour (dim); g.fillRect (229.0f, 30.0f, 2.0f, 48.0f);
    label (g, juce::String (owner.input.getValue(), 1) + " dB", { 1190, 40, 100, 28 }, 21, text, false, juce::Justification::centredRight);
    juce::Path gear;
    gear.addStar ({ 1533, 55 }, 8, 10.0f, 14.0f);
    g.setColour (dim); g.fillPath (gear);
    g.setColour (bg); g.fillEllipse (1528, 50, 10, 10);
    g.setColour (dim); g.fillRect (1588.0f, 54.0f, 20.0f, 3.0f);
    g.setColour (line); g.fillRect (1440.0f, 680.0f, 1.0f, 200.0f);
    box (g, { 1462, 674, 166, 218 }, panel, line, 14);
    label (g, "OUTPUT", { 1462, 808, 166, 24 }, 19, dim);
    label (g, juce::String (owner.output.getValue(), 1) + " dB", { 1462, 842, 166, 28 }, 21, text);
}

void ToneDrawEditor::Canvas::mouseDown (const juce::MouseEvent& e)
{
    if (juce::Rectangle<float> (1512, 34, 42, 42).contains (e.position))
    {
        juce::PopupMenu m;
        m.addItem (1, juce::String::fromUTF8 ("Tamaño pequeño"));
        m.addItem (2, juce::String::fromUTF8 ("Tamaño normal"));
        m.addItem (3, juce::String::fromUTF8 ("Tamaño grande"));
        juce::Component::SafePointer<ToneDrawEditor> safe (&owner);
        m.showMenuAsync (juce::PopupMenu::Options(), [safe] (int r)
        {
            if (safe != nullptr && r > 0) safe->setScale (r == 1 ? 0.55f : r == 2 ? 0.67f : 0.9f);
        });
    }
    else if (juce::Rectangle<float> (1575, 34, 46, 42).contains (e.position))
        owner.setScale (owner.getWidth() > 950 ? 0.55f : 0.67f);
}

ToneDrawEditor::ToneDrawEditor (ToneDrawProcessor& p)
    : AudioProcessorEditor (p), proc (p), timeline (p, effect), side (p, effect, [this] { return timeline.grid(); })
{
    setLookAndFeel (&look);
    addAndMakeVisible (canvas);
    canvas.setBounds (0, 0, 1655, 950);
    canvas.addAndMakeVisible (timeline); timeline.setBounds (34, 98, 1151, 554);
    canvas.addAndMakeVisible (side);     side.setBounds (1204, 102, 430, 546);
    for (int t = 0; t < td::numEffects; ++t)
    {
        auto* c = cards.add (new Card (*this, t));
        canvas.addAndMakeVisible (c);
        const int column = t % 6;
        const int row = t / 6;
        c->setBounds (40 + column * 230, 673 + row * 108, 220, 98);
    }
    canvas.addAndMakeVisible (input);  input.setBounds (1300, 40, 190, 28);
    canvas.addAndMakeVisible (output); output.setBounds (1497, 692, 96, 96);
    output.setColour (juce::Slider::rotarySliderFillColourId, yellow);
    inAttach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.params, "in", input);
    outAttach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.params, "out", output);
    timeline.onChange = [this] { changed(); };
    side.onChange = [this] { timeline.repaint(); for (auto* c : cards) c->repaint(); };
    setWantsKeyboardFocus (true);
    setResizable (true, true);
    getConstrainer()->setFixedAspectRatio (1655.0 / 950.0);
    setResizeLimits (828, 475, 1655, 950);
    setScale (0.67f);
    startTimerHz (30);
}

ToneDrawEditor::~ToneDrawEditor() { setLookAndFeel (nullptr); }
void ToneDrawEditor::setScale (float s) { setSize (juce::roundToInt (1655 * s), juce::roundToInt (950 * s)); }
void ToneDrawEditor::resized() { canvas.setTransform (juce::AffineTransform::scale ((float) getWidth() / 1655.0f)); }

void ToneDrawEditor::changed()
{
    side.refresh();
    timeline.repaint();
    for (auto* c : cards) c->repaint();
}

void ToneDrawEditor::timerCallback()
{
    timeline.follow();
    for (auto* c : cards) c->repaint();
    canvas.repaint (1180, 30, 130, 50);
    canvas.repaint (1462, 800, 166, 80);
}

bool ToneDrawEditor::keyPressed (const juce::KeyPress& k)
{
    auto& rm = proc.engine.regionManager();
    const bool cmd = k.getModifiers().isCommandDown();
    if (k == juce::KeyPress::deleteKey || k == juce::KeyPress::backspaceKey) rm.remove (rm.selected);
    else if (cmd && k.getKeyCode() == 'Z') rm.undo();
    else if (cmd && k.getKeyCode() == 'Y') rm.redo();
    else if (cmd && k.getKeyCode() == 'D') rm.duplicate (rm.selected);
    else return false;
    changed();
    return true;
}
