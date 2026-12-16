#include "PluginEditor.h"
#include "Patterns.h"

using namespace sq10;
using juce::Rectangle;

namespace
{
    Rectangle<int> centred (int cx, int cy, int w, int h) { return { cx - w / 2, cy - h / 2, w, h }; }

    constexpr int gridX0   = 412;
    constexpr int colWidth = 64;
    int columnCentre (int i) { return gridX0 + colWidth / 2 + i * colWidth; }

    juce::String two (int v) { return juce::String (v).paddedLeft ('0', 2); }

    // small orange step-position bar
    class StepBar : public juce::Component
    {
    public:
        void setLit (float l) { if (std::abs (l - lit) > 0.02f) { lit = l; repaint(); } }
        void paint (juce::Graphics& g) override
        {
            auto b = getLocalBounds().toFloat().reduced (1.0f);
            if (lit > 0.0f)
            {
                g.setColour (colours::orange.withAlpha (0.3f * lit));
                g.fillRoundedRectangle (b, 3.0f);
            }
            auto bar = b.reduced (3.0f, 2.0f);
            g.setColour (colours::orangeDim.withAlpha (0.35f).interpolatedWith (colours::orange, lit));
            g.fillRoundedRectangle (bar, 1.5f);
        }
    private:
        float lit = 0.0f;
    };

    // orange text tag (lane function under the lane letter)
    class Tag : public juce::Component
    {
    public:
        explicit Tag (std::function<juce::String()> f, juce::Colour c = colours::orange)
            : fn (std::move (f)), colour (c) { setInterceptsMouseClicks (false, false); }
        void refresh() { auto t = fn(); if (t != text) { text = t; repaint(); } }
        void paint (juce::Graphics& g) override
        {
            g.setColour (colour);
            g.setFont (uiFont (10.0f));
            g.drawFittedText (text, getLocalBounds(), juce::Justification::centred, 1, 0.7f);
        }
    private:
        std::function<juce::String()> fn;
        juce::String text;
        juce::Colour colour;
    };
}

