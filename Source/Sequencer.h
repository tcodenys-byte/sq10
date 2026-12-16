#pragma once

// sq10 sequencing engine.
// Pure logic (no AudioProcessor dependency) so it can be unit tested.

#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <limits>
#include <cmath>
#include <random>
#include <vector>

namespace sq10
{

constexpr int kNumSteps = 12;
constexpr int kNumLanes = 3;

enum StepSwitch { SwOn = 0, SwRest = 1, SwSkip = 2 };
enum Direction  { DirForward = 0, DirReverse, DirPendulum, DirRandom };
enum PlayMode   { PlayContinuous = 0, PlayOnce, PlayManual };

//==============================================================================
// Scales used by the pitch quantiser of lane A.
inline const juce::StringArray& scaleNames()
{
    static const juce::StringArray names { "Chromatic", "Major", "Minor", "Dorian", "Phrygian",
                                           "Mixolydian", "Pent. Major", "Pent. Minor", "Blues",
                                           "Harm. Minor", "Whole Tone" };
    return names;
}

inline const std::vector<int>& scaleIntervals (int scale)
{
    static const std::vector<std::vector<int>> table {
        { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 },
        { 0, 2, 4, 5, 7, 9, 11 },
        { 0, 2, 3, 5, 7, 8, 10 },
        { 0, 2, 3, 5, 7, 9, 10 },
        { 0, 1, 3, 5, 7, 8, 10 },
        { 0, 2, 4, 5, 7, 9, 10 },
        { 0, 2, 4, 7, 9 },
        { 0, 3, 5, 7, 10 },
        { 0, 3, 5, 6, 7, 10 },
        { 0, 2, 3, 5, 7, 8, 11 },
        { 0, 2, 4, 6, 8, 10 },
    };
    return table[(size_t) juce::jlimit (0, (int) table.size() - 1, scale)];
}

// Maps a knob position (0..1) to semitones above the root, quantised to a scale.
inline int quantizeSemitones (float knob, int rangeOctaves, int scale)
{
    const double maxSemis = rangeOctaves * 12.0;
    const double semis = juce::jlimit (0.0, 1.0, (double) knob) * maxSemis;

    if (scale <= 0)
        return (int) std::lround (semis);

    const auto& iv = scaleIntervals (scale);
    int best = 0;
    double bestDist = 1.0e9;

    for (int oct = 0; oct <= rangeOctaves; ++oct)
    {
        for (int i : iv)
        {
            const int c = oct * 12 + i;
            if (c > maxSemis)
                break;
            const double d = std::abs (c - semis);
            if (d < bestDist) { bestDist = d; best = c; }
        }
    }
    return best;
}

inline juce::String noteName (int midiNote)
{
    // MIDI 60 = C3 (Yamaha / most DAW convention).
    return juce::MidiMessage::getMidiNoteName (juce::jlimit (0, 127, midiNote), true, true, 3);
}

//==============================================================================
struct Settings
{
    int mode = 0;            // 0..5 : 12 CONT, 12 ONCE, 12 MAN, 24 CONT, 24 ONCE, 24 MAN
    int direction = DirForward;
    int lastStep = kNumSteps;
    int resetStep = 0;       // 0 = no cable; N = TRIG OUT of step N patched into RESET IN
    // Lanes B / C: true = run on lane A's clock (same rate), false = own independent clock.
    std::array<bool, kNumLanes> follow { true, true, true };
    double duty = 0.5;       // gate length as fraction of step
    int velocity = 100;
    int channel = 1;

    // Lane A (pitch)
    int root = 36;
    int range = 2;
    int scale = 0;
    float porta = 0.0f;
    int transpose = 0;

    // Lanes B / C (MIDI CC)
    std::array<bool, 2>  ccOn    { true, true };
    std::array<int, 2>   ccNum   { 74, 71 };
    std::array<int, 2>   ccMin   { 0, 0 };
    std::array<int, 2>   ccMax   { 127, 127 };
    std::array<float, 2> ccGlide { 0.0f, 0.0f };

    std::array<std::array<float, kNumSteps>, kNumLanes> knob {};
    std::array<int, kNumSteps> sw {};

    int banks() const noexcept    { return mode >= 3 ? 2 : 1; }
    int playMode() const noexcept { return mode % 3; }

