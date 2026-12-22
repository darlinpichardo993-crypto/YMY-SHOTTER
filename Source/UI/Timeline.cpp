#include "Timeline.h"
using namespace ui;

namespace
{
const juce::Rectangle<float> toolRect (int i) { return { 17.0f + 62.0f * (float) i, 20, 50, 50 }; }
const juce::Rectangle<float> snapR { 672, 28, 90, 30 }, playR { 796, 28, 90, 30 }, undoR { 906, 28, 100, 30 },
                             redoR { 1020, 28, 100, 30 }, prevR { 17, 468, 46, 68 }, nextR { 1088, 468, 46, 68 };
}

Timeline::Timeline (ToneDrawProcessor& p, int& e) : proc (p), effect (e) {}

float Timeline::xOf (double t) const { return wave.getX() + (float) ((t - viewStart) / viewLen) * wave.getWidth(); }
double Timeline::timeAt (float x) const
{
    return juce::jmax (0.0, viewStart + (double) ((juce::jlimit (wave.getX(), wave.getRight(), x) - wave.getX()) / wave.getWidth()) * viewLen);
}
double Timeline::snapped (double t) const { return snap ? std::round (t / grid()) * grid() : t; }

void Timeline::follow()
{
    const auto& pos = proc.engine.position();
    const double t = pos.seconds.load();
    if (drag == none && pos.playing.load() && (t < viewStart || t > viewStart + viewLen))
        viewStart = std::floor (t / viewLen) * viewLen;
    repaint();
}