//==============================================================================
Sq10Panel::Sq10Panel (Sq10Processor& p) : proc (p)
{
    setSize (baseWidth, baseHeight);
    auto& apvts = proc.apvts;

    // ================================================================== CLOCK
    section ({ 16, 16, 300, 520 }, "CLOCK");
    {
        auto* t = knob (ids::tempo, { 91, 54, 150, 150 }, 0, {});
        t->getProperties().set ("big", true);
        t->getProperties().set ("capText", "TEMPO");
        t->setMouseDragSensitivity (400);

        lcd ([this]
        {
            const bool host = getValue (ids::hostSync) > 0.5f && proc.uiHostClock.load();
            return juce::StringArray { juce::String (host ? proc.uiBpm.load() : getValue (ids::tempo), 1) + (host ? " H" : "") };
        }, { 30, 216, 124, 32 }, 18.0f);

        syncButton = button ("HOST SYNC", { 172, 212, 118, 44 }, "INTERNAL", ids::hostSync);

        // independent clock rate per lane
        for (int lane = 0; lane < kNumLanes; ++lane)
        {
            const int cx = 66 + lane * 100;
            const auto L = juce::String::charToString ((juce::juce_wchar) ('A' + lane));
            auto* r = knob (ids::rate (lane), centred (cx, 298, 46, 46), rateNames().size(), L + " RATE", false);
            const auto id = ids::rate (lane);
            auto* d = lcd ([this, &apvts, id, lane]
            {
                if (lane == 1 && proc.readSettings().banks() == 2)
                    return juce::StringArray { "= A" };
                return juce::StringArray { apvts.getParameter (id)->getCurrentValueAsText() };
            }, centred (cx, 352, 76, 22), 13.0f);
            if (lane == 1)
                laneBRate = { r, d };
        }

        auto* mode = knob (ids::mode, centred (86, 418, 50, 50), 6, "MODE", false);
        knobLabels (*mode, modeNames());
        auto* dir = knob (ids::direction, centred (250, 418, 50, 50), 4, "DIRECTION", false);
        knobLabels (*dir, { "FWD", "REV", "PEND", "RAND" });

        runButton = button ("RUN", { 28, 480, 84, 44 }, " ", ids::run);
        auto* stepB = button ("STEP", { 124, 480, 84, 44 }, "ADVANCE");
        stepB->onClick = [this] { proc.requestStep(); };
        auto* resetB = button ("RESET", { 220, 480, 84, 44 }, "TO STEP 1");
        resetB->onClick = [this] { proc.requestReset(); };
    }

    // ============================================================== SEQUENCER
    section ({ 328, 16, 860, 520 }, "SEQUENCER");
    const int rowY[3] = { 100, 194, 288 };

    for (int lane = 0; lane < kNumLanes; ++lane)
    {
        auto tag = std::make_unique<Tag> ([this, lane]
        {
            const auto st = proc.readSettings();
            if (lane == 0) return juce::String ("PITCH");
            if (lane == 1 && st.banks() == 2) return juce::String ("PITCH 13-24");
            return "CC " + juce::String (st.ccNum[(size_t) (lane - 1)]);
        });
        tag->setBounds (340, rowY[lane] + 8, 68, 16);
        laneTags[lane] = tag.get();
        addAndMakeVisible (*tag);
        owned.push_back (std::move (tag));

        auto rateTag = std::make_unique<Tag> ([this, lane]
        {
            const auto st = proc.readSettings();
            if (lane == 1 && st.banks() == 2) return juce::String ("@ A RATE");
            return "@ " + proc.apvts.getParameter (ids::rate (lane))->getCurrentValueAsText();
        }, colours::textDim);
        rateTag->setBounds (340, rowY[lane] + 26, 68, 14);
        rateTags[lane] = rateTag.get();
        addAndMakeVisible (*rateTag);
        owned.push_back (std::move (rateTag));

        auto strip = std::make_unique<LcdStrip> ([this, lane] (int s)
        {
            const auto st = proc.readSettings();
            if (lane == 0 || (lane == 1 && st.banks() == 2))
                return noteName (st.pitchForStep (lane, s));
            return juce::String (st.ccValueForStep (lane - 1, s));
        },
        [this, lane]
        {
            const auto st = proc.readSettings();
            return lane == 0 || (lane == 1 && st.banks() == 2) || st.ccLaneActive (lane - 1);
        });
        strip->setBounds (gridX0, rowY[lane] + 30, colWidth * kNumSteps, 26);
        strips[lane] = strip.get();
        addAndMakeVisible (*strip);
        owned.push_back (std::move (strip));
    }

    for (int s = 0; s < kNumSteps; ++s)
    {
        const int cx = columnCentre (s);

        auto bar = std::make_unique<StepBar>();
        bar->setBounds (centred (cx, 62, 34, 10));
        stepBars[s] = bar.get();
        addAndMakeVisible (*bar);
        owned.push_back (std::move (bar));

        for (int lane = 0; lane < kNumLanes; ++lane)
        {
            auto* k = knob (ids::knob (lane, s), centred (cx, rowY[lane], 48, 48), 11, {});
            k->setMouseDragSensitivity (300);
            k->textFromValueFunction = [this, lane, s] (double v)
            {
                auto st = proc.readSettings();
                st.knob[(size_t) lane][(size_t) s] = (float) v;
                if (lane == 0 || (lane == 1 && st.banks() == 2))
                    return noteName (st.pitchForStep (lane, s));
                return "CC" + juce::String (st.ccNum[(size_t) (lane - 1)]) + " = " + juce::String (st.ccValueForStep (lane - 1, s));
            };
        }

        auto sp = std::make_unique<StepPad> (*apvts.getParameter (ids::stepSwitch (s)));
        sp->setBounds (centred (cx, 382, 54, 52));
        addAndMakeVisible (*sp);
        owned.push_back (std::move (sp));

        auto jack = std::make_unique<PatchJack> ("TRIG " + juce::String (s + 1), s);
        jack->setBounds (centred (cx, 448, 56, 50));
        trigJacks[s] = jack.get();
        addAndMakeVisible (*jack);
        owned.push_back (std::move (jack));
    }

    {
        auto jack = std::make_unique<PatchJack> ("RESET IN", -1);
        jack->setBounds (centred (372, 448, 64, 50));
        resetJack = jack.get();
        addAndMakeVisible (*jack);
        owned.push_back (std::move (jack));
    }

    for (auto* j : trigJacks)
    {
        j->onDragStart = [this] (PatchJack& jk, const juce::MouseEvent& e) { jackDown (jk, e); };
        j->onDragMove  = [this] (PatchJack& jk, const juce::MouseEvent& e) { jackDrag (jk, e); };
        j->onDragEnd   = [this] (PatchJack& jk, const juce::MouseEvent& e) { jackUp (jk, e); };
        j->onDoubleClick = [this] (PatchJack& jk, const juce::MouseEvent&)
        {
            if ((int) getValue (ids::resetPatch) == jk.getIndex() + 1) setValue (ids::resetPatch, 0.0f);
        };
    }
    resetJack->onDragStart = [this] (PatchJack& jk, const juce::MouseEvent& e) { jackDown (jk, e); };
    resetJack->onDragMove  = [this] (PatchJack& jk, const juce::MouseEvent& e) { jackDrag (jk, e); };
    resetJack->onDragEnd   = [this] (PatchJack& jk, const juce::MouseEvent& e) { jackUp (jk, e); };
    resetJack->onDoubleClick = [this] (PatchJack&, const juce::MouseEvent&) { setValue (ids::resetPatch, 0.0f); };

    // =============================================================== CHANNELS
    section ({ 1200, 16, 344, 520 }, "CHANNELS");
    {
        knob (ids::root,  centred (1258, 92, 48, 48), 11, "ROOT");
        knob (ids::range, centred (1372, 92, 48, 48), 5, "RANGE");
        knob (ids::porta, centred (1486, 92, 48, 48), 11, "PORTAMENTO");
        lcd ([&apvts] { return juce::StringArray { apvts.getParameter (ids::root)->getCurrentValueAsText() }; },  centred (1258, 148, 76, 24), 13.0f);
        lcd ([&apvts] { return juce::StringArray { apvts.getParameter (ids::range)->getCurrentValueAsText() }; }, centred (1372, 148, 76, 24), 13.0f);
        lcd ([&apvts] { return juce::StringArray { apvts.getParameter (ids::porta)->getCurrentValueAsText() }; }, centred (1486, 148, 76, 24), 13.0f);
    }

    for (int lane = 0; lane < 2; ++lane)
    {
        const int y0 = lane == 0 ? 186 : 356;
        auto* display = lcd ([this, lane]
        {
            const auto st = proc.readSettings();
            if (lane == 0 && st.banks() == 2)
                return juce::StringArray { "PITCH 13-24", "(24 STEP MODE)" };
            const int num = st.ccNum[(size_t) lane];
            const int out = proc.uiCc[lane].load();
            auto name = ccName (num).toUpperCase();
            return juce::StringArray { "CC " + juce::String (num).paddedLeft ('0', 3) + "  OUT " + (out < 0 ? juce::String ("--") : juce::String (out)),
                                       name.isEmpty() ? juce::String ("-") : name };
        }, { 1214, y0 + 20, 210, 46 }, 13.0f, true);
        display->onClick = [this, lane] { showCcMenu (lane); };

        auto* dn = button ("<", { 1432, y0 + 20, 48, 30 });
        dn->onClick = [this, lane] { nudge (ids::ccNum (lane), -1); };
        auto* up = button (">", { 1486, y0 + 20, 48, 30 });
        up->onClick = [this, lane] { nudge (ids::ccNum (lane), 1); };

        auto* glide = knob (ids::ccGlide (lane), centred (1250, y0 + 104, 44, 44), 11, "GLIDE");
        auto* mn = knob (ids::ccMin (lane), centred (1336, y0 + 104, 44, 44), 11, "MIN");
        auto* mx = knob (ids::ccMax (lane), centred (1422, y0 + 104, 44, 44), 11, "MAX");
        auto* on = button ("ON", { 1464, y0 + 86, 72, 44 }, lane == 0 ? "LANE B" : "LANE C", ids::ccOn (lane));

        if (lane == 0)
        {
            laneBControls = { display, dn, up, glide, mn, mx, on };
            laneBControls.insert (laneBControls.end(), laneBRate.begin(), laneBRate.end());
        }
    }

    // ================================================================= OUTPUT
    section ({ 16, 548, 420, 252 }, "OUTPUT");
    {
        const juce::String kid[4] { ids::duty, ids::swing, ids::velocity, ids::lastStep };
        const juce::String kname[4] { "DUTY", "SWING", "VELOCITY", "LAST STEP" };
        const int kticks[4] { 11, 11, 11, 12 };
        for (int i = 0; i < 4; ++i)
        {
            const int cx = 72 + i * 98;
            knob (kid[i], centred (cx, 606, 56, 56), kticks[i], kname[i]);
            const auto id = kid[i];
            lcd ([&apvts, id] { return juce::StringArray { apvts.getParameter (id)->getCurrentValueAsText() }; }, centred (cx, 668, 82, 24), 13.0f);
        }

        lcd ([&apvts] { return juce::StringArray { "MIDI " + apvts.getParameter (ids::channel)->getCurrentValueAsText() }; }, { 32, 712, 120, 32 }, 14.0f);
        auto* dn = button ("<", { 160, 712, 44, 30 });
        dn->onClick = [this] { nudge (ids::channel, -1); };
        auto* up = button (">", { 210, 712, 44, 30 });
        up->onClick = [this] { nudge (ids::channel, 1); };
        keyButton = button ("KEY TRANS", { 274, 712, 146, 44 }, "TRANSPOSE +0", ids::keyTrans);
    }

    // ================================================================== SCALE
    section ({ 448, 548, 472, 252 }, "SCALE");
    {
        auto padX = [] (int i) { return 684 + (int) std::lround ((i - 2.5) * 74.0); };
        const juce::Colour util[6] { colours::padBlue, colours::padBlue, colours::padRed, colours::padRed, colours::padOlive, colours::padOlive };
        const char* utilNames[6] { "ROOT -", "ROOT +", "OCT -", "OCT +", "RANGE -", "RANGE +" };
        for (int i = 0; i < 6; ++i)
        {
            pad (utilNames[i], util[i], centred (padX (i), 598, 64, 54), [this, i]
            {
                switch (i)
                {
                    case 0: nudge (ids::root, -1); break;
                    case 1: nudge (ids::root, 1); break;
                    case 2: nudge (ids::root, -12); break;
                    case 3: nudge (ids::root, 12); break;
                    case 4: nudge (ids::range, -1); break;
                    default: nudge (ids::range, 1); break;
                }
            });
        }

        const auto& names = scaleNames();
        const juce::Colour cyc[3] { colours::padRed, colours::padBlue, colours::padOlive };
        for (int i = 0; i < names.size(); ++i)
        {
            const int row = i / 6, col = i % 6;
            auto* sp = pad (names[i], cyc[(i + row) % 3], centred (padX (col), 668 + row * 70, 64, 54),
                            [this, i] { setValue (ids::scale, (float) i); });
            scalePads.push_back (sp);
        }
        pad ("RANDOM A", colours::padOlive, centred (padX (5), 738, 64, 54), [this]
        {
            for (int s = 0; s < kNumSteps; ++s)
                setValue (ids::knob (0, s), rng.nextFloat());
        });
    }

    // ================================================================== VOICE
    section ({ 932, 548, 364, 252 }, "VOICE");
    {
        knob (ids::pvCutoff, centred (1000, 604, 54, 54), 11, "CUTOFF");
        knob (ids::pvReso,   centred (1114, 604, 54, 54), 11, "EMPHASIS");
        knob (ids::pvEnv,    centred (1228, 604, 54, 54), 11, "CONTOUR");
        knob (ids::pvDecay,  centred (1114, 716, 54, 54), 11, "DECAY");
        knob (ids::pvLevel,  centred (1228, 716, 54, 54), 11, "VOLUME");
        button ("ON", { 954, 680, 92, 44 }, "PREVIEW", ids::pvOn);
        waveButton = button ("SAW", { 954, 738, 92, 44 }, "WAVE", ids::pvSquare);
    }

    // ================================================================ MONITOR
    section ({ 1308, 548, 236, 252 }, "MONITOR");
    {
        lcd ([this]
        {
            const auto st = proc.readSettings();
            const int col = proc.uiColumn.load();
            const int bank = proc.uiBank.load();
            const int note = proc.uiNote.load();
            const int patch = (int) getValue (ids::resetPatch);
            const int pos = col < 0 ? 0 : col + 1 + bank * st.lastStep;
            const int len = patch > 0 ? juce::jmin (st.lastStep, patch) : st.lastStep * st.banks();
            return juce::StringArray {
                "STEP " + two (pos) + " / " + two (len),
                "NOTE " + (note < 0 ? juce::String ("---") : noteName (note).paddedRight (' ', 3)) + (proc.uiGate.load() ? "  GATE" : "      "),
                patch > 0 ? "RESET < TRIG " + juce::String (patch) : juce::String ("RESET  NO CABLE")
            };
        }, { 1322, 574, 208, 100 }, 14.0f, true);

        clockLight = button ("CLOCK", { 1322, 686, 100, 30 });
        gateLight  = button ("GATE",  { 1430, 686, 100, 30 });
        clockLight->setInterceptsMouseClicks (false, false);
        gateLight->setInterceptsMouseClicks (false, false);
        auto* unplug = button ("UNPLUG CABLE", { 1322, 732, 208, 44 }, "OR DOUBLE-CLICK A JACK");
        unplug->onClick = [this] { setValue (ids::resetPatch, 0.0f); };
    }

    // ============================================================= BOTTOM BAR
    {
        auto* prev = button ("<", { 896, 814, 40, 52 });
        prev->setTextSize (18.0f);
        prev->onClick = [this] { loadPattern (patternIndex - 1); };

        auto* name = lcd ([this] { return juce::StringArray { proc.getPatternName() }; }, { 944, 814, 236, 52 }, 20.0f);
        name->onClick = [this]
        {
            juce::PopupMenu m;
            const auto& pats = factoryPatterns();
            for (int i = 0; i < (int) pats.size(); ++i)
                m.addItem (i + 1, pats[(size_t) i].name, true, i == patternIndex);
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [this] (int r) { if (r > 0) loadPattern (r - 1); });
        };

        auto* next = button (">", { 1188, 814, 40, 52 });
        next->setTextSize (18.0f);
        next->onClick = [this] { loadPattern (patternIndex + 1); };

        auto* rnd = button ("RANDOM", { 1238, 814, 94, 52 });
        rnd->setTextSize (14.0f);
        rnd->setTextColour (colours::orange);
        rnd->onClick = [this]
        {
            randomisePattern (proc.apvts, rng);
            proc.setPatternName ("random");
        };
        auto* save = button ("SAVE", { 1340, 814, 66, 52 });
        save->setTextSize (14.0f);
        save->onClick = [this] { savePatternFile(); };
        auto* load = button ("LOAD", { 1412, 814, 66, 52 });
        load->setTextSize (14.0f);
        load->onClick = [this] { loadPatternFile(); };
        auto* init = button ("INIT", { 1484, 814, 60, 52 });
        init->setTextSize (14.0f);
        init->onClick = [this] { loadPattern (0); };
    }

    // cable overlay on top of everything
    {
        auto overlay = std::make_unique<CableOverlay>();
        overlay->setBounds (getLocalBounds());
        cables = overlay.get();
        addAndMakeVisible (*overlay);
        owned.push_back (std::move (overlay));
    }

    const auto current = proc.getPatternName();
    for (int i = 0; i < (int) factoryPatterns().size(); ++i)
        if (current == factoryPatterns()[(size_t) i].name)
            patternIndex = i;

    timerCallback();
    startTimerHz (30);
}

