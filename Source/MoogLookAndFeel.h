#pragma once

// Vintage "Moog-style" hardware look: black panel, knurled black skirted knobs with
// machined aluminium caps, slot faders with ridged caps, white legends.

#include <juce_gui_basics/juce_gui_basics.h>

namespace sq10
{
namespace colours
{
    const juce::Colour panel      { 0xff141414 };
    const juce::Colour panelLight { 0xff1d1d1d };
    const juce::Colour legend     { 0xffeeeae0 };
    const juce::Colour legendDim  { 0xff9c988e };
    const juce::Colour amber      { 0xffffb347 };
    const juce::Colour ledRed     { 0xffff3b2f };
    const juce::Colour ledGreen   { 0xff59ff6a };
    const juce::Colour rockerBlue   { 0xff2f6fb8 };
    const juce::Colour rockerOrange { 0xffe8762b };
    const juce::Colour rockerWhite  { 0xffe9e5da };
    const juce::Colour rockerBlack  { 0xff2a2a2a };
}

inline juce::Font panelFont (float size, bool bold = true)
{
    return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
}

class MoogLookAndFeel : public juce::LookAndFeel_V4
{
public:
    MoogLookAndFeel()
    {
        using namespace juce;
        setColour (ComboBox::backgroundColourId, Colour (0xff0b0b0b));
        setColour (ComboBox::textColourId, colours::amber);
        setColour (ComboBox::outlineColourId, Colour (0xff3a3a3a));
        setColour (ComboBox::arrowColourId, colours::legendDim);
        setColour (PopupMenu::backgroundColourId, Colour (0xff121212));
        setColour (PopupMenu::textColourId, colours::legend);
        setColour (PopupMenu::highlightedBackgroundColourId, Colour (0xff3a2a14));
        setColour (PopupMenu::highlightedTextColourId, colours::amber);
        setColour (BubbleComponent::backgroundColourId, Colour (0xf0101010));
        setColour (BubbleComponent::outlineColourId, colours::amber.withAlpha (0.6f));
        setColour (TooltipWindow::backgroundColourId, Colour (0xf0101010));
        setColour (TooltipWindow::textColourId, colours::legend);
        setColour (Slider::textBoxTextColourId, colours::amber);
    }

    //==========================================================================
    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                           float a0, float a1, juce::Slider& s) override
    {
        using namespace juce;
        const auto b = Rectangle<int> (x, y, w, h).toFloat();
        const float R = jmin (b.getWidth(), b.getHeight()) * 0.5f;
        const auto c = b.getCentre();
        const int ticks = (int) s.getProperties().getWithDefault ("ticks", 11);
        const float angle = a0 + pos * (a1 - a0);

        // panel scale
        g.setColour (colours::legend.withAlpha (s.isEnabled() ? 0.85f : 0.3f));
        for (int i = 0; i < ticks; ++i)
        {
            const float t = ticks > 1 ? (float) i / (float) (ticks - 1) : 0.5f;
            const float a = a0 + t * (a1 - a0);
            const bool major = (i == 0 || i == ticks - 1 || (ticks == 11 && i == 5));
            g.drawLine (Line<float> (c.getPointOnCircumference (R * (major ? 0.84f : 0.88f), a),
                                     c.getPointOnCircumference (R * 0.99f, a)),
                        major ? 1.7f : 1.1f);
        }

        const float r = R * 0.79f;

        // drop shadow
        g.setColour (Colours::black.withAlpha (0.65f));
        g.fillEllipse (c.x - r * 1.02f, c.y - r + r * 0.14f, r * 2.04f, r * 2.04f);

        // skirt
        g.setGradientFill (ColourGradient (Colour (0xff444444), c.x, c.y - r,
                                           Colour (0xff070707), c.x, c.y + r, false));
        g.fillEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);

