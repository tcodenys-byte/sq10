#include "PluginEditor.h"

using namespace sq10;
using juce::Rectangle;

namespace
{
    Rectangle<int> centred (int cx, int y, int w, int h) { return { cx - w / 2, y, w, h }; }

    constexpr int gridX0   = 342;   // left edge of step column 1
    constexpr int colWidth = 64;
    int columnCentre (int i) { return gridX0 + colWidth / 2 + i * colWidth; }
}

//==============================================================================
Sq10Panel::Sq10Panel (Sq10Processor& p) : proc (p)
{
    setSize (baseWidth, baseHeight);
    auto& apvts = proc.apvts;

    // ------------------------------------------------------------------ CLOCK
    section ({ 44, 72, 222, 488 }, "CLOCK");

    knob (ids::tempo, { 97, 100, 116, 116 }, 11, "TEMPO");
    readout ([&apvts] { return apvts.getParameter (ids::tempo)->getCurrentValueAsText(); }, centred (155, 222, 90, 18));

    knob (ids::rate, { 68, 270, 64, 64 }, 6, "RATE");
    readout ([&apvts] { return apvts.getParameter (ids::rate)->getCurrentValueAsText(); }, centred (100, 338, 76, 16));
    rocker (ids::hostSync, { 183, 262, 50, 80 }, colours::rockerWhite, "HOST", "INT", "SYNC");

    knob (ids::mode, { 68, 390, 64, 64 }, 6, "MODE");
    readout ([&apvts] { return apvts.getParameter (ids::mode)->getCurrentValueAsText(); }, centred (100, 458, 80, 16));
    knob (ids::direction, { 178, 390, 64, 64 }, 4, "DIRECTION");
    readout ([&apvts] { return apvts.getParameter (ids::direction)->getCurrentValueAsText(); }, centred (210, 458, 80, 16));

    {
        auto run = std::make_unique<PushButton> ("RUN", colours::ledRed, true);
        run->setBounds (52, 488, 58, 66);
        buttonAttachments.push_back (std::make_unique<ButtonAttachment> (apvts, ids::run, *run));
        runButton = run.get();
        addAndMakeVisible (*run);
        owned.push_back (std::move (run));

        auto stepB = std::make_unique<PushButton> ("STEP", colours::amber, false);
        stepB->setBounds (126, 488, 58, 66);
        stepB->onClick = [this] { proc.requestStep(); };
        addAndMakeVisible (*stepB);
        owned.push_back (std::move (stepB));

        auto resetB = std::make_unique<PushButton> ("RESET", colours::amber, false);
        resetB->setBounds (200, 488, 58, 66);
        resetB->onClick = [this] { proc.requestReset(); };
        addAndMakeVisible (*resetB);
        owned.push_back (std::move (resetB));
    }

    // -------------------------------------------------------------- SEQUENCER
    section ({ 278, 72, 832, 488 }, "SEQUENCER");

    const int rowY[3] = { 131, 229, 327 };
    for (int lane = 0; lane < kNumLanes; ++lane)
    {
        auto led = std::make_unique<Led> (colours::ledRed);
        led->setBounds (318, rowY[lane] + 4, 16, 16);
        laneLeds[lane] = led.get();
        addAndMakeVisible (*led);
        owned.push_back (std::move (led));

        readout ([this, lane]
        {
            const auto st = proc.readSettings();
            if (lane == 0) return juce::String ("PITCH");
            if (lane == 1 && st.banks() == 2) return juce::String ("PITCH+");
            return "CC " + juce::String (st.ccNum[(size_t) (lane - 1)]);
        }, { 286, rowY[lane] + 34, 52, 16 }, 11.0f);
    }

    for (int s = 0; s < kNumSteps; ++s)
    {
        const int cx = columnCentre (s);

        auto led = std::make_unique<Led> (colours::ledRed);
        led->setBounds (cx - 9, 100, 18, 18);
        stepLeds[s] = led.get();
        addAndMakeVisible (*led);
        owned.push_back (std::move (led));

        for (int lane = 0; lane < kNumLanes; ++lane)
        {
            auto* k = knob (ids::knob (lane, s), centred (cx, rowY[lane], 58, 58), 11, {});
            k->setMouseDragSensitivity (300);

            // value bubble text: show what the knob actually outputs
            k->textFromValueFunction = [this, lane, s] (double v)
            {
                auto st = proc.readSettings();
                if (lane == 0 || (lane == 1 && st.banks() == 2))
                {
                    st.knob[(size_t) lane][(size_t) s] = (float) v;
                    return noteName (st.pitchForStep (lane, s));
                }
                st.knob[(size_t) lane][(size_t) s] = (float) v;
                return "CC" + juce::String (st.ccNum[(size_t) (lane - 1)]) + " = " + juce::String (st.ccValueForStep (lane - 1, s));
            };

            stepReadouts[lane][s] = readout ([this, lane, s]
            {
                const auto st = proc.readSettings();
                if (lane == 0 || (lane == 1 && st.banks() == 2))
                    return noteName (st.pitchForStep (lane, s));
                return juce::String (st.ccValueForStep (lane - 1, s));
            }, centred (cx, rowY[lane] + 61, 52, 16), 12.0f);
        }

        auto sw = std::make_unique<StepSwitchComponent> (*apvts.getParameter (ids::stepSwitch (s)));
        sw->setBounds (cx - 18, 422, 36, 84);
        addAndMakeVisible (*sw);
        owned.push_back (std::move (sw));
    }

    // --------------------------------------------------------------- CHANNELS
    section ({ 1122, 72, 314, 488 }, "CHANNELS");

    knob (ids::root,  centred (1175, 118, 54, 54), 11, "ROOT");
    readout ([&apvts] { return apvts.getParameter (ids::root)->getCurrentValueAsText(); },  centred (1175, 176, 64, 16));
    knob (ids::range, centred (1279, 118, 54, 54), 5, "RANGE");
    readout ([&apvts] { return apvts.getParameter (ids::range)->getCurrentValueAsText(); }, centred (1279, 176, 64, 16));
    knob (ids::porta, centred (1383, 118, 54, 54), 11, "PORTAMENTO");
    readout ([&apvts] { return apvts.getParameter (ids::porta)->getCurrentValueAsText(); }, centred (1383, 176, 64, 16));
    combo (ids::scale, { 1140, 214, 278, 24 }, "QUANTIZE SCALE");

    for (int lane = 0; lane < 2; ++lane)
    {
        const int y0 = lane == 0 ? 254 : 412;
        auto* box = combo (ids::ccNum (lane), { 1140, y0 + 36, 210, 24 }, "CC NUMBER");
        auto* onSw = rocker (ids::ccOn (lane), { 1372, y0 + 10, 46, 76 }, colours::rockerOrange, "ON", "OFF", {});
        auto* glide = knob (ids::ccGlide (lane), centred (1175, y0 + 86, 50, 50), 11, "GLIDE");
        auto* out = readout ([this, lane]
        {
            const int v = proc.uiCc[lane].load();
            return v < 0 ? juce::String ("--") : juce::String (v);
        }, centred (1290, y0 + 100, 84, 20), 14.0f);
        caption (*out, "OUTPUT");

        if (lane == 0)
            laneBControls = { box, onSw, glide, out };
    }

    // ----------------------------------------------------------------- OUTPUT
    section ({ 44, 572, 512, 216 }, "OUTPUT");
    {
        const juce::String faderIds[7] { ids::duty, ids::swing, ids::velocity, ids::ccMin (0), ids::ccMax (0), ids::ccMin (1), ids::ccMax (1) };
        const juce::String faderNames[7] { "DUTY", "SWING", "VELOCITY", "B MIN", "B MAX", "C MIN", "C MAX" };
        for (int i = 0; i < 7; ++i)
        {
            const int cx = 94 + i * 70;
            auto* f = fader (faderIds[i], centred (cx, 606, 46, 150), faderNames[i]);
            const auto id = faderIds[i];
            readout ([&apvts, id] { return apvts.getParameter (id)->getCurrentValueAsText(); }, centred (cx, 762, 58, 16), 11.5f);
            if (i == 3 || i == 4)
                laneBControls.push_back (f);
        }
    }

    // ------------------------------------------------------------------- MIDI
    section ({ 568, 572, 198, 216 }, "MIDI");
    combo (ids::channel, { 584, 606, 92, 24 }, "CHANNEL");
    knob (ids::lastStep, centred (722, 606, 54, 54), 12, "LAST STEP");
    readout ([&apvts] { return apvts.getParameter (ids::lastStep)->getCurrentValueAsText(); }, centred (722, 664, 56, 16));
    rocker (ids::keyTrans, { 600, 690, 46, 80 }, colours::rockerBlue, "ON", "OFF", "KEY TRANS");
    {
        auto* r = readout ([this]
        {
            const int t = proc.uiTranspose.load();
            return (t > 0 ? "+" : "") + juce::String (t);
        }, centred (716, 718, 70, 20), 14.0f);
        caption (*r, "TRANSPOSE");
    }

    // ------------------------------------------------------------------ VOICE
    section ({ 778, 572, 332, 216 }, "VOICE");
    rocker (ids::pvOn, { 794, 600, 46, 76 }, colours::rockerOrange, "ON", "OFF", {});
    rocker (ids::pvSquare, { 794, 702, 46, 76 }, colours::rockerWhite, "SQR", "SAW", "WAVE");
    knob (ids::pvCutoff, centred (892, 606, 56, 56), 11, "CUTOFF");
    knob (ids::pvReso,   centred (977, 606, 56, 56), 11, "EMPHASIS");
    knob (ids::pvEnv,    centred (1062, 606, 56, 56), 11, "CONTOUR");
    knob (ids::pvDecay,  centred (892, 704, 56, 56), 11, "DECAY");
    knob (ids::pvLevel,  centred (977, 704, 56, 56), 11, "VOLUME");
    {
        auto* r = readout ([this]
        {
            const int n = proc.uiNote.load();
            return n < 0 ? juce::String ("--") : noteName (n);
        }, centred (1062, 720, 70, 20), 14.0f);
        caption (*r, "NOTE OUT");
    }

    // ------------------------------------------------------------------ PATCH
    section ({ 1122, 572, 314, 216 }, "PATCH");
    {
        const char* names[6] { "CLK IN", "RESET", "GATE OUT", "A OUT", "B OUT", "C OUT" };
        for (int i = 0; i < 6; ++i)
        {
            auto j = std::make_unique<Jack> (names[i], i >= 2);
            const int cx = 1175 + (i % 3) * 104;
            const int y = i < 3 ? 598 : 694;
            j->setBounds (centred (cx, y, 76, 84));
            jacks[i] = j.get();
            addAndMakeVisible (*j);
            owned.push_back (std::move (j));
        }
    }

    // run lamp in the header
    {
        auto lamp = std::make_unique<Led> (colours::ledRed);
        lamp->setBounds (1396, 20, 22, 22);
        runLamp = lamp.get();
        addAndMakeVisible (*lamp);
        owned.push_back (std::move (lamp));
    }

    timerCallback();
    startTimerHz (30);
}