Sq10Panel::~Sq10Panel()
{
    stopTimer();
}

//==============================================================================
juce::Slider* Sq10Panel::knob (const juce::String& id, Rectangle<int> b, int ticks, const juce::String& cap, bool arc)
{
    auto s = std::make_unique<juce::Slider> (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox);
    s->setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    s->getProperties().set ("ticks", ticks);
    s->getProperties().set ("arc", arc);
    s->setPopupDisplayEnabled (true, true, this);
    s->setMouseDragSensitivity (220);
    s->setBounds (b);
    sliderAttachments.push_back (std::make_unique<SliderAttachment> (proc.apvts, id, *s));
    if (auto* prm = proc.apvts.getParameter (id))
        s->setDoubleClickReturnValue (true, prm->convertFrom0to1 (prm->getDefaultValue()));
    addAndMakeVisible (*s);
    if (cap.isNotEmpty())
        caption (*s, cap);
    auto* raw = s.get();
    owned.push_back (std::move (s));
    return raw;
}

BarButton* Sq10Panel::button (const juce::String& text, Rectangle<int> b, const juce::String& cap, const juce::String& paramId)
{
    auto btn = std::make_unique<BarButton> (text, cap, paramId.isNotEmpty());
    btn->setBounds (b);
    if (paramId.isNotEmpty())
        buttonAttachments.push_back (std::make_unique<ButtonAttachment> (proc.apvts, paramId, *btn));
    addAndMakeVisible (*btn);
    auto* raw = btn.get();
    owned.push_back (std::move (btn));
    return raw;
}

