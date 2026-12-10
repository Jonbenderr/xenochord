// Headless test: renders the plugin's progression playback to WAV in several tunings,
// checks the output for NaNs/silence/clipping, and saves a UI screenshot.
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <set>
#include <functional>

static void setParam (XenochordProcessor& p, const char* id, float plainValue)
{
    auto* prm = p.apvts.getParameter (id);
    prm->setValueNotifyingHost (prm->convertTo0to1 (plainValue));
}

struct TestHost : juce::AudioPlayHead
{
    double ppq = 0, bpm = 120; bool playing = true;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p; p.setBpm (bpm); p.setPpqPosition (ppq); p.setIsPlaying (playing); return p;
    }
};

struct Ev { double ppq; bool on; int note, ch; };

// run the processor against a fake host; returns MIDI-out events with their song position
static std::vector<Ev> runHost (XenochordProcessor& proc, TestHost& host, double beats, double sr, int bs,
                                bool& audioOk, std::function<void (int, juce::MidiBuffer&)> inject = {})
{
    std::vector<Ev> evs; audioOk = true;
    proc.setPlayHead (&host);
    juce::AudioBuffer<float> b (2, bs); juce::MidiBuffer midi;
    const double pps = host.bpm / 60.0 / sr;
    const int blocks = (int) std::ceil (beats / (bs * pps));
    double energy = 0;
    for (int blk = 0; blk < blocks; ++blk)
    {
        midi.clear();
        if (inject) inject (blk, midi);
        const double base = host.ppq;
        proc.processBlock (b, midi);
        for (const auto meta : midi)
        {
            auto m = meta.getMessage();
            if (m.isNoteOn())  evs.push_back ({ base + meta.samplePosition * pps, true,  m.getNoteNumber(), m.getChannel() });
            if (m.isNoteOff()) evs.push_back ({ base + meta.samplePosition * pps, false, m.getNoteNumber(), m.getChannel() });
        }
        for (int i = 0; i < bs; ++i) { float v = b.getSample (0, i); if (! std::isfinite (v) || std::abs (v) > 1.f) audioOk = false; energy += v * v; }
        host.ppq += bs * pps;
    }
    if (energy < 0.5) audioOk = false;
    proc.setPlayHead (nullptr);
    return evs;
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

    // ================= step sequencer =================
    {
        auto prep = [&] (XenochordProcessor& proc)
        {
            setParam (proc, "length", 4);
            juce::MessageManager::getInstance()->runDispatchLoopUntil (30);
            proc.regenerate();
            setParam (proc, "stepseq", 1); setParam (proc, "midiout", 1);
            proc.setPlayConfigDetails (0, 2, sr, bs);
            proc.prepareToPlay (sr, bs);
            setParam (proc, "play", 1);
        };

        // 1) pattern 1 factory: each chord 4 steps (quarter steps), "Repeat / 8ths" -> hits every 1/8
        {
            XenochordProcessor proc; prep (proc);
            TestHost host; bool ok;
            const int n = proc.getUIProgression().chords[0].numTones;
            auto ev = runHost (proc, host, 16.0, sr, bs, ok);
            std::set<long long> hitTimes; int ons = 0, offs = 0; double worst = 0;
            for (auto& e : ev)
            {
                if (! e.on) { ++offs; continue; }
                ++ons;
                const double grid = e.ppq / 0.5;
                worst = std::max (worst, (grid - std::floor (grid + 1e-9)) * 0.5);
                hitTimes.insert ((long long) std::floor (grid + 1e-9));
            }
            std::cout << "seq 8ths: " << hitTimes.size() << " hits (expect 32), " << ons << " notes, "
                      << "worst late " << worst * 1000 << " mbeat, chord tones " << n << (ok ? "" : " AUDIO BAD") << std::endl;
            if (hitTimes.size() != 32 || worst > 0.02 || ! ok) ++failures;
        }

        // 2) ties hold a sustained chord: Sustain/Hold, chord on step 1 tied over 3 steps
        {
            XenochordProcessor proc;
            auto& P = proc.getSeqBank().p[0];
            P = SeqPattern(); P.length = 8; P.stepLen = 2; P.style = 0; P.var = 0;
            P.steps[0].chord = 0; P.steps[1].chord = kStepTie; P.steps[2].chord = kStepTie; P.steps[3].chord = kStepTie;
            P.steps[4].chord = 1;
            proc.seqBankChanged();
            prep (proc);
            TestHost host; bool ok;
            auto ev = runHost (proc, host, 8.0, sr, bs, ok);
            const int n0 = proc.getUIProgression().chords[0].numTones;
            int onsFirst = 0; double firstOff = 99;
            for (auto& e : ev) { if (e.on && e.ppq < 3.9) ++onsFirst; if (! e.on && e.ppq < 4.5) firstOff = std::min (firstOff, e.ppq); }
            std::cout << "ties: " << onsFirst << " note-ons in the tied chord (expect " << n0 << "), released at beat "
                      << firstOff << " (expect ~3.92)" << std::endl;
            if (onsFirst != n0 || std::abs (firstOff - 3.92) > 0.05) ++failures;
        }

        // 3) every phrase plays cleanly and balances note-on/off
        {
            int bad = 0;
            const auto& S = getPhraseStyles();
            for (int a = 0; a < (int) S.size(); ++a)
                for (int b2 = 0; b2 < (int) S[(size_t) a].vars.size(); ++b2)
                {
                    XenochordProcessor proc;
                    setParam (proc, "tuning", 5);   // 31-EDO so the Micro phrases do real microtonal steps
                    proc.fillPatternFromProgression (0, 2, a, b2);
                    proc.seqBankChanged();
                    prep (proc);
                    TestHost host; bool ok;
                    auto ev = runHost (proc, host, 6.0, sr, bs, ok);
                    setParam (proc, "play", 0);
                    TestHost host2; host2.ppq = 6.0; host2.playing = false; bool ok2;
                    auto tail = runHost (proc, host2, 1.0, sr, bs, ok2);
                    int on = 0, off = 0;
                    for (auto& e : ev)   { e.on ? ++on : ++off; }
                    for (auto& e : tail) { e.on ? ++on : ++off; }
                    if (! ok || on == 0 || on != off)
                    {
                        ++bad;
                        std::cout << "   phrase " << S[(size_t) a].name << " / " << S[(size_t) a].vars[(size_t) b2].name
                                  << ": on " << on << " off " << off << (ok ? "" : " audio bad") << std::endl;
                    }
                }
            std::cout << "phrases: " << (int) S.size() << " styles x 8 tested, " << bad << " bad" << std::endl;
            if (bad) ++failures;
        }

        // 4) micro phrase in MTS mode moves by one tuning step (31-EDO): grace note = chord note - 1
        {
            XenochordProcessor proc;
            setParam (proc, "tuning", 5); setParam (proc, "bass", 0);
            proc.fillPatternFromProgression (0, 1, 8, 0);   // Micro / Grace From Below
            proc.seqBankChanged();
            prep (proc);
            setParam (proc, "midiout", 3);
            TestHost host; bool ok;
            auto ev = runHost (proc, host, 0.9, sr, bs, ok);
            std::vector<int> graces, mains;
            for (auto& e : ev) if (e.on) (e.ppq < 0.1 ? graces : mains).push_back (e.note);
            std::sort (graces.begin(), graces.end()); std::sort (mains.begin(), mains.end());
            bool okShift = graces.size() == mains.size() && ! graces.empty();
            for (size_t i = 0; okShift && i < graces.size(); ++i) okShift = (mains[i] - graces[i] == 1);
            juce::String gs, ms; for (int g : graces) gs << g << " "; for (int m : mains) ms << m << " ";
            std::cout << "micro grace (31-EDO steps): grace [" << gs << "] -> chord [" << ms << "]" << std::endl;
            if (! okShift) ++failures;
        }

        // 5) chain: patterns 1 and 3 filled, others empty -> 1,3,1,3...
        {
            XenochordProcessor proc;
            for (auto& P : proc.getSeqBank().p) P = SeqPattern();
            proc.fillPatternFromProgression (0, 1, 0, 0);
            proc.fillPatternFromProgression (2, 1, 2, 0);
            proc.seqBankChanged();
            prep (proc);
            setParam (proc, "seqchain", 1);
            TestHost host; bool ok;
            std::vector<int> seen;
            runHost (proc, host, 17.0, sr, bs, ok, [&] (int, juce::MidiBuffer&)
            {
                const int pdisp = proc.seqPatternDisplay.load();
                if (seen.empty() || seen.back() != pdisp) seen.push_back (pdisp);
            });
            juce::String cs; for (int c : seen) cs << (c + 1) << " ";
            std::cout << "chain order: " << cs << std::endl;
            if (seen.size() < 4 || seen[0] != 0 || seen[1] != 2 || seen[2] != 0 || seen[3] != 2) ++failures;
        }

        // 6) real-time record: REC on, trigger chord 3 (E4 = white key 3) just after beat 5 -> step 6
        {
            XenochordProcessor proc;
            auto& P = proc.getSeqBank().p[0];
            P = SeqPattern(); P.length = 16; P.stepLen = 2; P.steps[0].chord = 0;
            proc.seqBankChanged();
            prep (proc);
            proc.seqRecord = true;
            TestHost host; bool ok;
            const double pps = host.bpm / 60.0 / sr;
            const int blkAt = (int) (5.1 / (bs * pps));
            runHost (proc, host, 6.0, sr, bs, ok, [&] (int blk, juce::MidiBuffer& m)
            { if (blk == blkAt) m.addEvent (juce::MidiMessage::noteOn (1, 64, 0.9f), 0); });
            XenochordProcessor::SeqInput in; int got = 0, step = -1, chord = -1;
            while (proc.popSeqInput (in)) { ++got; step = in.step; chord = in.chord; }
            std::cout << "record: " << got << " input, step " << (step + 1) << " chord " << (chord + 1) << " (expect step 6, chord 3)" << std::endl;
            if (got != 1 || step != 5 || chord != 2) ++failures;
        }

        // 7) state round trip of patterns
        {
            XenochordProcessor a;
            a.getSeqBank().p[5].length = 37; a.getSeqBank().p[5].steps[36].chord = 4; a.getSeqBank().p[5].steps[36].style = 8;
            a.getSeqBank().p[5].steps[36].var = 6; a.getSeqBank().p[5].steps[36].oct = -1; a.getSeqBank().p[5].swing = 0.33f;
            juce::MemoryBlock mb; a.getStateInformation (mb);
            XenochordProcessor b2; b2.setStateInformation (mb.getData(), (int) mb.getSize());
            const auto& q = b2.getSeqBank().p[5];
            const bool same = q.length == 37 && q.steps[36].chord == 4 && q.steps[36].style == 8 && q.steps[36].var == 6
                              && q.steps[36].oct == -1 && std::abs (q.swing - 0.33f) < 0.01f;
            std::cout << "pattern state restore: " << (same ? "ok" : "MISMATCH") << std::endl;
            if (! same) ++failures;
        }

        // demo render: pattern 2 (Broken / Alberti) and a micro phrase pattern in 31-EDO
        for (int demo = 0; demo < 2; ++demo)
        {
            XenochordProcessor proc;
            setParam (proc, "tuning", demo == 0 ? 0 : 5);
            setParam (proc, "scale", demo == 0 ? 0 : 8);
            setParam (proc, "aea", 0.004f); setParam (proc, "aer", 0.35f); setParam (proc, "fenv", 0.45f);
            if (demo == 1)
            {
                auto& P = proc.getSeqBank().p[0];
                proc.fillPatternFromProgression (0, 4, 4, 0);
                P.steps[4].style = 8; P.steps[4].var = 0;   // Micro: grace from below
                P.steps[8].style = 8; P.steps[8].var = 4;   // Micro: step run
                P.steps[12].style = 5; P.steps[12].var = 4; // Strum: D-DU
                proc.seqBankChanged();
            }
            else { setParam (proc, "seqpattern", 2); }
            prep (proc);
            setParam (proc, "midiout", 0);
            TestHost host; host.bpm = 100;
            juce::AudioBuffer<float> out (2, (int) (sr * 10.5)); out.clear();
            proc.setPlayHead (&host);
            juce::AudioBuffer<float> b (2, bs); juce::MidiBuffer midi;
            for (int pos = 0; pos + bs <= out.getNumSamples(); pos += bs)
            {
                midi.clear();
                proc.processBlock (b, midi);
                for (int ch = 0; ch < 2; ++ch) out.copyFrom (ch, pos, b, ch, 0, bs);
                host.ppq += bs * host.bpm / 60.0 / sr;
            }
            proc.setPlayHead (nullptr);
            juce::WavAudioFormat wav;
            auto f = outDir.getChildFile (demo == 0 ? "demo_stepseq_alberti.wav" : "demo_stepseq_micro_31edo.wav"); f.deleteFile();
            std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (f), sr, 2, 24, {}, 0));
            w->writeFromAudioSampleBuffer (out, 0, out.getNumSamples());
        }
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
        { juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os); }

        // step sequencer tab
        if (auto* tab = dynamic_cast<juce::Button*> (ed->findChildWithID ("seqTab"))) tab->triggerClick();
        setParam (proc, "stepseq", 1);
        auto& P = proc.getSeqBank().p[0];
        P.steps[4].style = 8; P.steps[4].var = 0; P.steps[9].oct = 1; P.steps[12].style = 5; P.steps[12].var = 2;
        proc.seqBankChanged();
        proc.seqStepDisplay = 6; proc.seqPatternDisplay = 0;
        juce::MessageManager::getInstance()->runDispatchLoopUntil (150);
        auto img2 = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        auto f2 = outDir.getChildFile ("screenshot_seq.png"); f2.deleteFile();
        { juce::FileOutputStream os2 (f2); juce::PNGImageFormat().writeImageToStream (img2, os2); }
    }

    std::cout << (failures ? "FAILURES: " + std::to_string (failures) : std::string ("ALL OK")) << std::endl;
    return failures;
}
