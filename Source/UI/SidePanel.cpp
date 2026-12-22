#include "SidePanel.h"
using namespace ui;

namespace
{
struct Spec { const char* name; int index; float lo, hi, step; };   // index 6 = mix, 7/8 = fades
const std::vector<Spec>& specs (int t)
{
    static const std::vector<Spec> s[11] = {
        { { "Feedback", 1, 0, 0.95f, 0.01f }, { "Low-pass Hz", 3, 500, 16000, 10 }, { "High-pass Hz", 4, 20, 2000, 10 }, { "Free time ms (0 = sync)", 5, 0, 2000, 1 } },
        { { "Gain dB", 1, -18, 12, 0.1f }, { "Swell fade-in", 2, 0, 1, 0.01f }, { "Swell fade-out", 3, 0, 0.5f, 0.01f } },
        { { "Gate", 1, 0.05f, 1, 0.01f }, { "Pattern", 2, 0, 3, 1 }, { "Pitch (st)", 3, -12, 12, 1 } },
        { { "Ramp seconds", 1, 0.05f, 4, 0.01f } },
        { { "Pitch (st)", 0, -24, 0, 0.1f }, { "Formant (st)", 1, -12, 12, 0.1f }, { "Saturation", 2, 0, 1, 0.01f }, { "Low shelf dB", 3, -12, 12, 0.1f }, { "Sub", 4, 0, 1, 0.01f } },
        { { "Left ms", 0, 2, 50, 0.1f }, { "Right ms", 1, 2, 50, 0.1f }, { "Detune cents", 2, 0, 40, 0.1f }, { "Width", 3, 0, 1, 0.01f }, { "Modulation", 4, 0, 1, 0.01f }, { "Timing variation", 5, 0, 1, 0.01f } },
        { { "High-pass Hz", 0, 100, 1500, 1 }, { "Low-pass Hz", 1, 1500, 8000, 10 }, { "Drive", 2, 0, 1, 0.01f }, { "Resonance", 3, 0.5f, 6, 0.01f } },
        { { "Room size", 0, 0.1f, 1, 0.01f }, { "Damping", 1, 0, 0.98f, 0.01f }, { "Width", 2, 0, 1, 0.01f }, { "Pre-delay ms", 3, 0, 250, 1 }, { "Wet", 4, 0, 1, 0.01f }, { "Decay", 5, 0.1f, 0.96f, 0.01f } },
        { { "Room size", 0, 0.1f, 1, 0.01f }, { "Damping", 1, 0, 0.98f, 0.01f }, { "Width", 2, 0, 1, 0.01f }, { "Pre-delay ms", 3, 0, 250, 1 }, { "Rise curve", 4, 0.25f, 4, 0.05f }, { "Decay", 5, 0.1f, 0.96f, 0.01f } },
        { { "Mode", 0, 0, 2, 1 }, { "Start Hz", 1, 20, 4000, 1 }, { "End Hz", 2, 20, 12000, 1 }, { "Noise mix", 3, 0, 1, 0.01f }, { "Level", 4, 0, 1, 0.01f }, { "Curve", 5, 0.25f, 4, 0.05f } },
        { { "Division", 0, 0, 3, 1 }, { "Gate", 1, 0.05f, 1, 0.01f }, { "Probability", 2, 0, 1, 0.01f }, { "Bit depth", 3, 4, 16, 1 }, { "Rate reduction", 4, 1, 32, 1 }, { "Pattern", 5, 0, 3, 1 } } };
    return s[t];
}
// big knob: parameter, range and caption per effect
const Spec mainKnob[11] = { { "TIME", 0, 0, 4, 1 }, { "LENGTH", 0, 0.25f, 4, 0.25f }, { "LENGTH", 0, 0, 4, 1 }, { "RAMP", 1, 0.05f, 4, 0.05f },
                           { "PITCH", 0, -24, 0, 1 }, { "DETUNE", 2, 0, 40, 1 }, { "TONE", 1, 1500, 8000, 100 },
                           { "ROOM", 0, 0.1f, 1, 0.01f }, { "RISE", 4, 0.25f, 4, 0.05f },
                           { "SWEEP", 2, 20, 12000, 10 }, { "RATE", 4, 1, 32, 1 } };

juce::StringArray choices (int t)
{
    switch (t)
    {
        case 0:  return { "1/4", "1/8", "1/8.", "1/16", "1/16." };
        case 1:  return { "1/2 T", "1 T", "2 T", "4 T" };
        case 2:  return { "1/4", "1/8", "1/16", "1/32", "BUILD" };
        case 3:  return { "STOP", "START", "HALF" };
        case 7:  return { "ROOM", "HALL", "PLATE" };
        case 8:  return { "SHORT", "MED", "LONG" };
        case 9:  return { "NOISE", "TONE", "HYBRID" };
        case 10: return { "1/4", "1/8", "1/16", "1/32" };
        case 4:  return { "-5", "-7", "-12", "-24" };
        case 5:  return { "TIGHT", "WIDE", "LUSH" };
        default: return { "LOW", "RADIO", "MEGA" };
    }
}
juce::String mainText (int t, const std::array<float, td::numParams>& p)
{
    if (t == 0 || t == 2) return choices (t)[juce::jlimit (0, 4, (int) p[0])];
    if (t == 1) return juce::String (p[0], 2) + " T";
    if (t == 3) return juce::String (p[1], 2) + "s";
    if (t == 4) return juce::String (p[0], 0);
    if (t == 7) return juce::String (p[4] * 100.0f, 0) + "%";
    if (t == 8) return juce::String (p[4], 1) + "x";
    if (t == 9) return juce::String (p[2], 0) + "Hz";
    if (t == 10) return juce::String (p[4], 0) + "x";
    if (t == 5) return juce::String (p[2], 0) + "c";
    return juce::String (p[1] / 1000.0f, 1) + "k";
}
const juce::Rectangle<float> tabR (int i) { return { 14.0f + 134.0f * (float) i, 22, 134, 56 }; }
const juce::Rectangle<float> modeR { 214, 100, 120, 38 }, toggleR { 362, 105, 48, 28 }, rowR { 18, 150, 395, 56 },
                             knobR { 90, 250, 250, 250 }, minusR { 175, 458, 40, 40 }, plusR { 232, 458, 40, 40 },
                             nudgeL { 30, 455, 80, 44 }, nudgeR { 320, 455, 80, 44 };
const juce::Rectangle<float> actionR (int i) { return { 30, 170.0f + 66.0f * (float) i, 370, 50 }; }
const char* actions[] = { "Duplicar región", "Borrar región", "Borrar todas las regiones", "Borrar audio capturado" };
}