Sq10Panel::~Sq10Panel()
{
    stopTimer();
}

//==============================================================================
juce::Slider* Sq10Panel::knob (const juce::String& id, Rectangle<int> b, int ticks, const juce::String& cap)
{
    auto s = std::make_unique<juce::Slider> (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox);
    s->setRotaryParameters (juce::MathConstants<float>::pi * 1.2f, juce::MathConstants<float>::pi * 2.8f, true);
    s->getProperties().set ("ticks", ticks);
    s->setPopupDisplayEnabled (true, true, this);
    s->setMouseDragSensitivity (220);
    s->setBounds (b);
    sliderAttachments.push_back (std::make_unique<SliderAttachment> (proc.apvts, id, *s));

    if (auto* param = proc.apvts.getParameter (id))
        s->setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));

    addAndMakeVisible (*s);
    if (cap.isNotEmpty())
        caption (*s, cap);
    auto* raw = s.get();
    owned.push_back (std::move (s));
    return raw;
}

juce::Slider* Sq10Panel::fader (const juce::String& id, Rectangle<int> b, const juce::String& cap)
{
    auto s = std::make_unique<juce::Slider> (juce::Slider::LinearVertical, juce::Slider::NoTextBox);
    s->setPopupDisplayEnabled (true, true, this);
    s->setBounds (b);
    sliderAttachments.push_back (std::make_unique<SliderAttachment> (proc.apvts, id, *s));

    if (auto* param = proc.apvts.getParameter (id))
        s->setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));

    addAndMakeVisible (*s);
    caption (*s, cap);
    auto* raw = s.get();
    owned.push_back (std::move (s));
    return raw;
}

