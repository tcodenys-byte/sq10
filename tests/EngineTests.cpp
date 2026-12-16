// Engine tests: run with ctest or directly (exit code 0 = pass).

#include <juce_core/juce_core.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include "Sequencer.h"

using namespace sq10;

namespace
{
    int failures = 0;

    void check (bool cond, const char* what)
    {
        if (! cond)
        {
            std::printf ("FAIL: %s\n", what);
            ++failures;
        }
    }

    struct Event { int sample; bool on; bool off; bool cc; int a; int b; };

    std::vector<Event> collect (const juce::MidiBuffer& buf)
    {
        std::vector<Event> v;
        for (const auto m : buf)
        {
            const auto msg = m.getMessage();
            v.push_back ({ m.samplePosition, msg.isNoteOn(), msg.isNoteOff(), msg.isController(),
                           msg.isController() ? msg.getControllerNumber() : msg.getNoteNumber(),
                           msg.isController() ? msg.getControllerValue() : msg.getVelocity() });
        }
        return v;
    }

    std::vector<int> playedNotes (Engine& e, const Settings& st, int steps)
    {
        std::vector<int> notes;
        for (int i = 0; i < steps; ++i)
        {
            juce::MidiBuffer b;
            e.step (b, 0, st, 1000.0);
            for (auto& ev : collect (b))
                if (ev.on) notes.push_back (ev.a);
        }
        return notes;
    }

    Settings chromaticRamp()
    {
        Settings st;
        st.root = 48;
        st.range = 1;
        st.porta = 0.0f;
        for (int s = 0; s < kNumSteps; ++s)
        {
            st.knob[0][(size_t) s] = (float) s / 12.0f;        // C, C#, D, ...
            st.knob[1][(size_t) s] = 1.0f;                     // bank B = octave up
            st.knob[2][(size_t) s] = (float) s / 11.0f;
            st.sw[(size_t) s] = SwOn;
        }
        return st;
    }
}

