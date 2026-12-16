#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace sq10;

Sq10Processor::Sq10Processor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "SQ10", createLayout())
{
    auto raw = [this] (const juce::String& id)
    {
        auto* v = apvts.getRawParameterValue (id);
        jassert (v != nullptr);
        return v;
    };

    p.run       = raw (ids::run);
    p.hostSync  = raw (ids::hostSync);
    p.tempo     = raw (ids::tempo);
    for (int lane = 0; lane < kNumLanes; ++lane)
        p.rate[lane] = raw (ids::rate (lane));
    p.mode      = raw (ids::mode);
    p.direction = raw (ids::direction);
    p.lastStep  = raw (ids::lastStep);
    p.resetPatch = raw (ids::resetPatch);
    p.duty      = raw (ids::duty);
    p.swing     = raw (ids::swing);
    p.velocity  = raw (ids::velocity);
    p.channel   = raw (ids::channel);
    p.keyTrans  = raw (ids::keyTrans);
    p.root      = raw (ids::root);
    p.range     = raw (ids::range);
    p.scale     = raw (ids::scale);
    p.porta     = raw (ids::porta);

    for (int lane = 0; lane < 2; ++lane)
    {
        p.ccNum[lane]   = raw (ids::ccNum (lane));
        p.ccMin[lane]   = raw (ids::ccMin (lane));
        p.ccMax[lane]   = raw (ids::ccMax (lane));
        p.ccGlide[lane] = raw (ids::ccGlide (lane));
        p.ccOn[lane]    = raw (ids::ccOn (lane));
    }

    for (int s = 0; s < kNumSteps; ++s)
    {
        for (int lane = 0; lane < kNumLanes; ++lane)
            p.knob[lane][s] = raw (ids::knob (lane, s));
        p.sw[s] = raw (ids::stepSwitch (s));
    }

    p.pvOn     = raw (ids::pvOn);
    p.pvSquare = raw (ids::pvSquare);
    p.pvCutoff = raw (ids::pvCutoff);
    p.pvReso   = raw (ids::pvReso);
    p.pvEnv    = raw (ids::pvEnv);
    p.pvDecay  = raw (ids::pvDecay);
    p.pvLevel  = raw (ids::pvLevel);
}

bool Sq10Processor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
}

void Sq10Processor::prepareToPlay (double sr, int samplesPerBlock)
{
    sampleRate = sr;
    voice.prepare (sr);
    outMidi.ensureSize ((size_t) juce::jmax (256, samplesPerBlock) * 3);
    engine.reset();
    wasRunning = false;
    internalPpq = 0.0;
    resetTickIndices();
}

Settings Sq10Processor::readSettings() const
{
    Settings st;
    st.mode      = (int) p.mode->load();
    st.direction = (int) p.direction->load();
    st.lastStep  = (int) p.lastStep->load();
    st.resetStep = (int) p.resetPatch->load();
    {
        const int rateA = (int) p.rate[0]->load();
        st.follow[1] = st.banks() == 2 || (int) p.rate[1]->load() == rateA;   // lane B is pitch in 24 modes
        st.follow[2] = (int) p.rate[2]->load() == rateA;
    }
    st.duty      = p.duty->load();
    st.velocity  = (int) p.velocity->load();
    st.channel   = (int) p.channel->load() + 1;
    st.root      = (int) p.root->load();
    st.range     = (int) p.range->load();
    st.scale     = (int) p.scale->load();
    st.porta     = p.porta->load();
    st.transpose = p.keyTrans->load() > 0.5f ? uiTranspose.load() : 0;

    for (int lane = 0; lane < 2; ++lane)
    {
        st.ccOn[(size_t) lane]    = p.ccOn[lane]->load() > 0.5f;
        st.ccNum[(size_t) lane]   = (int) p.ccNum[lane]->load();
        st.ccMin[(size_t) lane]   = (int) p.ccMin[lane]->load();
        st.ccMax[(size_t) lane]   = (int) p.ccMax[lane]->load();
        st.ccGlide[(size_t) lane] = p.ccGlide[lane]->load();
    }

    for (int s = 0; s < kNumSteps; ++s)
    {
        for (int lane = 0; lane < kNumLanes; ++lane)
            st.knob[(size_t) lane][(size_t) s] = p.knob[lane][s]->load();
        st.sw[(size_t) s] = (int) p.sw[s]->load();
    }
    return st;
}

