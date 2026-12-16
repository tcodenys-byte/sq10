#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "ByteLookAndFeel.h"
#include "Sequencer.h"

namespace sq10
{

//==============================================================================
// Charcoal button with an orange LED bar and an optional orange caption below.
class BarButton : public juce::Button
{
public:
    BarButton (juce::String text, juce::String captionText = {}, bool latching = false)
        : juce::Button (text), caption (std::move (captionText))
    {
        setClickingTogglesState (latching);
    }

    void setLit (bool l)              { if (l != litOverride) { litOverride = l; repaint(); } }
    void setCaption (juce::String c)  { if (c != caption) { caption = std::move (c); repaint(); } }
    void setTextSize (float s)        { textSize = s; repaint(); }
    void setTextColour (juce::Colour c) { textColour = c; repaint(); }

    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        using namespace juce;
        auto b = getLocalBounds().toFloat();
        Rectangle<float> capArea;
        if (caption.isNotEmpty())
            capArea = b.removeFromBottom (14.0f);

        auto body = b.reduced (1.0f, 1.0f).withTrimmedBottom (2.0f);
        g.setColour (Colours::black.withAlpha (0.28f));
        g.fillRoundedRectangle (body.translated (0.0f, 2.0f), 4.0f);

        const auto top = down ? Colour (0xff2c2c2c) : (over ? Colour (0xff505050) : Colour (0xff474747));
        g.setGradientFill (ColourGradient (top, body.getX(), body.getY(),
                                           Colour (0xff222222), body.getX(), body.getBottom(), false));
        g.fillRoundedRectangle (body, 4.0f);
        g.setColour (Colours::black.withAlpha (0.65f));
        g.drawRoundedRectangle (body.reduced (0.5f), 4.0f, 1.0f);
        g.setColour (Colours::white.withAlpha (0.08f));
        g.drawLine (body.getX() + 4.0f, body.getY() + 1.5f, body.getRight() - 4.0f, body.getY() + 1.5f, 1.0f);

        const bool lit = getToggleState() || down || litOverride;
        auto bar = Rectangle<float> (body.getX() + body.getWidth() * 0.14f, body.getBottom() - 7.0f,
                                     body.getWidth() * 0.72f, 3.0f);
        if (lit)
        {
            g.setColour (colours::orange.withAlpha (0.35f));
            g.fillRoundedRectangle (bar.expanded (2.0f, 1.5f), 2.5f);
        }
        g.setColour (lit ? colours::orange.brighter (0.15f) : colours::orange.withAlpha (0.38f));
        g.fillRoundedRectangle (bar, 1.5f);

        g.setColour (textColour);
        g.setFont (uiFont (textSize));
        g.drawFittedText (getButtonText(), body.withTrimmedBottom (8.0f).toNearestInt(), Justification::centred, 1, 0.8f);

        if (caption.isNotEmpty())
        {
            g.setColour (colours::orange);
            g.setFont (uiFont (9.5f));
            g.drawText (caption, capArea, Justification::centred);
        }
    }

private:
    juce::String caption;
    bool litOverride = false;
    float textSize = 10.5f;
    juce::Colour textColour { 0xfff2efe8 };
};

//==============================================================================
// Black LCD with one or more lines of orange monospace text.
class Lcd : public juce::Component
{
public:
    explicit Lcd (std::function<juce::StringArray()> fn, float size = 15.0f, bool rule = false)
        : textFn (std::move (fn)), fontSize (size), drawRule (rule) {}

    std::function<void()> onClick;

    void refresh()
    {
        auto t = textFn ? textFn() : juce::StringArray();
        if (t != lines) { lines = t; repaint(); }
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (onClick && e.mouseWasClicked()) onClick();
    }

    void paint (juce::Graphics& g) override
    {
        using namespace juce;
        auto b = getLocalBounds().toFloat();
        g.setColour (Colours::white.withAlpha (0.45f));
        g.drawRoundedRectangle (b.translated (0.0f, 1.0f).reduced (0.5f), 5.0f, 1.0f);
        g.setColour (colours::lcdBg);
        g.fillRoundedRectangle (b.reduced (0.5f), 5.0f);
        g.setColour (Colour (0xff2a2a2a));
        g.drawRoundedRectangle (b.reduced (1.0f), 5.0f, 1.0f);

        auto inner = getLocalBounds().reduced (8, 3);
        const int n = jmax (1, lines.size());
        const int lh = inner.getHeight() / n;
        g.setFont (lcdFont (fontSize));
        for (int i = 0; i < lines.size(); ++i)
        {
            auto r = inner.removeFromTop (lh);
            g.setColour (colours::lcdText);
            g.drawFittedText (lines[i], r, Justification::centred, 1, 0.6f);
            if (drawRule && i < lines.size() - 1)
            {
                g.setColour (colours::lcdText.withAlpha (0.6f));
                g.fillRect ((float) inner.getX() + 6.0f, (float) r.getBottom(), (float) inner.getWidth() - 12.0f, 1.0f);
            }
        }
    }

private:
    std::function<juce::StringArray()> textFn;
    juce::StringArray lines;
    float fontSize;
    bool drawRule;
};

