// Headless test: renders the plugin's progression playback to WAV in several tunings,
// checks the output for NaNs/silence/clipping, and saves a UI screenshot.
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <set>

static void setParam (XenochordProcessor& p, const char* id, float plainValue)
{
    auto* prm = p.apvts.getParameter (id);
    prm->setValueNotifyingHost (prm->convertTo0to1 (plainValue));
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    juce::File outDir = argc > 1 ? juce::File (argv[1]) : juce::File::getCurrentWorkingDirectory();
    outDir.createDirectory();

    const double sr = 48000; const int bs = 512;
    struct Case { const char* file; int tuning; int scale; float color; float complexity; int pattern; int arpMode = -1; };
    // tuning indices: 0=12,1=17,2=19,3=22,4=24,5=31,6=41,7=53,8=5JI,9=7JI,10=Harm,11=BP
    Case cases[] = {
        { "demo_12edo_major.wav",   0, 0, 0.0f, 0.5f, 1 },
        { "demo_31edo_neutral.wav", 5, 8, 0.3f, 0.6f, 0 },
        { "demo_arp_converge_31edo.wav", 5, 8, 0.2f, 0.5f, 0, 3 },
        { "demo_arp_stepdrift_53edo.wav", 7, 0, 0.0f, 0.4f, 0, 10 },
        { "demo_7limit_JI.wav",     9, 9, 0.0f, 0.7f, 0 },
        { "demo_bohlen_pierce.wav",11, 0, 0.2f, 0.4f, 1 },
    };
    int failures = 0;
    for (auto& c : cases)
    {
        XenochordProcessor proc;
        setParam (proc, "tuning", (float) c.tuning);
        setParam (proc, "scale", (float) c.scale);
        setParam (proc, "color", c.color);
        setParam (proc, "complexity", c.complexity);
        setParam (proc, "pattern", (float) c.pattern);
        setParam (proc, "length", 4);
        setParam (proc, "bpm", 100);
        setParam (proc, "beats", 1);   // 2 beats per chord
        if (c.arpMode >= 0)
        {
            setParam (proc, "arpon", 1); setParam (proc, "arpmode", (float) c.arpMode);
            setParam (proc, "arpsteps", 8); setParam (proc, "arphits", 5); setParam (proc, "arpswing", 0.3f);
            setParam (proc, "arpratchet", 0.15f); setParam (proc, "beats", 2);
            setParam (proc, "aea", 0.005f); setParam (proc, "aer", 0.25f); setParam (proc, "fenv", 0.5f);
        }
        juce::MessageManager::getInstance()->runDispatchLoopUntil (50); // flush async re-voice
        proc.regenerate();

        juce::String names;
        for (int i = 0; i < proc.getUIProgression().length; ++i)
            names << proc.getUIProgression().chords[i].name << " (" << proc.getUIProgression().chords[i].detail << ")  ";
        std::cout << c.file << ": " << names << std::endl;

        proc.setPlayConfigDetails (0, 2, sr, bs);
        proc.prepareToPlay (sr, bs);
        setParam (proc, "play", 1);

        const int total = (int) (sr * 11);
        juce::AudioBuffer<float> out (2, total);
        juce::AudioBuffer<float> block (2, bs);
        juce::MidiBuffer midi;
        double peak = 0, sumSq = 0; bool nan = false;
        for (int pos = 0; pos < total; pos += bs)
        {
            if (pos > sr * 9.5) setParam (proc, "play", 0);
            const int n = std::min (bs, total - pos);
            juce::AudioBuffer<float> b (block.getArrayOfWritePointers(), 2, n);
            proc.processBlock (b, midi);
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < n; ++i)
                {
                    float v = b.getSample (ch, i);
                    if (! std::isfinite (v)) nan = true;
                    peak = std::max (peak, (double) std::abs (v));
                    sumSq += v * v;
                    out.setSample (ch, pos + i, v);
                }
        }
        const double rms = std::sqrt (sumSq / (2.0 * total));
        std::cout << "   peak " << peak << "  rms " << rms << (nan ? "  NaN!" : "") << std::endl;
        if (nan || rms < 0.01 || peak > 1.0) ++failures;

        juce::WavAudioFormat wav;
        auto f = outDir.getChildFile (c.file); f.deleteFile();
        std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (f), sr, 2, 24, {}, 0));
        w->writeFromAudioSampleBuffer (out, 0, total);
    }

    // ---- arp modes + MIDI out ----
    {
        auto runArp = [&] (int mode, int hits, int steps, int midiOut, int tuning, int& noteOns, int& noteOffs,
                           int& bends, std::set<int>& chans, std::vector<int>& notes, bool& audioOk)
        {
            XenochordProcessor proc;
            setParam (proc, "tuning", (float) tuning);
            juce::MessageManager::getInstance()->runDispatchLoopUntil (30);
            setParam (proc, "arpon", 1); setParam (proc, "arpmode", (float) mode);
            setParam (proc, "arprate", 2); setParam (proc, "arpsteps", (float) steps); setParam (proc, "arphits", (float) hits);
            setParam (proc, "midiout", (float) midiOut); setParam (proc, "bpm", 120); setParam (proc, "beats", 2);
            proc.setPlayConfigDetails (0, 2, sr, bs);
            proc.prepareToPlay (sr, bs);
            setParam (proc, "play", 1);
            juce::AudioBuffer<float> b (2, bs); juce::MidiBuffer midi;
            noteOns = noteOffs = bends = 0; audioOk = true; double e = 0;
            const int total = (int) (sr * 4.0);   // 4 s at 120 bpm = 8 beats = 32 sixteenths
            for (int pos = 0; pos < total + (int) sr; pos += bs)
            {
                if (pos >= total) setParam (proc, "play", 0);
                midi.clear();
                proc.processBlock (b, midi);
                for (const auto meta : midi)
                {
                    auto m = meta.getMessage();
                    if (m.isNoteOn()) { ++noteOns; chans.insert (m.getChannel()); notes.push_back (m.getNoteNumber()); }
                    else if (m.isNoteOff()) ++noteOffs;
                    else if (m.isPitchWheel()) ++bends;
                }
                for (int i = 0; i < bs; ++i) { float v = b.getSample (0, i); if (! std::isfinite (v) || std::abs (v) > 1.f) audioOk = false; e += v * v; }
            }
            if (e < 1.0) audioOk = false;
        };

        const char* modeNames[] = { "Up","Down","Up-Down","Converge","Diverge","Thumb","Pinky","RandomWalk","Fragments","Spiral","StepDrift","Golden" };
        for (int mode = 0; mode < 12; ++mode)
        {
            int on, off, bends; std::set<int> ch; std::vector<int> notes; bool ok;
            runArp (mode, 8, 8, 1, 0, on, off, bends, ch, notes, ok);
            juce::String seq; for (size_t i = 0; i < std::min<size_t> (notes.size(), 14); ++i) seq << notes[i] << " ";
            std::cout << "arp " << modeNames[mode] << ": " << on << " on / " << off << " off  [" << seq << "]" << (ok ? "" : "  AUDIO BAD") << std::endl;
            const int expected = (mode == 8) ? 64 : 32;   // fragments play 2-3 notes per step
            if (! ok || on != off || on < 30 || (mode != 8 && on != expected)) { ++failures; std::cout << "   ^ FAIL" << std::endl; }
        }
        {
            int on, off, bends; std::set<int> ch; std::vector<int> notes; bool ok;
            runArp (0, 3, 8, 1, 0, on, off, bends, ch, notes, ok);
            std::cout << "euclid 3/8: " << on << " notes (expect 12)" << std::endl;
            if (on != 12) ++failures;
        }
        {
            int on, off, bends; std::set<int> ch; std::vector<int> notes; bool ok;
            runArp (3, 8, 8, 2, 5, on, off, bends, ch, notes, ok);   // MPE in 31-EDO
            juce::String cs; for (int c : ch) cs << c << " ";
            std::cout << "MPE 31-EDO: " << on << " notes, " << bends << " bends, channels [" << cs << "]" << std::endl;
            if (bends < on || ch.count (1) || on != off) ++failures;
        }
        {
            int on, off, bends; std::set<int> ch; std::vector<int> notes; bool ok;
            runArp (0, 8, 8, 3, 5, on, off, bends, ch, notes, ok);   // MTS-ESP note mapping in 31-EDO
            juce::String seq; for (size_t i = 0; i < std::min<size_t> (notes.size(), 12); ++i) seq << notes[i] << " ";
            std::cout << "MTS-ESP 31-EDO notes: " << seq << " (" << on << " on/" << off << " off)" << std::endl;
            if (on != off || on != 32) ++failures;
        }
    }

    // ---- host sync: host playing at 128 bpm from mid-beat, Xenochord's Play off ----
    {
        struct FakeHost : juce::AudioPlayHead
        {
            double ppq = 3.37, bpm = 128;
            juce::Optional<PositionInfo> getPosition() const override
            {
                PositionInfo p; p.setBpm (bpm); p.setPpqPosition (ppq); p.setIsPlaying (true); return p;
            }
        } host;
        XenochordProcessor proc;
        setParam (proc, "arpon", 1); setParam (proc, "arpmode", 0); setParam (proc, "arprate", 2);
        setParam (proc, "arpsteps", 8); setParam (proc, "arphits", 3);
        setParam (proc, "midiout", 1); setParam (proc, "bpm", 70);   // Tempo knob must be ignored
        proc.setPlayHead (&host);
        proc.setPlayConfigDetails (0, 2, sr, bs);
        proc.prepareToPlay (sr, bs);
        juce::AudioBuffer<float> b (2, bs); juce::MidiBuffer midi;
        const double pps = host.bpm / 60.0 / sr;
        double worstLate = 0; int count = 0, offPattern = 0;
        for (int blk = 0; blk < 200; ++blk)
        {
            midi.clear();
            if (blk == 0) midi.addEvent (juce::MidiMessage::noteOn (1, 60, 0.9f), 100);   // hold chord 1
            const double blockPpq = host.ppq;
            proc.processBlock (b, midi);
            for (const auto meta : midi)
                if (meta.getMessage().isNoteOn())
                {
                    const double at = blockPpq + meta.samplePosition * pps;
                    const double sixteenth = at / 0.25;
                    const long long idx = (long long) std::floor (sixteenth + 1e-9);
                    worstLate = std::max (worstLate, (sixteenth - idx) * 0.25 / pps);   // samples after the grid line
                    if ((((idx % 8) * 3) % 8) >= 3) ++offPattern;                       // 3/8 Euclid, counted from the bar
                    ++count;
                }
            host.ppq += bs * pps;
        }
        std::cout << "host sync: " << count << " arp notes, worst lateness " << worstLate
                  << " samples, off-pattern " << offPattern << ", synced flag " << proc.hostSynced.load() << std::endl;
        if (count < 6 || worstLate > 32.5 || offPattern > 0 || ! proc.hostSynced.load()) ++failures;
        proc.setPlayHead (nullptr);
    }

    // MIDI microtonal keys mode + state round trip
    {
        XenochordProcessor proc;
        setParam (proc, "midimode", 1); setParam (proc, "tuning", 5);
        proc.setPlayConfigDetails (0, 2, sr, bs);
        proc.prepareToPlay (sr, bs);
        juce::AudioBuffer<float> b (2, bs); juce::MidiBuffer midi;
        midi.addEvent (juce::MidiMessage::noteOn (1, 60, 0.9f), 0);
        midi.addEvent (juce::MidiMessage::noteOn (1, 70, 0.9f), 10);
        double e = 0;
        for (int i = 0; i < 40; ++i) { proc.processBlock (b, midi); midi.clear(); e += b.getRMSLevel (0, 0, bs); }
        std::cout << "keys mode energy " << e << std::endl;
        if (e < 0.1) ++failures;

        juce::MessageManager::getInstance()->runDispatchLoopUntil (50);
        juce::MemoryBlock mb; proc.getStateInformation (mb);
        juce::String before = proc.getUIProgression().chords[0].name;
        XenochordProcessor p2; p2.setStateInformation (mb.getData(), (int) mb.getSize());
        juce::MessageManager::getInstance()->runDispatchLoopUntil (50);
        std::cout << "state restore: " << before << " -> " << p2.getUIProgression().chords[0].name << std::endl;
        if (before != p2.getUIProgression().chords[0].name) ++failures;
    }

    // UI screenshot
    {
        XenochordProcessor proc;
        setParam (proc, "tuning", 5); setParam (proc, "scale", 8); setParam (proc, "length", 6);
        setParam (proc, "complexity", 0.7f); setParam (proc, "color", 0.25f);
        juce::MessageManager::getInstance()->runDispatchLoopUntil (50);
        setParam (proc, "arpon", 1); setParam (proc, "arpsteps", 8); setParam (proc, "arphits", 5);
        setParam (proc, "midiout", 3);
        juce::MessageManager::getInstance()->runDispatchLoopUntil (50);
        proc.currentChord = 2; proc.arpStepDisplay = 3;
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        juce::MessageManager::getInstance()->runDispatchLoopUntil (100);
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        auto f = outDir.getChildFile ("screenshot.png"); f.deleteFile();
        juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os);
    }

    std::cout << (failures ? "FAILURES: " + std::to_string (failures) : std::string ("ALL OK")) << std::endl;
    return failures;
}
