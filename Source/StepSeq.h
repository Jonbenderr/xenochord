#pragma once
#include <juce_core/juce_core.h>
#include <vector>
#include <string>

// ============================================================================
//  J-6 style step sequencer: data model + phrase library
//
//  A pattern has up to 64 steps. Each step holds a chord (an index into the
//  current progression), a tie (continues the previous step) or nothing.
//  A step can override the phrase (STYLE + VARIATION); steps without an
//  override use the most recent override before them, or the pattern's phrase.
// ============================================================================

constexpr int kSeqSteps = 64;
constexpr int kSeqPatterns = 8;

enum : int { kStepEmpty = -1, kStepTie = -2 };

struct SeqStep
{
    int8_t chord = kStepEmpty;  // 0..7 chord slot, kStepEmpty or kStepTie
    int8_t style = -1;          // -1 = no override
    int8_t var = 0;
    int8_t oct = 0;             // octave (period) shift -2..+2
};

struct SeqPattern
{
    int   length = 16;
    int   stepLen = 2;          // index into stepLengthBeats()
    float swing = 0.f;          // 0..0.75
    int   style = 1, var = 0;   // pattern phrase
    SeqStep steps[kSeqSteps];

    bool isEmpty() const
    {
        for (int i = 0; i < length; ++i) if (steps[i].chord >= 0) return false;
        return true;
    }
};

struct SeqBank { SeqPattern p[kSeqPatterns]; };

inline const double* stepLengthBeats() { static const double v[] = { 0.25, 0.5, 1.0, 2.0, 4.0 }; return v; }
inline juce::StringArray stepLengthNames() { return { "1/16", "1/8", "1/4", "1/2", "1 bar" }; }

// ---------------------------------------------------------------------------
//  Phrases
// ---------------------------------------------------------------------------
// tone selectors
enum : int { selAll = -1, selBass = -2, selTop = -3, selUpper = -4 };
inline int UP (int k)  { return k; }          // k-th tone from the bottom (wraps up a period)
inline int DN (int k)  { return 100 + k; }    // k-th tone from the top (wraps down a period)
inline int RUN (int k) { return 60 + k; }     // k-th point of an even run of tuning steps, bass -> top

struct PhraseEv
{
    int   tick = 0, len = 1;     // in phrase ticks
    int   sel = selAll;
    float vel = 1.f;
    int   shift = 0;             // tuning steps
    int   strumMs = 0;           // >0 low->high, <0 high->low
    int   oct = 0;               // periods
    float gate = 0.92f;          // fraction of len actually sounding
};

struct Phrase
{
    std::string name;
    int ticks = 4;               // subdivisions of one step
    std::vector<PhraseEv> ev;
};

struct PhraseStyle { std::string name; std::vector<Phrase> vars; };