Lcd* Sq10Panel::lcd (std::function<juce::StringArray()> fn, Rectangle<int> b, float size, bool rule)
{
    auto l = std::make_unique<Lcd> (std::move (fn), size, rule);
    l->setBounds (b);
    addAndMakeVisible (*l);
    auto* raw = l.get();
    lcds.push_back (raw);
    owned.push_back (std::move (l));
    return raw;
}

Pad* Sq10Panel::pad (const juce::String& text, juce::Colour colour, Rectangle<int> b, std::function<void()> onClick)
{
    auto pd = std::make_unique<Pad> (text, colour);
    pd->setBounds (b);
    pd->onClick = std::move (onClick);
    addAndMakeVisible (*pd);
    auto* raw = pd.get();
    owned.push_back (std::move (pd));
    return raw;
}

void Sq10Panel::section (Rectangle<int> r, const juce::String& title) { sections.emplace_back (r, title); }
void Sq10Panel::caption (juce::Component& c, const juce::String& text) { captions.push_back ({ &c, text }); }
void Sq10Panel::knobLabels (juce::Slider& s, juce::StringArray labels) { labelSets.push_back ({ &s, std::move (labels) }); }

float Sq10Panel::getValue (const juce::String& id) const { return sq10::getParam (proc.apvts, id); }
void  Sq10Panel::setValue (const juce::String& id, float v) { sq10::setParam (proc.apvts, id, v); }

