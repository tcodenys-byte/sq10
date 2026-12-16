#pragma once

// A small monophonic "MS-style" voice so the sequencer can be heard without
// routing its MIDI to another instrument. It listens to the sequencer's own
// MIDI output: notes, CC74 (cutoff), CC71 (emphasis), CC7 (volume), CC5/65 (portamento).

#include <juce_audio_basics/juce_audio_basics.h>
#include <cmath>

namespace sq10
{

struct VoiceParams
{
    bool square = false;
    float cutoff = 600.0f;
    float reso = 0.35f;
    float envAmount = 0.5f;
    float decay = 0.25f;
    float level = 0.6f;
};

class PreviewVoice
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate > 0 ? sampleRate : 44100.0;
        reset();
    }

    void reset()
    {
        phase = 0.0;
        gate = false;
        note = -1;
        ampEnv = filtEnv = 0.0f;
        ic1 = ic2 = 0.0f;
        cc74 = 64.0f; cc71 = 0.0f; cc7 = 100.0f;
        portaTime = 0.0f; portaOn = false;
    }

    void render (juce::AudioBuffer<float>& buffer, const juce::MidiBuffer& midi, const VoiceParams& p)
    {
        int pos = 0;
        const int n = buffer.getNumSamples();
        for (const auto meta : midi)
        {
            const int s = juce::jlimit (0, n, meta.samplePosition);
            renderRange (buffer, pos, s, p);
            handle (meta.getMessage());
            pos = s;
        }
        renderRange (buffer, pos, n, p);
    }

private:
    static float polyBlep (double t, double dt)
    {
        if (t < dt)        { t /= dt; return (float) (t + t - t * t - 1.0); }
        if (t > 1.0 - dt)  { t = (t - 1.0) / dt; return (float) (t * t + t + t + 1.0); }
        return 0.0f;
    }

    void handle (const juce::MidiMessage& m)
    {
        if (m.isNoteOn())
        {
            const bool legato = gate && portaOn && portaTime > 0.0f;
            note = m.getNoteNumber();
            targetFreq = (float) juce::MidiMessage::getMidiNoteInHertz (note);
            if (! legato)
            {
                freq = targetFreq;
                filtEnv = 1.0f; // retrigger contour
            }
            velocity = m.getFloatVelocity();
            gate = true;
        }
        else if (m.isNoteOff())
        {
            if (m.getNoteNumber() == note)
                gate = false;
        }
        else if (m.isController())
        {
            const int num = m.getControllerNumber();
            const float v = (float) m.getControllerValue();
            if      (num == 74) cc74 = v;
            else if (num == 71) cc71 = v;
            else if (num == 7)  cc7 = v;
            else if (num == 5)  portaTime = v / 127.0f;
            else if (num == 65) portaOn = v >= 64.0f;
            else if (num == 123 || num == 120) gate = false;
        }
        else if (m.isAllNotesOff() || m.isAllSoundOff())
        {
            gate = false;
        }
    }

    void renderRange (juce::AudioBuffer<float>& buffer, int start, int end, const VoiceParams& p)
    {
        if (end <= start)
            return;

        const float ampAttack  = 1.0f - std::exp (-1.0f / (0.002f * (float) sr));
        const float ampRelease = 1.0f - std::exp (-1.0f / (0.060f * (float) sr));
        const float filtDecay  = std::exp (-1.0f / (juce::jmax (0.005f, p.decay) * 0.35f * (float) sr));
        const float glideCoef  = (portaOn && portaTime > 0.0f)
                                    ? 1.0f - std::exp (-1.0f / (portaTime * 0.35f * (float) sr))
                                    : 1.0f;
        const float gain = p.level * (cc7 / 127.0f) * 0.5f;
        const float reso = juce::jlimit (0.0f, 1.0f, p.reso + cc71 / 127.0f * 0.5f);
        const float k = 2.0f - 1.94f * reso;
        const float ccCut = std::pow (2.0f, (cc74 - 64.0f) / 64.0f * 2.5f);

        auto* left  = buffer.getWritePointer (0);
        auto* right = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;

        float g = 0.0f, a1 = 0.0f, a2 = 0.0f, a3 = 0.0f;

        for (int i = start; i < end; ++i)
        {
            if (((i - start) & 15) == 0)
            {
                const float cutoff = juce::jlimit (20.0f, (float) sr * 0.45f,
                                                   p.cutoff * ccCut * std::pow (2.0f, p.envAmount * filtEnv * 5.0f));
                g  = std::tan (juce::MathConstants<float>::pi * cutoff / (float) sr);
                a1 = 1.0f / (1.0f + g * (g + k));
                a2 = g * a1;
                a3 = g * a2;
            }

            ampEnv += ((gate ? 1.0f : 0.0f) - ampEnv) * (gate ? ampAttack : ampRelease);
            filtEnv *= filtDecay;
            freq += (targetFreq - freq) * glideCoef;

            if (ampEnv < 1.0e-5f && ! gate)
            {
                ampEnv = 0.0f;
                continue;
            }

            const double dt = juce::jlimit (0.0, 0.5, (double) freq / sr);
            float osc;
            if (p.square)
            {
                osc = (phase < 0.5 ? 1.0f : -1.0f) + polyBlep (phase, dt) - polyBlep (std::fmod (phase + 0.5, 1.0), dt);
            }
            else
            {
                osc = (float) (2.0 * phase - 1.0) - polyBlep (phase, dt);
            }
            phase += dt;
            if (phase >= 1.0) phase -= 1.0;

            // TPT state-variable low-pass
            const float v3 = osc - ic2;
            const float v1 = a1 * ic1 + a2 * v3;
            const float v2 = ic2 + a2 * ic1 + a3 * v3;
            ic1 = 2.0f * v1 - ic1;
            ic2 = 2.0f * v2 - ic2;

            const float out = std::tanh (v2 * 1.4f) * ampEnv * gain * (0.6f + 0.4f * velocity);
            left[i] += out;
            if (right != nullptr) right[i] += out;
        }
    }

    double sr = 44100.0;
    double phase = 0.0;
    float freq = 110.0f, targetFreq = 110.0f;
    float velocity = 0.8f;
    bool gate = false;
    int note = -1;
    float ampEnv = 0.0f, filtEnv = 0.0f;
    float ic1 = 0.0f, ic2 = 0.0f;
    float cc74 = 64.0f, cc71 = 0.0f, cc7 = 100.0f;
    float portaTime = 0.0f;
    bool portaOn = false;
};

} // namespace sq10
