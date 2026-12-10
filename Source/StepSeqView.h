#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "Theme.h"

class StepSeqView;

// 64-step grid (4 rows x 16)
class StepGrid : public juce::Component
{
public:
    explicit StepGrid (StepSeqView& o) : owner (o) { setWantsKeyboardFocus (true); }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed (const juce::KeyPress&) override;
    int cellAt (juce::Point<int>) const;
    juce::Rectangle<float> cellBounds (int i) const;
private:
    StepSeqView& owner;
    int dragSource = -1, lastPainted = -1;
};

class StepSeqView : public juce::Component
{
public:
    explicit StepSeqView (XenochordProcessor&);
    ~StepSeqView() override;
    void paint (juce::Graphics&) override;
    void resized() override;

    void timerTick();                         // called by the editor's timer
    void chordCardClicked (int chordIndex);   // step entry from the chord cards
    void handleInput (const XenochordProcessor::SeqInput&);

    // model helpers (message thread)
    int editPattern() const;
    SeqPattern& pat();
    void changed();                           // publish + repaint
    void setChord (int step, int chord);
    void selectStep (int s);
    void showStepMenu (int step);
    juce::String stepDescription (int step) const;
    static juce::Colour chordColour (int i);
    juce::String chordName (int i) const;

    int selected = 0;
    XenochordProcessor& proc;

private:
    void setPatternParam (int index);
public:
    void refreshControls();
private:

    StepGrid grid { *this };
    juce::TextButton patBtns[kSeqPatterns];
    juce::TextButton seqOnBtn { "STEP SEQ ON" }, recBtn { "REC" }, chainBtn { "CHAIN" };
    juce::TextButton stepStyleBtn { "STEP STYLE" }, tieBtn { "TIE" }, fillBtn { "FILL" }, clearBtn { "CLEAR" };
    juce::ComboBox styleBox, varBox, stepLenBox;
    juce::Slider lengthSlider, swingSlider;
    juce::Label patLabel, lenLabel, stepLabel, swingLabel, phraseLabel, status;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> seqOnAtt, chainAtt;

    SeqStep clipStep;
    bool hasClipStep = false;
    SeqPattern clipPattern;
    bool hasClipPattern = false;
    int lastPlayStep = -2, lastPlayPat = -2, lastEditPat = -1, lastVersion = -1;
    bool refreshing = false;

    friend class StepGrid;
};