void Sq10Panel::nudge (const juce::String& id, int delta)
{
    if (auto* prm = dynamic_cast<juce::RangedAudioParameter*> (proc.apvts.getParameter (id)))
    {
        const auto& range = prm->getNormalisableRange();
        setValue (id, juce::jlimit (range.start, range.end, getValue (id) + (float) delta));
    }
}

void Sq10Panel::showCcMenu (int lane)
{
    juce::PopupMenu menu;
    const int current = (int) getValue (ids::ccNum (lane));
    for (int group = 0; group < 8; ++group)
    {
        juce::PopupMenu sub;
        for (int cc = group * 16; cc < group * 16 + 16; ++cc)
        {
            auto n = ccName (cc);
            sub.addItem (cc + 1, "CC " + juce::String (cc) + (n.isNotEmpty() ? "  " + n : juce::String()), true, cc == current);
        }
        menu.addSubMenu ("CC " + juce::String (group * 16) + " - " + juce::String (group * 16 + 15), sub, true, nullptr, current / 16 == group);
    }
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this),
                        [this, lane] (int r) { if (r > 0) setValue (ids::ccNum (lane), (float) (r - 1)); });
}

//==============================================================================
// Patch cables
juce::Point<float> Sq10Panel::jackCentre (const PatchJack& j) const
{
    return j.socketCentre() + j.getPosition().toFloat();
}

PatchJack* Sq10Panel::jackAt (juce::Point<float> pos) const
{
    if (resetJack->getBounds().toFloat().expanded (6.0f).contains (pos))
        return resetJack;
    for (auto* j : trigJacks)
        if (j->getBounds().toFloat().expanded (4.0f).contains (pos))
            return j;
    return nullptr;
}

void Sq10Panel::jackDown (PatchJack& jack, const juce::MouseEvent& e)
{
    const int patch = (int) getValue (ids::resetPatch);
    dragPos = e.getEventRelativeTo (this).position;

    if (&jack == resetJack)
    {
        if (patch > 0) { drag = Drag::moveResetEnd; dragAnchorStep = patch - 1; }
        else           { drag = Drag::newFromReset; dragAnchorStep = -1; }
    }
    else
    {
        if (patch == jack.getIndex() + 1) { drag = Drag::moveStepEnd; dragAnchorStep = -1; }
        else                              { drag = Drag::newFromStep; dragAnchorStep = jack.getIndex(); }
    }
}

