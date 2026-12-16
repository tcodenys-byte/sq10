#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Sequencer.h"

namespace sq10
{
namespace ids
{
    inline const juce::String run       = "run";
    inline const juce::String hostSync  = "hostsync";
    inline const juce::String tempo     = "tempo";
    // per-lane clock rates (lane 0 = A, 1 = B, 2 = C)
    inline juce::String rate (int lane) { return juce::String::charToString ((juce::juce_wchar) ('a' + lane)) + "_rate"; }
    inline const juce::String mode      = "mode";
    inline const juce::String direction = "direction";
    inline const juce::String lastStep  = "laststep";
    inline const juce::String resetPatch = "resetpatch";
    inline const juce::String duty      = "duty";
    inline const juce::String swing     = "swing";
    inline const juce::String velocity  = "velocity";
    inline const juce::String channel   = "midich";
    inline const juce::String keyTrans  = "keytrans";

    inline const juce::String root      = "a_root";
    inline const juce::String range     = "a_range";
    inline const juce::String scale     = "a_scale";
    inline const juce::String porta     = "a_porta";

    // lane 0 = B, lane 1 = C
    inline juce::String ccNum   (int lane) { return juce::String (lane == 0 ? "b" : "c") + "_cc"; }
    inline juce::String ccMin   (int lane) { return juce::String (lane == 0 ? "b" : "c") + "_min"; }
    inline juce::String ccMax   (int lane) { return juce::String (lane == 0 ? "b" : "c") + "_max"; }
    inline juce::String ccGlide (int lane) { return juce::String (lane == 0 ? "b" : "c") + "_glide"; }
    inline juce::String ccOn    (int lane) { return juce::String (lane == 0 ? "b" : "c") + "_on"; }

    // steps are 1-based in IDs: s1_a ... s12_c, s1_sw ...
    inline juce::String knob (int lane, int step) { return "s" + juce::String (step + 1) + "_" + juce::String::charToString ((juce::juce_wchar) ('a' + lane)); }
    inline juce::String stepSwitch (int step)     { return "s" + juce::String (step + 1) + "_sw"; }