inline const std::vector<PhraseStyle>& getPhraseStyles()
{
    static const std::vector<PhraseStyle> styles = []
    {
        auto e = [] (int tick, int len, int sel, float vel = 1.f, int shift = 0, int strum = 0, int oct = 0, float gate = 0.92f)
        { PhraseEv x; x.tick = tick; x.len = len; x.sel = sel; x.vel = vel; x.shift = shift; x.strumMs = strum; x.oct = oct; x.gate = gate; return x; };
        auto seq = [&] (int T, std::initializer_list<int> sels, std::initializer_list<float> vels = {})
        {
            std::vector<PhraseEv> v; int i = 0;
            std::vector<float> vv (vels);
            for (int s : sels) { v.push_back (e (i, 1, s, vv.empty() ? (i == 0 ? 1.f : 0.8f) : vv[(size_t) i % vv.size()])); ++i; }
            juce::ignoreUnused (T);
            return v;
        };

        std::vector<PhraseStyle> S;

        S.push_back ({ "Sustain", {
            { "Hold",            4, { e (0, 4, selAll) } },
            { "Hold + Low Bass", 4, { e (0, 4, selUpper), e (0, 4, selBass, 1.f, 0, 0, -1) } },
            { "Half",            4, { e (0, 2, selAll) } },
            { "Stab",            4, { e (0, 1, selAll, 1.f, 0, 0, 0, 0.7f) } },
            { "Soft Pad",        4, { e (0, 4, selAll, 0.55f) } },
            { "Upper Only",      4, { e (0, 4, selUpper) } },
            { "Bass Only",       4, { e (0, 4, selBass) } },
            { "Bass + Top",      4, { e (0, 4, selBass), e (0, 4, selTop) } } } });

        S.push_back ({ "Repeat", {
            { "8ths",            2, { e (0, 1, selAll), e (1, 1, selAll, 0.75f) } },
            { "16ths",           4, seq (4, { selAll, selAll, selAll, selAll }, { 1.f, 0.6f, 0.8f, 0.6f }) },
            { "Offbeat",         2, { e (1, 1, selAll, 0.9f) } },
            { "Dotted",          4, { e (0, 3, selAll), e (3, 1, selAll, 0.7f) } },
            { "Triplets",        3, seq (3, { selAll, selAll, selAll }, { 1.f, 0.65f, 0.75f }) },
            { "Gallop",          4, { e (0, 2, selAll), e (2, 1, selAll, 0.7f), e (3, 1, selAll, 0.8f) } },
            { "Push",            4, { e (1, 1, selAll, 0.7f), e (3, 1, selAll, 0.9f) } },
            { "Pump",            4, { e (0, 1, selBass), e (2, 2, selUpper, 0.85f) } } } });

        S.push_back ({ "Arp Up", {
            { "16ths",           4, seq (4, { UP (0), UP (1), UP (2), UP (3) }) },
            { "Triplets",        3, seq (3, { UP (0), UP (1), UP (2) }) },
            { "Sextuplets",      6, seq (6, { UP (0), UP (1), UP (2), UP (3), UP (4), UP (5) }) },
            { "32nds",           8, seq (8, { UP (0), UP (1), UP (2), UP (3), UP (4), UP (5), UP (6), UP (7) }) },
            { "Skip 1-3-2-4",    4, seq (4, { UP (0), UP (2), UP (1), UP (3) }) },
            { "Wide",            4, seq (4, { UP (0), UP (2), UP (4), UP (6) }) },
            { "Low Bass Start",  4, { e (0, 1, selBass, 1.f, 0, 0, -1), e (1, 1, UP (1), 0.8f), e (2, 1, UP (2), 0.8f), e (3, 1, UP (3), 0.8f) } },
            { "Accented",        4, seq (4, { UP (0), UP (1), UP (2), UP (3) }, { 1.f, 0.45f, 0.7f, 0.45f }) } } });

        S.push_back ({ "Arp Down", {
            { "16ths",           4, seq (4, { DN (0), DN (1), DN (2), DN (3) }) },
            { "Triplets",        3, seq (3, { DN (0), DN (1), DN (2) }) },
            { "Sextuplets",      6, seq (6, { DN (0), DN (1), DN (2), DN (3), DN (4), DN (5) }) },
            { "32nds",           8, seq (8, { DN (0), DN (1), DN (2), DN (3), DN (4), DN (5), DN (6), DN (7) }) },
            { "Skip 4-2-3-1",    4, seq (4, { DN (0), DN (2), DN (1), DN (3) }) },
            { "Wide",            4, seq (4, { DN (0), DN (2), DN (4), DN (6) }) },
            { "Top Accent",      4, seq (4, { DN (0), DN (1), DN (2), DN (3) }, { 1.f, 0.5f, 0.5f, 0.5f }) },
            { "Fall To Bass",    4, { e (0, 1, DN (0)), e (1, 1, DN (1), 0.8f), e (2, 1, DN (2), 0.8f), e (3, 1, selBass, 0.9f, 0, 0, -1) } } } });

        S.push_back ({ "Broken", {
            { "Alberti",         4, seq (4, { UP (0), UP (2), UP (1), UP (2) }) },
            { "Bass-Top-Mid-Top",4, seq (4, { selBass, selTop, UP (1), selTop }) },
            { "1-3-2-4",         4, seq (4, { UP (0), UP (2), UP (1), UP (3) }) },
            { "Pinky Pedal",     4, seq (4, { selTop, UP (0), selTop, UP (1) }) },
            { "Thumb Pedal",     4, seq (4, { UP (0), UP (1), UP (0), UP (2) }) },
            { "Up-Down",         4, seq (4, { UP (0), UP (1), UP (2), UP (1) }) },
            { "Leaps",           4, { e (0, 1, UP (0)), e (1, 1, UP (1), 0.8f, 0, 0, 1), e (2, 1, UP (2), 0.8f), e (3, 1, UP (0), 0.8f, 0, 0, 1) } },
            { "Triplet Broken",  3, seq (3, { UP (0), UP (2), UP (1) }) } } });

        S.push_back ({ "Strum", {
            { "Down",            4, { e (0, 4, selAll, 1.f, 0, 25) } },
            { "Up",              4, { e (0, 4, selAll, 0.9f, 0, -25) } },
            { "Down-Up 8ths",    2, { e (0, 1, selAll, 1.f, 0, 20), e (1, 1, selAll, 0.7f, 0, -15) } },
            { "Slow Harp",       4, { e (0, 4, selAll, 0.9f, 0, 90) } },
            { "D-DU",            4, { e (0, 2, selAll, 1.f, 0, 18), e (2, 1, selAll, 0.8f, 0, 18), e (3, 1, selAll, 0.6f, 0, -14) } },
            { "Muted 16ths",     4, { e (0, 1, selAll, 1.f, 0, 10, 0, 0.4f), e (1, 1, selAll, 0.5f, 0, -8, 0, 0.4f),
                                       e (2, 1, selAll, 0.8f, 0, 10, 0, 0.4f), e (3, 1, selAll, 0.5f, 0, -8, 0, 0.4f) } },
            { "Flam",            4, { e (0, 4, selAll, 1.f, 0, 8) } },
            { "Two-Octave Harp", 4, { e (0, 2, selAll, 0.9f, 0, 40), e (2, 2, selAll, 0.7f, 0, 40, 1) } } } });

        S.push_back ({ "Rhythm", {
            { "Funk x..x",       4, { e (0, 1, selAll, 1.f, 0, 0, 0, 0.5f), e (3, 1, selAll, 0.8f, 0, 0, 0, 0.5f) } },
            { "Ghost Notes",     4, { e (0, 1, selBass), e (1, 1, selUpper, 0.35f, 0, 0, 0, 0.4f), e (2, 1, selUpper, 0.8f, 0, 0, 0, 0.5f), e (3, 1, selUpper, 0.35f, 0, 0, 0, 0.4f) } },
            { "x.xx",            4, { e (0, 1, selAll, 1.f, 0, 0, 0, 0.5f), e (2, 1, selAll, 0.8f, 0, 0, 0, 0.5f), e (3, 1, selAll, 0.7f, 0, 0, 0, 0.5f) } },
            { "Tresillo",        8, { e (0, 3, selAll, 1.f, 0, 0, 0, 0.8f), e (3, 3, selAll, 0.85f, 0, 0, 0, 0.8f), e (6, 2, selAll, 0.9f, 0, 0, 0, 0.8f) } },
            { "Skank",           4, { e (2, 1, selUpper, 0.9f, 0, 0, 0, 0.35f) } },
            { "House Stab",      4, { e (2, 1, selAll, 1.f, 0, 0, 0, 0.45f) } },
            { "Long-Short",      4, { e (0, 3, selAll), e (3, 1, selAll, 0.8f, 0, 0, 0, 0.6f) } },
            { "Clave",           8, { e (0, 1, selBass), e (3, 1, selUpper, 0.85f, 0, 0, 0, 0.6f), e (6, 1, selAll, 0.9f, 0, 0, 0, 0.6f) } } } });

        S.push_back ({ "Bass + Chord", {
            { "Boom-Chick",      2, { e (0, 1, selBass, 1.f, 0, 0, -1), e (1, 1, selUpper, 0.8f, 0, 0, 0, 0.7f) } },
            { "Waltz",           3, { e (0, 1, selBass, 1.f, 0, 0, -1), e (1, 1, selUpper, 0.7f, 0, 0, 0, 0.7f), e (2, 1, selUpper, 0.7f, 0, 0, 0, 0.7f) } },
            { "Octave Bass",     2, { e (0, 2, selUpper, 0.7f), e (0, 1, selBass, 1.f, 0, 0, -1), e (1, 1, selBass, 0.8f) } },
            { "Pedal 16ths",     4, { e (0, 4, selUpper, 0.7f), e (0, 1, selBass, 1.f, 0, 0, -1, 0.5f), e (1, 1, selBass, 0.7f, 0, 0, -1, 0.5f),
                                       e (2, 1, selBass, 0.85f, 0, 0, -1, 0.5f), e (3, 1, selBass, 0.7f, 0, 0, -1, 0.5f) } },
            { "Stride",          4, { e (0, 1, selBass, 1.f, 0, 0, -1), e (1, 1, selUpper, 0.8f, 0, 0, 0, 0.6f), e (2, 1, selBass, 0.9f), e (3, 1, selUpper, 0.8f, 0, 0, 0, 0.6f) } },
            { "Bass + Stabs",    4, { e (0, 4, selBass, 1.f, 0, 0, -1), e (1, 1, selUpper, 0.8f, 0, 0, 0, 0.5f), e (3, 1, selUpper, 0.8f, 0, 0, 0, 0.5f) } },
            { "Syncopated Bass", 4, { e (0, 4, selUpper, 0.6f), e (0, 1, selBass, 1.f, 0, 0, -1), e (3, 1, selBass, 0.8f, 0, 0, -1) } },
            { "Bass Arp",        4, { e (0, 4, selUpper, 0.6f), e (0, 1, selBass, 1.f, 0, 0, -1), e (1, 1, UP (1), 0.7f, 0, 0, -1),
                                       e (2, 1, UP (2), 0.7f, 0, 0, -1), e (3, 1, UP (1), 0.7f, 0, 0, -1) } } } });

        // Microtonal phrases: they move by steps of the *current tuning*, so in 12-EDO a
        // grace note is a semitone, in 31-EDO a ~39 cent diesis, in 53-EDO a ~23 cent comma.
        std::vector<PhraseEv> trill { e (0, 8, selUpper, 0.8f) };
        for (int k = 0; k < 8; ++k) trill.push_back (e (k, 1, selTop, 0.7f, k % 2));
        std::vector<PhraseEv> run;
        for (int k = 0; k < 8; ++k) run.push_back (e (k, 1, RUN (k), k == 0 ? 1.f : 0.75f));
        std::vector<PhraseEv> shimmer { e (0, 8, selAll, 0.8f) };
        for (int k = 1; k < 8; k += 2) shimmer.push_back (e (k, 1, selTop, 0.35f, (k / 2) % 2 ? -1 : 1));

        S.push_back ({ "Micro", {
            { "Grace From Below", 8, { e (0, 1, selAll, 0.6f, -1), e (1, 7, selAll, 1.f) } },
            { "Grace From Above", 8, { e (0, 1, selAll, 0.6f, 1),  e (1, 7, selAll, 1.f) } },
            { "Top Trill",        8, trill },
            { "Slide In",         4, { e (0, 1, selAll, 0.6f, -2), e (1, 1, selAll, 0.75f, -1), e (2, 2, selAll, 1.f) } },
            { "Step Run",         8, run },
            { "Shimmer",          8, shimmer },
            { "Beating Cluster",  4, { e (0, 4, selAll, 0.8f), e (0, 4, selUpper, 0.45f, 1) } },
            { "Comma Pump",       4, { e (0, 2, selAll), e (2, 2, selAll, 0.9f, 1) } } } });

        return S;
    }();
    return styles;
}