juce::ComboBox* Sq10Panel::combo (const juce::String& id, Rectangle<int> b, const juce::String& cap)
{
    auto c = std::make_unique<juce::ComboBox>();
    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (id)))
        c->addItemList (choice->choices, 1);
    c->setBounds (b);
    comboAttachments.push_back (std::make_unique<ComboAttachment> (proc.apvts, id, *c));
    addAndMakeVisible (*c);
    if (cap.isNotEmpty())
        caption (*c, cap);
    auto* raw = c.get();
    owned.push_back (std::move (c));
    return raw;
}

Rocker* Sq10Panel::rocker (const juce::String& id, Rectangle<int> b, juce::Colour colour,
                           const juce::String& onText, const juce::String& offText, const juce::String& cap)
{
    auto r = std::make_unique<Rocker> (colour, onText, offText);
    r->setBounds (b);
    buttonAttachments.push_back (std::make_unique<ButtonAttachment> (proc.apvts, id, *r));
    addAndMakeVisible (*r);
    if (cap.isNotEmpty())
        caption (*r, cap);
    auto* raw = r.get();
    owned.push_back (std::move (r));
    return raw;
}

Readout* Sq10Panel::readout (std::function<juce::String()> fn, Rectangle<int> b, float fontSize)
{
    auto r = std::make_unique<Readout> (std::move (fn), fontSize);
    r->setBounds (b);
    addAndMakeVisible (*r);
    auto* raw = r.get();
    readouts.push_back (raw);
    owned.push_back (std::move (r));
    return raw;
}

