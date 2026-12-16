#pragma once

// byte house style: light brushed panel, black knobs with orange pointer/arc and dotted
// scales, charcoal buttons with orange LED bars, black LCDs with orange text.

#include <juce_gui_basics/juce_gui_basics.h>

namespace sq10
{
namespace colours
{
    const juce::Colour panel        { 0xffdcd7cd };
    const juce::Colour panelLight   { 0xffe7e3da };
    const juce::Colour section      { 0x14ffffff };
    const juce::Colour border       { 0xffb3ada1 };
    const juce::Colour text         { 0xff2b2a28 };
    const juce::Colour textDim      { 0xff6c675e };
    const juce::Colour dots         { 0xff3a3936 };
    const juce::Colour orange       { 0xffe2622a };
    const juce::Colour orangeDim    { 0xff8a5a44 };
    const juce::Colour lcdBg        { 0xff0b0b0b };
    const juce::Colour lcdText      { 0xffffa040 };
    const juce::Colour button       { 0xff3a3a3a };
    const juce::Colour blueRing     { 0xff2b2ce6 };
    const juce::Colour padBlue      { 0xff6f93a8 };
    const juce::Colour padRed       { 0xffa66f73 };
    const juce::Colour padOlive     { 0xff9c9572 };
    const juce::Colour cable        { 0xffe2622a };
}

inline juce::Font uiFont (float size, bool bold = true)
{
    return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
}

inline juce::Font lcdFont (float size)
{
    return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), size, juce::Font::bold));
}

class ByteLookAndFeel : public juce::LookAndFeel_V4
{
public:
    ByteLookAndFeel()
    {
        using namespace juce;
        setColour (PopupMenu::backgroundColourId, Colour (0xff1a1a1a));
        setColour (PopupMenu::textColourId, Colour (0xffe8e4da));
        setColour (PopupMenu::highlightedBackgroundColourId, colours::orange);
        setColour (PopupMenu::highlightedTextColourId, Colours::white);
        setColour (PopupMenu::headerTextColourId, colours::lcdText);
        setColour (BubbleComponent::backgroundColourId, colours::lcdBg);
        setColour (BubbleComponent::outlineColourId, colours::orange);
        setColour (TooltipWindow::backgroundColourId, colours::lcdBg);
        setColour (TooltipWindow::textColourId, colours::lcdText);
        setColour (TooltipWindow::outlineColourId, colours::orange);
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                           float a0, float a1, juce::Slider& s) override
    {
        using namespace juce;
        const auto b = Rectangle<int> (x, y, w, h).toFloat();
        const float R = jmin (b.getWidth(), b.getHeight()) * 0.5f;
        const auto c = b.getCentre();
        const float angle = a0 + pos * (a1 - a0);

        if ((bool) s.getProperties().getWithDefault ("big", false))
        {
            drawBigKnob (g, c, R, angle, s);
            return;
        }

        const int ticks = (int) s.getProperties().getWithDefault ("ticks", 11);
        const bool arc  = (bool) s.getProperties().getWithDefault ("arc", true);
        const float alpha = s.isEnabled() ? 1.0f : 0.35f;

        // dotted scale
        g.setColour (colours::dots.withAlpha (alpha));
        const float dotR = jmax (1.1f, R * 0.045f);
        for (int i = 0; i < ticks; ++i)
        {
            const float t = ticks > 1 ? (float) i / (float) (ticks - 1) : 0.5f;
            const auto p = c.getPointOnCircumference (R * 0.92f, a0 + t * (a1 - a0));
            g.fillEllipse (p.x - dotR, p.y - dotR, dotR * 2.0f, dotR * 2.0f);
        }

        // value arc
        if (arc && pos > 0.001f)
        {
            Path p;
            p.addCentredArc (c.x, c.y, R * 0.80f, R * 0.80f, 0.0f, a0, angle, true);
            g.setColour (colours::orange.withAlpha (alpha));
            g.strokePath (p, PathStrokeType (jmax (1.6f, R * 0.07f), PathStrokeType::curved, PathStrokeType::rounded));
        }

        const float r = R * 0.68f;

        // shadow
        g.setColour (Colours::black.withAlpha (0.28f * alpha));
        g.fillEllipse (c.x - r * 1.02f, c.y - r + r * 0.16f, r * 2.04f, r * 2.04f);

        // body
        g.setGradientFill (ColourGradient (Colour (0xff3b3b3b), c.x, c.y - r,
                                           Colour (0xff0d0d0d), c.x, c.y + r, false));
        g.fillEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);
        g.setColour (Colours::white.withAlpha (0.10f));
        g.drawEllipse (c.x - r + 0.5f, c.y - r + 0.5f, r * 2.0f - 1.0f, r * 2.0f - 1.0f, 1.0f);