inline juce::StringArray getPhraseStyleNames()
{
    juce::StringArray s;
    for (auto& st : getPhraseStyles()) s.add (st.name);
    return s;
}

inline const Phrase& getPhrase (int style, int var)
{
    const auto& S = getPhraseStyles();
    const auto& st = S[(size_t) juce::jlimit (0, (int) S.size() - 1, style)];
    return st.vars[(size_t) juce::jlimit (0, (int) st.vars.size() - 1, var)];
}

// ---------------------------------------------------------------------------
//  Serialisation (compact text)
// ---------------------------------------------------------------------------
inline juce::String serialiseBank (const SeqBank& b)
{
    juce::StringArray a;
    a.add ("v1");
    for (auto& p : b.p)
    {
        a.add (juce::String (p.length)); a.add (juce::String (p.stepLen)); a.add (juce::String (p.swing, 3));
        a.add (juce::String (p.style));  a.add (juce::String (p.var));
        for (auto& s : p.steps)
            a.add (juce::String (s.chord) + "," + juce::String (s.style) + "," + juce::String (s.var) + "," + juce::String (s.oct));
    }
    return a.joinIntoString (" ");
}

inline bool deserialiseBank (const juce::String& str, SeqBank& out)
{
    auto a = juce::StringArray::fromTokens (str, " ", "");
    const int per = 5 + kSeqSteps;
    if (a.size() < 1 + kSeqPatterns * per || a[0] != "v1") return false;
    SeqBank b;
    int i = 1;
    for (auto& p : b.p)
    {
        p.length  = juce::jlimit (1, kSeqSteps, a[i++].getIntValue());
        p.stepLen = juce::jlimit (0, 4, a[i++].getIntValue());
        p.swing   = juce::jlimit (0.f, 0.75f, a[i++].getFloatValue());
        p.style   = juce::jlimit (0, (int) getPhraseStyles().size() - 1, a[i++].getIntValue());
        p.var     = juce::jlimit (0, 7, a[i++].getIntValue());
        for (auto& s : p.steps)
        {
            auto f = juce::StringArray::fromTokens (a[i++], ",", "");
            if (f.size() < 4) return false;
            s.chord = (int8_t) juce::jlimit (-2, 7, f[0].getIntValue());
            s.style = (int8_t) juce::jlimit (-1, (int) getPhraseStyles().size() - 1, f[1].getIntValue());
            s.var   = (int8_t) juce::jlimit (0, 7, f[2].getIntValue());
            s.oct   = (int8_t) juce::jlimit (-2, 2, f[3].getIntValue());
        }
    }
    out = b;
    return true;
}

// The phrase that applies at a step: its own override, else the latest override before it,
// else the pattern's phrase.
inline void effectivePhrase (const SeqPattern& p, int step, int& style, int& var)
{
    for (int i = step; i >= 0; --i)
        if (p.steps[i].style >= 0) { style = p.steps[i].style; var = p.steps[i].var; return; }
    style = p.style; var = p.var;
}

// The chord that sounds at a step, following ties back to their source (-1 = silence)
inline int effectiveChord (const SeqPattern& p, int step, int* sourceStep = nullptr)
{
    for (int i = step; i >= 0; --i)
    {
        if (p.steps[i].chord == kStepTie) continue;
        if (sourceStep) *sourceStep = i;
        return p.steps[i].chord;   // chord index or kStepEmpty
    }
    return kStepEmpty;
}