    inline const juce::String pvOn     = "pv_on";
    inline const juce::String pvSquare = "pv_square";
    inline const juce::String pvCutoff = "pv_cutoff";
    inline const juce::String pvReso   = "pv_reso";
    inline const juce::String pvEnv    = "pv_env";
    inline const juce::String pvDecay  = "pv_decay";
    inline const juce::String pvLevel  = "pv_level";
}

inline const juce::StringArray& rateNames()
{
    // slowest to fastest; D = dotted, T = triplet
    static const juce::StringArray n { "1/1", "1/2", "1/4D", "1/2T", "1/4", "1/8D", "1/4T",
                                       "1/8", "1/16D", "1/8T", "1/16", "1/16T", "1/32" };
    return n;
}

constexpr int kDefaultRate = 10; // 1/16

inline double rateBeats (int idx)
{
    static const double b[] { 4.0, 2.0, 1.5, 4.0 / 3.0, 1.0, 0.75, 2.0 / 3.0,
                              0.5, 0.375, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125 };
    return b[juce::jlimit (0, 12, idx)];
}

inline const juce::StringArray& modeNames()
{
    static const juce::StringArray n { "12 CONT", "12 ONCE", "12 MAN", "24 CONT", "24 ONCE", "24 MAN" };
    return n;
}

inline const juce::StringArray& directionNames()
{
    static const juce::StringArray n { "FORWARD", "REVERSE", "PENDULUM", "RANDOM" };
    return n;
}

inline const juce::StringArray& stepSwitchNames()
{
    static const juce::StringArray n { "ON", "REST", "SKIP" };
    return n;
}

inline juce::String ccName (int cc)
{
    switch (cc)
    {
        case 0:   return "Bank Select";
        case 1:   return "Mod Wheel";
        case 2:   return "Breath";
        case 4:   return "Foot";
        case 5:   return "Porta Time";
        case 7:   return "Volume";
        case 8:   return "Balance";
        case 10:  return "Pan";
        case 11:  return "Expression";
        case 12:  return "Effect 1";
        case 13:  return "Effect 2";
        case 64:  return "Sustain";
        case 65:  return "Porta On";
        case 66:  return "Sostenuto";
        case 67:  return "Soft Pedal";
        case 68:  return "Legato";
        case 69:  return "Hold 2";
        case 70:  return "Variation";
        case 71:  return "Resonance";
        case 72:  return "Release";
        case 73:  return "Attack";
        case 74:  return "Cutoff";
        case 75:  return "Decay";
        case 76:  return "Vib Rate";
        case 77:  return "Vib Depth";
        case 78:  return "Vib Delay";
        case 84:  return "Porta Ctrl";
        case 91:  return "Reverb";
        case 92:  return "Tremolo";
        case 93:  return "Chorus";
        case 94:  return "Detune";
        case 95:  return "Phaser";
        default:  break;
    }
    if (cc >= 120) return "Channel Mode";
    return {};
}

inline juce::StringArray ccChoiceNames()
{
    juce::StringArray s;
    for (int i = 0; i < 128; ++i)
    {
        auto n = ccName (i);
        s.add ("CC " + juce::String (i) + (n.isNotEmpty() ? " " + n : juce::String()));
    }
    return s;
}

inline juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    auto pct = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (juce::roundToInt (v * 100.0f)) + "%"; });

    // ---- clock / transport
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ids::run, 1 }, "Run", true));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ids::hostSync, 1 }, "Host Sync", true));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ids::tempo, 1 }, "Tempo",
                    NormalisableRange<float> (30.0f, 300.0f, 0.1f, 0.6f), 120.0f,
                    AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, 1) + " BPM"; })));
    for (int lane = 0; lane < kNumLanes; ++lane)
        layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ids::rate (lane), 1 },
                        String::charToString ((juce_wchar) ('A' + lane)) + " Rate", rateNames(), kDefaultRate));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ids::mode, 1 }, "Mode", modeNames(), 0));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ids::direction, 1 }, "Direction", directionNames(), 0));
    layout.add (std::make_unique<AudioParameterInt> (ParameterID { ids::lastStep, 1 }, "Last Step", 1, kNumSteps, kNumSteps));
    layout.add (std::make_unique<AudioParameterInt> (ParameterID { ids::resetPatch, 1 }, "Reset Patch", 0, kNumSteps, 0,
                    AudioParameterIntAttributes().withStringFromValueFunction ([] (int v, int) { return v == 0 ? String ("--") : "STEP " + String (v); })));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ids::duty, 1 }, "Duty",
                    NormalisableRange<float> (0.05f, 1.0f, 0.01f), 0.5f, pct));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ids::swing, 1 }, "Swing",
                    NormalisableRange<float> (0.5f, 0.75f, 0.005f), 0.5f, pct));
    layout.add (std::make_unique<AudioParameterInt> (ParameterID { ids::velocity, 1 }, "Velocity", 1, 127, 100));

    StringArray channels;
    for (int i = 1; i <= 16; ++i) channels.add ("CH " + String (i));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ids::channel, 1 }, "MIDI Channel", channels, 0));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ids::keyTrans, 1 }, "Key Transpose", false));

    // ---- lane A : pitch
    layout.add (std::make_unique<AudioParameterInt> (ParameterID { ids::root, 1 }, "A Root", 24, 84, 36,
                    AudioParameterIntAttributes().withStringFromValueFunction ([] (int v, int) { return noteName (v); })));
    layout.add (std::make_unique<AudioParameterInt> (ParameterID { ids::range, 1 }, "A Range", 1, 5, 2,
                    AudioParameterIntAttributes().withStringFromValueFunction ([] (int v, int) { return String (v) + " OCT"; })));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ids::scale, 1 }, "A Scale", scaleNames(), 0));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ids::porta, 1 }, "A Portamento",
                    NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.0f, pct));

    // ---- lanes B / C : MIDI CC
    const auto ccChoices = ccChoiceNames();
    const int defaultCc[2] { 74, 71 };
    for (int lane = 0; lane < 2; ++lane)
    {
        const String L = lane == 0 ? "B" : "C";
        layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ids::ccNum (lane), 1 }, L + " CC Number", ccChoices, defaultCc[lane]));
        layout.add (std::make_unique<AudioParameterInt> (ParameterID { ids::ccMin (lane), 1 }, L + " CC Min", 0, 127, 0));
        layout.add (std::make_unique<AudioParameterInt> (ParameterID { ids::ccMax (lane), 1 }, L + " CC Max", 0, 127, 127));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ids::ccGlide (lane), 1 }, L + " Glide",
                        NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.0f, pct));
        layout.add (std::make_unique<AudioParameterBool> (ParameterID { ids::ccOn (lane), 1 }, L + " CC Enable", true));
    }

    // ---- steps
    const float defaults[3][kNumSteps] {
        { 0.0f, 0.0f, 0.5f, 0.0f, 0.29f, 0.0f, 0.58f, 0.5f, 0.0f, 0.42f, 0.0f, 0.29f },
        { 0.2f, 0.35f, 0.5f, 0.65f, 0.8f, 0.65f, 0.5f, 0.35f, 0.2f, 0.4f, 0.6f, 0.8f },
        { 0.6f, 0.1f, 0.3f, 0.1f, 0.6f, 0.1f, 0.3f, 0.1f, 0.6f, 0.1f, 0.3f, 0.5f },
    };
    for (int s = 0; s < kNumSteps; ++s)
    {
        for (int lane = 0; lane < kNumLanes; ++lane)
        {
            const String L = String::charToString ((juce_wchar) ('A' + lane));
            layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ids::knob (lane, s), 1 },
                            "Step " + String (s + 1) + " " + L,
                            NormalisableRange<float> (0.0f, 1.0f, 0.0f), defaults[lane][s]));
        }
        layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ids::stepSwitch (s), 1 },
                        "Step " + String (s + 1) + " Switch", stepSwitchNames(), 0));
    }

    // ---- built-in preview voice
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ids::pvOn, 1 }, "Voice On", true));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ids::pvSquare, 1 }, "Voice Square", false));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ids::pvCutoff, 1 }, "Voice Cutoff",
                    NormalisableRange<float> (40.0f, 12000.0f, 0.0f, 0.25f), 600.0f,
                    AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return v < 1000.0f ? String (roundToInt (v)) + " Hz" : String (v / 1000.0f, 2) + " kHz"; })));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ids::pvReso, 1 }, "Voice Emphasis",
                    NormalisableRange<float> (0.0f, 1.0f), 0.35f, pct));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ids::pvEnv, 1 }, "Voice Contour",
                    NormalisableRange<float> (0.0f, 1.0f), 0.5f, pct));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ids::pvDecay, 1 }, "Voice Decay",
                    NormalisableRange<float> (0.01f, 2.0f, 0.0f, 0.4f), 0.25f,
                    AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v * 1000.0f)) + " ms"; })));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ids::pvLevel, 1 }, "Voice Level",
                    NormalisableRange<float> (0.0f, 1.0f), 0.6f, pct));

    return layout;
}

} // namespace sq10