void Sq10Panel::section (Rectangle<int> r, const juce::String& title)
{
    sections.emplace_back (r, title);
}

void Sq10Panel::caption (juce::Component& c, const juce::String& text)
{
    captions.push_back ({ &c, text });
}

//==============================================================================
void Sq10Panel::paintWood (juce::Graphics& g, juce::Rectangle<float> r)
{
    using namespace juce;
    g.setGradientFill (ColourGradient (Colour (0xff5a3018), r.getX(), r.getY(),
                                       Colour (0xff7a4422), r.getRight(), r.getY(), false));
    g.fillRect (r);

    Random rng (1971);
    for (int i = 0; i < 70; ++i)
    {
        const float x = r.getX() + rng.nextFloat() * r.getWidth();
        const float w = 0.6f + rng.nextFloat() * 1.6f;
        Path grain;
        grain.startNewSubPath (x, r.getY());
        for (float y = r.getY(); y <= r.getBottom(); y += 40.0f)
            grain.lineTo (x + std::sin (y * 0.013f + (float) i) * 1.6f, y);
        g.setColour ((rng.nextBool() ? Colour (0xff2e160a) : Colour (0xff9a5a2e)).withAlpha (0.15f + rng.nextFloat() * 0.25f));
        g.strokePath (grain, PathStrokeType (w));
    }

    // edge shading
    g.setGradientFill (ColourGradient (Colours::black.withAlpha (0.45f), r.getX(), 0.0f,
                                       Colours::transparentBlack, r.getX() + 8.0f, 0.0f, false));
    g.fillRect (r);
    g.setGradientFill (ColourGradient (Colours::transparentBlack, r.getRight() - 8.0f, 0.0f,
                                       Colours::black.withAlpha (0.45f), r.getRight(), 0.0f, false));
    g.fillRect (r);
}

