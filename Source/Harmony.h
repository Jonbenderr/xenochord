#pragma once
#include <juce_core/juce_core.h>
#include "Tuning.h"

// ============================================================================
//  Progression generation.
//
//  A progression is stored as abstract "specs" (scale degree + random seeds for
//  extensions and microtonal colour). Specs are re-voiced whenever the tuning,
//  scale, complexity, colour, voicing etc. change, so the same progression can
//  be heard in 12-EDO, 31-EDO, Just Intonation, Bohlen-Pierce...
// ============================================================================

constexpr int kMaxChords = 8;
constexpr int kMaxTones  = 8;

struct ChordSpec
{
    int   degree = 0;           // functional degree 0..6
    float r7 = 1, r9 = 1, rSus = 1;
    float rColor[kMaxTones] {};
    int   colorSign[kMaxTones] {};
};

struct VoicedChord
{
    int   numTones = 0;
    float cents[kMaxTones + 1] {};  // relative to root note, voiced (may be negative)
    int   wheelSteps[kMaxTones] {}; // step index inside the period, for display
    int   numWheel = 0;
    int   rootWheelStep = 0;
    juce::String name, detail;
};

struct Progression
{
    int length = 0;
    VoicedChord chords[kMaxChords];
};

struct HarmonySettings
{
    int   tuning = 0, scale = 0, rootNote = 60, voicing = 0;
    bool  bass = true;
    float complexity = 0.3f, color = 0.0f;
};

class HarmonyEngine
{
public:
    void generate (int length, juce::Random& rng)
    {
        numSpecs = juce::jlimit (2, kMaxChords, length);

        // Functional root-motion table (I ii iii IV V vi vii)
        static const float table[7][7] =
        {
            /* I   */ { 0, 2, 1, 3, 3, 3, 0.5f },
            /* ii  */ { 0.5f, 0, 0.5f, 1, 5, 0.5f, 1 },
            /* iii */ { 0.5f, 0.5f, 0, 2, 1, 4, 0 },
            /* IV  */ { 2, 2, 0.5f, 0, 4, 1, 1 },
            /* V   */ { 5, 0.5f, 0.5f, 1, 0, 3, 0 },
            /* vi  */ { 0.5f, 3, 1, 3, 1, 0, 0.5f },
            /* vii */ { 3, 0, 1, 0, 0.5f, 1, 0 },
        };

        int deg = 0;
        for (int i = 0; i < numSpecs; ++i)
        {
            if (i > 0)
            {
                float total = 0;
                for (float w : table[deg]) total += w;
                float r = rng.nextFloat() * total;
                int next = 0;
                for (; next < 7; ++next) { r -= table[deg][next]; if (r <= 0) break; }
                deg = juce::jmin (next, 6);
            }
            // cadence: steer the last chord towards a dominant-ish function
            if (i == numSpecs - 1 && numSpecs > 2 && deg != 4 && deg != 3 && deg != 6 && rng.nextFloat() < 0.7f)
                deg = rng.nextBool() ? 4 : 3;

            specs[i] = randomSpec (deg, rng);
        }
    }

    void reroll (int index, juce::Random& rng)
    {
        if (index < 0 || index >= numSpecs) return;
        int deg = specs[index].degree;
        int newDeg = deg;
        for (int tries = 0; tries < 10 && newDeg == deg; ++tries)
            newDeg = rng.nextInt (7);
        specs[index] = randomSpec (newDeg, rng);
    }

    int getLength() const { return numSpecs; }

    juce::String serialise() const
    {
        juce::StringArray a;
        a.add (juce::String (numSpecs));
        for (int i = 0; i < numSpecs; ++i)
        {
            auto& s = specs[i];
            a.add (juce::String (s.degree)); a.add (juce::String (s.r7)); a.add (juce::String (s.r9)); a.add (juce::String (s.rSus));
            for (int k = 0; k < kMaxTones; ++k) { a.add (juce::String (s.rColor[k])); a.add (juce::String (s.colorSign[k])); }
        }
        return a.joinIntoString (" ");
    }

    bool deserialise (const juce::String& str)
    {
        auto a = juce::StringArray::fromTokens (str, " ", "");
        if (a.isEmpty()) return false;
        int n = a[0].getIntValue();
        const int per = 4 + 2 * kMaxTones;
        if (n < 2 || n > kMaxChords || a.size() < 1 + n * per) return false;
        numSpecs = n;
        int idx = 1;
        for (int i = 0; i < n; ++i)
        {
            auto& s = specs[i];
            s.degree = juce::jlimit (0, 6, a[idx++].getIntValue());
            s.r7 = a[idx++].getFloatValue(); s.r9 = a[idx++].getFloatValue(); s.rSus = a[idx++].getFloatValue();
            for (int k = 0; k < kMaxTones; ++k) { s.rColor[k] = a[idx++].getFloatValue(); s.colorSign[k] = a[idx++].getIntValue() < 0 ? -1 : 1; }
        }
        return true;
    }