void Sq10Panel::jackDrag (PatchJack&, const juce::MouseEvent& e)
{
    if (drag == Drag::none) return;
    dragPos = e.getEventRelativeTo (this).position;

    auto* target = jackAt (dragPos);
    const bool wantReset = drag == Drag::newFromStep || drag == Drag::moveResetEnd;
    resetJack->setHighlighted (wantReset && target == resetJack);
    for (auto* j : trigJacks)
        j->setHighlighted (! wantReset && target == j);
    updateCables();
}

void Sq10Panel::jackUp (PatchJack&, const juce::MouseEvent& e)
{
    if (drag == Drag::none) return;
    dragPos = e.getEventRelativeTo (this).position;
    auto* target = jackAt (dragPos);
    const bool moved = e.getDistanceFromDragStart() > 4;

    switch (drag)
    {
        case Drag::newFromStep:
        case Drag::moveResetEnd:
            if (target == resetJack)  setValue (ids::resetPatch, (float) (dragAnchorStep + 1));
            else if (moved && drag == Drag::moveResetEnd) setValue (ids::resetPatch, 0.0f);
            break;

        case Drag::newFromReset:
        case Drag::moveStepEnd:
            if (target != nullptr && target != resetJack) setValue (ids::resetPatch, (float) (target->getIndex() + 1));
            else if (moved && drag == Drag::moveStepEnd) setValue (ids::resetPatch, 0.0f);
            break;

        case Drag::none: break;
    }

    drag = Drag::none;
    resetJack->setHighlighted (false);
    for (auto* j : trigJacks) j->setHighlighted (false);
    updateCables();
}

void Sq10Panel::updateCables()
{
    std::vector<CableOverlay::Cable> list;
    const int patch = (int) getValue (ids::resetPatch);
    const auto resetPt = jackCentre (*resetJack);

    if (drag == Drag::none)
    {
        if (patch > 0)
            list.push_back ({ jackCentre (*trigJacks[patch - 1]), resetPt, colours::cable });
    }
    else if (drag == Drag::newFromStep || drag == Drag::moveResetEnd)
    {
        list.push_back ({ jackCentre (*trigJacks[dragAnchorStep]), dragPos, colours::cable });
    }
    else
    {
        list.push_back ({ dragPos, resetPt, colours::cable });
    }
    cables->setCables (std::move (list));
}

//==============================================================================
// Patterns
void Sq10Panel::loadPattern (int index)
{
    const auto& pats = factoryPatterns();
    const int n = (int) pats.size();
    patternIndex = ((index % n) + n) % n;
    applyPattern (proc.apvts, pats[(size_t) patternIndex]);
    proc.setPatternName (pats[(size_t) patternIndex].name);
}

void Sq10Panel::savePatternFile()
{
    chooser = std::make_unique<juce::FileChooser> ("Save sq10 pattern",
                  juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile (proc.getPatternName() + ".sq10"),
                  "*.sq10");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                              | juce::FileBrowserComponent::warnAboutOverwriting,
                          [this] (const juce::FileChooser& fc)
    {
        auto f = fc.getResult();
        if (f == juce::File()) return;
        f = f.withFileExtension ("sq10");
        proc.setPatternName (f.getFileNameWithoutExtension());
        if (auto xml = proc.apvts.copyState().createXml())
            xml->writeTo (f);
    });
}

void Sq10Panel::loadPatternFile()
{
    chooser = std::make_unique<juce::FileChooser> ("Load sq10 pattern",
                  juce::File::getSpecialLocation (juce::File::userDocumentsDirectory), "*.sq10");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this] (const juce::FileChooser& fc)
    {
        const auto f = fc.getResult();
        if (! f.existsAsFile()) return;
        if (auto xml = juce::XmlDocument::parse (f))
        {
            if (xml->hasTagName (proc.apvts.state.getType()))
            {
                proc.apvts.replaceState (juce::ValueTree::fromXml (*xml));
                proc.setPatternName (f.getFileNameWithoutExtension());
            }
        }
    });
}