void Sq10Panel::paint (juce::Graphics& g)
{
    using namespace juce;
    const auto full = getLocalBounds().toFloat();

    // panel
    g.setGradientFill (ColourGradient (colours::panelLight, 0.0f, 0.0f, colours::panel, 0.0f, full.getBottom(), false));
    g.fillRect (full);

    // subtle panel texture
    Random rng (42);
    g.setColour (Colours::white.withAlpha (0.012f));
    for (int i = 0; i < 1800; ++i)
        g.fillRect (rng.nextFloat() * full.getWidth(), rng.nextFloat() * full.getHeight(), 1.0f, 1.0f);

    // header strip
    auto header = Rectangle<float> (30.0f, 0.0f, full.getWidth() - 60.0f, 60.0f);
    g.setGradientFill (ColourGradient (Colour (0xff0b0b0b), 0.0f, 0.0f, Colour (0xff181818), 0.0f, 60.0f, false));
    g.fillRect (header);
    g.setColour (colours::legend.withAlpha (0.65f));
    g.fillRect (header.getX() + 14.0f, 58.0f, header.getWidth() - 28.0f, 1.0f);

    g.setColour (colours::legendDim);
    g.setFont (panelFont (14.0f));
    g.drawText ("byte", 62, 6, 60, 18, Justification::left);
    g.setColour (colours::legend);
    g.setFont (Font (FontOptions (40.0f, Font::bold | Font::italic)));
    g.drawText ("sq10", 60, 14, 140, 44, Justification::left);
    g.setFont (panelFont (13.0f));
    g.setColour (colours::legend.withAlpha (0.85f));
    g.drawText ("THREE  CHANNEL  ANALOG  SEQUENCER", 180, 30, 420, 20, Justification::left);
    g.setColour (colours::legendDim);
    g.setFont (panelFont (11.0f));
    g.drawText ("12 STEP  /  3 CHANNEL  /  6 MODE", 1060, 26, 320, 16, Justification::right);
    g.setColour (colours::legend);
    g.drawText ("RUN", 1424, 24, 30, 14, Justification::left);

    // sections
    for (auto& [r, title] : sections)
    {
        const auto rf = r.toFloat();
        g.setColour (colours::legend.withAlpha (0.38f));
        g.drawRoundedRectangle (rf, 4.0f, 1.0f);

        g.setFont (panelFont (12.5f));
        const float tw = (float) GlyphArrangement::getStringWidthInt (g.getCurrentFont(), title) + 18.0f;
        auto tr = Rectangle<float> (rf.getCentreX() - tw * 0.5f, rf.getY() - 8.0f, tw, 16.0f);
        g.setColour (colours::panel.brighter (0.03f));
        g.fillRect (tr);
        g.setColour (colours::legend);
        g.drawText (title, tr, Justification::centred);
    }

    // channel subsection headings + dividers
    g.setFont (panelFont (12.0f));
    g.setColour (colours::legend);
    g.drawText ("A  -  PITCH", 1140, 80, 200, 14, Justification::left);
    g.drawText ("B  -  MIDI CC", 1140, 256, 200, 14, Justification::left);
    g.drawText ("C  -  MIDI CC", 1140, 414, 200, 14, Justification::left);
    g.setColour (colours::legend.withAlpha (0.25f));
    g.fillRect (1134, 248, 290, 1);
    g.fillRect (1134, 406, 290, 1);

    // step grid legends
    g.setColour (colours::legend);
    g.setFont (panelFont (13.0f));
    for (int s = 0; s < kNumSteps; ++s)
        g.drawText (String (s + 1), columnCentre (s) - 20, 82, 40, 16, Justification::centred);

    g.setFont (Font (FontOptions (30.0f, Font::bold)));
    const int rowY[3] = { 131, 229, 327 };
    for (int lane = 0; lane < 3; ++lane)
        g.drawText (String::charToString ((juce_wchar) ('A' + lane)), 288, rowY[lane], 30, 32, Justification::centredLeft);

    g.setFont (panelFont (10.5f));
    g.setColour (colours::legendDim);
    g.drawText ("ON",   286, 428, 50, 14, Justification::centredLeft);
    g.drawText ("REST", 286, 457, 50, 14, Justification::centredLeft);
    g.drawText ("SKIP", 286, 486, 50, 14, Justification::centredLeft);
    g.drawText ("STEP", 286, 82, 50, 16, Justification::centredLeft);

    // faint column guides
    g.setColour (colours::legend.withAlpha (0.06f));
    for (int s = 1; s < kNumSteps; ++s)
        g.fillRect (gridX0 + s * colWidth, 96, 1, 412);

    // captions (legends above controls)
    g.setFont (panelFont (11.0f));
    for (auto& c : captions)
    {
        const auto b = c.comp->getBounds();
        const int w = jmax (b.getWidth() + 40, 96);
        g.setColour (c.comp->isEnabled() ? colours::legend : colours::legendDim.withAlpha (0.5f));
        g.drawText (c.text, b.getCentreX() - w / 2, b.getY() - 15, w, 14, Justification::centred);
    }

    // wooden end cheeks
    paintWood (g, { 0.0f, 0.0f, 30.0f, full.getHeight() });
    paintWood (g, { full.getWidth() - 30.0f, 0.0f, 30.0f, full.getHeight() });

    // screws
    for (auto pt : { Point<float> (44.0f, 14.0f), Point<float> (1436.0f, 14.0f),
                     Point<float> (44.0f, 790.0f), Point<float> (1436.0f, 790.0f) })
    {
        g.setGradientFill (ColourGradient (Colour (0xffcfcfcf), pt.x - 4.0f, pt.y - 4.0f,
                                           Colour (0xff4a4a4a), pt.x + 4.0f, pt.y + 4.0f, false));
        g.fillEllipse (pt.x - 5.0f, pt.y - 5.0f, 10.0f, 10.0f);
        g.setColour (Colour (0xff222222));
        g.drawLine (pt.x - 3.5f, pt.y + 1.5f, pt.x + 3.5f, pt.y - 1.5f, 1.2f);
    }
}

