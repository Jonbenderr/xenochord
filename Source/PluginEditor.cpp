#include "PluginEditor.h"

using namespace juce;

// ============================================================================
//  Look and feel
// ============================================================================
XenoLookAndFeel::XenoLookAndFeel()
{
    setColour (ComboBox::backgroundColourId, XC::panelHi);
    setColour (ComboBox::outlineColourId, XC::dim.withAlpha (0.4f));
    setColour (ComboBox::textColourId, XC::text);
    setColour (ComboBox::arrowColourId, XC::teal);
    setColour (PopupMenu::backgroundColourId, XC::panel);
    setColour (PopupMenu::textColourId, XC::text);
    setColour (PopupMenu::highlightedBackgroundColourId, XC::teal.withAlpha (0.25f));
    setColour (PopupMenu::highlightedTextColourId, Colours::white);
    setColour (Label::textColourId, XC::dim);
    setColour (Slider::textBoxTextColourId, XC::text);
    setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    setColour (Slider::textBoxBackgroundColourId, Colours::transparentBlack);
    setColour (TextButton::textColourOffId, XC::text);
    setColour (TextButton::textColourOnId, XC::bg);
}

void XenoLookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos,
                                        float start, float end, Slider& s)
{
    auto accent = s.findColour (Slider::rotarySliderFillColourId);
    auto b = Rectangle<int> (x, y, w, h).toFloat().reduced (3.f);
    const float r = jmin (b.getWidth(), b.getHeight()) * 0.5f;
    const auto c = b.getCentre();
    const float ang = start + pos * (end - start);

    // body
    g.setGradientFill (ColourGradient (XC::panelHi.brighter (0.15f), c.x, c.y - r, XC::bg, c.x, c.y + r, false));
    g.fillEllipse (c.x - r * 0.72f, c.y - r * 0.72f, r * 1.44f, r * 1.44f);

    // track
    Path track;
    track.addCentredArc (c.x, c.y, r * 0.9f, r * 0.9f, 0, start, end, true);
    g.setColour (XC::bg.brighter (0.25f));
    g.strokePath (track, PathStrokeType (3.f, PathStrokeType::curved, PathStrokeType::rounded));

    // value arc (bipolar params start from centre)
    const bool bipolar = s.getMinimum() < 0 && s.getMaximum() > 0;
    const float from = bipolar ? (start + end) * 0.5f : start;
    Path val;
    val.addCentredArc (c.x, c.y, r * 0.9f, r * 0.9f, 0, jmin (from, ang), jmax (from, ang), true);
    g.setColour (accent.withAlpha (0.25f));
    g.strokePath (val, PathStrokeType (7.f, PathStrokeType::curved, PathStrokeType::rounded));
    g.setColour (accent);
    g.strokePath (val, PathStrokeType (3.f, PathStrokeType::curved, PathStrokeType::rounded));

    // pointer
    Point<float> p1 = c.getPointOnCircumference (r * 0.25f, ang), p2 = c.getPointOnCircumference (r * 0.62f, ang);
    g.setColour (XC::text);
    g.drawLine ({ p1, p2 }, 2.2f);
}

void XenoLookAndFeel::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.f);
    const bool on = b.getToggleState();
    auto accent = b.findColour (TextButton::buttonOnColourId);
    if (on)
    {
        g.setGradientFill (ColourGradient (accent, r.getX(), r.getY(), accent.darker (0.3f), r.getRight(), r.getBottom(), false));
        g.fillRoundedRectangle (r, 6.f);
    }
    else
    {
        g.setColour (XC::panelHi.brighter (over ? 0.15f : 0.f).darker (down ? 0.2f : 0.f));
        g.fillRoundedRectangle (r, 6.f);
        g.setColour (accent.withAlpha (over ? 0.9f : 0.55f));
        g.drawRoundedRectangle (r, 6.f, 1.3f);
    }
}

void XenoLookAndFeel::drawComboBox (Graphics& g, int w, int h, bool, int, int, int, int, ComboBox& box)
{
    auto r = Rectangle<int> (0, 0, w, h).toFloat().reduced (0.5f);
    g.setColour (box.findColour (ComboBox::backgroundColourId));
    g.fillRoundedRectangle (r, 5.f);
    g.setColour (box.findColour (ComboBox::outlineColourId));
    g.drawRoundedRectangle (r, 5.f, 1.f);
    Path arrow;
    const float ax = (float) w - 14.f, ay = (float) h * 0.5f;
    arrow.addTriangle (ax - 4, ay - 2, ax + 4, ay - 2, ax, ay + 3);
    g.setColour (box.findColour (ComboBox::arrowColourId));
    g.fillPath (arrow);
}