//==============================================================================
void Sq10Panel::paint (juce::Graphics& g)
{
    using namespace juce;
    const auto full = getLocalBounds().toFloat();

    // brushed light panel
    g.setGradientFill (ColourGradient (colours::panelLight, 0.0f, 0.0f, colours::panel, 0.0f, full.getBottom(), false));
    g.fillRect (full);
    Random grain (7);
    for (int i = 0; i < 900; ++i)
    {
        const float y = grain.nextFloat() * full.getHeight();
        const float x = grain.nextFloat() * full.getWidth();
        const float len = 40.0f + grain.nextFloat() * 260.0f;
        g.setColour ((grain.nextBool() ? Colours::white : Colour (0xff8a8274)).withAlpha (0.05f + grain.nextFloat() * 0.06f));
        g.fillRect (x, y, len, 1.0f);
    }

    // sections
    for (auto& [r, title] : sections)
    {
        const auto rf = r.toFloat();
        g.setColour (Colours::white.withAlpha (0.10f));
        g.fillRoundedRectangle (rf, 8.0f);
        g.setColour (Colours::white.withAlpha (0.55f));
        g.drawRoundedRectangle (rf.translated (0.0f, 1.0f).reduced (0.5f), 8.0f, 1.0f);
        g.setColour (colours::border);
        g.drawRoundedRectangle (rf.reduced (0.5f), 8.0f, 1.2f);

        g.setColour (colours::text);
        g.setFont (uiFont (13.0f));
        g.drawText (title, rf.withHeight (34.0f), Justification::centred);
    }

    // channel sub-headings
    g.setFont (uiFont (11.5f));
    g.setColour (colours::text);
    g.drawText ("A  -  PITCH", 1214, 44, 200, 14, Justification::left);
    g.drawText ("B  -  MIDI CC", 1214, 190, 200, 14, Justification::left);
    g.drawText ("C  -  MIDI CC", 1214, 360, 200, 14, Justification::left);
    g.setColour (colours::border);
    g.fillRect (1214, 180, 316, 1);
    g.fillRect (1214, 350, 316, 1);

    // step numbers and lane letters
    g.setFont (uiFont (12.0f));
    for (int s = 0; s < kNumSteps; ++s)
        g.drawText (String (s + 1), columnCentre (s) - 20, 38, 40, 16, Justification::centred);
    g.setColour (colours::textDim);
    g.setFont (uiFont (10.0f));
    g.drawText ("STEP", 340, 38, 68, 16, Justification::centred);
    g.drawText ("SWITCH", 340, 370, 68, 16, Justification::centred);

    g.setColour (colours::text);
    g.setFont (Font (FontOptions (30.0f, Font::bold)));
    const int rowY[3] = { 100, 194, 288 };
    for (int lane = 0; lane < 3; ++lane)
        g.drawText (String::charToString ((juce_wchar) ('A' + lane)), 340, rowY[lane] - 30, 68, 36, Justification::centred);

    // column guides
    g.setColour (colours::border.withAlpha (0.45f));
    for (int s = 1; s < kNumSteps; ++s)
        g.fillRect (gridX0 + s * colWidth, 52, 1, 360);

    g.setColour (colours::textDim);
    g.setFont (uiFont (10.0f, false));
    g.drawText ("Drag a cable from a step's TRIG jack into RESET IN to end the sequence on that step.",
                340, 514, 840, 16, Justification::centred);

    // captions under controls
    g.setFont (uiFont (10.5f));
    for (auto& c : captions)
    {
        const auto b = c.comp->getBounds();
        const int w = jmax (b.getWidth() + 40, 96);
        g.setColour (c.comp->isEnabled() ? colours::text : colours::textDim.withAlpha (0.5f));
        g.drawText (c.text, b.getCentreX() - w / 2, b.getBottom() + 2, w, 14, Justification::centred);
    }

    // labels around stepped knobs
    g.setFont (uiFont (8.5f));
    for (auto& set : labelSets)
    {
        const auto b = set.slider->getBounds().toFloat();
        const auto c = b.getCentre();
        const float R = b.getWidth() * 0.5f;
        const auto rp = set.slider->getRotaryParameters();
        const int n = set.labels.size();
        for (int i = 0; i < n; ++i)
        {
            const float a = rp.startAngleRadians + (n > 1 ? (float) i / (float) (n - 1) : 0.5f) * (rp.endAngleRadians - rp.startAngleRadians);
            const auto p1 = c.getPointOnCircumference (R * 0.98f, a);
            const auto p2 = c.getPointOnCircumference (R * 1.18f, a);
            g.setColour (colours::dots);
            g.drawLine (Line<float> (p1, p2), 1.0f);

            const float sx = std::sin (a);
            const float tw = 46.0f;
            Rectangle<float> tr;
            if (sx > 0.25f)       tr = { p2.x + 2.0f, p2.y - 6.0f, tw, 12.0f };
            else if (sx < -0.25f) tr = { p2.x - 2.0f - tw, p2.y - 6.0f, tw, 12.0f };
            else                  tr = { p2.x - tw * 0.5f, p2.y - 13.0f, tw, 12.0f };
            g.setColour (colours::text);
            g.drawText (set.labels[i], tr, sx > 0.25f ? Justification::centredLeft
                                         : (sx < -0.25f ? Justification::centredRight : Justification::centred));
        }
    }

    // bottom bar
    g.setColour (colours::text);
    g.setFont (Font (FontOptions (44.0f, Font::bold)));
    g.drawText ("sq10", 30, 812, 140, 56, Justification::centredLeft);
    g.setColour (colours::text.withAlpha (0.8f));
    g.fillRect (166, 820, 2, 42);
    g.fillRect (420, 820, 2, 42);
    g.setFont (uiFont (11.5f));
    g.drawText ("THREE CHANNEL", 184, 822, 220, 16, Justification::left);
    g.drawText ("STEP SEQUENCER", 184, 844, 220, 16, Justification::left);
    g.drawText ("12 STEP  x  3 CHANNEL", 438, 822, 260, 16, Justification::left);
    g.drawText ("VERSION " + String (SQ10_VERSION), 438, 844, 260, 16, Justification::left);

    // [byte] badge
    auto badge = Rectangle<float> (738.0f, 814.0f, 148.0f, 52.0f);
    g.setColour (Colours::white.withAlpha (0.45f));
    g.drawRoundedRectangle (badge.translated (0.0f, 1.0f).reduced (0.5f), 5.0f, 1.0f);
    g.setColour (Colour (0xff1c1c1c));
    g.fillRoundedRectangle (badge, 5.0f);
    g.setColour (Colour (0xffeeeeee));
    g.setFont (lcdFont (24.0f));
    g.drawText ("[byte]", badge, Justification::centred);
}

