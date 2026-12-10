#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "../ThirdParty/MTS-ESP/libMTSMaster.h"

using APVTS = juce::AudioProcessorValueTreeState;

static const char* harmonyParamIDs[] = { "tuning", "scale", "root", "complexity", "color", "voicing", "bass" };

static juce::StringArray rootNames()
{
    static const char* n[] = { "C","C#","D","Eb","E","F","F#","G","Ab","A","Bb","B" };
    juce::StringArray s;
    for (int m = 48; m < 72; ++m) s.add (juce::String (n[m % 12]) + juce::String (m / 12 - 1));
    return s;
}

APVTS::ParameterLayout XenochordProcessor::createLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> ps;
    auto pid = [] (const char* id) { return ParameterID { id, 1 }; };

    auto timeRange = [] (float lo, float hi, float centre)
    {
        NormalisableRange<float> r (lo, hi);
        r.setSkewForCentre (centre);
        return r;
    };
    auto msAttr = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
        { return v < 1.f ? String ((int) std::round (v * 1000)) + " ms" : String (v, 2) + " s"; });
    auto pctAttr = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
        { return String ((int) std::round (v * 100)) + "%"; });

    // ---------------- harmony ----------------
    ps.push_back (std::make_unique<AudioParameterChoice> (pid ("tuning"), "Tuning", getTuningNames(), 0));
    ps.push_back (std::make_unique<AudioParameterChoice> (pid ("scale"), "Scale", getScaleNames(), 0));
    ps.push_back (std::make_unique<AudioParameterChoice> (pid ("root"), "Root", rootNames(), 12));
    ps.push_back (std::make_unique<AudioParameterInt>    (pid ("length"), "Length", 2, kMaxChords, 4));
    ps.push_back (std::make_unique<AudioParameterFloat>  (pid ("complexity"), "Complexity", NormalisableRange<float> (0, 1), 0.35f, pctAttr));
    ps.push_back (std::make_unique<AudioParameterFloat>  (pid ("color"), "Micro Color", NormalisableRange<float> (0, 1), 0.0f, pctAttr));
    ps.push_back (std::make_unique<AudioParameterChoice> (pid ("voicing"), "Voicing", StringArray { "Close (voice-led)", "Open (drop 2)", "Wide spread" }, 0));
    ps.push_back (std::make_unique<AudioParameterBool>   (pid ("bass"), "Bass Note", true));
    ps.push_back (std::make_unique<AudioParameterChoice> (pid ("pattern"), "Pattern", StringArray { "Block", "Strum", "Pulse" }, 0));
    ps.push_back (std::make_unique<AudioParameterChoice> (pid ("rate"), "Rate", StringArray { "1/4", "1/8", "1/16", "1/8T" }, 1));
    ps.push_back (std::make_unique<AudioParameterChoice> (pid ("beats"), "Beats / Chord", StringArray { "1", "2", "4", "8" }, 2));
    ps.push_back (std::make_unique<AudioParameterFloat>  (pid ("bpm"), "Tempo", NormalisableRange<float> (50, 200, 1), 96,
                     AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String ((int) v) + " bpm"; })));
    ps.push_back (std::make_unique<AudioParameterBool>   (pid ("play"), "Play", false));
    ps.push_back (std::make_unique<AudioParameterChoice> (pid ("midimode"), "MIDI Mode", StringArray { "Chord Trigger", "Microtonal Keys" }, 0));

    // ---------------- arpeggiator ----------------
    ps.push_back (std::make_unique<AudioParameterBool>   (pid ("arpon"), "Arp On", false));
    ps.push_back (std::make_unique<AudioParameterChoice> (pid ("arpmode"), "Arp Mode", StringArray {
        "Up", "Down", "Up-Down", "Converge", "Diverge", "Thumb", "Pinky",
        "Random Walk", "Fragments", "Spiral", "Step Drift", "Golden" }, 3));
    ps.push_back (std::make_unique<AudioParameterChoice> (pid ("arprate"), "Arp Rate", StringArray { "1/4", "1/8", "1/16", "1/32", "1/8T", "1/16T" }, 2));
    ps.push_back (std::make_unique<AudioParameterInt>    (pid ("arpoct"), "Arp Octaves", 1, 4, 2));
    ps.push_back (std::make_unique<AudioParameterFloat>  (pid ("arpgate"), "Arp Gate", NormalisableRange<float> (0.05f, 1.f), 0.6f, pctAttr));
    ps.push_back (std::make_unique<AudioParameterFloat>  (pid ("arpswing"), "Arp Swing", NormalisableRange<float> (0, 0.75f), 0.f, pctAttr));
    ps.push_back (std::make_unique<AudioParameterInt>    (pid ("arpsteps"), "Arp Steps", 2, 16, 8));
    ps.push_back (std::make_unique<AudioParameterInt>    (pid ("arphits"), "Arp Hits", 1, 16, 8));
    ps.push_back (std::make_unique<AudioParameterFloat>  (pid ("arpratchet"), "Arp Ratchet", NormalisableRange<float> (0, 1), 0.f, pctAttr));
    ps.push_back (std::make_unique<AudioParameterFloat>  (pid ("arpchance"), "Arp Chance", NormalisableRange<float> (0, 1), 1.f, pctAttr));

    // ---------------- step sequencer ----------------
    ps.push_back (std::make_unique<AudioParameterBool>   (pid ("stepseq"), "Step Sequencer", false));
    ps.push_back (std::make_unique<AudioParameterInt>    (pid ("seqpattern"), "Seq Pattern", 1, kSeqPatterns, 1));
    ps.push_back (std::make_unique<AudioParameterBool>   (pid ("seqchain"), "Seq Chain", false));

    // ---------------- MIDI out ----------------
    ps.push_back (std::make_unique<AudioParameterChoice> (pid ("midiout"), "MIDI Out", StringArray {
        "Off", "Notes (12-TET)", "MPE (pitch bend)", "MTS-ESP (tuned)" }, 0));
    ps.push_back (std::make_unique<AudioParameterInt>    (pid ("bendrange"), "MPE Bend Range", 1, 96, 48));
    ps.push_back (std::make_unique<AudioParameterBool>   (pid ("synthon"), "Internal Synth", true));

    // ---------------- oscillators ----------------
    const StringArray waves { "Sine", "Triangle", "Saw", "Square", "Noise" };
    const int   defWave[3]  = { 2, 2, 3 };
    const int   defOct[3]   = { 0, 0, -1 };
    const float defFine[3]  = { 0, 9, -4 };
    const float defLevel[3] = { 0.8f, 0.6f, 0.35f };
    for (int o = 0; o < 3; ++o)
    {
        String n = "osc" + String (o + 1);
        String N = "Osc " + String (o + 1) + " ";
        ps.push_back (std::make_unique<AudioParameterChoice> (ParameterID { n + "wave", 1 }, N + "Wave", waves, defWave[o]));
        ps.push_back (std::make_unique<AudioParameterInt>    (ParameterID { n + "oct", 1 }, N + "Octave", -3, 3, defOct[o]));
        ps.push_back (std::make_unique<AudioParameterInt>    (ParameterID { n + "semi", 1 }, N + "Semi", -12, 12, 0));
        ps.push_back (std::make_unique<AudioParameterFloat>  (ParameterID { n + "fine", 1 }, N + "Fine", NormalisableRange<float> (-100, 100), defFine[o],
                         AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String ((int) std::round (v)) + " ct"; })));
        ps.push_back (std::make_unique<AudioParameterFloat>  (ParameterID { n + "level", 1 }, N + "Level", NormalisableRange<float> (0, 1), defLevel[o], pctAttr));
    }

    // ---------------- filter ----------------
    ps.push_back (std::make_unique<AudioParameterChoice> (pid ("ftype"), "Filter Type", StringArray { "LP 24", "LP 12", "HP 12", "BP 12" }, 0));
    ps.push_back (std::make_unique<AudioParameterFloat>  (pid ("cutoff"), "Cutoff", timeRange (20, 20000, 1200), 1400,
                     AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
                        { return v >= 1000 ? String (v / 1000, 1) + " kHz" : String ((int) v) + " Hz"; })));
    ps.push_back (std::make_unique<AudioParameterFloat>  (pid ("reso"), "Resonance", NormalisableRange<float> (0, 1), 0.25f, pctAttr));
    ps.push_back (std::make_unique<AudioParameterFloat>  (pid ("drive"), "Drive", NormalisableRange<float> (0, 1), 0.1f, pctAttr));
    ps.push_back (std::make_unique<AudioParameterFloat>  (pid ("fenv"), "Env Amount", NormalisableRange<float> (-1, 1), 0.3f, pctAttr));
    ps.push_back (std::make_unique<AudioParameterFloat>  (pid ("keytrk"), "Key Track", NormalisableRange<float> (0, 1), 0.5f, pctAttr));

    // ---------------- envelopes ----------------
    auto addEnv = [&] (const String& pre, const String& name, float a, float d, float s, float r)
    {
        ps.push_back (std::make_unique<AudioParameterFloat> (ParameterID { pre + "a", 1 }, name + " Attack",  timeRange (0.001f, 10, 0.5f), a, msAttr));
        ps.push_back (std::make_unique<AudioParameterFloat> (ParameterID { pre + "d", 1 }, name + " Decay",   timeRange (0.001f, 10, 0.5f), d, msAttr));
        ps.push_back (std::make_unique<AudioParameterFloat> (ParameterID { pre + "s", 1 }, name + " Sustain", NormalisableRange<float> (0, 1), s, pctAttr));
        ps.push_back (std::make_unique<AudioParameterFloat> (ParameterID { pre + "r", 1 }, name + " Release", timeRange (0.001f, 10, 0.5f), r, msAttr));
    };
    addEnv ("fe", "Filter Env", 0.02f, 0.8f, 0.35f, 0.9f);
    addEnv ("ae", "Amp Env",    0.06f, 0.5f, 0.8f, 1.1f);

    // ---------------- LFO ----------------
    ps.push_back (std::make_unique<AudioParameterChoice> (pid ("lfoshape"), "LFO Shape", StringArray { "Sine", "Triangle", "Random" }, 0));
    ps.push_back (std::make_unique<AudioParameterFloat>  (pid ("lforate"), "LFO Rate", timeRange (0.05f, 20, 2), 0.35f,
                     AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, 2) + " Hz"; })));
    ps.push_back (std::make_unique<AudioParameterFloat>  (pid ("lfopitch"), "LFO > Pitch", NormalisableRange<float> (0, 50), 3,
                     AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, 1) + " ct"; })));
    ps.push_back (std::make_unique<AudioParameterFloat>  (pid ("lfocut"), "LFO > Cutoff", NormalisableRange<float> (0, 3), 0.3f,
                     AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, 2) + " oct"; })));

    // ---------------- FX / master ----------------
    ps.push_back (std::make_unique<AudioParameterFloat> (pid ("chorus"), "Chorus", NormalisableRange<float> (0, 1), 0.35f, pctAttr));
    ps.push_back (std::make_unique<AudioParameterFloat> (pid ("reverb"), "Reverb", NormalisableRange<float> (0, 1), 0.3f, pctAttr));
    ps.push_back (std::make_unique<AudioParameterFloat> (pid ("master"), "Master", NormalisableRange<float> (-36, 6), -6,
                     AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, 1) + " dB"; })));

    return { ps.begin(), ps.end() };
}