// ============================================================================
//  Knob / Combo
// ============================================================================
Knob::Knob (AudioProcessorValueTreeState& s, const String& id, const String& name, Colour accent)
{
    slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (Slider::TextBoxBelow, false, 70, 14);
    slider.setColour (Slider::rotarySliderFillColourId, accent);
    slider.setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    slider.setColour (Slider::textBoxBackgroundColourId, Colours::transparentBlack);
    slider.setColour (Slider::textBoxTextColourId, XC::text);
    slider.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    addAndMakeVisible (slider);
    label.setText (name.toUpperCase(), dontSendNotification);
    label.setJustificationType (Justification::centred);
    label.setFont (xfont (10.5f, true));
    addAndMakeVisible (label);
    att = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (s, id, slider);
    slider.setDoubleClickReturnValue (true, s.getParameter (id)->convertFrom0to1 (s.getParameter (id)->getDefaultValue()));
}

void Knob::resized()
{
    auto r = getLocalBounds();
    label.setBounds (r.removeFromTop (13));
    slider.setBounds (r);
}

Combo::Combo (AudioProcessorValueTreeState& s, const String& id, const String& name)
{
    if (auto* p = dynamic_cast<AudioParameterChoice*> (s.getParameter (id)))
        box.addItemList (p->choices, 1);
    else if (auto* pi = dynamic_cast<AudioParameterInt*> (s.getParameter (id)))
        for (int v = pi->getRange().getStart(); v <= pi->getRange().getEnd(); ++v)
            box.addItem (String (v), v - pi->getRange().getStart() + 1);
    addAndMakeVisible (box);
    if (name.isNotEmpty())
    {
        label.setText (name.toUpperCase(), dontSendNotification);
        label.setFont (xfont (10.5f, true));
        addAndMakeVisible (label);
    }
    att = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (s, id, box);
}

void Combo::resized()
{
    auto r = getLocalBounds();
    if (label.isVisible() && label.getText().isNotEmpty()) label.setBounds (r.removeFromTop (14));
    box.setBounds (r);
}

// ============================================================================
//  Progression view (chord cards)
// ============================================================================
Rectangle<float> ProgressionView::cardBounds (int i, int n) const
{
    const int cols = n <= 4 ? n : (n + 1) / 2;
    const int rows = n <= 4 ? 1 : 2;
    auto r = getLocalBounds().toFloat();
    const float gap = 8.f;
    const float cw = (r.getWidth() - gap * (cols - 1)) / cols;
    const float ch = rows == 1 ? jmin (r.getHeight(), 110.f) : (r.getHeight() - gap) / 2;
    const float yOff = rows == 1 ? (r.getHeight() - ch) * 0.5f : 0.f;
    return { (i % cols) * (cw + gap), yOff + (i / cols) * (ch + gap), cw, ch };
}

int ProgressionView::cardAt (Point<int> pt) const
{
    const int n = proc.getUIProgression().length;
    for (int i = 0; i < n; ++i)
        if (cardBounds (i, n).contains (pt.toFloat())) return i;
    return -1;
}