//==============================================================================
void Sq10Panel::timerCallback()
{
    const auto st = proc.readSettings();
    const int column = proc.uiColumn.load();
    const int bank = proc.uiBank.load();
    const bool gate = proc.uiGate.load();
    const bool running = proc.uiRunning.load();
    const bool twentyFour = st.banks() == 2;

    for (int s = 0; s < kNumSteps; ++s)
        static_cast<StepBar*> (stepBars[s])->setLit (s == column ? (gate ? 1.0f : 0.6f) : 0.0f);

    strips[0]->refresh (! twentyFour || bank == 0 ? column : -1);
    strips[1]->refresh (twentyFour ? (bank == 1 ? column : -1) : proc.uiLaneColumn[1].load());
    strips[2]->refresh (proc.uiLaneColumn[2].load());

    for (auto* t : laneTags)
        static_cast<Tag*> (t)->refresh();
    for (auto* t : rateTags)
        static_cast<Tag*> (t)->refresh();
    for (auto* l : lcds)
        l->refresh();

    for (auto* c : laneBControls)
    {
        if (c->isEnabled() == twentyFour)
        {
            c->setEnabled (! twentyFour);
            c->setAlpha (twentyFour ? 0.45f : 1.0f);
            repaint();
        }
    }

    for (int i = 0; i < (int) scalePads.size(); ++i)
        scalePads[(size_t) i]->setSelected (i == st.scale);

    // trig jack activity + reset flash
    const int fires = proc.uiFireCount.load();
    if (fires != lastFire && column >= 0)
        stepFlash[column] = 1.0f;
    lastFire = fires;
    const int resets = proc.uiResetCount.load();
    if (resets != lastReset) resetFlash = 1.0f;
    lastReset = resets;
    const int clk = proc.uiClockFlash.load();
    if (clk != lastClock) clockFlash = 1.0f;
    lastClock = clk;

    for (int s = 0; s < kNumSteps; ++s)
    {
        trigJacks[s]->setActivity (stepFlash[s]);
        stepFlash[s] *= 0.6f;
    }
    resetJack->setActivity (resetFlash);
    resetFlash *= 0.6f;

    clockLight->setLit (clockFlash > 0.3f);
    clockFlash *= 0.5f;
    gateLight->setLit (gate);

    // button captions
    const bool runOn = getValue (ids::run) > 0.5f;
    runButton->setCaption (running ? "PLAYING" : (runOn ? (st.playMode() == PlayManual ? "MANUAL" : "WAIT HOST") : "STOPPED"));
    syncButton->setCaption (getValue (ids::hostSync) > 0.5f ? (proc.uiHostClock.load() ? "HOST" : "NO HOST: INT") : "INTERNAL");
    const int tr = proc.uiTranspose.load();
    keyButton->setCaption ("TRANSPOSE " + juce::String (tr > 0 ? "+" : "") + juce::String (tr));
    waveButton->setButtonText (getValue (ids::pvSquare) > 0.5f ? "SQUARE" : "SAW");

    const int patch = (int) getValue (ids::resetPatch);
    if (patch != lastPatch && drag == Drag::none)
    {
        lastPatch = patch;
        updateCables();
    }
}

//==============================================================================
Sq10Editor::Sq10Editor (Sq10Processor& p) : AudioProcessorEditor (p)
{
    setLookAndFeel (&lnf);
    panel = std::make_unique<Sq10Panel> (p);
    addAndMakeVisible (*panel);

    setResizable (true, true);
    setResizeLimits (Sq10Panel::baseWidth / 2, Sq10Panel::baseHeight / 2,
                     Sq10Panel::baseWidth * 3 / 2, Sq10Panel::baseHeight * 3 / 2);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) Sq10Panel::baseWidth / (double) Sq10Panel::baseHeight);

    setSize (juce::roundToInt (Sq10Panel::baseWidth * 0.85), juce::roundToInt (Sq10Panel::baseHeight * 0.85));
}

Sq10Editor::~Sq10Editor()
{
    panel.reset();
    setLookAndFeel (nullptr);
}

void Sq10Editor::resized()
{
    panel->setTransform (juce::AffineTransform::scale ((float) getWidth() / (float) Sq10Panel::baseWidth));
}
