#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Parameters.h"
#include "PreviewVoice.h"
#include "Sequencer.h"

class Sq10Processor : public juce::AudioProcessor
{
public:
    Sq10Processor();
    ~Sq10Processor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "sq10"; }
    bool acceptsMidi() const override  { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

    // ---- GUI -> audio requests
    void requestStep()  { pendingSteps.fetch_add (1); }
    void requestReset() { pendingReset.store (true); }

    // ---- audio -> GUI state
    std::atomic<int>  uiColumn { -1 };
    std::atomic<int>  uiLaneColumn[sq10::kNumLanes] { { -1 }, { -1 }, { -1 } };
    std::atomic<int>  uiBank { 0 };
    std::atomic<bool> uiGate { false };
    std::atomic<int>  uiNote { -1 };
    std::atomic<bool> uiFinished { false };
    std::atomic<bool> uiRunning { false };
    std::atomic<int>  uiCc[2] { { -1 }, { -1 } };
    std::atomic<int>  uiClockFlash { 0 };
    std::atomic<int>  uiTranspose { 0 };
    std::atomic<bool> uiHostClock { false };
    std::atomic<int>  uiFireCount { 0 };
    std::atomic<float> uiBpm { 120.0f };
    std::atomic<int>  uiResetCount { 0 };

    // Name of the loaded pattern (message thread only; stored in the state tree).
    juce::String getPatternName() const { return apvts.state.getProperty ("patternName", "init").toString(); }
    void setPatternName (const juce::String& n) { apvts.state.setProperty ("patternName", n, nullptr); }

    // Builds the engine settings from the current parameter values (also used by the editor).
    sq10::Settings readSettings() const;

private:
    struct Params
    {
        std::atomic<float>* run = nullptr;
        std::atomic<float>* hostSync = nullptr;
        std::atomic<float>* tempo = nullptr;
        std::atomic<float>* rate[sq10::kNumLanes] {};
        std::atomic<float>* mode = nullptr;
        std::atomic<float>* direction = nullptr;
        std::atomic<float>* lastStep = nullptr;
        std::atomic<float>* resetPatch = nullptr;
        std::atomic<float>* duty = nullptr;
        std::atomic<float>* swing = nullptr;
        std::atomic<float>* velocity = nullptr;
        std::atomic<float>* channel = nullptr;
        std::atomic<float>* keyTrans = nullptr;
        std::atomic<float>* root = nullptr;
        std::atomic<float>* range = nullptr;
        std::atomic<float>* scale = nullptr;
        std::atomic<float>* porta = nullptr;
        std::atomic<float>* ccNum[2] {};
        std::atomic<float>* ccMin[2] {};
        std::atomic<float>* ccMax[2] {};
        std::atomic<float>* ccGlide[2] {};
        std::atomic<float>* ccOn[2] {};
        std::atomic<float>* knob[sq10::kNumLanes][sq10::kNumSteps] {};
        std::atomic<float>* sw[sq10::kNumSteps] {};
        std::atomic<float>* pvOn = nullptr;
        std::atomic<float>* pvSquare = nullptr;
        std::atomic<float>* pvCutoff = nullptr;
        std::atomic<float>* pvReso = nullptr;
        std::atomic<float>* pvEnv = nullptr;
        std::atomic<float>* pvDecay = nullptr;
        std::atomic<float>* pvLevel = nullptr;
    } p;

    sq10::Engine engine;
    sq10::PreviewVoice voice;
    juce::MidiBuffer outMidi;

    double sampleRate = 44100.0;
    double internalPpq = 0.0;
    double lastPpqEnd = 0.0;
    long long lastTickIndex[sq10::kNumLanes] { std::numeric_limits<long long>::min(), std::numeric_limits<long long>::min(), std::numeric_limits<long long>::min() };
    void resetTickIndices() { for (auto& t : lastTickIndex) t = std::numeric_limits<long long>::min(); }
    bool wasRunning = false;
    int transpose = 0;

    std::atomic<int>  pendingSteps { 0 };
    std::atomic<bool> pendingReset { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Sq10Processor)
};