//==============================================================================
// A strip of 12 LCD cells, one per step, with the current step highlighted.
class LcdStrip : public juce::Component
{
public:
    LcdStrip (std::function<juce::String (int)> fn, std::function<bool()> activeFn)
        : textFn (std::move (fn)), isActive (std::move (activeFn))
    {
        setInterceptsMouseClicks (false, false);
    }

    void refresh (int highlightIndex)
    {
        bool changed = highlightIndex != highlight;
        highlight = highlightIndex;
        const bool act = isActive ? isActive() : true;
        changed |= act != active;
        active = act;
        for (int i = 0; i < kNumSteps; ++i)
        {
            auto t = textFn (i);
            if (t != cells[(size_t) i]) { cells[(size_t) i] = t; changed = true; }
        }
        if (changed) repaint();
    }

    void paint (juce::Graphics& g) override
    {
        using namespace juce;
        auto b = getLocalBounds().toFloat();
        g.setColour (Colours::white.withAlpha (0.45f));
        g.drawRoundedRectangle (b.translated (0.0f, 1.0f).reduced (0.5f), 5.0f, 1.0f);
        g.setColour (colours::lcdBg);
        g.fillRoundedRectangle (b.reduced (0.5f), 5.0f);

        const float cw = b.getWidth() / (float) kNumSteps;
        g.setFont (lcdFont (13.5f));
        for (int i = 0; i < kNumSteps; ++i)
        {
            auto cell = Rectangle<float> (b.getX() + cw * (float) i, b.getY(), cw, b.getHeight());
            if (i > 0)
            {
                g.setColour (Colour (0xff262626));
                g.fillRect (cell.getX(), cell.getY() + 4.0f, 1.0f, cell.getHeight() - 8.0f);
            }
            const bool hl = i == highlight && active;
            if (hl)
            {
                g.setColour (colours::lcdText.withAlpha (0.14f));
                g.fillRoundedRectangle (cell.reduced (2.0f, 3.0f), 3.0f);
                g.setColour (colours::lcdText);
                g.fillRect (cell.getX() + 8.0f, cell.getBottom() - 4.0f, cell.getWidth() - 16.0f, 1.5f);
            }
            g.setColour (! active ? colours::lcdText.withAlpha (0.25f)
                                  : (hl ? colours::lcdText.brighter (0.3f) : colours::lcdText.withAlpha (0.8f)));
            g.drawFittedText (cells[(size_t) i], cell.reduced (2.0f, 0.0f).toNearestInt(), Justification::centred, 1, 0.6f);
        }
    }

private:
    std::function<juce::String (int)> textFn;
    std::function<bool()> isActive;
    std::array<juce::String, kNumSteps> cells;
    int highlight = -1;
    bool active = true;
};

//==============================================================================
// Coloured square pad with a label underneath.
class Pad : public juce::Component, public juce::SettableTooltipClient
{
public:
    Pad (juce::String text, juce::Colour c) : label (std::move (text)), colour (c) {}

    std::function<void()> onClick;
    std::function<void()> onRightClick;

    void setColour (juce::Colour c)       { if (c != colour) { colour = c; repaint(); } }
    void setLabel (juce::String t)        { if (t != label) { label = std::move (t); repaint(); } }
    void setSelected (bool s)             { if (s != selected) { selected = s; repaint(); } }
    void setLit (bool l)                  { if (l != lit) { lit = l; repaint(); } }
    void setDimmed (bool d)               { if (d != dimmed) { dimmed = d; repaint(); } }

    void mouseDown (const juce::MouseEvent& e) override
    {
        pressed = true; repaint();
        if (e.mods.isPopupMenu()) { if (onRightClick) onRightClick(); }
        else if (onClick) onClick();
    }
    void mouseUp (const juce::MouseEvent&) override { pressed = false; repaint(); }