// key spaces used to tag voices / held notes by where they came from
static constexpr int kSeqBase = 1000, kAuditionBase = 2000, kArpBase = 3000, kStepBase = 4000, kTrigBase = 10000;
static constexpr int kStepKeys = 64;
static constexpr int kKeyMax = 1 << 30;

// ============================================================================
XenochordProcessor::XenochordProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "XENOCHORD", createLayout())
{
    getTunings(); getScales(); // build static tables off the audio thread
    for (auto* param : getParameters())
        if (auto* wp = dynamic_cast<juce::AudioProcessorParameterWithID*> (param))
            paramRefs.push_back ({ wp->paramID, apvts.getRawParameterValue (wp->paramID) });

    for (int i = 0; i < kNumVoices; ++i) voices[i].setSeed ((uint32_t) i + 1);
    for (int o = 0; o < 3; ++o)
    {
        juce::String n = "osc" + juce::String (o + 1);
        oscWave[o]  = apvts.getRawParameterValue (n + "wave");
        oscOct[o]   = apvts.getRawParameterValue (n + "oct");
        oscSemi[o]  = apvts.getRawParameterValue (n + "semi");
        oscFine[o]  = apvts.getRawParameterValue (n + "fine");
        oscLevel[o] = apvts.getRawParameterValue (n + "level");
    }

    for (auto* id : harmonyParamIDs) apvts.addParameterListener (id, this);
    apvts.addParameterListener ("length", this);
    apvts.addParameterListener ("midiout", this);

    getPhraseStyles();
    regenerate();

    // factory patterns built from the progression (styles: 1 Repeat, 4 Broken, 5 Strum, 7 Bass+Chord)
    fillPatternFromProgression (0, 4, 1, 0);
    fillPatternFromProgression (1, 2, 4, 0);
    fillPatternFromProgression (2, 4, 5, 2);
    fillPatternFromProgression (3, 4, 7, 0);
    seqBankChanged();
}

XenochordProcessor::~XenochordProcessor()
{
    cancelPendingUpdate();
    for (auto* id : harmonyParamIDs) apvts.removeParameterListener (id, this);
    apvts.removeParameterListener ("length", this);
    apvts.removeParameterListener ("midiout", this);
    if (mtsRegistered) MTS_DeregisterMaster();
}