SidePanel::SidePanel (ToneDrawProcessor& p, int& e, std::function<double()> g) : proc (p), effect (e), grid (std::move (g)) {}

td::EffectRegion* SidePanel::target() const
{
    auto& rm = proc.engine.regionManager();
    auto* r = rm.find (rm.selected);
    return r != nullptr && (int) r->type == effect ? r : nullptr;
}
std::array<float, td::numParams> SidePanel::values() const
{
    if (auto* r = target()) return r->p;
    return proc.drafts[(size_t) effect];
}
void SidePanel::setValue (int index, float v, bool newUndoStep)
{
    auto& rm = proc.engine.regionManager();
    if (target() != nullptr)
    {
        if (newUndoStep) rm.beginEdit();
        auto* r = target();
        if (index < 6) r->p[(size_t) index] = v;
        else if (index == 6) r->mix = v;
        else if (index == 7) r->fadeIn = v;
        else r->fadeOut = v;
        rm.commit();
    }
    if (index < 6) proc.drafts[(size_t) effect][(size_t) index] = v;
    repaint();
    if (onChange) onChange();
}

void SidePanel::refresh()
{
    sliders.clear();
    names.clear();
    if (tab == 1)
    {
        auto list = specs (effect);
        if (target() != nullptr)
            list.insert (list.end(), { { "Region mix", 6, 0, 1, 0.01f }, { "Fade-in (s)", 7, 0, 0.5f, 0.001f }, { "Fade-out (s)", 8, 0, 0.5f, 0.001f } });
        float y = 148;
        for (const auto& s : list)
        {
            auto* sl = sliders.add (new juce::Slider (juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight));
            sl->setTextBoxStyle (juce::Slider::TextBoxRight, false, 70, 24);
            sl->setRange (s.lo, s.hi, s.step);
            auto* r = target();
            sl->setValue (s.index < 6 ? values()[(size_t) s.index] : s.index == 6 ? r->mix : s.index == 7 ? r->fadeIn : r->fadeOut,
                          juce::dontSendNotification);
            const int index = s.index;
            sl->onDragStart = [this] { if (target() != nullptr) proc.engine.regionManager().beginEdit(); };
            sl->onValueChange = [this, sl, index] { setValue (index, (float) sl->getValue(), false); };
            const float h = 380.0f / (float) juce::jmax (7, (int) list.size());
            sl->setBounds (20, (int) (y + h * 0.42f), 395, (int) (h * 0.58f));
            addAndMakeVisible (sl);
            names.add (s.name);
            y += h;
        }
    }
    repaint();
}

