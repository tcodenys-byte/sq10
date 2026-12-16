#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "MoogLookAndFeel.h"
#include "Sequencer.h"

namespace sq10
{

//==============================================================================
// Minimoog-style coloured rocker switch with legends above and below.
class Rocker : public juce::Button
{
public:
    Rocker (juce::Colour c, juce::String onText, juce::String offText)
        : juce::Button ({}), colour (c), topText (std::move (onText)), bottomText (std::move (offText))
    {
        setClickingTogglesState (true);
    }

    void paintButton (juce::Graphics& g, bool over, bool) override
    {
        using namespace juce;
        auto b = getLocalBounds().toFloat();
        const bool on = getToggleState();

        g.setFont (panelFont (10.5f));
        g.setColour (on ? colours::legend : colours::legendDim);
        g.drawText (topText, b.removeFromTop (13.0f), Justification::centred);
        g.setColour (! on ? colours::legend : colours::legendDim);
        g.drawText (bottomText, b.removeFromBottom (13.0f), Justification::centred);

        auto body = b.reduced (jmax (0.0f, (b.getWidth() - 26.0f) * 0.5f), 2.0f);

        // bezel
        g.setColour (Colours::black);
        g.fillRoundedRectangle (body.expanded (3.0f), 3.0f);
        g.setColour (Colour (0xff3a3a3a));
        g.drawRoundedRectangle (body.expanded (3.0f), 3.0f, 1.0f);

        auto topHalf = body.withHeight (body.getHeight() * 0.5f);
        auto botHalf = topHalf.withY (topHalf.getBottom());
        const Colour base = colour.withMultipliedBrightness (over ? 1.08f : 1.0f);

        // pressed half is in shadow, raised half catches the light
        auto paintHalf = [&] (Rectangle<float> r, bool pressed, bool isTop)
        {
            const Colour a = pressed ? base.darker (0.55f) : base.brighter (0.25f);
            const Colour z = pressed ? base.darker (0.25f) : base.darker (0.15f);
            g.setGradientFill (ColourGradient (isTop ? a : z, r.getX(), r.getY(),
                                               isTop ? z : a, r.getX(), r.getBottom(), false));
            g.fillRect (r);
        };
        paintHalf (topHalf, on, true);
        paintHalf (botHalf, ! on, false);

        g.setColour (Colours::black.withAlpha (0.5f));
        g.drawLine (body.getX(), body.getCentreY(), body.getRight(), body.getCentreY(), 1.0f);
        g.drawRect (body, 1.0f);
    }

private:
    juce::Colour colour;
    juce::String topText, bottomText;
};

//==============================================================================
// Square chrome-bezel push button with an LED above it.
class PushButton : public juce::Button
{
public:
    PushButton (juce::String buttonText, juce::Colour led, bool latching)
        : juce::Button (buttonText), ledColour (led)
    {
        setClickingTogglesState (latching);
    }

    void setLedOverride (bool shouldBeLit)
    {
        if (ledOverride != shouldBeLit) { ledOverride = shouldBeLit; repaint(); }
    }

    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        using namespace juce;
        auto b = getLocalBounds().toFloat();
        auto ledArea = b.removeFromTop (16.0f);
        auto label = b.removeFromBottom (14.0f);

        const bool lit = getToggleState() || down || ledOverride;
        auto lc = ledArea.getCentre();
        if (lit)
        {
            g.setGradientFill (ColourGradient (ledColour.withAlpha (0.55f), lc.x, lc.y,
                                               ledColour.withAlpha (0.0f), lc.x + 11.0f, lc.y, true));
            g.fillEllipse (lc.x - 11.0f, lc.y - 11.0f, 22.0f, 22.0f);
        }
        g.setColour (lit ? ledColour : ledColour.darker (2.2f));
        g.fillEllipse (lc.x - 4.5f, lc.y - 4.5f, 9.0f, 9.0f);
        g.setColour (Colours::white.withAlpha (lit ? 0.7f : 0.15f));
        g.fillEllipse (lc.x - 2.5f, lc.y - 3.0f, 3.0f, 2.5f);

        auto body = b.reduced (jmax (2.0f, (b.getWidth() - 40.0f) * 0.5f), 3.0f);
        g.setGradientFill (ColourGradient (Colour (0xffd8d8d8), body.getX(), body.getY(),
                                           Colour (0xff5a5a5a), body.getRight(), body.getBottom(), false));
        g.fillRoundedRectangle (body, 4.0f);

        auto cap = body.reduced (4.0f).translated (0.0f, down ? 1.0f : 0.0f);
        g.setGradientFill (ColourGradient (Colour (over ? 0xff3c3c3c : 0xff303030), cap.getX(), cap.getY(),
                                           Colour (0xff080808), cap.getX(), cap.getBottom(), false));
        g.fillRoundedRectangle (cap, 3.0f);
        g.setColour (Colours::black);
        g.drawRoundedRectangle (cap, 3.0f, 1.0f);