    // ------------------------------------------------------------------------
    static std::vector<int> scaleSteps (const Tuning& t, int scaleIdx)
    {
        std::vector<int> out;
        if (t.tritave)  // Bohlen-Pierce Lambda mode
            return { 0, 2, 3, 4, 6, 7, 9, 10, 12 };

        auto& sc = getScales()[(size_t) juce::jlimit (0, (int) getScales().size() - 1, scaleIdx)];
        for (double c : sc.cents)
        {
            int s = t.nearestStep (c);
            if (s >= t.size()) continue;
            if (std::find (out.begin(), out.end(), s) == out.end())
                out.push_back (s);
        }
        std::sort (out.begin(), out.end());
        if (out.empty()) out.push_back (0);
        return out;
    }

    Progression voice (const HarmonySettings& hs) const
    {
        Progression p;
        p.length = numSpecs;
        const auto& tunings = getTunings();
        const Tuning& t = tunings[(size_t) juce::jlimit (0, (int) tunings.size() - 1, hs.tuning)];
        const auto steps = scaleSteps (t, hs.scale);
        const int S = (int) steps.size();
        const int N = t.size();
        const double P = t.periodCents;
        const bool twelve = (t.isEDO && N == 12 && ! t.tritave);

        std::vector<double> prev;

        for (int ci = 0; ci < numSpecs; ++ci)
        {
            const auto& sp = specs[ci];
            VoicedChord vc;

            // map functional degree (7-space) into this scale's size
            const int deg = juce::jlimit (0, S - 1, (int) std::lround (sp.degree * S / 7.0) % S);

            int numTones = 3;
            if (sp.r7 < hs.complexity) ++numTones;
            if (numTones == 4 && sp.r9 < hs.complexity * 0.6f) ++numTones;
            const bool sus = sp.rSus < hs.complexity * 0.25f;

            auto absStepOfDegree = [&] (int i)
            {
                int oct = (int) std::floor ((double) i / S);
                return steps[(size_t) (i - oct * S)] + N * oct;
            };

            // stacking pattern in scale degrees: thirds normally; Bohlen-Pierce
            // stacks its native 3:5:7 shape (Lambda degrees 0,4,7 + extensions)
            static const int stackStd[] = { 0, 2, 4, 6, 8, 10, 12, 14 };
            static const int stackBP[]  = { 0, 4, 7, 11, 13, 16, 18, 20 };
            const int* stack = t.tritave ? stackBP : stackStd;

            int absSteps[kMaxTones];
            for (int k = 0; k < numTones; ++k)
            {
                int di = deg + stack[k];
                if (k == 1 && sus) di = deg + 3;
                int s = absStepOfDegree (di);
                if (k > 0 && sp.rColor[k] < hs.color) s += sp.colorSign[k];
                absSteps[k] = s;
            }

            // chord tones as cents (root position, ascending)
            std::vector<double> tones;
            for (int k = 0; k < numTones; ++k) tones.push_back (t.centsOf (absSteps[k]));
            std::sort (tones.begin(), tones.end());
            const double rootC = t.centsOf (absSteps[0]);

            // ---------------- voicing ----------------
            std::vector<double> best;
            if (hs.voicing == 0 || hs.voicing == 1)
            {
                // pitch classes inside [0,P)
                std::vector<double> pcs;
                for (double c : tones) pcs.push_back (c - P * std::floor (c / P));
                std::sort (pcs.begin(), pcs.end());
                const int n = (int) pcs.size();
                double bestScore = 1e18;

                for (int inv = 0; inv < n; ++inv)
                    for (int o = -1; o <= 1; ++o)
                    {
                        std::vector<double> v;
                        for (int k = 0; k < n; ++k)
                        {
                            int idx = (k + inv) % n;
                            v.push_back (pcs[(size_t) idx] + ((k + inv) >= n ? P : 0.0) + o * P);
                        }
                        double mean = 0; for (double c : v) mean += c; mean /= n;
                        double score = std::abs (mean - 0.55 * P) * (prev.empty() ? 4.0 : 0.6);
                        if (! prev.empty())
                        {
                            for (double c : v)
                            {
                                double m = 1e9;
                                for (double q : prev) m = std::min (m, std::abs (c - q));
                                score += m;
                            }
                        }
                        if (prev.empty() && inv != 0) score += 400; // first chord in root position
                        if (score < bestScore) { bestScore = score; best = v; }
                    }

                if (hs.voicing == 1 && n >= 3)  // open: drop-2 (or spread triad)
                {
                    if (n >= 4) best[(size_t) (n - 2)] -= P;
                    else        best[1] += P;
                    std::sort (best.begin(), best.end());
                }
            }
            else // wide / spread: root, 5th, 3rd+P, 7th+P, 9th+P
            {
                std::vector<double> rel;
                double r0 = rootC - P * std::floor (rootC / P);
                for (double c : tones) rel.push_back (c - rootC);
                best.push_back (r0 - (r0 > 0.45 * P ? P : 0.0));
                double base = best[0];
                if (rel.size() > 2) best.push_back (base + rel[2]);
                best.push_back (base + rel[1] + P);
                for (size_t k = 3; k < rel.size(); ++k) best.push_back (base + rel[k] + P);
                std::sort (best.begin(), best.end());
            }

            prev = best;

            if (hs.bass)
            {
                double r0 = rootC - P * std::floor (rootC / P);
                double b = r0 - P;
                while (b > best.front() - 150.0) b -= P;
                while (b < -2.2 * P) b += P;
                best.insert (best.begin(), b);
            }

            vc.numTones = juce::jmin ((int) best.size(), kMaxTones + 1);
            for (int k = 0; k < vc.numTones; ++k) vc.cents[k] = (float) best[(size_t) k];

            vc.numWheel = numTones;
            for (int k = 0; k < numTones; ++k) vc.wheelSteps[k] = ((absSteps[k] % N) + N) % N;
            vc.rootWheelStep = vc.wheelSteps[0];

            nameChord (vc, t, twelve, hs.rootNote, deg, absSteps, numTones, sus);
            p.chords[ci] = vc;
        }
        return p;
    }

private:
    ChordSpec specs[kMaxChords];
    int numSpecs = 0;