void SidePanel::paint (juce::Graphics& g)
{
    box (g, getLocalBounds().toFloat().reduced (1), panel, line, 20);
    box (g, { 14, 20, 402, 60 }, deep, line, 12);
    const char* tabs[] = { "PRESETS", "EDIT", "MORE" };
    for (int i = 0; i < 3; ++i)
    {
        if (i == tab) box (g, tabR (i).reduced (1), panel, yellow, 12, 2);
        label (g, tabs[i], tabR (i), 18, i == tab ? yellow : dim, true);
    }
    const auto p = values();
    label (g, effectName (effect), { 18, 100, 190, 38 }, 30, text, true, juce::Justification::centredLeft);
    label (g, "FX +", { 206, 106, 56, 26 }, 14, yellow, true);
    if (effect == 0 || effect == 2)
    {
        const bool second = effect == 0 ? p[2] > 0.5f : p[4] > 0.5f;
        box (g, modeR, deep, line, 19);
        label (g, effect == 0 ? "MONO" : "LOOP", modeR.withWidth (60), 15, second ? dim : text, true);
        label (g, effect == 0 ? "PING" : "TRIG", modeR.withTrimmedLeft (60), 15, second ? text : dim, true);
    }
    else
    {
        box (g, modeR, deep, line, 19);
        label (g, "MORE FX  +", modeR, 15, yellow, true);
    }
    auto* r = target();
    const bool on = r != nullptr ? r->enabled : proc.params.getRawParameterValue ("on" + juce::String (effect))->load() > 0.5f;
    box (g, toggleR, on ? yellow : line, on ? yellow : line, 14);
    g.setColour (deep); g.fillEllipse (on ? toggleR.getRight() - 25 : toggleR.getX() + 3, toggleR.getY() + 3, 22, 22);

    if (tab == 0)
    {
        const auto items = choices (effect);
        box (g, rowR, deep, line, 12);
        const float w = rowR.getWidth() / (float) items.size();
        for (int i = 0; i < items.size(); ++i)
        {
            const juce::Rectangle<float> c (rowR.getX() + w * (float) i, rowR.getY(), w, rowR.getHeight());
            const bool sel = ((effect == 0 || effect == 2 || effect == 3 || effect == 9 || effect == 10) && (int) p[0] == i)
                          || (effect == 1 && std::abs (p[0] - std::pow (2.0f, (float) i - 1)) < 0.01f)
                          || (effect == 7 && std::abs (p[0] - (i == 0 ? 0.35f : i == 1 ? 0.72f : 0.88f)) < 0.03f)
                          || (effect == 8 && std::abs (p[4] - (i == 0 ? 2.5f : i == 1 ? 1.5f : 0.8f)) < 0.1f);
            if (sel) box (g, c.reduced (4), juce::Colour (0xff2b2a1c), juce::Colour (0xff2b2a1c), 8);
            label (g, items[i], c, 17, sel ? yellow : text);
        }
        box (g, { 12, 225, 406, 312 }, deep, line, 14);
        const auto spec = mainKnob[effect];
        const float amount = (p[(size_t) spec.index] - spec.lo) / (spec.hi - spec.lo);
        arc (g, knobR.getCentre(), 118, amount, 18, yellow);
        const float a = -2.36f + 4.72f * juce::jlimit (0.0f, 1.0f, amount);
        g.setColour (juce::Colours::white);
        g.fillEllipse (juce::Rectangle<float> (30, 30).withCentre (knobR.getCentre().getPointOnCircumference (118, a)));
        label (g, mainText (effect, p), { 90, 340, 250, 60 }, 52, juce::Colours::white);
        label (g, spec.name, { 90, 400, 250, 26 }, 17, dim);
        box (g, minusR, panel, line, 8); box (g, plusR, panel, line, 8);
        label (g, "-", minusR, 30, text); label (g, "+", plusR, 30, text);
        label (g, juce::String::fromUTF8 ("\xe2\x86\x90 L"), nudgeL, 20, dim);
        label (g, juce::String::fromUTF8 ("R \xe2\x86\x92"), nudgeR, 20, dim);
    }
    else if (tab == 1)
    {
        for (int i = 0; i < sliders.size(); ++i)
            label (g, names[i], { 30, (float) sliders[i]->getY() - 20, 380, 20 }, 15, dim, false, juce::Justification::centredLeft);
    }
    else
        for (int i = 0; i < 4; ++i)
        {
            box (g, actionR (i), deep, line, 10);
            label (g, juce::String::fromUTF8 (actions[i]), actionR (i), 18, text);
        }
}