    // In 24-step modes lane B's knobs become pitch steps 13..24, so its CC output is muted.
    bool ccLaneActive (int i) const noexcept { return ccOn[(size_t) i] && ! (banks() == 2 && i == 0); }

    int pitchForStep (int bank, int column) const noexcept
    {
        const float k = knob[(size_t) bank][(size_t) column];
        return juce::jlimit (0, 127, root + quantizeSemitones (k, range, scale) + transpose);
    }

    int ccValueForStep (int lane, int column) const noexcept
    {
        const float k = knob[(size_t) (lane + 1)][(size_t) column];
        const float v = (float) ccMin[(size_t) lane] + k * (float) (ccMax[(size_t) lane] - ccMin[(size_t) lane]);
        return juce::jlimit (0, 127, (int) std::lround (v));
    }
};

//==============================================================================
class Engine
{
public:
    Engine() : rng (0x5a10u) {}

    // Restart every lane from the beginning.
    void reset() noexcept
    {
        for (auto& c : cur)
        {
            c.pos = -1;
            c.pingDir = 1;
            c.finished = false;
            c.onceCount = 0;
        }
    }

    void allNotesOff (juce::MidiBuffer& out, int sample)
    {
        if (activeNote >= 0)
            out.addEvent (juce::MidiMessage::noteOff (noteChannel, activeNote), sample);
        activeNote = -1;
        samplesToOff = -1;
    }

    // Advance one lane by one step. Lane 0 plays the pitch and also drives any CC
    // lanes that follow its clock; lanes 1 / 2 drive their own CC lane only.
    bool stepLane (juce::MidiBuffer& out, int sample, const Settings& st, int lane, double stepSamples)
    {
        auto& c = cur[(size_t) lane];
        const int banks = lane == 0 ? st.banks() : 1;

        if (c.finished || ! advance (c, st, banks))
        {
            if (lane == 0)
                allNotesOff (out, sample);
            return false;
        }

        const int last = juce::jlimit (1, kNumSteps, st.lastStep);
        c.column = c.pos % last;
        c.bank   = c.pos / last;

        if (lane == 0)
        {
            // CC lanes first so the receiving synth has the new timbre before the note.
            for (int l = 1; l < kNumLanes; ++l)
            {
                if (! st.follow[(size_t) l])
                    continue;
                cur[(size_t) l].column = c.column;
                fireCc (out, sample, st, l - 1, c.column, stepSamples);
            }
            fireNote (out, sample, st, c.column, c.bank, stepSamples);
            ++fireCount;
        }
        else
        {
            fireCc (out, sample, st, lane - 1, c.column, stepSamples);
        }

        // Patch cable: TRIG OUT of step N wired to RESET IN, so each lane
        // restarts after its own step N (or ends there in ONCE modes).
        if (st.resetStep > 0 && c.column == st.resetStep - 1)
        {
            if (st.playMode() == PlayOnce) c.finished = true;
            else                           c.pos = -1;
            if (lane == 0) ++resetCount;
        }
        return true;
    }

    // Advance all lanes together (STEP button, MIDI-triggered manual mode, tests).
    bool stepAll (juce::MidiBuffer& out, int sample, const Settings& st, const double* stepSamples)
    {
        for (int l = 1; l < kNumLanes; ++l)
            if (! st.follow[(size_t) l])
                stepLane (out, sample, st, l, stepSamples[l]);
        return stepLane (out, sample, st, 0, stepSamples[0]);
    }

    bool step (juce::MidiBuffer& out, int sample, const Settings& st, double stepSamples)
    {
        const double s[kNumLanes] { stepSamples, stepSamples, stepSamples };
        return stepAll (out, sample, st, s);
    }