bool XenochordProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

// ---------------- harmony (message thread) ----------------
HarmonySettings XenochordProcessor::currentSettings() const
{
    HarmonySettings hs;
    hs.tuning     = (int) p ("tuning")->load();
    hs.scale      = (int) p ("scale")->load();
    hs.rootNote   = rootNote();
    hs.voicing    = (int) p ("voicing")->load();
    hs.bass       = p ("bass")->load() > 0.5f;
    hs.complexity = p ("complexity")->load();
    hs.color      = p ("color")->load();
    return hs;
}

void XenochordProcessor::regenerate()
{
    rng.setSeedRandomly();
    engine.generate ((int) p ("length")->load(), rng);
    revoice();
}

void XenochordProcessor::rerollChord (int index)
{
    rng.setSeedRandomly();
    engine.reroll (index, rng);
    revoice();
}

void XenochordProcessor::revoice()
{
    uiProgression = engine.voice (currentSettings());

    AudioProg ap;
    ap.length = uiProgression.length;
    for (int i = 0; i < ap.length; ++i)
    {
        ap.chords[i].n = uiProgression.chords[i].numTones;
        for (int k = 0; k < ap.chords[i].n; ++k) ap.chords[i].cents[k] = uiProgression.chords[i].cents[k];
    }
    {
        const juce::SpinLock::ScopedLockType sl (progLock);
        sharedProg = ap;
    }
    ++progressionVersion;
    updateMts();   // tuning or root may have changed
}

// MTS-ESP: broadcast the current tuning so MTS-ESP-aware synths play our MIDI out in tune
void XenochordProcessor::updateMts()
{
    const bool want = (int) p ("midiout")->load() == 3;
    if (! want)
    {
        if (mtsRegistered) { MTS_DeregisterMaster(); mtsRegistered = false; }
        mtsStatus = MtsStatus::off;
        return;
    }

   #if JUCE_WINDOWS
    const juce::File lib ("C:\\Program Files\\Common Files\\MTS-ESP\\LIBMTS.dll");
   #elif JUCE_MAC
    const juce::File lib ("/Library/Application Support/MTS-ESP/libMTS.dylib");
   #else
    const juce::File lib ("/usr/local/lib/libMTS.so");
   #endif
    if (! lib.existsAsFile()) { mtsStatus = MtsStatus::noLibrary; return; }

    if (! mtsRegistered)
    {
        if (! MTS_CanRegisterMaster()) { mtsStatus = MtsStatus::otherMaster; return; }
        MTS_RegisterMaster();
        mtsRegistered = true;
    }

    const Tuning& t = currentTuning();
    const int rn = rootNote();
    double freqs[128];
    for (int n = 0; n < 128; ++n)
        freqs[n] = rootHz() * std::exp2 (t.centsOf (n - rn) / 1200.0);
    MTS_SetNoteTunings (freqs);
    MTS_SetScaleName (t.name.c_str());
    mtsStatus = MtsStatus::active;
}

void XenochordProcessor::parameterChanged (const juce::String& id, float)
{
    if (id == "length")       needRegen = true;
    else if (id == "midiout") needMts = true;
    else                      needRevoice = true;
    triggerAsyncUpdate();
}

void XenochordProcessor::handleAsyncUpdate()
{
    if (needRegen.exchange (false)) { needRevoice = false; regenerate(); }
    else if (needRevoice.exchange (false)) revoice();
    if (needMts.exchange (false)) updateMts();
}

// ---------------- audio ----------------
void XenochordProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    for (auto& v : voices) { v.prepare (sr); v.kill(); }
    lfoBuf.assign ((size_t) samplesPerBlock + 64, 0.f);
    tmpL.assign ((size_t) samplesPerBlock + 64, 0.f);
    tmpR.assign ((size_t) samplesPerBlock + 64, 0.f);
    outMidi.ensureSize (8192);

    juce::dsp::ProcessSpec spec { sr, (juce::uint32) samplesPerBlock, 2 };
    chorus.prepare (spec);
    chorus.setRate (0.45f); chorus.setDepth (0.3f); chorus.setCentreDelay (9.f); chorus.setFeedback (0.05f);
    reverb.setSampleRate (sr);
    reverb.reset();
    masterGain.reset (sr, 0.05);
    masterGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (p ("master")->load()));
    numPending = 0;
    numHeld = 0;
    seqRunning = false;
    for (auto& n : seqNotes) n.active = false;
    lastChordAbs = lastStepAbs = arpLastStep = -1;
    wasPlaying = false;
    needMpeConfig = true;
    for (auto& o : outNotes) o.active = false;
}

int XenochordProcessor::rootNote() const { return 48 + (int) p ("root")->load(); }
float XenochordProcessor::rootHz() const { return 440.f * std::exp2 ((rootNote() - 69) / 12.f); }

const Tuning& XenochordProcessor::currentTuning() const
{
    const auto& tunings = getTunings();
    return tunings[(size_t) juce::jlimit (0, (int) tunings.size() - 1, (int) p ("tuning")->load())];
}

// ---- sounding notes ----
void XenochordProcessor::triggerNote (int key, float cents, float vel, float pan)
{
    if ((int) p ("midiout")->load() > 0)
        midiOutNoteOn (key, cents, vel);

    if (p ("synthon")->load() < 0.5f) return;

    const double f = rootHz() * std::exp2 (cents / 1200.0);
    if (f < 8.0 || f > sr * 0.45) return;

    SynthVoice* target = nullptr;
    for (auto& v : voices) if (! v.active) { target = &v; break; }
    if (target == nullptr)
    {
        uint64_t oldest = UINT64_MAX;
        for (auto& v : voices) if (v.releasing && v.age < oldest) { oldest = v.age; target = &v; }
    }
    if (target == nullptr)
    {
        uint64_t oldest = UINT64_MAX;
        for (auto& v : voices) if (v.age < oldest) { oldest = v.age; target = &v; }
        target->kill();
    }
    target->start (key, f, vel, pan, ++voiceStamp);
}

void XenochordProcessor::releaseKeyRange (int lo, int hi)
{
    for (auto& v : voices)
        if (v.active && v.key >= lo && v.key < hi) v.release();
    for (int i = 0; i < numPending; ++i)
        if (pending[i].key >= lo && pending[i].key < hi) { pending[i] = pending[--numPending]; --i; }
    midiOutNoteOff (lo, hi);
}

// ---- sources ----
void XenochordProcessor::sourceNoteOn (int key, float cents, float vel, float pan, int delaySamples)
{
    if (arpActive)
    {
        for (int i = 0; i < numHeld; ++i)
            if (held[i].key == key) { held[i] = held[--numHeld]; --i; }
        if (numHeld < 64) held[numHeld++] = { key, cents, vel };
        return;
    }
    if (delaySamples > 0 && numPending < 64)
        pending[numPending++] = { key, cents, vel, pan, delaySamples, false };
    else
        triggerNote (key, cents, vel, pan);
}