//==============================================================================
void Sq10Panel::timerCallback()
{
    const auto st = proc.readSettings();
    const int column = proc.uiColumn.load();
    const int bank = proc.uiBank.load();
    const bool gate = proc.uiGate.load();
    const bool running = proc.uiRunning.load();

    for (int s = 0; s < kNumSteps; ++s)
    {
        const bool current = s == column;
        stepLeds[s]->setLevel (current ? (gate ? 1.0f : 0.55f) : 0.0f);
        const bool tf = st.banks() == 2;
        stepReadouts[0][s]->setHighlighted (current && (! tf || bank == 0));
        stepReadouts[1][s]->setHighlighted (current && (! tf || bank == 1));
        stepReadouts[2][s]->setHighlighted (current);
    }

    const bool twentyFour = st.banks() == 2;
    laneLeds[0]->setLevel (column >= 0 && (! twentyFour || bank == 0) && gate ? 1.0f : 0.0f);
    laneLeds[1]->setLevel (twentyFour ? (column >= 0 && bank == 1 && gate ? 1.0f : 0.0f) : (st.ccOn[0] ? 0.35f : 0.0f));
    laneLeds[2]->setLevel (st.ccOn[1] ? 0.35f : 0.0f);

    for (auto* c : laneBControls)
    {
        if (c->isEnabled() == twentyFour)
        {
            c->setEnabled (! twentyFour);
            c->setAlpha (twentyFour ? 0.35f : 1.0f);
            repaint();   // captions dim with their control
        }
    }

    for (auto* r : readouts)
        r->refresh();

    runLamp->setLevel (running ? 1.0f : (st.playMode() == PlayManual ? 0.25f : 0.0f));
    if (runButton != nullptr)
        runButton->setLedOverride (running);

    const int flash = proc.uiClockFlash.load();
    if (flash != lastClockFlash) { clockLevel = 1.0f; lastClockFlash = flash; }
    else clockLevel *= 0.55f;

    if (column != lastColumn)
    {
        if (column == 0 && bank == 0) resetLevel = 1.0f;
        lastColumn = column;
    }
    else resetLevel *= 0.6f;

    jacks[0]->setActivity (clockLevel);
    jacks[1]->setActivity (resetLevel);
    jacks[2]->setActivity (gate ? 1.0f : 0.0f);
    jacks[3]->setActivity (gate ? 0.4f + 0.6f * (float) juce::jmax (0, proc.uiNote.load() - 24) / 72.0f : 0.0f);
    jacks[4]->setActivity (twentyFour ? 0.0f : (float) juce::jmax (0, proc.uiCc[0].load()) / 127.0f);
    jacks[5]->setActivity ((float) juce::jmax (0, proc.uiCc[1].load()) / 127.0f);
}

//==============================================================================
Sq10Editor::Sq10Editor (Sq10Processor& p) : AudioProcessorEditor (p)
{
    setLookAndFeel (&lnf);
    panel = std::make_unique<Sq10Panel> (p);
    addAndMakeVisible (*panel);

    const double ratio = (double) Sq10Panel::baseWidth / (double) Sq10Panel::baseHeight;
    setResizable (true, true);
    setResizeLimits (Sq10Panel::baseWidth / 2, Sq10Panel::baseHeight / 2,
                     Sq10Panel::baseWidth * 3 / 2, Sq10Panel::baseHeight * 3 / 2);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio (ratio);

    setSize (juce::roundToInt (Sq10Panel::baseWidth * 0.85), juce::roundToInt (Sq10Panel::baseHeight * 0.85));
}

Sq10Editor::~Sq10Editor()
{
    panel.reset();
    setLookAndFeel (nullptr);
}

void Sq10Editor::resized()
{
    const float scale = (float) getWidth() / (float) Sq10Panel::baseWidth;
    panel->setTransform (juce::AffineTransform::scale (scale));
}