void ProgressionView::paint (Graphics& g)
{
    const auto& prog = proc.getUIProgression();
    const int n = prog.length;
    const int active = proc.currentChord.load();

    for (int i = 0; i < n; ++i)
    {
        auto r = cardBounds (i, n).reduced (1.f);
        const auto& c = prog.chords[i];
        const bool isActive = (i == active);
        const bool isSel = (i == selected);

        if (isActive)
        {
            g.setColour (XC::teal.withAlpha (0.18f));
            g.fillRoundedRectangle (r.expanded (2.f), 10.f);
        }
        g.setGradientFill (ColourGradient (isActive ? XC::panelHi.brighter (0.25f) : XC::panelHi, r.getX(), r.getY(),
                                           XC::panel, r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle (r, 8.f);
        g.setColour (isActive ? XC::teal : isSel ? XC::violet : (i == hover ? XC::dim : XC::dim.withAlpha (0.35f)));
        g.drawRoundedRectangle (r, 8.f, isActive || isSel ? 2.f : 1.f);

        g.setColour (XC::dim);
        g.setFont (xfont (10.f, true));
        g.drawText (String (i + 1), r.reduced (8, 5), Justification::topLeft);

        g.setColour (isActive ? Colours::white : XC::text);
        const float nameSize = jlimit (13.f, 24.f, r.getWidth() / jmax (3, c.name.length()) * 1.5f);
        g.setFont (xfont (nameSize, true));
        g.drawFittedText (c.name, r.reduced (6, 0).withTrimmedBottom (r.getHeight() * 0.25f).toNearestInt(),
                          Justification::centred, 1);

        g.setColour (isActive ? XC::teal : XC::magenta.withAlpha (0.85f));
        g.setFont (xfont (10.5f));
        g.drawFittedText (c.detail, r.reduced (6, 6).removeFromBottom (r.getHeight() * 0.3f).toNearestInt(),
                          Justification::centred, 1);
    }

    if (n > 0)
    {
        g.setColour (XC::dim.withAlpha (0.8f));
        g.setFont (xfont (10.f));
    }
}

void ProgressionView::mouseDown (const MouseEvent& e)
{
    const int i = cardAt (e.getPosition());
    if (i < 0) return;
    if (e.mods.isPopupMenu())
    {
        proc.rerollChord (i);
        return;
    }
    selected = i;
    proc.setAudition (i);
    if (onSelect) onSelect();
    if (onChordClicked) onChordClicked (i);
    repaint();
}

void ProgressionView::mouseUp (const MouseEvent&) { proc.setAudition (-1); }

void ProgressionView::mouseMove (const MouseEvent& e)
{
    const int h = cardAt (e.getPosition());
    if (h != hover) { hover = h; repaint(); }
}

// ============================================================================
//  Tuning wheel
// ============================================================================
void TuningWheel::paint (Graphics& g)
{
    auto& apvts = proc.apvts;
    const auto& tunings = getTunings();
    const Tuning& t = tunings[(size_t) jlimit (0, (int) tunings.size() - 1, (int) apvts.getRawParameterValue ("tuning")->load())];
    const auto steps = HarmonyEngine::scaleSteps (t, (int) apvts.getRawParameterValue ("scale")->load());
    const auto& prog = proc.getUIProgression();

    auto b = getLocalBounds().toFloat();
    auto area = b.withTrimmedBottom (34.f);
    const float R = jmin (area.getWidth(), area.getHeight()) * 0.5f - 14.f;
    const auto c = area.getCentre();
    auto angleOf = [&] (double cents) { return (float) (cents / t.periodCents * MathConstants<double>::twoPi); };

    // glow
    g.setGradientFill (ColourGradient (XC::violet.withAlpha (0.18f), c.x, c.y, Colours::transparentBlack, c.x + R * 1.2f, c.y, true));
    g.fillEllipse (c.x - R * 1.2f, c.y - R * 1.2f, R * 2.4f, R * 2.4f);

    g.setColour (XC::dim.withAlpha (0.4f));
    g.drawEllipse (c.x - R, c.y - R, R * 2, R * 2, 1.f);

    // 12-TET reference ticks (outside)
    g.setColour (XC::dim.withAlpha (0.35f));
    for (int i = 0; i * 100.0 < t.periodCents; ++i)
    {
        const float a = angleOf (i * 100.0);
        g.drawLine ({ c.getPointOnCircumference (R + 4, a), c.getPointOnCircumference (R + 10, a) }, 1.f);
    }

    // tuning steps
    for (int i = 0; i < t.size(); ++i)
    {
        const float a = angleOf (t.steps[(size_t) i]);
        const bool inScale = std::find (steps.begin(), steps.end(), i) != steps.end();
        g.setColour (inScale ? XC::text.withAlpha (0.8f) : XC::dim.withAlpha (0.5f));
        g.drawLine ({ c.getPointOnCircumference (R - (inScale ? 9.f : 5.f), a), c.getPointOnCircumference (R, a) }, inScale ? 2.f : 1.f);
    }

    // chord polygon
    const int ci = jlimit (0, jmax (0, prog.length - 1), chordToShow);
    if (prog.length > 0)
    {
        const auto& ch = prog.chords[ci];
        Path poly;
        for (int k = 0; k < ch.numWheel; ++k)
        {
            auto pt = c.getPointOnCircumference (R - 14.f, angleOf (t.steps[(size_t) ch.wheelSteps[k]]));
            if (k == 0) poly.startNewSubPath (pt); else poly.lineTo (pt);
        }
        poly.closeSubPath();
        g.setColour (XC::teal.withAlpha (0.13f));
        g.fillPath (poly);
        g.setColour (XC::teal.withAlpha (0.8f));
        g.strokePath (poly, PathStrokeType (1.6f));
        for (int k = 0; k < ch.numWheel; ++k)
        {
            auto pt = c.getPointOnCircumference (R - 14.f, angleOf (t.steps[(size_t) ch.wheelSteps[k]]));
            const float s = k == 0 ? 11.f : 8.f;
            g.setColour (k == 0 ? XC::magenta : XC::teal);
            g.fillEllipse (pt.x - s / 2, pt.y - s / 2, s, s);
        }

        g.setColour (Colours::white);
        g.setFont (xfont (20.f, true));
        g.drawFittedText (ch.name, Rectangle<float> (c.x - R * 0.6f, c.y - 16, R * 1.2f, 24).toNearestInt(), Justification::centred, 1);
    }
    g.setColour (XC::dim);
    g.setFont (xfont (11.f));
    g.drawText (String (t.size()) + " steps / " + String (t.tritave ? "tritave" : "octave"),
                Rectangle<float> (c.x - R, c.y + 10, R * 2, 16), Justification::centred);

    g.setColour (XC::text);
    g.setFont (xfont (12.f, true));
    g.drawText (String (t.name).toUpperCase(), b.removeFromBottom (30.f), Justification::centred);
}

// ============================================================================
//  Arp rhythm view
// ============================================================================
void ArpRhythmView::paint (Graphics& g)
{
    const int S = jlimit (2, 16, (int) proc.apvts.getRawParameterValue ("arpsteps")->load());
    const int H = jlimit (1, S, (int) proc.apvts.getRawParameterValue ("arphits")->load());
    const int pos = proc.arpStepDisplay.load();
    const bool on = proc.apvts.getRawParameterValue ("arpon")->load() > 0.5f;
    auto r = getLocalBounds().toFloat();
    const float cell = jmin (r.getHeight(), r.getWidth() / S);
    const float d = cell * 0.62f;
    for (int i = 0; i < S; ++i)
    {
        const bool hit = (i * H) % S < H;
        auto c = Rectangle<float> (r.getX() + i * cell + (cell - d) * 0.5f, r.getCentreY() - d * 0.5f, d, d);
        if (i == pos)
        {
            g.setColour (XC::teal.withAlpha (0.3f));
            g.fillEllipse (c.expanded (3.f));
        }
        g.setColour (hit ? (i == pos ? XC::teal : XC::violet.withAlpha (on ? 0.95f : 0.45f)) : XC::bg.brighter (0.2f));
        g.fillEllipse (c);
        if (! hit) { g.setColour (XC::dim.withAlpha (0.5f)); g.drawEllipse (c, 1.f); }
    }
}

// ============================================================================
//  Editor
// ============================================================================
Knob* XenochordEditor::addKnob (const String& id, const String& name, Colour c)
{
    knobs.push_back (std::make_unique<Knob> (proc.apvts, id, name, c));
    addAndMakeVisible (*knobs.back());
    knobById[id] = knobs.back().get();
    return knobs.back().get();
}

Combo* XenochordEditor::addCombo (const String& id, const String& name)
{
    combos.push_back (std::make_unique<Combo> (proc.apvts, id, name));
    addAndMakeVisible (*combos.back());
    comboById[id] = combos.back().get();
    return combos.back().get();
}

XenochordEditor::XenochordEditor (XenochordProcessor& p)
    : AudioProcessorEditor (&p), proc (p), progView (p), wheel (p), arpView (p), stepView (p)
{
    setLookAndFeel (&lnf);

    for (auto [id, name] : std::initializer_list<std::pair<const char*, const char*>> {
            { "tuning", "Tuning" }, { "scale", "Scale" }, { "root", "Root" }, { "length", "Chords" },
            { "voicing", "Voicing" }, { "pattern", "Pattern" }, { "rate", "Rate" }, { "beats", "Beats / Chord" },
            { "midimode", "MIDI Mode" }, { "arpmode", "Arp Mode" }, { "arprate", "Arp Rate" },
            { "midiout", "Output" } })
        addCombo (id, name);

    addKnob ("arpoct", "Octaves", XC::violet);
    addKnob ("arpgate", "Gate", XC::violet);
    addKnob ("arpswing", "Swing", XC::violet);
    addKnob ("arpsteps", "Steps", XC::teal);
    addKnob ("arphits", "Hits", XC::teal);
    addKnob ("arpratchet", "Ratchet", XC::magenta);
    addKnob ("arpchance", "Chance", XC::magenta);
    addKnob ("bendrange", "MPE Bend", XC::text);

    addKnob ("complexity", "Complexity", XC::violet);
    addKnob ("color", "Micro Color", XC::magenta);
    addKnob ("bpm", "Tempo", XC::teal);

    for (int o = 1; o <= 3; ++o)
    {
        String n = "osc" + String (o);
        addCombo (n + "wave", {});
        addKnob (n + "oct", "Octave");
        addKnob (n + "semi", "Semi");
        addKnob (n + "fine", "Fine");
        addKnob (n + "level", "Level");
    }
    addCombo ("ftype", {});
    addKnob ("cutoff", "Cutoff", XC::magenta);
    addKnob ("reso", "Reso", XC::magenta);
    addKnob ("drive", "Drive", XC::magenta);
    addKnob ("fenv", "Env Amt", XC::magenta);
    addKnob ("keytrk", "Key Trk", XC::magenta);
    for (auto* e : { "fe", "ae" })
    {
        const auto col = String (e) == "fe" ? XC::magenta : XC::teal;
        addKnob (String (e) + "a", "Attack", col);
        addKnob (String (e) + "d", "Decay", col);
        addKnob (String (e) + "s", "Sustain", col);
        addKnob (String (e) + "r", "Release", col);
    }
    addCombo ("lfoshape", {});
    addKnob ("lforate", "Rate", XC::violet);
    addKnob ("lfopitch", "> Pitch", XC::violet);
    addKnob ("lfocut", "> Cutoff", XC::violet);
    addKnob ("chorus", "Chorus", XC::violet);
    addKnob ("reverb", "Reverb", XC::violet);
    addKnob ("master", "Master", XC::text);

    generateBtn.setColour (TextButton::buttonOnColourId, XC::teal);
    generateBtn.onClick = [this] { proc.regenerate(); };
    generateBtn.setTooltip ("Roll a new progression");
    addAndMakeVisible (generateBtn);

    playBtn.setClickingTogglesState (true);
    playBtn.setColour (TextButton::buttonOnColourId, XC::magenta);
    addAndMakeVisible (playBtn);
    playAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "play", playBtn);

    bassBtn.setClickingTogglesState (true);
    bassBtn.setColour (TextButton::buttonOnColourId, XC::violet);
    addAndMakeVisible (bassBtn);
    bassAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "bass", bassBtn);

    arpBtn.setClickingTogglesState (true);
    arpBtn.setColour (TextButton::buttonOnColourId, XC::violet);
    addAndMakeVisible (arpBtn);
    arpAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "arpon", arpBtn);

    synthBtn.setClickingTogglesState (true);
    synthBtn.setColour (TextButton::buttonOnColourId, XC::teal);
    synthBtn.setTooltip ("Turn off to use Xenochord only as a MIDI generator");
    addAndMakeVisible (synthBtn);
    synthAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "synthon", synthBtn);

    addAndMakeVisible (arpView);
    syncLabel.setFont (xfont (10.5f, true));
    syncLabel.setJustificationType (Justification::centredRight);
    addAndMakeVisible (syncLabel);
    midiStatus.setFont (xfont (11.f));
    midiStatus.setJustificationType (Justification::topLeft);
    midiStatus.setMinimumHorizontalScale (1.f);
    addAndMakeVisible (midiStatus);

    progView.onSelect = [this] { wheel.chordToShow = progView.selected; wheel.repaint(); };
    addAndMakeVisible (progView);
    addAndMakeVisible (wheel);

    // synth controls live on the SYNTH tab; the step sequencer shares that space
    for (auto& [id, k] : knobById)
        if (id.startsWith ("osc") || id.startsWith ("fe") || id.startsWith ("ae") || id.startsWith ("lfo")
            || id == "cutoff" || id == "reso" || id == "drive" || id == "fenv" || id == "keytrk"
            || id == "chorus" || id == "reverb" || id == "master")
            synthComps.push_back (k);
    for (auto& [id, c] : comboById)
        if (id.startsWith ("osc") || id == "ftype" || id == "lfoshape") synthComps.push_back (c);

    addChildComponent (stepView);
    for (auto* t : { &synthTab, &seqTab })
    {
        t->setClickingTogglesState (true);
        t->setRadioGroupId (4242);
        t->setColour (TextButton::buttonOnColourId, XC::teal);
        addAndMakeVisible (*t);
    }
    synthTab.setToggleState (true, dontSendNotification);
    seqTab.setComponentID ("seqTab");
    synthTab.onClick = [this] { setShowSeq (false); };
    seqTab.onClick   = [this] { setShowSeq (true); };
    progView.onChordClicked = [this] (int i) { if (showSeq) stepView.chordCardClicked (i); };

    setSize (1180, 818);
    updateMidiStatus();
    startTimerHz (30);
}