void Timeline::paint (juce::Graphics& g)
{
    box (g, getLocalBounds().toFloat().reduced (1), panel, line, 20);
    auto& rm = proc.engine.regionManager();
    const auto& w = proc.engine.waveform();
    const auto& pos = proc.engine.position();

    for (int i = 0; i < 4; ++i)
    {
        const auto r = toolRect (i);
        box (g, r, deep, i == tool ? yellow : line, 8, i == tool ? 2.0f : 1.0f);
        const auto c = r.getCentre();
        juce::Path p;
        if (i == pencil)      { p.addRoundedRectangle (-4, -13, 8, 19, 1); p.addTriangle (-4, 8, 4, 8, 0, 14); p.applyTransform (juce::AffineTransform::rotation (0.78f)); }
        else if (i == arrow)  { p.startNewSubPath (-7, -12); p.lineTo (9, 3); p.lineTo (2, 4); p.lineTo (6, 12); p.lineTo (2, 13); p.lineTo (-2, 6); p.lineTo (-7, 10); p.closeSubPath(); }
        else if (i == mover)  { p.addArrow ({ 0, 0, 0, -13 }, 2.5f, 9, 6); p.addArrow ({ 0, 0, 0, 13 }, 2.5f, 9, 6);
                                p.addArrow ({ 0, 0, -13, 0 }, 2.5f, 9, 6); p.addArrow ({ 0, 0, 13, 0 }, 2.5f, 9, 6); }
        else                  { p.addRoundedRectangle (-6, -13, 12, 24, 3); p.applyTransform (juce::AffineTransform::rotation (0.78f)); }
        g.setColour (i == tool ? yellow : text);
        g.fillPath (p, juce::AffineTransform::translation (c.x, c.y));
    }

    g.setColour (snap ? yellow : text); g.drawEllipse (snapR.getX() + 8, snapR.getCentreY() - 7, 14, 14, 2.5f);
    if (snap) g.fillEllipse (snapR.getX() + 11, snapR.getCentreY() - 4, 8, 8);
    label (g, "SNAP", snapR.withTrimmedLeft (30), 17, snap ? yellow : text, true);
    const bool previewing = proc.engine.isPreviewing();
    juce::Path tri; tri.addTriangle (playR.getX() + 8, 34, playR.getX() + 8, 52, playR.getX() + 24, 43);
    g.setColour (previewing ? yellow : text);
    if (previewing) g.fillRect (playR.getX() + 8, 36.0f, 14.0f, 14.0f); else g.fillPath (tri);
    label (g, previewing ? "STOP" : "PLAY", playR.withTrimmedLeft (30), 17, previewing ? yellow : text, true);
    label (g, juce::String::fromUTF8 ("\xe2\x86\xb6  UNDO"), undoR, 17, text, true);
    label (g, juce::String::fromUTF8 ("\xe2\x86\xb7  REDO"), redoR, 17, dim, true);

    g.setColour (deep); g.fillRect (wave);
    const double beat = 60.0 / pos.bpm.load();
    const int perBar = juce::jmax (1, pos.beatsPerBar.load());
    double step = beat;
    while (step / viewLen * wave.getWidth() < 120) step *= 2;
    for (double t = std::ceil (viewStart / step) * step; t < viewStart + viewLen; t += step)
    {
        const int beats = juce::roundToInt (t / beat);
        const float x = xOf (t);
        g.setColour (line); g.drawVerticalLine ((int) x, wave.getY() - 10, wave.getBottom());
        label (g, juce::String (beats / perBar + 1) + "." + juce::String (beats % perBar + 1), { x - 30, 78, 60, 22 }, 17, text);
    }

    // waveform bars
    g.setColour (dim);
    for (float x = wave.getX() + 3; x < wave.getRight() - 2; x += 7)
    {
        float peak = 0;
        const int a = (int) (timeAt (x) / WaveformData::binSeconds), b = (int) (timeAt (x + 7) / WaveformData::binSeconds);
        for (int i = a; i <= b; ++i) peak = juce::jmax (peak, w.peak (i));
        const float h = juce::jmax (1.0f, juce::jmin (1.0f, peak) * wave.getHeight() * 0.9f);
        g.fillRoundedRectangle (x, wave.getCentreY() - h / 2, 4, h, 2);
    }
    if (w.length.load() <= 0)
        label (g, juce::String::fromUTF8 ("Dale play en FL Studio para capturar la voz, luego dibuja sobre la palabra"),
               wave.withTrimmedBottom (160), 19, dim);

    for (const auto& r : rm.regions())
    {
        const float x0 = juce::jmax (wave.getX(), xOf (r.start)), x1 = juce::jmin (wave.getRight(), xOf (r.end));
        if (x1 <= x0) continue;
        const auto col = effectColour ((int) r.type).withMultipliedAlpha (r.enabled ? 1.0f : 0.35f);
        const juce::Rectangle<float> area (x0, wave.getY(), x1 - x0, wave.getHeight());
        const bool sel = r.id == rm.selected;
        g.setColour (col.withMultipliedAlpha (sel ? 0.32f : 0.22f)); g.fillRect (area);
        g.setColour (col); g.drawRect (area, sel ? 2.5f : 1.0f);
        if (sel)
            for (auto pt : { area.getTopLeft(), area.getTopRight(), area.getBottomLeft(), area.getBottomRight() })
                g.fillEllipse (juce::Rectangle<float> (13, 13).withCentre (pt));
        label (g, effectName ((int) r.type), area.withHeight (22).reduced (6, 0), 13, col, true, juce::Justification::centredLeft);
    }
    const float ph = xOf (pos.seconds.load());
    if (ph >= wave.getX() && ph <= wave.getRight()) { g.setColour (juce::Colours::white); g.fillRect (ph, wave.getY(), 1.5f, wave.getHeight()); }

    for (int lane = 0; lane < 3; ++lane) { g.setColour (line); g.fillRoundedRectangle (17, 406.0f + 12.0f * (float) lane, 1117, 6, 3); }
    for (const auto& r : rm.regions())
    {
        const float x0 = juce::jmax (wave.getX(), xOf (r.start)), x1 = juce::jmin (wave.getRight(), xOf (r.end));
        g.setColour (effectColour ((int) r.type));
        if (x1 > x0) g.fillRect (x0, 405.0f + 12.0f * (float) ((int) r.type % 3), x1 - x0, 8.0f);
    }

    box (g, { 17, 468, 1117, 68 }, deep, line, 10);
    label (g, "<", prevR, 30, text);  label (g, ">", nextR, 30, text);
    const double total = juce::jmax (w.length.load(), viewStart + viewLen, 30.0);
    g.setColour (dim);
    for (float x = strip.getX(); x < strip.getRight(); x += 4)
    {
        const int a = (int) ((x - strip.getX()) / strip.getWidth() * total / WaveformData::binSeconds);
        const int b = (int) ((x + 4 - strip.getX()) / strip.getWidth() * total / WaveformData::binSeconds);
        float peak = 0;
        for (int i = a; i <= b; ++i) peak = juce::jmax (peak, w.peak (i));
        const float h = juce::jmax (1.0f, juce::jmin (1.0f, peak) * 54);
        g.fillRect (x, strip.getCentreY() - h / 2, 2.0f, h);
    }
    box (g, { strip.getX() + (float) (viewStart / total) * strip.getWidth(), 470, (float) (viewLen / total) * strip.getWidth(), 64 },
         juce::Colours::white.withAlpha (0.08f), dim, 6, 2);
}