    // Render one block. Each lane has its own ascending list of tick sample offsets.
    // Lanes that follow lane A should be given no ticks.
    void render (juce::MidiBuffer& out, const int* const* ticks, const int* numTicks, int numSamples,
                 const Settings& st, const double* stepSamples, bool allLanesTogether = false)
    {
        sendPortamentoIfChanged (out, st);

        int idx[kNumLanes] {};
        int cursor = 0;
        for (;;)
        {
            // next tick; on a tie the CC lanes go before the pitch lane
            int lane = -1, t = std::numeric_limits<int>::max();
            for (int l : { 1, 2, 0 })
            {
                if (idx[l] < numTicks[l] && ticks[l][idx[l]] < t)
                {
                    t = ticks[l][idx[l]];
                    lane = l;
                }
            }
            if (lane < 0)
                break;
            ++idx[lane];

            t = juce::jlimit (0, juce::jmax (0, numSamples - 1), t);
            advanceTime (out, cursor, t, st);
            if (allLanesTogether) stepAll (out, t, st, stepSamples);
            else                  stepLane (out, t, st, lane, stepSamples[lane]);
            cursor = t;
        }
        advanceTime (out, cursor, numSamples, st);
    }

    // Single shared clock for all lanes (kept for tests / simple use).
    void render (juce::MidiBuffer& out, const int* ticks, int numTicks, int numSamples,
                 const Settings& st, double stepSamples)
    {
        const int* t[kNumLanes] { ticks, nullptr, nullptr };
        const int n[kNumLanes] { numTicks, 0, 0 };
        const double s[kNumLanes] { stepSamples, stepSamples, stepSamples };
        render (out, t, n, numSamples, st, s, true);
    }

    int  position() const noexcept       { return cur[0].pos; }
    bool isFinished() const noexcept     { return cur[0].finished; }
    bool gateOpen() const noexcept       { return activeNote >= 0; }
    int  currentNote() const noexcept    { return activeNote; }
    int  currentColumn() const noexcept  { return cur[0].column; }
    int  currentBank() const noexcept    { return cur[0].bank; }
    int  laneColumn (int lane) const noexcept { return cur[(size_t) lane].column; }
    int  lastCcValue (int lane) const noexcept { return cc[(size_t) lane].lastSent; }
    int  firedCount() const noexcept     { return fireCount; }
    int  resetsCount() const noexcept    { return resetCount; }

private:
    struct Cursor
    {
        int pos = -1;
        int pingDir = 1;
        bool finished = false;
        int onceCount = 0;
        int column = -1;
        int bank = 0;
    };

    struct CcState
    {
        float current = -1.0f;
        float target  = 0.0f;
        float rate    = 0.0f;
        int   lastSent = -1;
    };

    bool advance (Cursor& c, const Settings& st, int banks)
    {
        const int L = juce::jlimit (1, kNumSteps, st.lastStep) * banks;
        const bool once = st.playMode() == PlayOnce;

        for (int attempt = 0; attempt < L; ++attempt)
        {
            int p = 0;

            if (c.pos < 0 || c.pos >= L)
            {
                c.pingDir = 1;
                if (st.direction == DirReverse)      p = L - 1;
                else if (st.direction == DirRandom)  p = randomIndex (L);
                else                                 p = 0;
                c.onceCount = 0;
            }
            else
            {
                switch (st.direction)
                {
                    case DirReverse:
                        p = c.pos - 1;
                        if (p < 0) { if (once) { c.finished = true; return false; } p = L - 1; }
                        break;

                    case DirPendulum:
                        if (L == 1) { if (once) { c.finished = true; return false; } p = 0; break; }
                        p = c.pos + c.pingDir;
                        if (p >= L)      { c.pingDir = -1; p = L - 2; }
                        else if (p < 0)  { if (once) { c.finished = true; return false; } c.pingDir = 1; p = 1; }
                        break;

                    case DirRandom:
                        if (once && c.onceCount >= L - 1) { c.finished = true; return false; }
                        p = randomIndex (L);
                        break;

                    case DirForward:
                    default:
                        p = c.pos + 1;
                        if (p >= L) { if (once) { c.finished = true; return false; } p = 0; }
                        break;
                }
                ++c.onceCount;
            }

            c.pos = p;
            const int column = c.pos % juce::jlimit (1, kNumSteps, st.lastStep);
            if (st.sw[(size_t) column] != SwSkip)
                return true;
        }
        return false; // every step is set to SKIP
    }

