#pragma once
#include <vector>
#include <cmath>
#include <string>
#include <juce_core/juce_core.h>

// ============================================================================
//  Tunings: a set of pitches (in cents) inside a repeating period.
// ============================================================================
struct Tuning
{
    std::string name;
    double periodCents = 1200.0;
    std::vector<double> steps;   // cents of each step inside the period, steps[0] == 0
    bool isEDO = false;
    bool tritave = false;        // Bohlen-Pierce style non-octave tuning

    int size() const { return (int) steps.size(); }

    double centsOf (int step) const
    {
        const int n = size();
        int oct = (int) std::floor ((double) step / n);
        int idx = step - oct * n;
        return oct * periodCents + steps[(size_t) idx];
    }

    // absolute step index whose pitch is nearest to a cents value (any octave)
    int stepOf (double cents) const
    {
        int oct = (int) std::floor (cents / periodCents);
        int idx = nearestStep (cents - oct * periodCents);
        return oct * size() + idx;   // idx may equal size(): that is the next period's step 0
    }

    // nearest step index (0..n-1) to a cents value inside the period
    int nearestStep (double cents) const
    {
        int best = 0; double bestD = 1e9;
        for (int i = 0; i <= size(); ++i)
        {
            double c = (i == size()) ? periodCents : steps[(size_t) i];
            double d = std::abs (c - cents);
            if (d < bestD) { bestD = d; best = i; }
        }
        return best; // may equal size() (== next period)
    }
};

inline double ratioToCents (double r) { return 1200.0 * std::log2 (r); }

inline Tuning makeEDO (int n)
{
    Tuning t; t.name = std::to_string (n) + "-EDO"; t.isEDO = true;
    for (int i = 0; i < n; ++i) t.steps.push_back (1200.0 * i / n);
    return t;
}

inline Tuning makeRatios (const std::string& name, std::initializer_list<double> ratios)
{
    Tuning t; t.name = name;
    for (double r : ratios) t.steps.push_back (ratioToCents (r));
    return t;
}

inline const std::vector<Tuning>& getTunings()
{
    static const std::vector<Tuning> tunings = []
    {
        std::vector<Tuning> v;
        for (int n : { 12, 17, 19, 22, 24, 31, 41, 53 })
            v.push_back (makeEDO (n));

        v.push_back (makeRatios ("5-limit JI", { 1.0, 16.0/15, 9.0/8, 6.0/5, 5.0/4, 4.0/3, 45.0/32,
                                                 3.0/2, 8.0/5, 5.0/3, 9.0/5, 15.0/8 }));
        v.push_back (makeRatios ("7-limit JI", { 1.0, 15.0/14, 9.0/8, 7.0/6, 5.0/4, 4.0/3, 7.0/5,
                                                 3.0/2, 8.0/5, 5.0/3, 7.0/4, 15.0/8 }));
        v.push_back (makeRatios ("Harmonic 8-16", { 8.0/8, 9.0/8, 10.0/8, 11.0/8, 12.0/8, 13.0/8, 14.0/8, 15.0/8 }));

        Tuning bp; bp.name = "Bohlen-Pierce"; bp.tritave = true; bp.isEDO = true;
        bp.periodCents = ratioToCents (3.0);
        for (int i = 0; i < 13; ++i) bp.steps.push_back (bp.periodCents * i / 13.0);
        v.push_back (bp);
        return v;
    }();
    return tunings;
}

inline juce::StringArray getTuningNames()
{
    juce::StringArray s;
    for (auto& t : getTunings()) s.add (t.name);
    return s;
}

// ============================================================================
//  Scales: target shapes in cents (octave based). Mapped onto the tuning.
// ============================================================================
struct ScaleDef { const char* name; std::vector<double> cents; };

inline const std::vector<ScaleDef>& getScales()
{
    static const std::vector<ScaleDef> s =
    {
        { "Major",          { 0, 200, 400, 500, 700, 900, 1100 } },
        { "Minor",          { 0, 200, 300, 500, 700, 800, 1000 } },
        { "Dorian",         { 0, 200, 300, 500, 700, 900, 1000 } },
        { "Phrygian",       { 0, 100, 300, 500, 700, 800, 1000 } },
        { "Lydian",         { 0, 200, 400, 600, 700, 900, 1100 } },
        { "Mixolydian",     { 0, 200, 400, 500, 700, 900, 1000 } },
        { "Harmonic Minor", { 0, 200, 300, 500, 700, 800, 1100 } },
        { "Melodic Minor",  { 0, 200, 300, 500, 700, 900, 1100 } },
        { "Neutral (Rast)", { 0, 200, 350, 500, 700, 900, 1050 } },
        { "Septimal Minor", { 0, 204, 267, 498, 702, 814, 969 } },
        { "Overtone 8-15",  { 0, 204, 386, 551, 702, 841, 969, 1088 } },
        { "Pentatonic",     { 0, 200, 400, 700, 900 } },
    };
    return s;
}

inline juce::StringArray getScaleNames()
{
    juce::StringArray s;
    for (auto& d : getScales()) s.add (d.name);
    return s;
}