void XenochordProcessor::sourceRelease (int lo, int hi)
{
    for (int i = 0; i < numHeld; ++i)
        if (held[i].key >= lo && held[i].key < hi) { held[i] = held[--numHeld]; --i; }
    releaseKeyRange (lo, hi);
}

void XenochordProcessor::triggerChord (int idx, int keyBase, float vel, int strumSamples)
{
    if (audioProg.length <= 0) return;
    idx = ((idx % audioProg.length) + audioProg.length) % audioProg.length;
    const auto& c = audioProg.chords[idx];
    for (int k = 0; k < c.n; ++k)
    {
        const float pan = 0.5f + 0.32f * std::sin (k * 2.1f + 0.4f);
        sourceNoteOn (keyBase + k, c.cents[k], vel * (1.f - 0.04f * k * (strumSamples > 0)), pan, k * strumSamples);
    }
}

void XenochordProcessor::handleMidi (const juce::MidiMessage& m)
{
    const bool chordMode = p ("midimode")->load() < 0.5f;

    if (m.isNoteOn())
    {
        const int note = m.getNoteNumber();
        const float vel = m.getFloatVelocity();
        if (chordMode)
        {
            static const int whiteIdx[12] = { 0, -1, 1, -1, 2, 3, -1, 4, -1, 5, -1, 6 };
            const int w = whiteIdx[note % 12];
            if (w < 0 || audioProg.length <= 0) return;
            int idx = (note / 12 - 5) * 7 + w;
            idx = ((idx % audioProg.length) + audioProg.length) % audioProg.length;
            sourceRelease (kTrigBase + note * 16, kTrigBase + note * 16 + 16);
            triggerChord (idx, kTrigBase + note * 16, vel, 0);
            currentChord = idx;

            if (p ("stepseq")->load() > 0.5f)   // step entry (stopped) or real-time record (playing)
            {
                SeqInput in; in.chord = idx;
                if (seqRunning && seqRecord.load())
                {
                    const int len = audioBank.p[seqCurPat].length;
                    in.step = (seqLastStep + (seqStepFrac > 0.5 ? 1 : 0)) % juce::jmax (1, len);
                    in.pattern = seqCurPat;
                }
                int s1, n1, s2, n2;
                seqFifo.prepareToWrite (1, s1, n1, s2, n2);
                if (n1 + n2 > 0) { seqFifoBuf[n1 > 0 ? s1 : s2] = in; seqFifo.finishedWrite (1); }
            }
        }
        else
        {
            sourceRelease (note, note + 1);
            sourceNoteOn (note, (float) currentTuning().centsOf (note - rootNote()), vel,
                          0.5f + 0.15f * std::sin (note * 0.7f), 0);
        }
    }
    else if (m.isNoteOff())
    {
        const int note = m.getNoteNumber();
        sourceRelease (note, note + 1);
        sourceRelease (kTrigBase + note * 16, kTrigBase + note * 16 + 16);
    }
    else if (m.isAllNotesOff() || m.isAllSoundOff())
    {
        numHeld = 0;
        releaseKeyRange (0, kKeyMax);
    }
}

// ---- chord sequencer ----
void XenochordProcessor::sequencerTick (double ppq)
{
    const int L = audioProg.length;
    if (L <= 0) return;

    static const double beatOpts[] = { 1, 2, 4, 8 };
    static const double rateOpts[] = { 1.0, 0.5, 0.25, 1.0 / 3.0 };
    const double bpc = beatOpts[juce::jlimit (0, 3, (int) p ("beats")->load())];
    const double stepLen = rateOpts[juce::jlimit (0, 3, (int) p ("rate")->load())];
    const int pattern = arpActive ? 0 : (int) p ("pattern")->load();   // the arp takes over rhythm

    const long long chordAbs = (long long) std::floor (ppq / bpc + 1e-9);
    const long long stepAbs  = (long long) std::floor (ppq / stepLen + 1e-9);
    const bool newChord = chordAbs != lastChordAbs;
    const bool newStep  = stepAbs != lastStepAbs;
    lastChordAbs = chordAbs;
    lastStepAbs = stepAbs;

    if (newChord)
    {
        seqChord = (int) (((chordAbs % L) + L) % L);
        currentChord = seqChord;
    }

    switch (pattern)
    {
        case 0: // block
            if (newChord) { sourceRelease (kSeqBase, kSeqBase + 100); triggerChord (seqChord, kSeqBase, 0.78f, 0); }
            break;
        case 1: // strum
            if (newChord) { sourceRelease (kSeqBase, kSeqBase + 100); triggerChord (seqChord, kSeqBase, 0.78f, (int) (sr * 0.045)); }
            break;
        default: // pulse
            if (newStep)
            {
                sourceRelease (kSeqBase, kSeqBase + 100);
                triggerChord (seqChord, kSeqBase, (stepAbs % 2 == 0) ? 0.85f : 0.6f, 0);
                pulseOn = true;
                pulseOffPpq = (stepAbs + 0.55) * stepLen;
            }
            else if (pulseOn && ppq >= pulseOffPpq)
            {
                sourceRelease (kSeqBase, kSeqBase + 100);
                pulseOn = false;
            }
            break;
    }
}