        g.setColour (colours::legend);
        g.setFont (panelFont (11.0f));
        g.drawText (getButtonText(), label, Justification::centred);
    }

private:
    juce::Colour ledColour;
    bool ledOverride = false;
};

//==============================================================================
// Three-position chrome bat-handle toggle: up = ON, centre = REST, down = SKIP.
class StepSwitchComponent : public juce::Component
{
public:
    explicit StepSwitchComponent (juce::RangedAudioParameter& param)
        : attachment (param, [this] (float v) { value = juce::roundToInt (v); repaint(); }, nullptr)
    {
        attachment.sendInitialUpdate();
        setRepaintsOnMouseActivity (true);
    }

    void paint (juce::Graphics& g) override
    {
        using namespace juce;
        auto b = getLocalBounds().toFloat();
        const auto c = b.getCentre();
        const float r = jmin (b.getWidth(), b.getHeight() / 3.0f) * 0.42f;

        // hex nut
        Path nut;
        nut.addPolygon (c, 6, r * 1.05f, MathConstants<float>::pi / 6.0f);
        g.setGradientFill (ColourGradient (Colour (0xffe0e0e0), c.x - r, c.y - r,
                                           Colour (0xff5e5e5e), c.x + r, c.y + r, false));
        g.fillPath (nut);
        g.setColour (Colours::black.withAlpha (0.6f));
        g.strokePath (nut, PathStrokeType (1.0f));
        g.setColour (Colour (0xff202020));
        g.fillEllipse (c.x - r * 0.45f, c.y - r * 0.45f, r * 0.9f, r * 0.9f);

        // bat handle
        const float len = b.getHeight() * 0.36f;
        auto drawBat = [&] (float dir)
        {
            const Point<float> tip (c.x, c.y + dir * len);
            Path bat;
            bat.startNewSubPath (c.x - r * 0.28f, c.y);
            bat.lineTo (tip.x - r * 0.42f, tip.y);
            bat.lineTo (tip.x + r * 0.42f, tip.y);
            bat.lineTo (c.x + r * 0.28f, c.y);
            bat.closeSubPath();
            g.setColour (Colours::black.withAlpha (0.45f));
            g.fillPath (bat, AffineTransform::translation (2.0f, 2.0f));
            g.setGradientFill (ColourGradient (Colour (0xfff5f5f5), c.x - r * 0.4f, c.y,
                                               Colour (0xff7a7a7a), c.x + r * 0.4f, c.y, false));
            g.fillPath (bat);
            g.fillEllipse (tip.x - r * 0.46f, tip.y - r * 0.46f, r * 0.92f, r * 0.92f);
            g.setColour (Colours::black.withAlpha (0.5f));
            g.drawEllipse (tip.x - r * 0.46f, tip.y - r * 0.46f, r * 0.92f, r * 0.92f, 0.8f);
        };

        if (value == SwOn)        drawBat (-1.0f);
        else if (value == SwSkip) drawBat (1.0f);
        else
        {
            // centre position: handle points at the viewer
            g.setGradientFill (ColourGradient (Colour (0xfff5f5f5), c.x - r * 0.5f, c.y - r * 0.5f,
                                               Colour (0xff6a6a6a), c.x + r * 0.5f, c.y + r * 0.5f, false));
            g.fillEllipse (c.x - r * 0.55f, c.y - r * 0.55f, r * 1.1f, r * 1.1f);
            g.setColour (Colours::black.withAlpha (0.5f));
            g.drawEllipse (c.x - r * 0.55f, c.y - r * 0.55f, r * 1.1f, r * 1.1f, 0.8f);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const float third = (float) getHeight() / 3.0f;
        const int newValue = e.position.y < third ? SwOn : (e.position.y > 2.0f * third ? SwSkip : SwRest);
        attachment.setValueAsCompleteGesture ((float) (newValue == value && newValue != SwRest ? SwRest : newValue));
    }

    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override
    {
        const int dir = w.deltaY > 0 ? -1 : 1;
        attachment.setValueAsCompleteGesture ((float) juce::jlimit (0, 2, value + dir));
    }

private:
    juce::ParameterAttachment attachment;
    int value = 0;
};

//==============================================================================
class Led : public juce::Component
{
public:
    explicit Led (juce::Colour c = colours::ledRed) : colour (c) { setInterceptsMouseClicks (false, false); }

    void setLevel (float newLevel)
    {
        newLevel = juce::jlimit (0.0f, 1.0f, newLevel);
        if (std::abs (newLevel - level) > 0.01f) { level = newLevel; repaint(); }
    }