int main()
{
    // ---- quantiser
    check (quantizeSemitones (0.0f, 2, 0) == 0, "quantize 0");
    check (quantizeSemitones (1.0f, 2, 0) == 24, "quantize full range");
    check (quantizeSemitones (0.5f, 1, 0) == 6, "chromatic half octave");
    check (quantizeSemitones (6.4f / 12.0f, 1, 1) == 7 || quantizeSemitones (6.4f / 12.0f, 1, 1) == 5, "major scale snaps off tritone");
    check (quantizeSemitones (1.0f / 12.0f, 1, 6) == 0 || quantizeSemitones (1.0f / 12.0f, 1, 6) == 2, "pentatonic snaps");

    // ---- forward 12 step
    {
        Engine e; auto st = chromaticRamp();
        auto n = playedNotes (e, st, 14);
        check (n.size() == 14, "forward plays 14 notes");
        check (n[0] == 48 && n[11] == 59 && n[12] == 48, "forward wraps after step 12");
    }

    // ---- last step
    {
        Engine e; auto st = chromaticRamp(); st.lastStep = 4;
        auto n = playedNotes (e, st, 6);
        check (n[3] == 51 && n[4] == 48, "last step = 4 wraps");
    }

    // ---- reverse
    {
        Engine e; auto st = chromaticRamp(); st.direction = DirReverse;
        auto n = playedNotes (e, st, 2);
        check (n[0] == 59 && n[1] == 58, "reverse starts at step 12");
    }

    // ---- pendulum does not repeat end points
    {
        Engine e; auto st = chromaticRamp(); st.direction = DirPendulum; st.lastStep = 3;
        auto n = playedNotes (e, st, 6);
        const std::vector<int> expect { 48, 49, 50, 49, 48, 49 };
        check (n == expect, "pendulum 1-2-3-2-1-2");
    }

    // ---- skip and rest
    {
        Engine e; auto st = chromaticRamp(); st.lastStep = 4;
        st.sw[1] = SwSkip; st.sw[2] = SwRest;
        auto n = playedNotes (e, st, 3);   // steps 1, 3(rest), 4
        check (n.size() == 2 && n[0] == 48 && n[1] == 51, "skip jumps, rest is silent");
    }

    // ---- all skip: no output, no hang
    {
        Engine e; auto st = chromaticRamp();
        for (auto& s : st.sw) s = SwSkip;
        auto n = playedNotes (e, st, 3);
        check (n.empty(), "all skipped plays nothing");
    }

    // ---- 24 step mode chains A then B
    {
        Engine e; auto st = chromaticRamp(); st.mode = 3; st.lastStep = 2;
        auto n = playedNotes (e, st, 5);
        const std::vector<int> expect { 48, 49, 60, 60, 48 };
        check (n == expect, "24 mode: A1 A2 B1 B2 A1");
        check (! st.ccLaneActive (0) && st.ccLaneActive (1), "24 mode mutes lane B CC");
    }

    // ---- one-time mode stops
    {
        Engine e; auto st = chromaticRamp(); st.mode = 1; st.lastStep = 3;
        auto n = playedNotes (e, st, 6);
        check (n.size() == 3 && e.isFinished(), "once mode plays 3 then stops");
        e.reset();
        check (playedNotes (e, st, 1).size() == 1, "reset restarts once mode");
    }

    // ---- CC output and gate timing in render()
    {
        Engine e; auto st = chromaticRamp(); st.duty = 0.5; st.ccNum = { 74, 71 };
        juce::MidiBuffer b;
        const int ticks[] { 0, 1000 };
        e.render (b, ticks, 2, 2000, st, 1000.0);
        auto ev = collect (b);
        int noteOns = 0, noteOffs = 0, cc74 = 0, cc71 = 0; int firstOff = -1;
        for (auto& x : ev)
        {
            if (x.on) ++noteOns;
            if (x.off) { ++noteOffs; if (firstOff < 0) firstOff = x.sample; }
            if (x.cc && x.a == 74) ++cc74;
            if (x.cc && x.a == 71) ++cc71;
        }
        check (noteOns == 2, "render: two notes");
        check (noteOffs == 2, "render: two note-offs with 50% duty");
        check (firstOff == 500, "render: note-off at half step");
        check (cc74 >= 1 && cc71 >= 1, "render: CC lanes emit");
    }

    // ---- glide sends intermediate CC values
    {
        Engine e; auto st = chromaticRamp(); st.ccGlide = { 1.0f, 0.0f };
        st.knob[1][0] = 0.0f; st.knob[1][1] = 1.0f;
        juce::MidiBuffer b;
        const int ticks[] { 0, 1000 };
        e.render (b, ticks, 2, 2000, st, 1000.0);
        int cc74 = 0;
        for (auto& x : collect (b)) if (x.cc && x.a == 74) ++cc74;
        check (cc74 > 5, "glide interpolates CC");
    }

    // ---- legato (portamento) overlaps notes
    {
        Engine e; auto st = chromaticRamp(); st.porta = 0.5f; st.duty = 1.0;
        juce::MidiBuffer b;
        e.step (b, 0, st, 1000.0);
        juce::MidiBuffer b2;
        e.step (b2, 0, st, 1000.0);
        std::vector<Event> ev;
        for (auto& x : collect (b2)) if (! x.cc) ev.push_back (x);
        check (ev.size() == 2 && ev[0].on && ev[0].a == 49 && ev[1].off && ev[1].a == 48, "legato: note-on before note-off");
    }

    // ---- patch cable: step 5 TRIG OUT -> RESET IN
    {
        Engine e; auto st = chromaticRamp(); st.resetStep = 5;
        auto n = playedNotes (e, st, 7);
        const std::vector<int> expect { 48, 49, 50, 51, 52, 48, 49 };
        check (n == expect, "reset patch on step 5 loops 1-5");
    }
    {
        Engine e; auto st = chromaticRamp(); st.resetStep = 3; st.sw[2] = SwRest;
        auto n = playedNotes (e, st, 5);   // 1, 2, 3(rest, still resets), 1, 2
        const std::vector<int> expect { 48, 49, 48, 49 };
        check (n == expect, "reset fires from a REST step");
    }
    {
        Engine e; auto st = chromaticRamp(); st.resetStep = 4; st.direction = DirReverse;
        auto n = playedNotes (e, st, 10);  // 12..4 then back to 12
        check (n.size() == 10 && n[8] == 51 && n[9] == 59, "reset in reverse returns to step 12");
    }
    {
        Engine e; auto st = chromaticRamp(); st.resetStep = 3; st.mode = 1;
        auto n = playedNotes (e, st, 6);
        check (n.size() == 3 && e.isFinished(), "reset patch ends ONCE mode");
    }

    // ---- independent lane clocks: A every 1000 samples, C every 2000 (half speed)
    {
        Engine e; auto st = chromaticRamp();
        st.follow = { true, true, false };
        st.ccNum = { 74, 71 };
        for (int s = 0; s < kNumSteps; ++s) st.knob[2][(size_t) s] = (float) s / 11.0f; // distinct C values
        const int a[] { 0, 1000, 2000, 3000 };
        const int c[] { 0, 2000 };
        const int* t[3] { a, nullptr, c };
        const int n[3] { 4, 0, 2 };
        const double ss[3] { 1000.0, 1000.0, 2000.0 };
        juce::MidiBuffer b;
        e.render (b, t, n, 4000, st, ss);
        int notes = 0; std::vector<int> c71;
        for (auto& x : collect (b)) { if (x.on) ++notes; if (x.cc && x.a == 71) c71.push_back (x.b); }
        check (notes == 4, "independent: lane A plays 4 steps");
        check (c71.size() == 2 && c71[0] == 0 && c71[1] == 12, "independent: lane C moved 2 steps (values 0, 12)");
        check (e.laneColumn (0) == 3 && e.laneColumn (2) == 1, "independent: lanes at their own columns");
    }

    // ---- reset patch applies to each lane on its own clock
    {
        Engine e; auto st = chromaticRamp(); st.resetStep = 2;
        st.follow = { true, true, false };
        const int a[] { 0 };
        const int c[] { 0, 1, 2 };
        const int* t[3] { a, nullptr, c };
        const int n[3] { 1, 0, 3 };
        const double ss[3] { 1000.0, 1000.0, 1000.0 };
        juce::MidiBuffer b;
        e.render (b, t, n, 100, st, ss);
        check (e.laneColumn (2) == 0, "patch: lane C loops 1-2-1 on its own clock");
    }

    if (failures == 0)
        std::printf ("All sq10 engine tests passed.\n");
    return failures == 0 ? 0 : 1;
}