// ---- arpeggiator ----
void XenochordProcessor::arpTick (double ppq)
{
    static const double rates[] = { 1.0, 0.5, 0.25, 0.125, 1.0 / 3.0, 1.0 / 6.0 };
    const double len = rates[juce::jlimit (0, 5, (int) p ("arprate")->load())];

    if (arpSounding && ppq >= arpOffPpq)
    {
        releaseKeyRange (kArpBase, kArpBase + 100);
        arpSounding = false;
    }

    const long long step = (long long) std::floor (ppq / len + 1e-9);
    if (step == arpLastStep) return;
    arpLastStep = step;

    if (numHeld == 0)
    {
        arpRhythmCounter = arpNoteCounter = 0;
        arpStepDisplay = -1;
        return;
    }

    // Euclidean rhythm: spread `hits` onsets as evenly as possible over `steps`
    const int S = juce::jlimit (2, 16, (int) p ("arpsteps")->load());
    const int H = juce::jlimit (1, S, (int) p ("arphits")->load());
    // rhythm position comes from the grid itself, so a Euclidean pattern always starts on the bar
    const int pos = (int) (((step % S) + S) % S);
    ++arpRhythmCounter;
    arpStepDisplay = pos;
    if ((pos * H) % S >= H) return;
    if (rng.nextFloat() > p ("arpchance")->load()) return;

    // held notes, sorted low to high
    float base[64]; int n = numHeld; float velSum = 0;
    for (int i = 0; i < n; ++i) { base[i] = held[i].cents; velSum += held[i].vel; }
    std::sort (base, base + n);
    const float vel = velSum / n;

    const Tuning& t = currentTuning();
    const double P = t.periodCents;
    const int octs = juce::jlimit (1, 4, (int) p ("arpoct")->load());
    const int mode = (int) p ("arpmode")->load();

    float list[64]; int m = 0;
    if (mode == 9) { for (int i = 0; i < n; ++i) list[m++] = base[i]; }       // Spiral: octaves handled below
    else
    {
        for (int o = 0; o < octs; ++o) for (int i = 0; i < n && m < 64; ++i) list[m++] = base[i] + (float) (o * P);
        std::sort (list, list + m);
        int u = 0;   // drop duplicates (e.g. the bass note's octave copy)
        for (int i = 0; i < m; ++i) if (u == 0 || list[i] - list[u - 1] > 1.f) list[u++] = list[i];
        m = u;
    }

    const long long k = arpNoteCounter++;
    int chosen[3] = { 0, 0, 0 }; int numChosen = 1;
    float transpose = 0;

    switch (mode)
    {
        case 0: chosen[0] = (int) (k % m); break;                                     // Up
        case 1: chosen[0] = m - 1 - (int) (k % m); break;                             // Down
        case 2: { const int cyc = juce::jmax (1, 2 * m - 2); const int ph = (int) (k % cyc);
                  chosen[0] = ph < m ? ph : cyc - ph; break; }                        // Up-Down
        case 3: { const int i = (int) (k % m); chosen[0] = (i % 2 == 0) ? i / 2 : m - 1 - i / 2; break; } // Converge: outside in
        case 4: { const int j = m - 1 - (int) (k % m); chosen[0] = (j % 2 == 0) ? j / 2 : m - 1 - j / 2; break; } // Diverge: inside out
        case 5: chosen[0] = (m < 2 || k % 2 == 0) ? 0 : 1 + (int) ((k / 2) % (m - 1)); break;           // Thumb: bass pedal
        case 6: chosen[0] = (m < 2) ? 0 : (k % 2 == 1 ? m - 1 : (int) ((k / 2) % (m - 1))); break;      // Pinky: top pedal
        case 7:                                                                        // Random Walk
            if (k == 0) arpWalkPos = 0;
            else
            {
                const int jump = rng.nextFloat() < 0.2f ? 2 : 1;
                arpWalkPos += rng.nextBool() ? jump : -jump;
                if (arpWalkPos < 0) arpWalkPos = -arpWalkPos;
                if (arpWalkPos >= m) arpWalkPos = juce::jmax (0, 2 * (m - 1) - arpWalkPos);
            }
            chosen[0] = juce::jlimit (0, m - 1, arpWalkPos);
            break;
        case 8:                                                                        // Fragments: random 2-3 note shards
            numChosen = juce::jmin (m, 2 + rng.nextInt (2));
            for (int c = 0; c < numChosen; ++c)
            {
                int idx, guard = 0;
                do { idx = rng.nextInt (m); } while (++guard < 20 && ((c > 0 && idx == chosen[0]) || (c > 1 && idx == chosen[1])));
                chosen[c] = idx;
            }
            break;
        case 9:                                                                        // Spiral: up, then climb an octave each pass
            chosen[0] = (int) (k % m);
            transpose = (float) (((k / m) % octs) * P);
            break;
        case 10:                                                                       // Step Drift: each pass rises one tuning step
            chosen[0] = (int) (k % m);
            transpose = (float) t.centsOf ((int) ((k / m) % 8));
            break;
        default:                                                                       // Golden: quasi-periodic golden-ratio order
        {
            const double g = std::fmod ((double) k * 0.6180339887498949, 1.0);
            chosen[0] = juce::jlimit (0, m - 1, (int) (g * m));
            break;
        }
    }

    const float accent = (k % m == 0) ? 1.f : 0.82f;
    const double swingOff = (step % 2 == 1) ? p ("arpswing")->load() * len * 0.5 : 0.0;
    const int delay = (int) (swingOff / ppqPerSample);
    const bool ratchet = rng.nextFloat() < p ("arpratchet")->load();
    const int halfStep = (int) (len * 0.5 / ppqPerSample);

    releaseKeyRange (kArpBase, kArpBase + 100);
    for (int c = 0; c < numChosen; ++c)
    {
        const int idx = chosen[c];
        const int key = kArpBase + c;
        const float cents = list[idx] + transpose;
        const float pan = 0.5f + 0.3f * std::sin (idx * 1.7f);
        const float v = juce::jlimit (0.05f, 1.f, vel * accent);
        if (delay > 0 && numPending < 64) pending[numPending++] = { key, cents, v, pan, delay, false };
        else triggerNote (key, cents, v, pan);
        if (ratchet && numPending < 64) pending[numPending++] = { key, cents, v * 0.8f, pan, delay + halfStep, true };
    }

    const double gate = juce::jmax (0.02, (double) p ("arpgate")->load());
    arpOffPpq = step * len + swingOff + (ratchet ? len * (0.5 + 0.5 * gate) : len * gate);
    arpSounding = true;
}

// ---- step sequencer ----
void XenochordProcessor::seqBankChanged()
{
    {
        const juce::SpinLock::ScopedLockType sl (bankLock);
        sharedBank = seqBank;
    }
    ++bankVersion;
}

void XenochordProcessor::fillPatternFromProgression (int pattern, int stepsPerChord, int style, int var)
{
    auto& P = seqBank.p[juce::jlimit (0, kSeqPatterns - 1, pattern)];
    const int L = juce::jmax (1, engine.getLength());
    const int spc = juce::jlimit (1, 16, stepsPerChord);
    P = SeqPattern();
    P.length = juce::jlimit (1, kSeqSteps, L * spc);
    P.style = style; P.var = var;
    for (int i = 0; i < P.length; ++i)
        P.steps[i].chord = (int8_t) ((i % spc == 0) ? (i / spc) % L : kStepTie);
}

bool XenochordProcessor::popSeqInput (SeqInput& out)
{
    int s1, n1, s2, n2;
    seqFifo.prepareToRead (1, s1, n1, s2, n2);
    if (n1 + n2 == 0) return false;
    out = seqFifoBuf[n1 > 0 ? s1 : s2];
    seqFifo.finishedRead (1);
    return true;
}

int XenochordProcessor::nextSeqPattern (int current, bool chain, int selected) const
{
    if (! chain) return selected;
    for (int k = 1; k <= kSeqPatterns; ++k)
    {
        const int q = (current + k) % kSeqPatterns;
        if (! audioBank.p[q].isEmpty()) return q;
    }
    return current;
}