    static ChordSpec randomSpec (int deg, juce::Random& rng)
    {
        ChordSpec s;
        s.degree = deg;
        s.r7 = rng.nextFloat(); s.r9 = rng.nextFloat(); s.rSus = rng.nextFloat();
        for (int k = 0; k < kMaxTones; ++k)
        {
            s.rColor[k] = rng.nextFloat();
            s.colorSign[k] = rng.nextBool() ? 1 : -1;
        }
        return s;
    }

    static juce::String roman (int d)
    {
        static const char* r[] = { "I","II","III","IV","V","VI","VII","VIII","IX","X","XI","XII" };
        return r[juce::jlimit (0, 11, d)];
    }

    static void nameChord (VoicedChord& vc, const Tuning& t, bool twelve, int rootNote, int deg,
                           const int* absSteps, int n, bool sus)
    {
        const double third = t.centsOf (absSteps[1]) - t.centsOf (absSteps[0]);

        juce::String rn = roman (deg);
        if (third < 350.0) rn = rn.toLowerCase();

        if (twelve)
        {
            static const char* names[] = { "C","C#","D","Eb","E","F","F#","G","Ab","A","Bb","B" };
            int pc = ((rootNote + absSteps[0]) % 12 + 12) % 12;
            int i3 = absSteps[1] - absSteps[0], i5 = absSteps[2] - absSteps[0];
            juce::String tri;
            if      (i3 == 4 && i5 == 7) tri = "";
            else if (i3 == 3 && i5 == 7) tri = "m";
            else if (i3 == 3 && i5 == 6) tri = "dim";
            else if (i3 == 4 && i5 == 8) tri = "aug";
            else if (i3 == 5 && i5 == 7) tri = "sus4";
            else if (i3 == 2 && i5 == 7) tri = "sus2";
            else if (i3 == 4 && i5 == 6) tri = "(b5)";
            else if (i3 == 3 && i5 == 8) tri = "m(#5)";
            else tri = "[" + juce::String (i3) + "," + juce::String (i5) + "]";

            juce::String name = juce::String (names[pc]);
            if (n >= 4)
            {
                int i7 = absSteps[3] - absSteps[0];
                juce::String sev = i7 == 11 ? "maj7" : i7 == 10 ? "7" : i7 == 9 ? "6" : "add" + juce::String (i7);
                if (n >= 5)
                {
                    int i9 = (absSteps[4] - absSteps[0]) % 12;
                    if (i9 == 2 && (sev == "7" || sev == "maj7")) sev = sev.replace ("7", "9");
                    else sev << (i9 == 1 ? "(b9)" : i9 == 3 ? "(#9)" : i9 == 2 ? "(9)" : "(+" + juce::String (i9) + ")");
                }
                if (tri == "dim" && sev.startsWith ("7")) { tri = "m"; sev = sev.replace ("7", "7b5"); }
                else if (tri == "dim" && sev.startsWith ("6")) sev = "7";
                else if (tri == "sus4" && (sev.startsWith ("7") || sev.startsWith ("9"))) { tri = ""; sev = sev + "sus4"; }
                name << tri << sev;
            }
            else name << tri;

            vc.name = name;
            vc.detail = rn;
        }
        else
        {
            // prefix marks the colour of the third: "-" subminor, "~" neutral, "+" supermajor
            juce::String prefix, mark;
            if (! sus && ! t.tritave)
            {
                if      (third < 285) prefix = "-";
                else if (third >= 330 && third < 375) prefix = "~";
                else if (third >= 420) prefix = "+";
            }
            if (sus) mark = "sus";
            if (n == 4) mark << "7";
            if (n >= 5) mark << "9";
            vc.name = prefix + rn + mark;

            juce::String d;
            for (int k = 0; k < n; ++k)
            {
                if (k) d << " ";
                d << juce::String ((int) std::lround (t.centsOf (absSteps[k]) - t.centsOf (absSteps[0])));
            }
            vc.detail = d + juce::String (juce::CharPointer_UTF8 ("\xc2\xa2"));
        }
    }
};
