#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "Harmony.h"
#include "SynthVoice.h"
#include "StepSeq.h"

class XenochordProcessor : public juce::AudioProcessor,
                           private juce::AsyncUpdater,
                           private juce::AudioProcessorValueTreeState::Listener
{
public:
    XenochordProcessor();
    ~XenochordProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Xenochord"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // ---- harmony API (message thread) ----
    void regenerate();
    void rerollChord (int index);
    const Progression& getUIProgression() const { return uiProgression; }
    void setAudition (int index) { auditionRequest.store (index); }

    // ---- step sequencer (message thread) ----
    SeqBank& getSeqBank() { return seqBank; }
    void seqBankChanged();                               // publish edits to the audio thread
    void fillPatternFromProgression (int pattern, int stepsPerChord, int style, int var);
    struct SeqInput { int chord = 0, step = -1, pattern = -1; };   // step >= 0: recorded while playing
    bool popSeqInput (SeqInput& out);
    std::atomic<int> seqStepDisplay { -1 }, seqPatternDisplay { 0 };
    std::atomic<bool> seqRecord { false };

    // ---- MTS-ESP status for the UI ----
    enum class MtsStatus { off, active, noLibrary, otherMaster };
    MtsStatus getMtsStatus() const { return mtsStatus.load(); }

    std::atomic<int> progressionVersion { 0 };
    std::atomic<int> currentChord { -1 };
    std::atomic<int> arpStepDisplay { -1 };
    std::atomic<bool> hostSynced { false };   // host transport running: arp/sequencer locked to it   // current position in the arp rhythm, -1 = idle

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

private:
    void handleAsyncUpdate() override;
    void parameterChanged (const juce::String& id, float) override;
    void revoice();
    void updateMts();
    HarmonySettings currentSettings() const;

    // ---- audio thread helpers ----
    struct AudioChord { int n = 0; float cents[kMaxTones + 1] {}; };
    struct AudioProg  { int length = 0; AudioChord chords[kMaxChords]; };

    // "sources" (sequencer, chord trigger, audition, keys) go through these;
    // with the arp on they feed the arp's held-note pool instead of sounding directly
    void sourceNoteOn (int key, float cents, float vel, float pan, int delaySamples);
    void sourceRelease (int lo, int hi);
    void triggerChord (int chordIdx, int keyBase, float vel, int strumSamples);

    // actually sound a note: internal synth and/or MIDI out
    void triggerNote (int key, float cents, float vel, float pan);
    void releaseKeyRange (int lo, int hi);

    void handleMidi (const juce::MidiMessage& m);
    void sequencerTick (double ppq);
    void arpTick (double ppq);
    void stepSeqTick (double ppq);
    void stepSeqStop();
    int  nextSeqPattern (int current, bool chain, int selected) const;
    void playPhraseEvent (const PhraseEv& ev, int chord, int octShift, double onPpq, double tickLen,
                          int extraTicks, double nowPpq);
    float rootHz() const;
    int rootNote() const;
    const Tuning& currentTuning() const;
    SynthParams snapshotParams();

    // MIDI out
    void midiOutNoteOn (int key, float cents, float vel);
    void midiOutNoteOff (int lo, int hi);
    void midiOutAllOff();
    void sendMpeConfig (int bendRange);

    HarmonyEngine engine;
    juce::Random rng;
    Progression uiProgression;
    std::atomic<bool> needRegen { false }, needRevoice { false }, needMts { false };

    juce::SpinLock progLock;
    AudioProg sharedProg, audioProg;

    static constexpr int kNumVoices = 32;
    SynthVoice voices[kNumVoices];
    uint64_t voiceStamp = 0;

    struct Pending { int key; float cents, vel, pan; int delay; bool retrigger; };
    Pending pending[64];
    int numPending = 0;

    // sequencer state
    bool wasPlaying = false;
    double internalPpq = 0;
    long long lastChordAbs = -1, lastStepAbs = -1;
    int seqChord = 0;
    bool pulseOn = false;
    double pulseOffPpq = 0;
    int lastAudition = -1;
    std::atomic<int> auditionRequest { -1 };

    // arp state
    struct Held { int key; float cents, vel; };
    Held held[64];
    int numHeld = 0;
    bool arpActive = false;
    double freePpq = 0, ppqPerSample = 0;
    long long arpLastStep = -1;
    long long arpRhythmCounter = 0, arpNoteCounter = 0;
    int arpWalkPos = 0;
    bool arpSounding = false;
    double arpOffPpq = 0;

    // step sequencer state
    SeqBank seqBank;                 // message thread
    juce::SpinLock bankLock;
    SeqBank sharedBank, audioBank;
    std::atomic<int> bankVersion { 0 };
    int audioBankVersion = -1;
    juce::AbstractFifo seqFifo { 64 };
    SeqInput seqFifoBuf[64];
    bool seqRunning = false, lastStepSeqOn = false;
    int seqCurPat = 0, seqLastStep = -1, seqLastTick = -1, seqKeySlot = 0;
    double seqPatStart = 0, seqStepFrac = 0;
    struct SeqNote { int key = 0; double offPpq = 0; bool sustain = false, active = false; };
    SeqNote seqNotes[64];

    // midi out state
    juce::MidiBuffer outMidi;
    int curSample = 0;
    struct OutNote { int key = -1, ch = 0, note = 0; bool active = false; };
    OutNote outNotes[64];
    int nextMpeChannel = 0, lastMidiOutMode = 0, lastBendRange = -1;
    bool needMpeConfig = true;

    std::atomic<MtsStatus> mtsStatus { MtsStatus::off };
    bool mtsRegistered = false;

    // lfo
    double lfoPhase = 0;
    float lfoHold = 0;
    std::vector<float> lfoBuf, tmpL, tmpR;

    juce::dsp::Chorus<float> chorus;
    juce::Reverb reverb;
    juce::SmoothedValue<float> masterGain;
    double sr = 44100;

    std::atomic<float>* oscWave[3] {}, *oscOct[3] {}, *oscSemi[3] {}, *oscFine[3] {}, *oscLevel[3] {};

    // allocation-free parameter lookup for the audio thread
    struct ParamRef { juce::String id; std::atomic<float>* value; };
    std::vector<ParamRef> paramRefs;
    std::atomic<float>* p (const char* id) const
    {
        for (auto& r : paramRefs) if (std::strcmp (r.id.toRawUTF8(), id) == 0) return r.value;
        jassertfalse; return paramRefs.front().value;
    }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (XenochordProcessor)
};