    void fireCc (juce::MidiBuffer& out, int sample, const Settings& st, int ccLane, int column, double stepSamples)
    {
        if (! st.ccLaneActive (ccLane))
            return;

        auto& c = cc[(size_t) ccLane];
        const float target = (float) st.ccValueForStep (ccLane, column);
        const float glide  = st.ccGlide[(size_t) ccLane];

        if (glide <= 0.001f || c.current < 0.0f)
        {
            c.current = target;
            c.target  = target;
            c.rate    = 0.0f;
            emitCc (out, sample, st, ccLane, (int) target);
        }
        else
        {
            c.target = target;
            const double glideSamples = juce::jmax (1.0, (double) glide * stepSamples);
            c.rate = (float) ((target - c.current) / glideSamples);
        }
    }

    void fireNote (juce::MidiBuffer& out, int sample, const Settings& st, int column, int bank, double stepSamples)
    {
        if (st.sw[(size_t) column] != SwOn)
        {
            allNotesOff (out, sample);
            return;
        }

        const int note = st.pitchForStep (bank, column);
        const bool legato = st.porta > 0.001f;

        if (! (legato && activeNote == note))   // same note + legato = tie
        {
            if (activeNote >= 0 && ! legato)
                out.addEvent (juce::MidiMessage::noteOff (noteChannel, activeNote), sample);

            out.addEvent (juce::MidiMessage::noteOn (st.channel, note, (juce::uint8) juce::jlimit (1, 127, st.velocity)), sample);

            if (activeNote >= 0 && legato)
                out.addEvent (juce::MidiMessage::noteOff (noteChannel, activeNote), sample);
        }

        activeNote   = note;
        noteChannel  = st.channel;
        samplesToOff = st.duty >= 0.99 ? -1 : juce::jmax (1, (int) (st.duty * stepSamples));
    }

    void advanceTime (juce::MidiBuffer& out, int from, int to, const Settings& st)
    {
        if (to <= from)
            return;
        const int len = to - from;

        if (activeNote >= 0 && samplesToOff >= 0)
        {
            if (samplesToOff < len)
            {
                out.addEvent (juce::MidiMessage::noteOff (noteChannel, activeNote), from + samplesToOff);
                activeNote = -1;
                samplesToOff = -1;
            }
            else
            {
                samplesToOff -= len;
            }
        }

        constexpr int chunk = 32;
        for (int lane = 0; lane < 2; ++lane)
        {
            auto& c = cc[(size_t) lane];
            if (std::abs (c.rate) < 1.0e-9f || ! st.ccLaneActive (lane))
                continue;

            for (int k = from; k < to; k += chunk)
            {
                const int n = juce::jmin (chunk, to - k);
                c.current += c.rate * (float) n;
                if ((c.rate > 0.0f && c.current >= c.target) || (c.rate < 0.0f && c.current <= c.target))
                {
                    c.current = c.target;
                    c.rate = 0.0f;
                }
                emitCc (out, k, st, lane, (int) std::lround (c.current));
                if (std::abs (c.rate) < 1.0e-9f)
                    break;
            }
        }
    }

    void emitCc (juce::MidiBuffer& out, int sample, const Settings& st, int lane, int value)
    {
        auto& c = cc[(size_t) lane];
        const int num = st.ccNum[(size_t) lane];
        if (value == c.lastSent && num == lastCcNum[(size_t) lane])
            return;
        out.addEvent (juce::MidiMessage::controllerEvent (st.channel, num, juce::jlimit (0, 127, value)), sample);
        c.lastSent = value;
        lastCcNum[(size_t) lane] = num;
    }

    void sendPortamentoIfChanged (juce::MidiBuffer& out, const Settings& st)
    {
        const int value = (int) std::lround (st.porta * 127.0f);
        if (value == lastPortaSent)
            return;
        out.addEvent (juce::MidiMessage::controllerEvent (st.channel, 5, value), 0);              // portamento time
        out.addEvent (juce::MidiMessage::controllerEvent (st.channel, 65, value > 0 ? 127 : 0), 0); // portamento on/off
        lastPortaSent = value;
    }

    int randomIndex (int n) { return (int) (rng() % (unsigned) juce::jmax (1, n)); }

    std::mt19937 rng;
    std::array<Cursor, kNumLanes> cur {};

    int activeNote = -1;
    int noteChannel = 1;
    int samplesToOff = -1;
    int fireCount = 0;
    int resetCount = 0;

    std::array<CcState, 2> cc {};
    std::array<int, 2> lastCcNum { -1, -1 };
    int lastPortaSent = -1;
};

} // namespace sq10