    void paint (juce::Graphics& g) override
    {
        using namespace juce;
        auto b = getLocalBounds().toFloat();
        auto text = b.removeFromBottom (15.0f);
        auto body = b.reduced (2.0f);

        g.setColour (Colours::black.withAlpha (0.18f));
        g.fillRoundedRectangle (body.translated (0.0f, 2.5f), 5.0f);
        g.setColour (Colour (0xfff4f1ea));
        g.fillRoundedRectangle (body, 5.0f);

        auto face = body.reduced (3.0f).translated (0.0f, pressed ? 1.0f : 0.0f);
        Colour c = dimmed ? colour.withSaturation (0.12f).withMultipliedBrightness (0.85f) : colour;
        if (lit) c = c.brighter (0.35f);
        g.setGradientFill (ColourGradient (c.brighter (0.12f), face.getX(), face.getY(),
                                           c.darker (0.12f), face.getX(), face.getBottom(), false));
        g.fillRoundedRectangle (face, 3.5f);
        g.setColour (Colours::black.withAlpha (0.25f));
        g.drawRoundedRectangle (face, 3.5f, 1.0f);
        if (lit)
        {
            g.setColour (Colours::white.withAlpha (0.35f));
            g.drawRoundedRectangle (face.reduced (2.0f), 2.5f, 1.5f);
        }

        g.setFont (uiFont (9.5f));
        if (selected)
        {
            const float tw = (float) GlyphArrangement::getStringWidthInt (g.getCurrentFont(), label) + 12.0f;
            auto tag = Rectangle<float> (text.getCentreX() - tw * 0.5f, text.getY() + 1.0f, tw, 13.0f);
            g.setColour (colours::orange);
            g.fillRoundedRectangle (tag, 2.0f);
            g.setColour (Colours::white);
        }
        else
        {
            g.setColour (colours::text);
        }
        g.drawText (label, text, Justification::centred);
    }

private:
    juce::String label;
    juce::Colour colour;
    bool selected = false, lit = false, dimmed = false, pressed = false;
};

//==============================================================================
// Step pad bound to a step's ON / REST / SKIP parameter.
class StepPad : public Pad
{
public:
    explicit StepPad (juce::RangedAudioParameter& param)
        : Pad ("ON", colours::padBlue),
          attachment (param, [this] (float v) { setValue (juce::roundToInt (v)); }, nullptr)
    {
        onClick      = [this] { attachment.setValueAsCompleteGesture ((float) ((value + 1) % 3)); };
        onRightClick = [this] { attachment.setValueAsCompleteGesture ((float) (value == SwSkip ? SwOn : SwSkip)); };
        attachment.sendInitialUpdate();
        setTooltip ("Click: ON > REST > SKIP.  Right-click: SKIP");
    }

private:
    void setValue (int v)
    {
        value = v;
        setLabel (stepSwitchNames()[v]);
        setColour (v == SwOn ? colours::padBlue : (v == SwRest ? colours::padRed : colours::padOlive));
        setDimmed (v == SwSkip);
    }

    static const juce::StringArray& stepSwitchNames()
    {
        static const juce::StringArray n { "ON", "REST", "SKIP" };
        return n;
    }

    juce::ParameterAttachment attachment;
    int value = 0;
};

//==============================================================================
// Patchable jack. The panel handles the drag gesture so cables can cross components.
class PatchJack : public juce::Component
{
public:
    PatchJack (juce::String text, int jackIndex) : label (std::move (text)), index (jackIndex)
    {
        setMouseCursor (juce::MouseCursor::DraggingHandCursor);
    }

    std::function<void (PatchJack&, const juce::MouseEvent&)> onDragStart, onDragMove, onDragEnd, onDoubleClick;

    int getIndex() const noexcept { return index; }
    juce::Point<float> socketCentre() const { return { (float) getWidth() * 0.5f, socketY() }; }

    void setActivity (float v)
    {
        v = juce::jlimit (0.0f, 1.0f, v);
        if (std::abs (v - activity) > 0.02f) { activity = v; repaint(); }
    }
    void setHighlighted (bool h) { if (h != highlighted) { highlighted = h; repaint(); } }

    void mouseDown (const juce::MouseEvent& e) override        { if (onDragStart) onDragStart (*this, e); }
    void mouseDrag (const juce::MouseEvent& e) override        { if (onDragMove) onDragMove (*this, e); }
    void mouseUp (const juce::MouseEvent& e) override          { if (onDragEnd) onDragEnd (*this, e); }
    void mouseDoubleClick (const juce::MouseEvent& e) override { if (onDoubleClick) onDoubleClick (*this, e); }