XenochordEditor::~XenochordEditor() { setLookAndFeel (nullptr); }

void XenochordEditor::updateMidiStatus()
{
    const int mode = (int) proc.apvts.getRawParameterValue ("midiout")->load();
    String t; Colour c = XC::dim;
    switch (mode)
    {
        case 0: t = "MIDI out is off. Notes play on the internal synth only."; break;
        case 1: t = "Plain notes, rounded to the nearest 12-TET key. Use for normal 12-tone tunings."; break;
        case 2: t = "One channel per note (2-16) with pitch bend. Set the receiving synth's bend range to match. "
                    "Needs a host that keeps MIDI channels (not Ableton Live)."; break;
        default:
            switch (proc.getMtsStatus())
            {
                case XenochordProcessor::MtsStatus::active:
                    t = "MTS-ESP tuning active. MTS-ESP synths on other tracks play the notes in this tuning."; c = XC::teal; break;
                case XenochordProcessor::MtsStatus::noLibrary:
                    t = "MTS-ESP library not found. Install the free MTS-ESP library (oddsound.com) and reload the plugin."; c = XC::magenta; break;
                case XenochordProcessor::MtsStatus::otherMaster:
                    t = "Another MTS-ESP tuning source is already running. Remove it to use this one."; c = XC::magenta; break;
                default: t = "MTS-ESP starting..."; break;
            }
    }
    {
        const bool synced = proc.hostSynced.load();
        const String st = synced ? "SYNCED TO HOST" : "FREE (HOST STOPPED)";
        if (syncLabel.getText() != st) syncLabel.setText (st, dontSendNotification);
        syncLabel.setColour (Label::textColourId, synced ? XC::teal : XC::dim);
    }
    if (midiStatus.getText() != t) midiStatus.setText (t, dontSendNotification);
    midiStatus.setColour (Label::textColourId, c);
    knobById["bendrange"]->setEnabled (mode == 2);
    knobById["bendrange"]->setAlpha (mode == 2 ? 1.f : 0.35f);
}