    void paint (juce::Graphics& g) override
    {
        using namespace juce;
        auto b = getLocalBounds().toFloat();
        const auto c = b.getCentre();
        const float r = jmin (b.getWidth(), b.getHeight()) * 0.5f;
        const float core = r * 0.42f;
        if (level > 0.0f)
        {
            g.setGradientFill (ColourGradient (colour.withAlpha (0.6f * level), c.x, c.y,
                                               colour.withAlpha (0.0f), c.x + r, c.y, true));
            g.fillEllipse (b);
        }
        g.setColour (Colours::black);
        g.fillEllipse (c.x - core - 1.5f, c.y - core - 1.5f, (core + 1.5f) * 2.0f, (core + 1.5f) * 2.0f);
        g.setColour (colour.darker (2.2f).interpolatedWith (colour, level));
        g.fillEllipse (c.x - core, c.y - core, core * 2.0f, core * 2.0f);
        g.setColour (Colours::white.withAlpha (0.15f + 0.5f * level));
        g.fillEllipse (c.x - core * 0.5f, c.y - core * 0.65f, core * 0.6f, core * 0.45f);
    }

private:
    juce::Colour colour;
    float level = 0.0f;
};

//==============================================================================
// 1/4" jack socket with a chrome hex nut and an activity LED.
class Jack : public juce::Component
{
public:
    Jack (juce::String text, bool output) : label (std::move (text)), isOutput (output)
    {
        addAndMakeVisible (led);
        setInterceptsMouseClicks (false, true);
    }

    void setActivity (float v) { led.setLevel (v); }

    void resized() override
    {
        led.setBounds (getWidth() - 16, 2, 14, 14);
    }

    void paint (juce::Graphics& g) override
    {
        using namespace juce;
        auto b = getLocalBounds().toFloat();
        auto text = b.removeFromBottom (14.0f);
        const auto c = b.getCentre();
        const float r = jmin (b.getWidth(), b.getHeight()) * 0.34f;

        if (isOutput)
        {
            // Moog-style printed box around outputs
            g.setColour (colours::legend.withAlpha (0.8f));
            g.drawRoundedRectangle (Rectangle<float> (c.x - r * 1.3f, c.y - r * 1.3f, r * 2.6f, r * 2.6f), 2.0f, 1.0f);
        }

        Path nut;
        nut.addPolygon (c, 6, r, 0.0f);
        g.setGradientFill (ColourGradient (Colour (0xfff0f0f0), c.x - r, c.y - r,
                                           Colour (0xff595959), c.x + r, c.y + r, false));
        g.fillPath (nut);
        g.setColour (Colours::black.withAlpha (0.55f));
        g.strokePath (nut, PathStrokeType (1.0f));

        const float r2 = r * 0.68f;
        g.setGradientFill (ColourGradient (Colour (0xff9a9a9a), c.x, c.y - r2,
                                           Colour (0xff2a2a2a), c.x, c.y + r2, false));
        g.fillEllipse (c.x - r2, c.y - r2, r2 * 2.0f, r2 * 2.0f);
        const float hole = r * 0.42f;
        g.setColour (Colours::black);
        g.fillEllipse (c.x - hole, c.y - hole, hole * 2.0f, hole * 2.0f);

        g.setColour (colours::legend);
        g.setFont (panelFont (10.5f));
        g.drawText (label, text, Justification::centred);
    }

private:
    juce::String label;
    bool isOutput;
    Led led { colours::ledRed };
};

//==============================================================================
// Small recessed amber readout.
class Readout : public juce::Component
{
public:
    explicit Readout (std::function<juce::String()> fn, float size = 12.5f)
        : textFn (std::move (fn)), fontSize (size)
    {
        setInterceptsMouseClicks (false, false);
    }

    void refresh()
    {
        auto t = textFn ? textFn() : juce::String();
        if (t != text) { text = t; repaint(); }
    }

    void setHighlighted (bool h) { if (h != highlighted) { highlighted = h; repaint(); } }

    void paint (juce::Graphics& g) override
    {
        using namespace juce;
        auto b = getLocalBounds().toFloat();
        g.setColour (Colour (0xff050505));
        g.fillRoundedRectangle (b, 2.5f);
        g.setColour (Colour (0xff2c2c2c));
        g.drawRoundedRectangle (b.reduced (0.5f), 2.5f, 1.0f);
        g.setColour (highlighted ? colours::amber : colours::amber.withAlpha (0.75f));
        g.setFont (panelFont (fontSize));
        g.drawFittedText (text, getLocalBounds().reduced (2, 0), Justification::centred, 1, 0.7f);
    }

private:
    std::function<juce::String()> textFn;
    juce::String text;
    float fontSize;
    bool highlighted = false;
};

} // namespace sq10
