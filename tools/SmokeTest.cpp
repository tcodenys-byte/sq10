#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"

struct FakeHead : juce::AudioPlayHead {
    double ppq = 0, bpm = 120; bool playing = true;
    juce::Optional<PositionInfo> getPosition() const override {
        PositionInfo i; i.setIsPlaying(playing); i.setBpm(bpm); i.setPpqPosition(ppq); return i; }
};

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    std::unique_ptr<juce::AudioProcessor> proc (createPluginFilter());
    auto* sq = dynamic_cast<Sq10Processor*> (proc.get());
    const double sr = 48000; const int bs = 480;
    proc->setPlayConfigDetails (0, 2, sr, bs);
    proc->prepareToPlay (sr, bs);
    FakeHead head; proc->setPlayHead (&head);

    juce::AudioBuffer<float> buf (2, bs);
    int notes = 0; int firstNoteSample = -1; int cc = 0; double peak = 0; int64_t t = 0;
    std::vector<int> onTimes;
    for (int b = 0; b < 200; ++b) {               // 2 seconds @120 bpm = 4 beats = 16 sixteenths
        juce::MidiBuffer m;
        proc->processBlock (buf, m);
        for (auto e : m) { auto msg = e.getMessage();
            if (msg.isNoteOn()) { ++notes; onTimes.push_back ((int)(t + e.samplePosition)); }
            if (msg.isController()) ++cc; }
        peak = std::max (peak, (double) buf.getMagnitude (0, bs));
        t += bs; head.ppq += bs * (head.bpm / 60.0 / sr);
    }
    std::printf ("host-sync: notes=%d cc=%d peak=%.3f\n", notes, cc, peak);
    if (onTimes.size() > 2) std::printf ("first=%d interval=%d (expect 6000)\n", onTimes[0], onTimes[1]-onTimes[0]);

    // stop transport -> no more notes
    head.playing = false; int after = 0;
    for (int b = 0; b < 50; ++b) { juce::MidiBuffer m; proc->processBlock (buf, m); for (auto e : m) if (e.getMessage().isNoteOn()) ++after; }
    std::printf ("stopped: notes=%d (expect 0)\n", after);

    // no playhead -> internal clock
    proc->setPlayHead (nullptr); int internal = 0;
    for (int b = 0; b < 100; ++b) { juce::MidiBuffer m; proc->processBlock (buf, m); for (auto e : m) if (e.getMessage().isNoteOn()) ++internal; }
    std::printf ("no host: notes=%d (expect 8)\n", internal);

    // patch cable: TRIG 5 -> RESET IN, internal clock, 1/16 @120 => 8 steps per second
    {
        auto setP = [&] (const char* id, float v) { auto* prm = sq->apvts.getParameter (id); prm->setValueNotifyingHost (prm->convertTo0to1 (v)); };
        setP ("resetpatch", 5.0f);
        for (int s = 1; s <= 12; ++s) { auto id = "s" + juce::String (s) + "_a"; auto* prm = sq->apvts.getParameter (id); prm->setValueNotifyingHost ((float) (s - 1) / 24.0f); }
        setP ("run", 0.0f); { juce::MidiBuffer m; proc->processBlock (buf, m); }
        setP ("run", 1.0f);
        std::vector<int> seq;
        for (int b = 0; b < 100; ++b) { juce::MidiBuffer m; proc->processBlock (buf, m); for (auto e : m) if (e.getMessage().isNoteOn()) seq.push_back (e.getMessage().getNoteNumber() - 36); }
        juce::String str; for (int v : seq) str << v << " ";
        std::printf ("patched step5: %s(expect 0 1 2 3 4 0 1 2)\n", str.toRawUTF8());
    }

    // independent lane rates: A 1/16, B 1/8, C 1/4 for one second @120
    {
        auto setP = [&] (const char* id, float v) { auto* prm = sq->apvts.getParameter (id); prm->setValueNotifyingHost (prm->convertTo0to1 (v)); };
        setP ("resetpatch", 0.0f);
        setP ("b_rate", 7.0f);   // 1/8
        setP ("c_rate", 4.0f);   // 1/4
        for (int s = 1; s <= 12; ++s)
        {
            sq->apvts.getParameter ("s" + juce::String (s) + "_b")->setValueNotifyingHost ((float) s / 13.0f);
            sq->apvts.getParameter ("s" + juce::String (s) + "_c")->setValueNotifyingHost ((float) s / 13.0f);
        }
        setP ("run", 0.0f); { juce::MidiBuffer m; proc->processBlock (buf, m); }
        setP ("run", 1.0f);
        int notes = 0, b = 0, c = 0;
        for (int k = 0; k < 100; ++k)
        {
            juce::MidiBuffer m; proc->processBlock (buf, m);
            for (auto e : m) { auto msg = e.getMessage();
                if (msg.isNoteOn()) ++notes;
                if (msg.isController() && msg.getControllerNumber() == 74) ++b;
                if (msg.isController() && msg.getControllerNumber() == 71) ++c; }
        }
        std::printf ("lane rates: notes=%d cc74=%d cc71=%d (expect 8 4 2)\n", notes, b, c);
    }

    // snapshot the editor
    if (argc > 1) {
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc->createEditor());
        ed->setSize (1560, 880);
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        juce::File f (argv[1]); f.deleteFile(); juce::FileOutputStream os (f);
        juce::PNGImageFormat().writeImageToStream (img, os);
        std::printf ("snapshot %dx%d\n", img.getWidth(), img.getHeight());
    }
    juce::ignoreUnused (sq);
    return 0;
}