void XenochordEditor::setShowSeq (bool seq)
{
    showSeq = seq;
    for (auto* c : synthComps) c->setVisible (! seq);
    stepView.setVisible (seq);
    synthTab.setToggleState (! seq, dontSendNotification);
    seqTab.setToggleState (seq, dontSendNotification);
    if (seq) stepView.refreshControls();
    repaint();
}

void XenochordEditor::timerCallback()
{
    {
        XenochordProcessor::SeqInput in;
        while (proc.popSeqInput (in)) stepView.handleInput (in);
        if (showSeq) stepView.timerTick();
        const bool on = proc.apvts.getRawParameterValue ("stepseq")->load() > 0.5f;
        seqTab.setButtonText (on ? "STEP SEQUENCER  (ON)" : "STEP SEQUENCER");
    }
    updateMidiStatus();
    {
        const int pos = proc.arpStepDisplay.load();
        const int S = (int) proc.apvts.getRawParameterValue ("arpsteps")->load();
        const int H = (int) proc.apvts.getRawParameterValue ("arphits")->load();
        if (pos != arpView.lastPos || S != arpView.lastSteps || H != arpView.lastHits)
        {
            arpView.lastPos = pos; arpView.lastSteps = S; arpView.lastHits = H;
            arpView.repaint();
        }
    }
    const int v = proc.progressionVersion.load();
    const int c = proc.currentChord.load();
    if (v != lastVersion || c != lastChord)
    {
        lastVersion = v; lastChord = c;
        wheel.chordToShow = c >= 0 ? c : progView.selected;
        progView.repaint();
        wheel.repaint();
    }
}