void Sq10Processor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    buffer.clear();
    outMidi.clear();

    const Settings st = readSettings();
    const bool manualMode = st.playMode() == PlayManual;
    const bool keyTrans = p.keyTrans->load() > 0.5f;

    // ---- clock
    const bool run = p.run->load() > 0.5f;
    bool hostSync = p.hostSync->load() > 0.5f;

    double bpm = p.tempo->load();
    bool hostPlaying = false;
    bool hasPpq = false;
    bool hasHostClock = false;
    double hostPpq = 0.0;

    if (auto* ph = getPlayHead())
    {
        if (auto pos = ph->getPosition())
        {
            hasHostClock = true;
            hostPlaying = pos->getIsPlaying();
            if (hostSync)
            {
                if (auto b = pos->getBpm()) bpm = *b;
                if (auto q = pos->getPpqPosition()) { hostPpq = *q; hasPpq = true; }
            }
        }
    }

    // No host transport (e.g. the Standalone app): fall back to the internal clock.
    if (! hasHostClock)
        hostSync = false;
    uiHostClock.store (hasHostClock);
    bpm = juce::jlimit (10.0, 999.0, bpm);
    uiBpm.store ((float) bpm);

    double stepBeats[kNumLanes], stepSamples[kNumLanes], swingOffset[kNumLanes];
    const double ppqPerSample = bpm / 60.0 / sampleRate;
    const double swing = (double) p.swing->load();
    for (int lane = 0; lane < kNumLanes; ++lane)
    {
        stepBeats[lane]   = rateBeats ((int) p.rate[lane]->load());
        stepSamples[lane] = stepBeats[lane] / ppqPerSample;
        swingOffset[lane] = (swing - 0.5) * 2.0 * stepBeats[lane];
    }

    const bool runningNow = run && (hostSync ? hostPlaying : true);

    if (runningNow && ! wasRunning)
    {
        engine.reset();
        internalPpq = 0.0;
        resetTickIndices();
    }
    if (! runningNow && wasRunning)
        engine.allNotesOff (outMidi, 0);

    const bool useHostPpq = hostSync && hasPpq;
    const double ppqStart = useHostPpq ? hostPpq : internalPpq;
    const double ppqEnd   = ppqStart + numSamples * ppqPerSample;

    // Host looped / jumped backwards: restart the pattern.
    if (runningNow && wasRunning && useHostPpq && ppqStart < lastPpqEnd - 0.0625)
    {
        engine.allNotesOff (outMidi, 0);
        engine.reset();
        resetTickIndices();
    }

    // ---- GUI requests
    if (pendingReset.exchange (false))
    {
        engine.allNotesOff (outMidi, 0);
        engine.reset();
    }

    for (int n = pendingSteps.exchange (0); n > 0; --n)
    {
        if (engine.isFinished()) engine.reset();
        engine.stepAll (outMidi, 0, st, stepSamples);
    }

    // ---- incoming MIDI: key transpose, manual stepping, pass-through
    constexpr int maxTicks = 256;
    int ticks[kNumLanes][maxTicks];
    int numTicks[kNumLanes] {};

    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        const bool isNote = m.isNoteOnOrOff();

        if (m.isNoteOn())
        {
            if (keyTrans)
                transpose = m.getNoteNumber() - 60;
            if (manualMode && numTicks[0] < maxTicks)
                ticks[0][numTicks[0]++] = meta.samplePosition;
        }

        if (! isNote || (! keyTrans && ! manualMode))
            outMidi.addEvent (m, meta.samplePosition);
    }
    uiTranspose.store (transpose);

    // ---- clock ticks, one grid per lane (lanes on lane A's rate just follow it)
    if (runningNow && ! manualMode)
    {
        for (int lane = 0; lane < kNumLanes; ++lane)
        {
            if (lane > 0 && st.follow[(size_t) lane])
                continue;

            const double sb = stepBeats[lane];
            long long n = (long long) std::floor (ppqStart / sb) - 1;
            for (; numTicks[lane] < maxTicks; ++n)
            {
                const double t = (double) n * sb + ((n & 1) != 0 ? swingOffset[lane] : 0.0);
                if (t >= ppqEnd)
                    break;
                if (t >= ppqStart - 1.0e-9 && n > lastTickIndex[lane])
                {
                    ticks[lane][numTicks[lane]++] = juce::jlimit (0, numSamples - 1, (int) std::floor ((t - ppqStart) / ppqPerSample));
                    lastTickIndex[lane] = n;
                    if (lane == 0)
                        uiClockFlash.fetch_add (1);
                }
            }
        }
    }

    if (! useHostPpq && runningNow)
        internalPpq = ppqEnd;

    // Re-read settings with the current transpose so it applies immediately.
    Settings live = st;
    live.transpose = keyTrans ? transpose : 0;

    const int* tickPtrs[kNumLanes] { ticks[0], ticks[1], ticks[2] };
    engine.render (outMidi, tickPtrs, numTicks, numSamples, live, stepSamples, manualMode);

    // ---- preview voice
    if (p.pvOn->load() > 0.5f)
    {
        VoiceParams vp;
        vp.square    = p.pvSquare->load() > 0.5f;
        vp.cutoff    = p.pvCutoff->load();
        vp.reso      = p.pvReso->load();
        vp.envAmount = p.pvEnv->load();
        vp.decay     = p.pvDecay->load();
        vp.level     = p.pvLevel->load();
        voice.render (buffer, outMidi, vp);
    }

    midi.swapWith (outMidi);

    // ---- publish state for the GUI
    uiColumn.store (engine.currentColumn());
    for (int lane = 0; lane < kNumLanes; ++lane)
        uiLaneColumn[lane].store (lane > 0 && st.follow[(size_t) lane] ? engine.currentColumn() : engine.laneColumn (lane));
    uiBank.store (engine.currentBank());
    uiGate.store (engine.gateOpen());
    uiNote.store (engine.currentNote());
    uiFinished.store (engine.isFinished());
    uiRunning.store (runningNow);
    uiCc[0].store (engine.lastCcValue (0));
    uiCc[1].store (engine.lastCcValue (1));
    uiFireCount.store (engine.firedCount());
    uiResetCount.store (engine.resetsCount());

    wasRunning = runningNow;
    lastPpqEnd = ppqEnd;
}

juce::AudioProcessorEditor* Sq10Processor::createEditor()
{
    return new Sq10Editor (*this);
}

void Sq10Processor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void Sq10Processor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new Sq10Processor();
}
