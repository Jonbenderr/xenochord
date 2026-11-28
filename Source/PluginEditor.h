#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"

// Font helper that compiles on JUCE 7 (used for the MinGW Windows build) and JUCE 8
inline juce::Font xfont (float size, bool bold = false)
{
   #if JUCE_MAJOR_VERSION >= 8
    return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
   #else
    return juce::Font (size, bold ? juce::Font::bold : juce::Font::plain);
   #endif
}

namespace XC
{
    const juce::Colour bg       { 0xff0d0e18 };
    const juce::Colour panel    { 0xff161a2b };
    const juce::Colour panelHi  { 0xff1f2440 };
    const juce::Colour teal     { 0xff3ef2d0 };
    const juce::Colour magenta  { 0xffff4fa3 };
    const juce::Colour violet   { 0xff8a7dff };
    const juce::Colour text     { 0xffd2d6f0 };
    const juce::Colour dim      { 0xff6b7094 };
}

class XenoLookAndFeel : public juce::LookAndFeel_V4
{
public:
    XenoLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override { return xfont (13.f); }
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return xfont (13.f, true); }
};

// ---------------------------------------------------------------------------
struct Knob : public juce::Component
{
    Knob (juce::AudioProcessorValueTreeState& s, const juce::String& id, const juce::String& name, juce::Colour accent = XC::teal);
    void resized() override;
    juce::Slider slider;
    juce::Label label;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
};

struct Combo : public juce::Component
{
    Combo (juce::AudioProcessorValueTreeState& s, const juce::String& id, const juce::String& name);
    void resized() override;
    juce::ComboBox box;
    juce::Label label;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> att;
};

// ---------------------------------------------------------------------------
class ProgressionView : public juce::Component
{
public:
    explicit ProgressionView (XenochordProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }
    int selected = 0;
    std::function<void()> onSelect;
private:
    int cardAt (juce::Point<int>) const;
    juce::Rectangle<float> cardBounds (int i, int n) const;
    XenochordProcessor& proc;
    int hover = -1;
};

class TuningWheel : public juce::Component
{
public:
    explicit TuningWheel (XenochordProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    int chordToShow = 0;
private:
    XenochordProcessor& proc;
};

// Euclidean rhythm display for the arp (dots = steps, filled = hits, glow = now)
class ArpRhythmView : public juce::Component
{
public:
    explicit ArpRhythmView (XenochordProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    int lastPos = -2, lastSteps = 0, lastHits = 0;
private:
    XenochordProcessor& proc;
};

// ---------------------------------------------------------------------------
class XenochordEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit XenochordEditor (XenochordProcessor&);
    ~XenochordEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    Knob*  addKnob  (const juce::String& id, const juce::String& name, juce::Colour c = XC::teal);
    Combo* addCombo (const juce::String& id, const juce::String& name);
    void layoutKnobs (juce::Rectangle<int> area, std::initializer_list<Knob*> knobs);

    XenochordProcessor& proc;
    XenoLookAndFeel lnf;

    std::vector<std::unique_ptr<Knob>>  knobs;
    std::vector<std::unique_ptr<Combo>> combos;
    std::map<juce::String, Knob*>  knobById;
    std::map<juce::String, Combo*> comboById;

    juce::TextButton generateBtn { "GENERATE" }, playBtn { "PLAY" }, bassBtn { "BASS NOTE" },
                     arpBtn { "ARP ON" }, synthBtn { "SYNTH ON" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> playAtt, bassAtt, arpAtt, synthAtt;
    ArpRhythmView arpView;
    juce::Label midiStatus, syncLabel;
    void updateMidiStatus();

    ProgressionView progView;
    TuningWheel wheel;

    struct Section { juce::String title; juce::Rectangle<int> r; juce::Colour c; };
    std::vector<Section> sections;

    int lastVersion = -1, lastChord = -2;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (XenochordEditor)
};