void XenochordEditor::layoutKnobs (Rectangle<int> area, std::initializer_list<Knob*> ks)
{
    const int n = (int) ks.size();
    const int w = area.getWidth() / n;
    int i = 0;
    for (auto* k : ks)
        k->setBounds (area.getX() + i++ * w + (w - 62) / 2, area.getY(), 62, area.getHeight());
}

void XenochordEditor::resized()
{
    sections.clear();
    auto K = [this] (const char* id) { return knobById[id]; };
    auto C = [this] (const char* id) { return comboById[id]; };

    // ---------------- header ----------------
    playBtn.setBounds (getWidth() - 12 - 100, 12, 100, 30);
    generateBtn.setBounds (playBtn.getX() - 10 - 130, 12, 130, 30);

    // ---------------- harmony panel ----------------
    Rectangle<int> harm (12, 56, getWidth() - 24, 300);
    sections.push_back ({ "HARMONY ENGINE", harm, XC::teal });
    auto inner = harm.withTrimmedTop (32).reduced (12, 6);

    auto ctrl = inner.removeFromLeft (370);
    const char* grid[5][2] = { { "tuning", "scale" }, { "root", "length" }, { "voicing", "pattern" },
                               { "rate", "beats" }, { "midimode", nullptr } };
    for (int row = 0; row < 5; ++row)
    {
        auto rr = ctrl.removeFromTop (50).withTrimmedBottom (8);
        auto left = rr.removeFromLeft (rr.getWidth() / 2).withTrimmedRight (6);
        auto right = rr.withTrimmedLeft (6);
        C (grid[row][0])->setBounds (left);
        if (grid[row][1]) C (grid[row][1])->setBounds (right);
        else bassBtn.setBounds (right.withTrimmedTop (14));
    }

    inner.removeFromLeft (14);
    auto wheelArea = inner.removeFromRight (250);
    wheel.setBounds (wheelArea);
    inner.removeFromRight (10);

    auto top = inner.removeFromTop (84);
    layoutKnobs (top.removeFromLeft (220), { K ("complexity"), K ("color"), K ("bpm") });
    inner.removeFromTop (8);
    progView.setBounds (inner);

    // ---------------- arp + MIDI out row ----------------
    {
        const int y = harm.getBottom() + 8, h = 132, wMidi = 300;
        Rectangle<int> arpR (12, y, getWidth() - 24 - wMidi - 8, h);
        Rectangle<int> midR (arpR.getRight() + 8, y, wMidi, h);
        sections.push_back ({ "ARPEGGIATOR", arpR, XC::violet });
        sections.push_back ({ "MIDI OUT", midR, XC::text });

        arpBtn.setBounds (arpR.getRight() - 88, arpR.getY() + 5, 80, 22);
        arpView.setBounds (arpR.getX() + 140, arpR.getY() + 6, jmin (16 * 20, arpR.getWidth() - 260), 20);
        syncLabel.setBounds (arpBtn.getX() - 170, arpR.getY() + 5, 160, 22);

        auto in = arpR.withTrimmedTop (32).reduced (14, 6);
        auto left = in.removeFromLeft (160);
        C ("arpmode")->setBounds (left.removeFromTop (40).withTrimmedBottom (4));
        left.removeFromTop (6);
        C ("arprate")->setBounds (left.removeFromTop (40).withTrimmedBottom (4));
        in.removeFromLeft (8);
        layoutKnobs (in, { K ("arpoct"), K ("arpgate"), K ("arpswing"), K ("arpsteps"), K ("arphits"), K ("arpratchet"), K ("arpchance") });

        synthBtn.setBounds (midR.getRight() - 96, midR.getY() + 5, 88, 22);
        auto mi = midR.withTrimmedTop (32).reduced (12, 6);
        auto kn = mi.removeFromRight (66);
        K ("bendrange")->setBounds (kn.withHeight (jmin (kn.getHeight(), 88)));
        C ("midiout")->setBounds (mi.removeFromTop (40).withTrimmedBottom (4).withTrimmedRight (6));
        midiStatus.setBounds (mi.withTrimmedTop (2).withTrimmedRight (4));
    }

    // ---------------- synth sections ----------------
    const int tabY = harm.getBottom() + 8 + 132 + 6;
    synthTab.setBounds (12, tabY, 90, 24);
    seqTab.setBounds (108, tabY, 170, 24);
    const int y1 = tabY + 30, h = 132, gap = 8;
    stepView.setBounds (12, y1, getWidth() - 24, 2 * h + gap);
    const int y2 = y1 + h + gap;
    const int wSmall = 270, wBig = getWidth() - 24 - 3 * wSmall - 3 * gap;

    auto sec = [&] (const String& title, int x, int y, int w, Colour col, Combo* combo, std::initializer_list<Knob*> ks)
    {
        Rectangle<int> r (x, y, w, h);
        sections.push_back ({ title, r, col, true });
        if (combo) combo->setBounds (r.getRight() - 112, r.getY() + 5, 104, 22);
        layoutKnobs (r.withTrimmedTop (32).reduced (6, 4), ks);
    };

    int x = 12;
    for (int o = 1; o <= 3; ++o)
    {
        String n = "osc" + String (o);
        sec ("OSC " + String (o), x, y1, wSmall, XC::teal, comboById[n + "wave"],
             { knobById[n + "oct"], knobById[n + "semi"], knobById[n + "fine"], knobById[n + "level"] });
        x += wSmall + gap;
    }
    sec ("FILTER", x, y1, wBig, XC::magenta, C ("ftype"), { K ("cutoff"), K ("reso"), K ("drive"), K ("fenv"), K ("keytrk") });

    x = 12;
    sec ("FILTER ENV", x, y2, wSmall, XC::magenta, nullptr, { K ("fea"), K ("fed"), K ("fes"), K ("fer") }); x += wSmall + gap;
    sec ("AMP ENV", x, y2, wSmall, XC::teal, nullptr, { K ("aea"), K ("aed"), K ("aes"), K ("aer") });     x += wSmall + gap;
    sec ("LFO", x, y2, wSmall, XC::violet, C ("lfoshape"), { K ("lforate"), K ("lfopitch"), K ("lfocut") }); x += wSmall + gap;
    sec ("FX / OUT", x, y2, wBig, XC::violet, nullptr, { K ("chorus"), K ("reverb"), K ("master") });
}