void XenochordProcessor::stepSeqStop()
{
    releaseKeyRange (kStepBase, kStepBase + kStepKeys);
    sourceRelease (kStepBase, kStepBase + kStepKeys);
    for (auto& n : seqNotes) n.active = false;
    seqRunning = false;
    seqLastStep = seqLastTick = -1;
    seqStepDisplay = -1;
}

void XenochordProcessor::stepSeqTick (double ppq)
{
    // end notes whose time is up
    for (auto& n : seqNotes)
        if (n.active && ppq >= n.offPpq) { releaseKeyRange (n.key, n.key + 1); n.active = false; }

    const bool chain = p ("seqchain")->load() > 0.5f;
    const int selected = juce::jlimit (0, kSeqPatterns - 1, (int) p ("seqpattern")->load() - 1);
    auto patBeats = [this] (int pi) { const auto& P = audioBank.p[pi]; return P.length * stepLengthBeats()[P.stepLen]; };

    if (! seqRunning)
    {
        seqCurPat = selected;
        const double L = patBeats (seqCurPat);
        seqPatStart = std::floor (ppq / L + 1e-9) * L;     // align to the host's grid
        seqRunning = true;
        seqLastStep = seqLastTick = -1;
    }
    double L = patBeats (seqCurPat);
    if (ppq < seqPatStart - 1e-9 || ppq > seqPatStart + 4 * L)   // host looped or relocated
    {
        seqCurPat = selected;
        L = patBeats (seqCurPat);
        seqPatStart = std::floor (ppq / L + 1e-9) * L;
        seqLastStep = seqLastTick = -1;
    }
    for (int guard = 0; ppq >= seqPatStart + L - 1e-9 && guard < 64; ++guard)
    {
        seqPatStart += L;
        seqCurPat = nextSeqPattern (seqCurPat, chain, selected);   // pattern changes land on pattern boundaries
        L = patBeats (seqCurPat);
        seqLastStep = seqLastTick = -1;
    }

    const SeqPattern& P = audioBank.p[seqCurPat];
    seqPatternDisplay = seqCurPat;
    const double sb = stepLengthBeats()[P.stepLen];
    const double rel = ppq - seqPatStart;
    const int s = juce::jlimit (0, P.length - 1, (int) std::floor (rel / sb + 1e-9));
    seqStepFrac = (rel - s * sb) / sb;

    int style, var;
    effectivePhrase (P, s, style, var);
    const Phrase& ph = getPhrase (style, var);
    const int T = juce::jmax (1, ph.ticks);
    const double tickLen = sb / T;
    const int tick = juce::jlimit (0, T - 1, (int) std::floor ((rel - s * sb) / tickLen + 1e-9));
    if (s == seqLastStep && tick == seqLastTick) return;

    const bool newStep = s != seqLastStep;
    const int firstTick = newStep ? 0 : seqLastTick + 1;
    seqLastStep = s; seqLastTick = tick;
    seqStepDisplay = s;

    int src = s;
    const int chord = effectiveChord (P, s, &src);
    const bool isTie = P.steps[s].chord == kStepTie;
    const int nChords = juce::jmax (1, audioProg.length);

    if (newStep)
    {
        if (chord >= 0) currentChord = chord % nChords;

        if (arpActive)                                     // the arp plays the step's chord instead of the phrase
        {
            if (! isTie)
            {
                sourceRelease (kStepBase, kStepBase + kStepKeys);
                if (chord >= 0) triggerChord (chord % nChords, kStepBase, 0.8f, 0);
            }
            return;
        }
    }
    if (arpActive || chord < 0 || audioProg.length <= 0) return;

    // ties after this step: sustained notes are held through all of them
    int tiesAhead = 0;
    if (! isTie)
        for (int i = s + 1; i < P.length && P.steps[i].chord == kStepTie; ++i) ++tiesAhead;

    const double stepStart = seqPatStart + s * sb;
    for (int t = firstTick; t <= tick; ++t)
        for (const auto& ev : ph.ev)
        {
            if (ev.tick != t) continue;
            const bool sustain = ev.tick == 0 && ev.len >= T && ev.gate >= 0.9f;
            if (isTie && sustain) continue;                // already held from the tied step
            double on = stepStart + t * tickLen;
            if (T % 2 == 0 && t % 2 == 1) on += P.swing * tickLen * 0.5;   // swing the off-ticks
            playPhraseEvent (ev, chord % nChords, P.steps[src].oct, on, tickLen, sustain ? tiesAhead * T : 0, ppq);
        }
}

void XenochordProcessor::playPhraseEvent (const PhraseEv& ev, int chord, int octShift, double onPpq,
                                          double tickLen, int extraTicks, double nowPpq)
{
    const auto& c = audioProg.chords[chord];
    if (c.n <= 0) return;
    float tones[kMaxTones + 1];
    const int n = c.n;
    for (int i = 0; i < n; ++i) tones[i] = c.cents[i];
    std::sort (tones, tones + n);

    const Tuning& t = currentTuning();
    const double P = t.periodCents;
    float sel[kMaxTones + 1]; int m = 0;
    auto wrapUp = [&] (int k) { return (float) (tones[k % n] + (k / n) * P); };
    auto wrapDn = [&] (int k) { return (float) (tones[n - 1 - (k % n)] - (k / n) * P); };

    if      (ev.sel == selAll)   { for (int i = 0; i < n; ++i) sel[m++] = tones[i]; }
    else if (ev.sel == selBass)  { sel[m++] = tones[0]; }
    else if (ev.sel == selTop)   { sel[m++] = tones[n - 1]; }
    else if (ev.sel == selUpper) { for (int i = (n > 1 ? 1 : 0); i < n; ++i) sel[m++] = tones[i]; }
    else if (ev.sel >= 100)      { sel[m++] = wrapDn (ev.sel - 100); }
    else if (ev.sel >= 60)       // even run of tuning steps from bass to top
    {
        const int k = ev.sel - 60;
        const int a = t.stepOf (tones[0]), b = t.stepOf (tones[n - 1]);
        sel[m++] = (float) t.centsOf (a + (int) std::lround ((b - a) * k / 7.0));
    }
    else sel[m++] = wrapUp (ev.sel);

    const double shiftCents = (ev.oct + octShift) * P;
    const double onDelay = juce::jmax (0.0, (onPpq - nowPpq) / ppqPerSample);
    // gate shortens only the end of the note, so a tied note runs right up to the end of its last tie
    const double durPpq = juce::jmax (tickLen * 0.05, (ev.len + extraTicks - ev.len * (1.0 - ev.gate)) * tickLen);

    for (int k = 0; k < m; ++k)
    {
        double cents = sel[k] + shiftCents;
        if (ev.shift != 0) cents = t.centsOf (t.stepOf (cents) + ev.shift);
        const int order = ev.strumMs >= 0 ? k : (m - 1 - k);
        const double strumSamples = order * std::abs (ev.strumMs) * 0.001 * sr;
        const int delay = (int) (onDelay + strumSamples);

        const int slot = seqKeySlot++ % kStepKeys;
        const int key = kStepBase + slot;
        releaseKeyRange (key, key + 1);
        const float vel = juce::jlimit (0.05f, 1.f, ev.vel * 0.85f);
        const float pan = 0.5f + 0.3f * std::sin ((float) (k * 1.9 + chord));
        if (delay > 0 && numPending < 64) pending[numPending++] = { key, (float) cents, vel, pan, delay, false };
        else triggerNote (key, (float) cents, vel, pan);
        seqNotes[slot] = { key, onPpq + strumSamples * ppqPerSample + durPpq, extraTicks > 0, true };
    }
}

