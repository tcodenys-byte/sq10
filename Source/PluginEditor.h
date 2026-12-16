#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "MoogLookAndFeel.h"
#include "Components.h"

// The hardware panel, laid out at a fixed base size and scaled by the editor.
class Sq10Panel : public juce::Component, private juce::Timer
{
public:
    static constexpr int baseWidth  = 1480;
    static constexpr int baseHeight = 800;

    explicit Sq10Panel (Sq10Processor&);
    ~Sq10Panel() override;

    void paint (juce::Graphics&) override;

private:
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using ComboAttachment  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

    void timerCallback() override;

    juce::Slider*   knob   (const juce::String& paramId, juce::Rectangle<int> bounds, int ticks, const juce::String& caption);
    juce::Slider*   fader  (const juce::String& paramId, juce::Rectangle<int> bounds, const juce::String& caption);
    juce::ComboBox* combo  (const juce::String& paramId, juce::Rectangle<int> bounds, const juce::String& caption);
    sq10::Rocker*   rocker (const juce::String& paramId, juce::Rectangle<int> bounds, juce::Colour colour,
                            const juce::String& onText, const juce::String& offText, const juce::String& caption);
    sq10::Readout*  readout (std::function<juce::String()> fn, juce::Rectangle<int> bounds, float fontSize = 12.5f);
    void section (juce::Rectangle<int> r, const juce::String& title);
    void caption (juce::Component& c, const juce::String& text);

    void paintWood (juce::Graphics&, juce::Rectangle<float>);

    Sq10Processor& proc;

    std::vector<std::unique_ptr<juce::Component>> owned;
    std::vector<std::unique_ptr<SliderAttachment>> sliderAttachments;
    std::vector<std::unique_ptr<ButtonAttachment>> buttonAttachments;
    std::vector<std::unique_ptr<ComboAttachment>>  comboAttachments;
    std::vector<sq10::Readout*> readouts;

    struct Caption { juce::Component* comp; juce::String text; };
    std::vector<Caption> captions;
    std::vector<std::pair<juce::Rectangle<int>, juce::String>> sections;

    // things the timer touches
    sq10::Led* stepLeds[sq10::kNumSteps] {};
    sq10::Readout* stepReadouts[sq10::kNumLanes][sq10::kNumSteps] {};
    sq10::Led* laneLeds[sq10::kNumLanes] {};
    sq10::Led* runLamp = nullptr;
    sq10::Jack* jacks[6] {};
    std::vector<juce::Component*> laneBControls;
    sq10::PushButton* runButton = nullptr;

    int lastClockFlash = 0;
    float clockLevel = 0.0f;
    int lastColumn = -1;
    float resetLevel = 0.0f;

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
    sq10::MoogLookAndFeel lnf;
    std::unique_ptr<Sq10Panel> panel;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Sq10Editor)
};