        // top face
        const float rf = r * 0.82f;
        g.setGradientFill (ColourGradient (Colour (0xff2b2b2b), c.x - rf * 0.4f, c.y - rf,
                                           Colour (0xff111111), c.x + rf * 0.4f, c.y + rf, false));
        g.fillEllipse (c.x - rf, c.y - rf, rf * 2.0f, rf * 2.0f);

        // pointer
        g.setColour (colours::orange.withAlpha (alpha));
        g.drawLine (Line<float> (c.getPointOnCircumference (r * 0.18f, angle),
                                 c.getPointOnCircumference (r * 0.88f, angle)),
                    jmax (2.0f, r * 0.13f));

        if (! s.isEnabled())
        {
            g.setColour (colours::panel.withAlpha (0.5f));
            g.fillEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);
        }
    }

    void drawBigKnob (juce::Graphics& g, juce::Point<float> c, float R, float angle, juce::Slider& s)
    {
        using namespace juce;

        // blue glow ring
        for (int i = 4; i >= 1; --i)
        {
            g.setColour (colours::blueRing.withAlpha (0.06f * (float) i));
            g.drawEllipse (c.x - R * 0.95f, c.y - R * 0.95f, R * 1.9f, R * 1.9f, R * 0.025f * (float) (6 - i) * 2.0f);
        }
        g.setColour (colours::blueRing);
        g.drawEllipse (c.x - R * 0.93f, c.y - R * 0.93f, R * 1.86f, R * 1.86f, R * 0.045f);

        // knurled steel ring
        const float ro = R * 0.84f, ri = R * 0.62f;
        g.setGradientFill (ColourGradient (Colour (0xffe8e8e8), c.x - ro, c.y - ro,
                                           Colour (0xff8d8d8d), c.x + ro, c.y + ro, false));
        g.fillEllipse (c.x - ro, c.y - ro, ro * 2.0f, ro * 2.0f);
        g.setColour (Colour (0xff6f6f6f));
        for (int k = 0; k < 90; ++k)
        {
            const float a = angle + (float) k * MathConstants<float>::twoPi / 90.0f;
            g.drawLine (Line<float> (c.getPointOnCircumference (ri + 2.0f, a), c.getPointOnCircumference (ro - 1.0f, a)), 0.8f);
        }
        g.setColour (Colours::black.withAlpha (0.35f));
        g.drawEllipse (c.x - ro, c.y - ro, ro * 2.0f, ro * 2.0f, 1.0f);

        // pointer notch on the ring
        g.setColour (colours::orange);
        g.drawLine (Line<float> (c.getPointOnCircumference (ri + 1.0f, angle), c.getPointOnCircumference (ro - 1.0f, angle)), 3.5f);

        // black cap
        g.setColour (Colours::black.withAlpha (0.4f));
        g.fillEllipse (c.x - ri, c.y - ri + 3.0f, ri * 2.0f, ri * 2.0f);
        g.setGradientFill (ColourGradient (Colour (0xff383838), c.x, c.y - ri,
                                           Colour (0xff0a0a0a), c.x, c.y + ri, false));
        g.fillEllipse (c.x - ri, c.y - ri, ri * 2.0f, ri * 2.0f);

        g.setColour (Colours::white);
        g.setFont (uiFont (R * 0.17f));
        g.drawText (s.getProperties().getWithDefault ("capText", "").toString(),
                    Rectangle<float> (c.x - ri, c.y - R * 0.12f, ri * 2.0f, R * 0.24f), Justification::centred);
    }

    juce::Font getSliderPopupFont (juce::Slider&) override { return lcdFont (14.0f); }
    int getSliderPopupPlacement (juce::Slider&) override { return juce::BubbleComponent::above; }
    juce::Font getPopupMenuFont() override { return uiFont (14.0f, false); }

    void drawBubble (juce::Graphics& g, juce::BubbleComponent&, const juce::Point<float>&,
                     const juce::Rectangle<float>& body) override
    {
        g.setColour (colours::lcdBg);
        g.fillRoundedRectangle (body, 4.0f);
        g.setColour (colours::orange);
        g.drawRoundedRectangle (body.reduced (0.5f), 4.0f, 1.0f);
    }
};

} // namespace sq10