// ---- MIDI out ----
void XenochordProcessor::midiOutNoteOn (int key, float cents, float vel)
{
    const int mode = (int) p ("midiout")->load();
    const int rn = rootNote();
    int note = 0, ch = 1, bend = -1;

    if (mode == 1)
        note = (int) std::lround (rn + cents / 100.0);
    else if (mode == 2)
    {
        const double pitch = rn + cents / 100.0;
        note = (int) std::lround (pitch);
        const double range = juce::jmax (1.0, (double) p ("bendrange")->load());
        bend = juce::jlimit (0, 16383, 8192 + (int) std::lround ((pitch - note) / range * 8192.0));
        // pick a member channel (2-16) with no sounding note, round robin
        ch = 2 + (nextMpeChannel++ % 15);
        for (int tries = 0; tries < 15; ++tries)
        {
            const int c = 2 + ((nextMpeChannel + tries) % 15);
            bool busy = false;
            for (auto& o : outNotes) if (o.active && o.ch == c) { busy = true; break; }
            if (! busy) { ch = c; nextMpeChannel = nextMpeChannel + tries + 1; break; }
        }
    }
    else // MTS-ESP: note number = root + tuning step; the MTS-ESP table gives it the right pitch
    {
        const Tuning& t = currentTuning();
        note = rn + t.stepOf (cents);
        while (note > 127) note -= t.size();
        while (note < 0)   note += t.size();
    }
    if (note < 0 || note > 127) return;

    OutNote* slot = nullptr;
    for (auto& o : outNotes)
    {
        if (o.active && o.ch == ch && o.note == note)  // same pitch already sounding: retrigger it
        {
            outMidi.addEvent (juce::MidiMessage::noteOff (ch, note), curSample);
            o.active = false;
        }
        if (! o.active && slot == nullptr) slot = &o;
    }
    if (slot == nullptr) return;

    if (bend >= 0) outMidi.addEvent (juce::MidiMessage::pitchWheel (ch, bend), curSample);
    outMidi.addEvent (juce::MidiMessage::noteOn (ch, note, (juce::uint8) juce::jlimit (1, 127, (int) std::lround (vel * 127))), curSample);
    *slot = { key, ch, note, true };
}

void XenochordProcessor::midiOutNoteOff (int lo, int hi)
{
    for (auto& o : outNotes)
        if (o.active && o.key >= lo && o.key < hi)
        {
            outMidi.addEvent (juce::MidiMessage::noteOff (o.ch, o.note), curSample);
            o.active = false;
        }
}

void XenochordProcessor::midiOutAllOff() { midiOutNoteOff (std::numeric_limits<int>::min(), kKeyMax); }

void XenochordProcessor::sendMpeConfig (int bendRange)
{
    auto cc = [this] (int ch, int num, int val) { outMidi.addEvent (juce::MidiMessage::controllerEvent (ch, num, val), curSample); };
    // MPE Configuration Message: lower zone, 15 member channels
    cc (1, 101, 0); cc (1, 100, 6); cc (1, 6, 15); cc (1, 101, 127); cc (1, 100, 127);
    // pitch-bend range on every member channel
    for (int ch = 2; ch <= 16; ++ch)
    {
        cc (ch, 101, 0); cc (ch, 100, 0); cc (ch, 6, bendRange); cc (ch, 38, 0);
        cc (ch, 101, 127); cc (ch, 100, 127);
    }
}

SynthParams XenochordProcessor::snapshotParams()
{
    SynthParams sp;
    for (int o = 0; o < 3; ++o)
    {
        sp.wave[o]       = (int) oscWave[o]->load();
        sp.pitchSemis[o] = oscOct[o]->load() * 12.f + oscSemi[o]->load() + oscFine[o]->load() * 0.01f;
        sp.level[o]      = oscLevel[o]->load();
    }
    sp.filterType = (int) p ("ftype")->load();
    sp.cutoff   = p ("cutoff")->load();
    sp.reso     = p ("reso")->load();
    sp.drive    = p ("drive")->load();
    sp.envAmt   = p ("fenv")->load();
    sp.keytrack = p ("keytrk")->load();
    sp.fEnv = { p ("fea")->load(), p ("fed")->load(), p ("fes")->load(), p ("fer")->load() };
    sp.aEnv = { p ("aea")->load(), p ("aed")->load(), p ("aes")->load(), p ("aer")->load() };
    sp.lfoPitchCents = p ("lfopitch")->load();
    sp.lfoCutoffOct  = p ("lfocut")->load();
    return sp;
}

void XenochordProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    buffer.clear();
    outMidi.clear();
    curSample = 0;

    if ((int) lfoBuf.size() < numSamples)  // host exceeded the announced block size
    {
        lfoBuf.resize ((size_t) numSamples); tmpL.resize ((size_t) numSamples); tmpR.resize ((size_t) numSamples);
    }

    {   // pick up latest progression
        const juce::SpinLock::ScopedTryLockType tl (progLock);
        if (tl.isLocked()) audioProg = sharedProg;
    }

    if (bankVersion.load() != audioBankVersion)
    {
        const int v = bankVersion.load();
        const juce::SpinLock::ScopedTryLockType tl (bankLock);
        if (tl.isLocked()) { audioBank = sharedBank; audioBankVersion = v; }
    }

    const SynthParams sp = snapshotParams();

    // ---- MIDI out mode changes ----
    const int midiOutMode = (int) p ("midiout")->load();
    if (midiOutMode != lastMidiOutMode)
    {
        midiOutAllOff();
        lastMidiOutMode = midiOutMode;
        needMpeConfig = true;
    }
    if (midiOutMode == 2)
    {
        const int br = (int) p ("bendrange")->load();
        if (needMpeConfig || br != lastBendRange) { sendMpeConfig (br); lastBendRange = br; needMpeConfig = false; }
    }

    // ---- transport ----
    double bpm = p ("bpm")->load();
    bool hostPlaying = false;
    double hostPpq = 0;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) bpm = *b;
            hostPlaying = pos->getIsPlaying();
            if (auto q = pos->getPpqPosition()) hostPpq = *q; else hostPlaying = false;
        }

    const bool playOn = p ("play")->load() > 0.5f;
    ppqPerSample = bpm / 60.0 / sr;
    double ppqStart = 0;
    if (playOn)
    {
        if (! wasPlaying) { internalPpq = 0; lastChordAbs = lastStepAbs = -1; seqRunning = false; }
        ppqStart = hostPlaying ? hostPpq : internalPpq;
    }
    else if (wasPlaying)
    {
        sourceRelease (kSeqBase, kSeqBase + 100);
        stepSeqStop();
        currentChord = -1;
    }
    wasPlaying = playOn;

    const bool stepSeqOn = p ("stepseq")->load() > 0.5f;
    if (stepSeqOn != lastStepSeqOn)      // switching between progression playback and the step sequencer
    {
        sourceRelease (kSeqBase, kSeqBase + 100);
        stepSeqStop();
        lastChordAbs = lastStepAbs = -1;
        lastStepSeqOn = stepSeqOn;
    }
    // Arp clock: whenever the host transport runs, lock to the host's song position so steps land
    // on the project's beat grid (even with Xenochord's own Play off). With the host stopped it
    // free-runs at the host tempo (or the Tempo knob when the host reports none).
    const double arpPpqStart = hostPlaying ? hostPpq : (playOn ? internalPpq : freePpq);
    hostSynced = hostPlaying;

    // ---- arp on/off ----
    const bool arpOnNow = p ("arpon")->load() > 0.5f;
    if (arpOnNow != arpActive)
    {
        // hand the currently sounding sources over cleanly
        releaseKeyRange (0, kKeyMax);
        numHeld = 0;
        arpActive = arpOnNow;
        arpLastStep = -1; arpRhythmCounter = arpNoteCounter = 0; arpSounding = false;
        arpStepDisplay = -1;
        lastChordAbs = -1;      // sequencer re-sends its chord
        seqLastStep = seqLastTick = -1;
        lastAudition = -1;      // re-send a held audition
    }

    // ---- audition requests from the UI ----
    const int aud = auditionRequest.load();
    if (aud != lastAudition)
    {
        sourceRelease (kAuditionBase, kAuditionBase + 100);
        if (aud >= 0) { triggerChord (aud, kAuditionBase, 0.8f, 0); currentChord = aud; }
        else if (! playOn) currentChord = -1;
        lastAudition = aud;
    }

    // ---- LFO ----
    const int lfoShape = (int) p ("lfoshape")->load();
    const double lfoInc = p ("lforate")->load() / sr;
    for (int i = 0; i < numSamples; ++i)
    {
        float v;
        if (lfoShape == 0)      v = (float) std::sin (lfoPhase * juce::MathConstants<double>::twoPi);
        else if (lfoShape == 1) v = (float) (1.0 - 4.0 * std::abs (lfoPhase - 0.5));
        else                    v = lfoHold;
        lfoPhase += lfoInc;
        if (lfoPhase >= 1.0) { lfoPhase -= 1.0; lfoHold = rng.nextFloat() * 2.f - 1.f; }
        lfoBuf[(size_t) i] = v;
    }

    // ---- render in small chunks so events land close to their time ----
    std::fill (tmpL.begin(), tmpL.begin() + numSamples, 0.f);
    std::fill (tmpR.begin(), tmpR.begin() + numSamples, 0.f);

    auto midiIt = midi.cbegin();
    constexpr int chunk = 32;
    for (int pos = 0; pos < numSamples; pos += chunk)
    {
        const int len = juce::jmin (chunk, numSamples - pos);
        curSample = pos;

        while (midiIt != midi.cend() && (*midiIt).samplePosition < pos + len)
        {
            handleMidi ((*midiIt).getMessage());
            ++midiIt;
        }

        if (playOn)
        {
            if (stepSeqOn) stepSeqTick (ppqStart + pos * ppqPerSample);
            else           sequencerTick (ppqStart + pos * ppqPerSample);
        }
        if (arpActive) arpTick (arpPpqStart + pos * ppqPerSample);

        for (int i = 0; i < numPending; ++i)
        {
            if (pending[i].delay <= 0)
            {
                auto pn = pending[i];
                pending[i] = pending[--numPending]; --i;
                if (pn.retrigger) releaseKeyRange (pn.key, pn.key + 1);
                triggerNote (pn.key, pn.cents, pn.vel, pn.pan);
            }
            else pending[i].delay -= len;
        }

        for (auto& v : voices)
            if (v.active) v.render (tmpL.data() + pos, tmpR.data() + pos, len, sp, lfoBuf.data() + pos);
    }

    if (playOn && ! hostPlaying) internalPpq += numSamples * ppqPerSample;
    freePpq += numSamples * ppqPerSample;

    // generated notes replace the incoming MIDI on the output
    midi.swapWith (outMidi);

    // ---- FX ----
    float* L = buffer.getWritePointer (0);
    float* R = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;
    std::copy (tmpL.begin(), tmpL.begin() + numSamples, L);
    if (R) std::copy (tmpR.begin(), tmpR.begin() + numSamples, R);

    if (R)
    {
        const float ch = p ("chorus")->load();
        if (ch > 0.001f)
        {
            chorus.setMix (ch * 0.6f);
            juce::dsp::AudioBlock<float> block (buffer);
            chorus.process (juce::dsp::ProcessContextReplacing<float> (block));
        }
        const float rv = p ("reverb")->load();
        juce::Reverb::Parameters rp;
        rp.roomSize = 0.82f; rp.damping = 0.45f; rp.width = 1.f;
        rp.wetLevel = rv * 0.45f; rp.dryLevel = 1.f - rv * 0.35f;
        reverb.setParameters (rp);
        if (rv > 0.001f) reverb.processStereo (L, R, numSamples);
    }

    masterGain.setTargetValue (juce::Decibels::decibelsToGain (p ("master")->load()));
    for (int i = 0; i < numSamples; ++i)
    {
        const float g = masterGain.getNextValue();
        L[i] = std::tanh (L[i] * g);
        if (R) R[i] = std::tanh (R[i] * g);
    }
}

// ---------------- state ----------------
void XenochordProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("progression", engine.serialise(), nullptr);
    state.setProperty ("seqbank", serialiseBank (seqBank), nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void XenochordProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml (*xml);
            auto prog = tree.getProperty ("progression").toString();
            apvts.replaceState (tree);
            if (engine.deserialise (prog))
            {
                cancelPendingUpdate();
                needRegen = needRevoice = false;
                revoice();
            }
            if (deserialiseBank (tree.getProperty ("seqbank").toString(), seqBank))
                seqBankChanged();
            needMts = false;
            updateMts();
        }
}

juce::AudioProcessorEditor* XenochordProcessor::createEditor() { return new XenochordEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new XenochordProcessor(); }