void Timeline::mouseDown (const juce::MouseEvent& e)
{
    auto& rm = proc.engine.regionManager();
    const auto p = e.position;
    drag = none;
    undoPushed = false;
    for (int i = 0; i < 4; ++i) if (toolRect (i).contains (p)) tool = (Tool) i;
    if (snapR.contains (p)) snap = ! snap;
    if (playR.contains (p)) proc.engine.setPreview (! proc.engine.isPreviewing(), viewStart);
    if (undoR.contains (p)) rm.undo();
    if (redoR.contains (p)) rm.redo();
    if (prevR.contains (p)) viewStart = juce::jmax (0.0, viewStart - viewLen / 2);
    if (nextR.contains (p)) viewStart = juce::jmin (td::captureSeconds - viewLen, viewStart + viewLen / 2);
    if (strip.contains (p)) { drag = overview; mouseDrag (e); return; }

    if (wave.expanded (8, 8).contains (p))
    {
        uint32_t hit = 0;
        Drag kind = none;
        for (auto it = rm.regions().rbegin(); it != rm.regions().rend() && hit == 0; ++it)
        {
            const float x0 = xOf (it->start), x1 = xOf (it->end);
            const bool mine = it->id == rm.selected || tool != pencil || (int) it->type == effect;
            if (std::abs (p.x - x0) < 9)                  { hit = it->id; kind = left; }
            else if (std::abs (p.x - x1) < 9)             { hit = it->id; kind = right; }
            else if (mine && p.x > x0 && p.x < x1)        { hit = it->id; kind = body; }
        }
        const double t = timeAt (p.x);
        if (hit != 0)
        {
            rm.selected = hit;
            const auto* r = rm.find (hit);
            effect = (int) r->type;
            grabOffset = t - r->start;
            if (tool == eraser) rm.remove (hit);
            else drag = kind;
        }
        else if (tool == pencil)
        {
            anchor = snapped (t);
            const auto id = rm.create ((td::EffectType) effect, anchor, anchor + 0.02);
            if (auto* r = rm.find (id)) { r->p = proc.drafts[(size_t) effect]; rm.commit(); drag = createEnd; }
        }
        else rm.selected = 0;
    }
    if (onChange) onChange();
    repaint();
}

void Timeline::mouseDrag (const juce::MouseEvent& e)
{
    auto& rm = proc.engine.regionManager();
    if (drag == overview)
    {
        const double total = juce::jmax (proc.engine.waveform().length.load(), viewStart + viewLen, 30.0);
        viewStart = juce::jlimit (0.0, td::captureSeconds - viewLen,
                                  (double) ((e.position.x - strip.getX()) / strip.getWidth()) * total - viewLen / 2);
        repaint();
        return;
    }
    auto* r = rm.find (rm.selected);
    if (drag == none || r == nullptr || e.getDistanceFromDragStart() < 3) return;
    if (drag != createEnd && ! undoPushed) { rm.beginEdit(); undoPushed = true; r = rm.find (rm.selected); }
    const double t = timeAt (e.position.x);
    if (drag == createEnd)  { const double u = snapped (t); rm.resize (r->id, juce::jmin (anchor, u), juce::jmax (anchor, u)); }
    else if (drag == left)  rm.resize (r->id, juce::jmin (snapped (t), r->end - 0.02), r->end);
    else if (drag == right) rm.resize (r->id, r->start, juce::jmax (snapped (t), r->start + 0.02));
    else                    rm.move (r->id, snapped (t - grabOffset));
    repaint();
}

void Timeline::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& d)
{
    if (e.mods.isCommandDown())
    {
        const double at = timeAt (e.position.x), ratio = (at - viewStart) / viewLen;
        viewLen = juce::jlimit (1.0, 60.0, viewLen * (d.deltaY > 0 ? 0.8 : 1.25));
        viewStart = juce::jmax (0.0, at - ratio * viewLen);
    }
    else
        viewStart = juce::jlimit (0.0, td::captureSeconds - viewLen, viewStart - (double) (d.deltaY + d.deltaX) * viewLen * 0.3);
    repaint();
}