        // knurling
        const int knurls = r > 30.0f ? 40 : 28;
        for (int k = 0; k < knurls; ++k)
        {
            const float a = (float) k * MathConstants<float>::twoPi / (float) knurls;
            const float shade = 0.5f + 0.5f * std::cos (a);   // lighter at the top
            g.setColour (Colour (0xff000000).interpolatedWith (Colour (0xff5a5a5a), shade * 0.6f));
            g.drawLine (Line<float> (c.getPointOnCircumference (r * 0.80f, a),
                                     c.getPointOnCircumference (r * 0.985f, a)),
                        jmax (1.0f, r * 0.05f));
        }
        g.setColour (Colours::black);
        g.drawEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f, 1.0f);

        // skirt index line
        g.setColour (colours::legend);
        g.drawLine (Line<float> (c.getPointOnCircumference (r * 0.60f, angle),
                                 c.getPointOnCircumference (r * 0.97f, angle)),
                    jmax (1.6f, r * 0.08f));

        // aluminium cap
        const float rc = r * 0.58f;
        g.setGradientFill (ColourGradient (Colour (0xfff2f2f2), c.x - rc * 0.7f, c.y - rc * 0.9f,
                                           Colour (0xff6c6c6c), c.x + rc * 0.7f, c.y + rc * 0.9f, false));
        g.fillEllipse (c.x - rc, c.y - rc, rc * 2.0f, rc * 2.0f);

        // machined rings
        for (float rr = rc * 0.25f; rr < rc; rr += jmax (1.5f, rc * 0.12f))
        {
            g.setColour (Colours::white.withAlpha (0.10f));
            g.drawEllipse (c.x - rr, c.y - rr, rr * 2.0f, rr * 2.0f, 0.6f);
        }
        g.setColour (Colours::black.withAlpha (0.55f));
        g.drawEllipse (c.x - rc, c.y - rc, rc * 2.0f, rc * 2.0f, 1.0f);

        // cap index
        g.setColour (Colour (0xff111111));
        g.drawLine (Line<float> (c.getPointOnCircumference (rc * 0.10f, angle),
                                 c.getPointOnCircumference (rc * 0.92f, angle)),
                    jmax (1.4f, rc * 0.14f));

        if (! s.isEnabled())
        {
            g.setColour (colours::panel.withAlpha (0.55f));
            g.fillEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);
        }
    }

    //==========================================================================
    int getSliderThumbRadius (juce::Slider& s) override
    {
        return s.isRotary() ? LookAndFeel_V4::getSliderThumbRadius (s) : 14;
    }

    void drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float sliderPos,
                           float minPos, float maxPos, juce::Slider::SliderStyle style, juce::Slider& s) override
    {
        using namespace juce;
        if (style != Slider::LinearVertical)
        {
            LookAndFeel_V4::drawLinearSlider (g, x, y, w, h, sliderPos, minPos, maxPos, style, s);
            return;
        }

        const auto b = Rectangle<int> (x, y, w, h).toFloat();
        const float cx = b.getCentreX();
        juce::ignoreUnused (minPos, maxPos);
        // the slider rect is already inset by the thumb radius, so it spans the full travel
        const float top = (float) y, bottom = (float) (y + h);

        // scale
        g.setColour (colours::legend.withAlpha (0.8f));
        for (int i = 0; i <= 10; ++i)
        {
            const float yy = bottom - (float) i / 10.0f * (bottom - top);
            const float len = (i % 5 == 0) ? 9.0f : 5.0f;
            const float th = (i % 5 == 0) ? 1.5f : 1.0f;
            g.drawLine (cx - 8.0f - len, yy, cx - 8.0f, yy, th);
            g.drawLine (cx + 8.0f, yy, cx + 8.0f + len, yy, th);
        }

        // slot
        auto slot = Rectangle<float> (cx - 3.5f, top - 6.0f, 7.0f, bottom - top + 12.0f);
        g.setColour (Colour (0xff000000));
        g.fillRoundedRectangle (slot, 3.5f);
        g.setColour (Colour (0xff2e2e2e));
        g.drawRoundedRectangle (slot, 3.5f, 1.0f);

        // cap
        const float capW = jmin (b.getWidth() * 0.78f, 38.0f);
        const float capH = 28.0f;
        auto cap = Rectangle<float> (cx - capW * 0.5f, sliderPos - capH * 0.5f, capW, capH);

        g.setColour (Colours::black.withAlpha (0.6f));
        g.fillRoundedRectangle (cap.translated (0.0f, 3.0f), 3.0f);

        g.setGradientFill (ColourGradient (Colour (0xff4a4a4a), cap.getX(), cap.getY(),
                                           Colour (0xff0c0c0c), cap.getX(), cap.getBottom(), false));
        g.fillRoundedRectangle (cap, 3.0f);

        // ridges
        for (int i = 1; i < 6; ++i)
        {
            const float yy = cap.getY() + (float) i * capH / 6.0f;
            if (i == 3) continue;
            g.setColour (Colours::black.withAlpha (0.7f));
            g.drawLine (cap.getX() + 3.0f, yy, cap.getRight() - 3.0f, yy, 1.0f);
            g.setColour (Colours::white.withAlpha (0.08f));
            g.drawLine (cap.getX() + 3.0f, yy + 1.0f, cap.getRight() - 3.0f, yy + 1.0f, 1.0f);
        }
        g.setColour (colours::legend);
        g.fillRect (cap.getX() + 2.0f, cap.getCentreY() - 1.0f, cap.getWidth() - 4.0f, 2.0f);
        g.setColour (Colours::black);
        g.drawRoundedRectangle (cap, 3.0f, 1.0f);
    }

    //==========================================================================
    void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box) override
    {
        using namespace juce;
        auto r = Rectangle<float> (0.0f, 0.0f, (float) w, (float) h);
        g.setColour (Colour (0xff050505));
        g.fillRoundedRectangle (r, 3.0f);
        g.setGradientFill (ColourGradient (Colours::black, 0.0f, 0.0f, Colour (0xff181818), 0.0f, (float) h, false));
        g.fillRoundedRectangle (r.reduced (1.0f), 3.0f);
        g.setColour (box.findColour (ComboBox::outlineColourId));
        g.drawRoundedRectangle (r.reduced (0.5f), 3.0f, 1.0f);

        Path arrow;
        const float ax = (float) w - 12.0f, ay = (float) h * 0.5f;
        arrow.addTriangle (ax - 4.0f, ay - 2.0f, ax + 4.0f, ay - 2.0f, ax, ay + 3.0f);
        g.setColour (box.findColour (ComboBox::arrowColourId));
        g.fillPath (arrow);
    }

    juce::Font getComboBoxFont (juce::ComboBox& box) override
    {
        return panelFont (juce::jmin (14.0f, (float) box.getHeight() * 0.6f));
    }

    void positionComboBoxText (juce::ComboBox& box, juce::Label& label) override
    {
        label.setBounds (6, 1, box.getWidth() - 22, box.getHeight() - 2);
        label.setFont (getComboBoxFont (box));
        label.setJustificationType (juce::Justification::centredLeft);
    }

    juce::Font getPopupMenuFont() override { return panelFont (14.0f, false); }

    juce::Font getSliderPopupFont (juce::Slider&) override { return panelFont (13.0f); }
    int getSliderPopupPlacement (juce::Slider&) override { return juce::BubbleComponent::above; }

    void drawBubble (juce::Graphics& g, juce::BubbleComponent&, const juce::Point<float>&,
                     const juce::Rectangle<float>& body) override
    {
        g.setColour (juce::Colour (0xf0101010));
        g.fillRoundedRectangle (body, 3.0f);
        g.setColour (colours::amber.withAlpha (0.7f));
        g.drawRoundedRectangle (body.reduced (0.5f), 3.0f, 1.0f);
    }
};

} // namespace sq10
