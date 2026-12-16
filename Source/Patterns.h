#pragma once

// Factory patterns, randomiser and pattern file I/O helpers (message thread only).

#include <juce_audio_processors/juce_audio_processors.h>
#include "Parameters.h"

namespace sq10
{

struct Pattern
{
    const char* name;
    int root, range, scale, lastStep, resetPatch;
    int semis[kNumSteps];      // lane A, semitones above root
    float b[kNumSteps];
    float c[kNumSteps];
    int sw[kNumSteps];         // 0 = ON, 1 = REST, 2 = SKIP
    int rates[kNumLanes] { kDefaultRate, kDefaultRate, kDefaultRate };   // rateNames() indices
};

inline const std::vector<Pattern>& factoryPatterns()
{
    static const std::vector<Pattern> p {
        { "init", 36, 2, 0, 12, 0,
          { 0,0,0,0,0,0,0,0,0,0,0,0 },
          { .5f,.5f,.5f,.5f,.5f,.5f,.5f,.5f,.5f,.5f,.5f,.5f },
          { .5f,.5f,.5f,.5f,.5f,.5f,.5f,.5f,.5f,.5f,.5f,.5f },
          { 0,0,0,0,0,0,0,0,0,0,0,0 } },

        { "acid line", 36, 2, 2, 12, 0,
          { 0,0,12,0,7,0,15,12,0,10,0,7 },
          { .2f,.35f,.5f,.65f,.8f,.65f,.5f,.35f,.2f,.4f,.6f,.8f },
          { .6f,.1f,.3f,.1f,.6f,.1f,.3f,.1f,.6f,.1f,.3f,.5f },
          { 0,0,0,1,0,0,0,0,1,0,0,0 } },

        { "berlin school", 36, 3, 2, 12, 0,
          { 0,12,7,12,3,12,7,12,0,12,10,12 },
          { .30f,.38f,.46f,.54f,.62f,.70f,.78f,.70f,.62f,.54f,.46f,.38f },
          { .4f,.4f,.4f,.4f,.4f,.4f,.4f,.4f,.4f,.4f,.4f,.4f },
          { 0,0,0,0,0,0,0,0,0,0,0,0 } },

        { "octave bounce", 36, 1, 0, 12, 0,
          { 0,12,0,12,0,12,3,15,5,17,7,19 },
          { .8f,.3f,.6f,.3f,.8f,.3f,.6f,.3f,.8f,.3f,.6f,.3f },
          { .2f,.2f,.2f,.2f,.2f,.2f,.2f,.2f,.2f,.2f,.2f,.2f },
          { 0,0,0,0,0,0,0,0,0,0,0,0 } },

        { "pent rise", 48, 2, 7, 12, 0,
          { 0,3,5,7,10,12,15,17,19,22,24,22 },
          { .1f,.18f,.26f,.34f,.42f,.5f,.58f,.66f,.74f,.82f,.9f,.82f },
          { .3f,.3f,.3f,.3f,.3f,.3f,.3f,.3f,.3f,.3f,.3f,.3f },
          { 0,0,0,0,0,0,0,0,0,0,0,0 } },

        { "dub pulse", 36, 1, 2, 12, 0,
          { 0,0,0,0,7,7,5,5,3,3,0,0 },
          { .25f,.25f,.35f,.35f,.45f,.45f,.35f,.35f,.25f,.25f,.2f,.2f },
          { .7f,.0f,.7f,.0f,.7f,.0f,.7f,.0f,.7f,.0f,.7f,.0f },
          { 0,1,0,1,0,1,0,1,0,1,0,1 } },

        { "patched 7", 40, 2, 1, 12, 7,
          { 0,4,7,11,12,7,4,0,0,0,0,0 },
          { .3f,.4f,.5f,.6f,.7f,.6f,.5f,.5f,.5f,.5f,.5f,.5f },
          { .2f,.5f,.2f,.5f,.2f,.5f,.8f,.5f,.5f,.5f,.5f,.5f },
          { 0,0,0,0,0,0,0,0,0,0,0,0 } },

        { "chain 5 x 24", 36, 2, 3, 5, 0,
          { 0,3,7,10,14,0,0,0,0,0,0,0 },
          { .5f,.416f,.5f,.583f,.792f,.5f,.5f,.5f,.5f,.5f,.5f,.5f },
          { .1f,.3f,.5f,.7f,.9f,.5f,.5f,.5f,.5f,.5f,.5f,.5f },
          { 0,0,0,0,0,0,0,0,0,0,0,0 } },

        // independent lane clocks: pitch on 1/16, cutoff on 1/8T, resonance on 1/16D
        { "poly drift", 36, 2, 2, 12, 0,
          { 0,12,7,0,15,12,0,10,7,0,19,12 },
          { .15f,.3f,.45f,.6f,.75f,.9f,.75f,.6f,.45f,.3f,.15f,.05f },
          { .1f,.7f,.2f,.6f,.3f,.5f,.4f,.4f,.5f,.3f,.6f,.2f },
          { 0,0,0,0,0,0,0,0,0,0,0,0 },
          { 10, 9, 8 } },

        { "triplet pulse", 43, 2, 6, 12, 0,
          { 0,4,7,12,7,4,0,9,12,16,12,9 },
          { .9f,.2f,.5f,.2f,.9f,.2f,.5f,.2f,.9f,.2f,.5f,.2f },
          { .2f,.4f,.6f,.8f,.6f,.4f,.2f,.4f,.6f,.8f,.6f,.4f },
          { 0,0,0,0,0,0,0,0,0,0,0,0 },
          { 10, 11, 4 } },
    };
    return p;
}

inline void setParam (juce::AudioProcessorValueTreeState& apvts, const juce::String& id, float realValue)
{
    if (auto* prm = apvts.getParameter (id))
    {
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (prm->convertTo0to1 (realValue));
        prm->endChangeGesture();
    }
}

inline float getParam (juce::AudioProcessorValueTreeState& apvts, const juce::String& id)
{
    if (auto* v = apvts.getRawParameterValue (id))
        return v->load();
    return 0.0f;
}

inline void applyPattern (juce::AudioProcessorValueTreeState& apvts, const Pattern& pt)
{
    setParam (apvts, ids::root, (float) pt.root);
    setParam (apvts, ids::range, (float) pt.range);
    setParam (apvts, ids::scale, (float) pt.scale);
    setParam (apvts, ids::lastStep, (float) pt.lastStep);
    setParam (apvts, ids::resetPatch, (float) pt.resetPatch);
    for (int lane = 0; lane < kNumLanes; ++lane)
        setParam (apvts, ids::rate (lane), (float) pt.rates[lane]);

    // the "x 24" pattern shows off the chained 24-step mode
    const bool is24 = juce::String (pt.name).contains ("24");
    setParam (apvts, ids::mode, is24 ? 3.0f : 0.0f);

    for (int s = 0; s < kNumSteps; ++s)
    {
        setParam (apvts, ids::knob (0, s), juce::jlimit (0.0f, 1.0f, (float) pt.semis[s] / (float) (pt.range * 12)));
        setParam (apvts, ids::knob (1, s), pt.b[s]);
        setParam (apvts, ids::knob (2, s), pt.c[s]);
        setParam (apvts, ids::stepSwitch (s), (float) pt.sw[s]);
    }
}

inline void randomisePattern (juce::AudioProcessorValueTreeState& apvts, juce::Random& rng)
{
    for (int s = 0; s < kNumSteps; ++s)
    {
        setParam (apvts, ids::knob (0, s), rng.nextFloat());
        setParam (apvts, ids::knob (1, s), rng.nextFloat());
        setParam (apvts, ids::knob (2, s), rng.nextFloat());
        const float r = rng.nextFloat();
        setParam (apvts, ids::stepSwitch (s), r < 0.8f ? 0.0f : (r < 0.95f ? 1.0f : 2.0f));
    }
}

} // namespace sq10