void SidePanel::mouseDown (const juce::MouseEvent& e)
{
    const auto pos = e.position;
    auto& rm = proc.engine.regionManager();
    knobDrag = false;
    for (int i = 0; i < 3; ++i) if (tabR (i).contains (pos)) { tab = i; refresh(); return; }
    const auto p = values();
    if (juce::Rectangle<float> (18, 100, 190, 40).contains (pos))
    {
        juce::PopupMenu menu;
        for (int i = 0; i < td::numEffects; ++i) menu.addItem (i + 1, effectName (i), true, i == effect);
        menu.showMenuAsync (juce::PopupMenu::Options(), [this] (int result)
        {
            if (result > 0 && result <= td::numEffects) { effect = result - 1; refresh(); if (onChange) onChange(); }
        });
        return;
    }
    if (modeR.contains (pos) && effect != 0 && effect != 2)
    {
        juce::PopupMenu menu;
        for (int i = 0; i < td::numEffects; ++i) menu.addItem (i + 1, effectName (i), true, i == effect);
        menu.showMenuAsync (juce::PopupMenu::Options(), [this] (int result)
        {
            if (result > 0 && result <= td::numEffects) { effect = result - 1; refresh(); if (onChange) onChange(); }
        });
        return;
    }
    if ((effect == 0 || effect == 2) && modeR.contains (pos))
        setValue (effect == 0 ? 2 : 4, pos.x > modeR.getCentreX() ? 1.0f : 0.0f, true);
    else if (toggleR.contains (pos))
    {
        if (target() != nullptr) { rm.beginEdit(); target()->enabled = ! target()->enabled; rm.commit(); }
        else if (auto* par = proc.params.getParameter ("on" + juce::String (effect)))
            par->setValueNotifyingHost (par->getValue() > 0.5f ? 0.0f : 1.0f);
    }
    else if (tab == 0)
    {
        const auto spec = mainKnob[effect];
        const auto items = choices (effect);
        if (rowR.contains (pos))
        {
            const int i = juce::jlimit (0, items.size() - 1, (int) ((pos.x - rowR.getX()) / rowR.getWidth() * (float) items.size()));
            if (effect == 1) setValue (0, std::pow (2.0f, (float) i - 1), true);
            else if (effect == 4) setValue (0, (float) items[i].getIntValue(), true);
            else if (effect == 5)
            {
                const float set[3][3] = { { 8, 12, 5 }, { 14, 23, 10 }, { 22, 34, 18 } };
                setValue (0, set[i][0], true); setValue (1, set[i][1], false); setValue (2, set[i][2], false);
            }
            else if (effect == 6)
            {
                const float set[3][3] = { { 350, 3200, 0.3f }, { 500, 4500, 0.15f }, { 700, 3000, 0.8f } };
                setValue (0, set[i][0], true); setValue (1, set[i][1], false); setValue (2, set[i][2], false);
            }
            else if (effect == 7)
            {
                const float set[3][6] = { { 0.35f, 0.70f, 0.72f, 8, 0.25f, 0.65f },
                                          { 0.72f, 0.35f, 1.00f, 28, 0.35f, 0.78f },
                                          { 0.88f, 0.22f, 0.85f, 42, 0.45f, 0.84f } };
                for (int k = 0; k < 6; ++k) setValue (k, set[i][k], k == 0);
            }
            else if (effect == 8)
            {
                const float curve[] = { 2.5f, 1.5f, 0.8f };
                setValue (4, curve[i], true);
            }
            else setValue (0, (float) i, true);
        }
        else if (minusR.contains (pos) || plusR.contains (pos))
            setValue (spec.index, juce::jlimit (spec.lo, spec.hi, p[(size_t) spec.index] + (plusR.contains (pos) ? spec.step : -spec.step)), true);
        else if ((nudgeL.contains (pos) || nudgeR.contains (pos)) && target() != nullptr)
        {
            rm.beginEdit();
            rm.move (rm.selected, target()->start + (nudgeR.contains (pos) ? grid() : -grid()));
        }
        else if (knobR.contains (pos))
        {
            knobDrag = true;
            dragStart = p[(size_t) spec.index];
            if (target() != nullptr) rm.beginEdit();
        }
    }
    else if (tab == 2)
    {
        if (actionR (0).contains (pos)) rm.duplicate (rm.selected);
        if (actionR (1).contains (pos)) rm.remove (rm.selected);
        if (actionR (2).contains (pos)) rm.clear();
        if (actionR (3).contains (pos)) proc.clearCapture();
    }
    repaint();
    if (onChange) onChange();
}

void SidePanel::mouseDrag (const juce::MouseEvent& e)
{
    if (! knobDrag) return;
    const auto spec = mainKnob[effect];
    float v = dragStart - (float) e.getDistanceFromDragStartY() / 200.0f * (spec.hi - spec.lo);
    v = spec.lo + std::round ((v - spec.lo) / spec.step) * spec.step;
    setValue (spec.index, juce::jlimit (spec.lo, spec.hi, v), false);
}