void XenochordEditor::paint (Graphics& g)
{
    g.fillAll (XC::bg);

    // subtle background grid
    g.setColour (Colours::white.withAlpha (0.025f));
    for (int x = 0; x < getWidth(); x += 24) g.drawVerticalLine (x, 0, (float) getHeight());
    for (int y = 0; y < getHeight(); y += 24) g.drawHorizontalLine (y, 0, (float) getWidth());

    // title
    {
        Rectangle<float> tr (18, 8, 300, 36);
        g.setGradientFill (ColourGradient (XC::teal, tr.getX(), 0, XC::magenta, tr.getX() + 200, 0, false));
        g.setFont (xfont (28.f, true));
        g.drawText ("XENOCHORD", tr, Justification::centredLeft);
        g.setColour (XC::dim);
        g.setFont (xfont (11.5f));
        g.drawText ("microtonal progression engine  /  3-osc poly synth", Rectangle<float> (200, 16, 360, 24), Justification::centredLeft);
        g.drawText ("click a chord to hear it  -  right-click to re-roll it",
                    Rectangle<float> ((float) getWidth() - 640, 16, 380, 24), Justification::centredRight);
    }

    for (auto& s : sections)
    {
        if (s.synth && showSeq) continue;
        auto r = s.r.toFloat();
        g.setColour (XC::panel);
        g.fillRoundedRectangle (r, 10.f);
        g.setColour (Colours::white.withAlpha (0.05f));
        g.drawRoundedRectangle (r.reduced (0.5f), 10.f, 1.f);

        g.setColour (s.c);
        g.fillRoundedRectangle (r.getX() + 12, r.getY() + 12, 4, 12, 2);
        g.setColour (XC::text);
        g.setFont (xfont (12.f, true));
        g.drawText (s.title, Rectangle<float> (r.getX() + 22, r.getY() + 6, 200, 24), Justification::centredLeft);
    }
}
