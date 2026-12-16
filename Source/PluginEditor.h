#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "ByteLookAndFeel.h"
#include "Components.h"

class Sq10Panel : public juce::Component, private juce::Timer
{
public:
    static constexpr int baseWidth  = 1560;
    static constexpr int baseHeight = 880;

    explicit Sq10Panel (Sq10Processor&);
    ~Sq10Panel() override;

    void paint (juce::Graphics&) override;

private:
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

    void timerCallback() override;

    // builders
    juce::Slider*     knob (const juce::String& paramId, juce::Rectangle<int> bounds, int ticks,
                            const juce::String& caption, bool arc = true);
    sq10::BarButton*  button (const juce::String& text, juce::Rectangle<int> bounds,
                              const juce::String& caption = {}, const juce::String& paramId = {});
    sq10::Lcd*        lcd (std::function<juce::StringArray()> fn, juce::Rectangle<int> bounds, float size = 15.0f, bool rule = false);
    sq10::Pad*        pad (const juce::String& text, juce::Colour colour, juce::Rectangle<int> bounds, std::function<void()> onClick);
    void section (juce::Rectangle<int> r, const juce::String& title);
    void caption (juce::Component& c, const juce::String& text);
    void knobLabels (juce::Slider& s, juce::StringArray labels);

    // parameter helpers
    float getValue (const juce::String& id) const;
    void  setValue (const juce::String& id, float realValue);
    void  nudge (const juce::String& id, int delta);
    void  showCcMenu (int lane);

    // patch cable handling
    void jackDown (sq10::PatchJack&, const juce::MouseEvent&);
    void jackDrag (sq10::PatchJack&, const juce::MouseEvent&);
    void jackUp   (sq10::PatchJack&, const juce::MouseEvent&);
    sq10::PatchJack* jackAt (juce::Point<float> panelPos) const;
    juce::Point<float> jackCentre (const sq10::PatchJack&) const;
    void updateCables();

    // patterns
    void loadPattern (int index);
    void savePatternFile();
    void loadPatternFile();

    Sq10Processor& proc;

    std::vector<std::unique_ptr<juce::Component>> owned;
    std::vector<std::unique_ptr<SliderAttachment>> sliderAttachments;
    std::vector<std::unique_ptr<ButtonAttachment>> buttonAttachments;
    std::vector<sq10::Lcd*> lcds;

    struct Caption { juce::Component* comp; juce::String text; };
    struct KnobLabelSet { juce::Slider* slider; juce::StringArray labels; };
    std::vector<Caption> captions;
    std::vector<KnobLabelSet> labelSets;
    std::vector<std::pair<juce::Rectangle<int>, juce::String>> sections;

    sq10::LcdStrip* strips[sq10::kNumLanes] {};
    juce::Component* stepBars[sq10::kNumSteps] {};
    sq10::PatchJack* trigJacks[sq10::kNumSteps] {};
    sq10::PatchJack* resetJack = nullptr;
    sq10::CableOverlay* cables = nullptr;
    std::vector<sq10::Pad*> scalePads;
    std::vector<juce::Component*> laneBControls;
    sq10::BarButton* runButton = nullptr;
    sq10::BarButton* syncButton = nullptr;
    sq10::BarButton* keyButton = nullptr;
    sq10::BarButton* waveButton = nullptr;
    sq10::BarButton* clockLight = nullptr;
    sq10::BarButton* gateLight = nullptr;
    juce::Component* laneTags[sq10::kNumLanes] {};
    juce::Component* rateTags[sq10::kNumLanes] {};
    std::vector<juce::Component*> laneBRate;

    // drag state
    enum class Drag { none, newFromStep, moveStepEnd, newFromReset, moveResetEnd };
    Drag drag = Drag::none;
    int dragAnchorStep = -1;
    juce::Point<float> dragPos;

    int lastFire = 0, lastReset = 0, lastClock = 0;
    float stepFlash[sq10::kNumSteps] {};
    float resetFlash = 0.0f, clockFlash = 0.0f;
    int lastPatch = -1;
    int patternIndex = 0;

    std::unique_ptr<juce::FileChooser> chooser;
    juce::Random rng;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Sq10Panel)
};

class Sq10Editor : public juce::AudioProcessorEditor
{
public:
    explicit Sq10Editor (Sq10Processor&);
    ~Sq10Editor() override;

    void paint (juce::Graphics&) override {}
    void resized() override;

private:
    sq10::ByteLookAndFeel lnf;
    std::unique_ptr<Sq10Panel> panel;
    juce::TooltipWindow tooltips { this, 600 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Sq10Editor)
};