    void paint (juce::Graphics& g) override
    {
        using namespace juce;
        const Point<float> c (socketCentre());
        const float r = jmin ((float) getWidth() * 0.5f, socketY()) * 0.78f;

        if (highlighted)
        {
            g.setColour (colours::orange.withAlpha (0.35f));
            g.fillEllipse (c.x - r * 1.35f, c.y - r * 1.35f, r * 2.7f, r * 2.7f);
        }

        Path nut;
        nut.addPolygon (c, 6, r, 0.0f);
        g.setColour (Colours::black.withAlpha (0.25f));
        g.fillPath (nut, AffineTransform::translation (0.0f, 2.0f));
        g.setGradientFill (ColourGradient (Colour (0xfff4f4f4), c.x - r, c.y - r,
                                           Colour (0xff8a8a8a), c.x + r, c.y + r, false));
        g.fillPath (nut);
        g.setColour (Colours::black.withAlpha (0.35f));
        g.strokePath (nut, PathStrokeType (1.0f));

        const float r2 = r * 0.66f;
        g.setGradientFill (ColourGradient (Colour (0xffb5b5b5), c.x, c.y - r2, Colour (0xff3a3a3a), c.x, c.y + r2, false));
        g.fillEllipse (c.x - r2, c.y - r2, r2 * 2.0f, r2 * 2.0f);
        const float hole = r * 0.40f;
        g.setColour (Colour (0xff050505));
        g.fillEllipse (c.x - hole, c.y - hole, hole * 2.0f, hole * 2.0f);

        // activity LED
        const Point<float> lc (c.x + r * 1.05f, c.y - r * 1.0f);
        if (activity > 0.0f)
        {
            g.setColour (colours::orange.withAlpha (0.45f * activity));
            g.fillEllipse (lc.x - 5.5f, lc.y - 5.5f, 11.0f, 11.0f);
        }
        g.setColour (colours::orangeDim.darker (0.6f).interpolatedWith (colours::orange.brighter (0.3f), activity));
        g.fillEllipse (lc.x - 2.8f, lc.y - 2.8f, 5.6f, 5.6f);

        g.setColour (colours::text);
        g.setFont (uiFont (9.5f));
        g.drawText (label, Rectangle<float> (0.0f, (float) getHeight() - 13.0f, (float) getWidth(), 13.0f), Justification::centred);
    }

private:
    float socketY() const { return ((float) getHeight() - 14.0f) * 0.5f; }

    juce::String label;
    int index;
    float activity = 0.0f;
    bool highlighted = false;
};

//==============================================================================
// Draws patch cables above the panel. Does not take mouse input.
class CableOverlay : public juce::Component
{
public:
    CableOverlay() { setInterceptsMouseClicks (false, false); }

    struct Cable { juce::Point<float> a, b; juce::Colour colour; };

    void setCables (std::vector<Cable> c) { cables = std::move (c); repaint(); }

    void paint (juce::Graphics& g) override
    {
        for (auto& c : cables)
            drawCable (g, c);
    }

    static void drawCable (juce::Graphics& g, const Cable& c)
    {
        using namespace juce;
        const float dist = c.a.getDistanceFrom (c.b);
        const float sag = juce::jmin (70.0f, 18.0f + dist * 0.1f);
        Path p;
        p.startNewSubPath (c.a);
        p.cubicTo (c.a.translated (0.0f, sag), c.b.translated (0.0f, sag), c.b);

        g.setColour (Colours::black.withAlpha (0.22f));
        g.strokePath (p, PathStrokeType (7.0f, PathStrokeType::curved, PathStrokeType::rounded), AffineTransform::translation (0.0f, 4.0f));
        g.setColour (c.colour.darker (0.45f));
        g.strokePath (p, PathStrokeType (7.0f, PathStrokeType::curved, PathStrokeType::rounded));
        g.setColour (c.colour);
        g.strokePath (p, PathStrokeType (4.6f, PathStrokeType::curved, PathStrokeType::rounded));
        g.setColour (Colours::white.withAlpha (0.25f));
        g.strokePath (p, PathStrokeType (1.4f, PathStrokeType::curved, PathStrokeType::rounded), AffineTransform::translation (-1.0f, -1.2f));

        for (auto pt : { c.a, c.b })
        {
            g.setColour (Colours::black.withAlpha (0.3f));
            g.fillEllipse (pt.x - 8.0f, pt.y - 6.0f, 16.0f, 16.0f);
            g.setGradientFill (ColourGradient (Colour (0xffeeeeee), pt.x - 7.0f, pt.y - 7.0f,
                                               Colour (0xff6a6a6a), pt.x + 7.0f, pt.y + 7.0f, false));
            g.fillEllipse (pt.x - 7.5f, pt.y - 7.5f, 15.0f, 15.0f);
            g.setColour (c.colour.darker (0.2f));
            g.fillEllipse (pt.x - 4.5f, pt.y - 4.5f, 9.0f, 9.0f);
        }
    }

private:
    std::vector<Cable> cables;
};

} // namespace sq10
