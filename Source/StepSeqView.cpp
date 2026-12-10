#include "StepSeqView.h"

using namespace juce;

// ============================================================================
//  StepSeqView
// ============================================================================
StepSeqView::StepSeqView (XenochordProcessor& p) : proc (p)
{
    auto setupBtn = [this] (TextButton& b, Colour c, bool toggle)
    {
        b.setColour (TextButton::buttonOnColourId, c);
        b.setClickingTogglesState (toggle);
        addAndMakeVisible (b);
    };

    for (int i = 0; i < kSeqPatterns; ++i)
    {
        patBtns[i].setButtonText (String (i + 1));
        setupBtn (patBtns[i], XC::teal, false);
        patBtns[i].onClick = [this, i] { setPatternParam (i); };
    }
    setupBtn (seqOnBtn, XC::magenta, true);
    seqOnBtn.setTooltip ("Play uses the step sequencer instead of looping the progression");
    seqOnAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "stepseq", seqOnBtn);
    setupBtn (chainBtn, XC::violet, true);
    chainBtn.setTooltip ("Play all non-empty patterns one after another");
    chainAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "seqchain", chainBtn);
    setupBtn (recBtn, Colour (0xffff5a5a), true);
    recBtn.setTooltip ("While playing, chords you trigger are recorded into the current step");
    recBtn.onClick = [this] { proc.seqRecord = recBtn.getToggleState(); };

    for (auto* b : { &stepStyleBtn, &tieBtn, &fillBtn, &clearBtn })
        setupBtn (*b, XC::violet, false);

    auto label = [this] (Label& l, const String& t)
    {
        l.setText (t, dontSendNotification);
        l.setFont (xfont (10.5f, true));
        l.setColour (Label::textColourId, XC::dim);
        addAndMakeVisible (l);
    };
    label (patLabel, "PATTERN");
    label (lenLabel, "LENGTH");
    label (stepLabel, "STEP");
    label (swingLabel, "SWING");
    label (phraseLabel, "PATTERN PHRASE");
    status.setFont (xfont (11.f));
    status.setColour (Label::textColourId, XC::text.withAlpha (0.8f));
    addAndMakeVisible (status);

    styleBox.addItemList (getPhraseStyleNames(), 1);
    addAndMakeVisible (styleBox);
    addAndMakeVisible (varBox);
    stepLenBox.addItemList (stepLengthNames(), 1);
    addAndMakeVisible (stepLenBox);

    for (auto* s : { &lengthSlider, &swingSlider })
    {
        s->setSliderStyle (Slider::LinearBar);
        s->setColour (Slider::trackColourId, XC::teal.withAlpha (0.45f));
        s->setColour (Slider::backgroundColourId, XC::panelHi);
        s->setColour (Slider::textBoxTextColourId, XC::text);
        s->setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
        addAndMakeVisible (*s);
    }
    lengthSlider.setRange (1, kSeqSteps, 1);
    swingSlider.setRange (0, 75, 1);
    swingSlider.setTextValueSuffix ("%");

    // ---- control callbacks ----
    lengthSlider.onValueChange = [this] { if (! refreshing) { pat().length = (int) lengthSlider.getValue(); selected = jmin (selected, pat().length - 1); changed(); } };
    swingSlider.onValueChange  = [this] { if (! refreshing) { pat().swing = (float) swingSlider.getValue() / 100.f; changed(); } };
    stepLenBox.onChange = [this] { if (! refreshing) { pat().stepLen = stepLenBox.getSelectedItemIndex(); changed(); } };
    // Style/Variation edit the selected step's phrase when it has one (STEP STYLE lit),
    // otherwise the pattern's phrase - like the J-6's STYLE [ON] button.
    styleBox.onChange = [this]
    {
        if (refreshing) return;
        auto& st = pat().steps[selected];
        if (st.style >= 0) { st.style = (int8_t) styleBox.getSelectedItemIndex(); st.var = 0; }
        else               { pat().style = styleBox.getSelectedItemIndex(); pat().var = 0; }
        refreshControls();
        changed();
    };
    varBox.onChange = [this]
    {
        if (refreshing) return;
        auto& st = pat().steps[selected];
        if (st.style >= 0) st.var = (int8_t) varBox.getSelectedItemIndex();
        else               pat().var = varBox.getSelectedItemIndex();
        changed();
    };

    stepStyleBtn.setTooltip ("Give the selected step its own phrase. Steps after it use that phrase until the next step with its own.");
    stepStyleBtn.onClick = [this]
    {
        auto& st = pat().steps[selected];
        if (st.style >= 0) st.style = -1;
        else
        {
            int style, var;
            effectivePhrase (pat(), selected, style, var);   // start from what this step plays now
            st.style = (int8_t) style; st.var = (int8_t) var;
        }
        refreshControls();
        changed();
    };

    tieBtn.setTooltip ("Hold the previous chord through the selected step (like the J-6 HOLD button)");
    tieBtn.onClick = [this]
    {
        setChord (selected, kStepTie);
        selectStep (jmin (selected + 1, pat().length - 1));
    };

    fillBtn.setTooltip ("Fill this pattern with the progression");
    fillBtn.onClick = [this]
    {
        PopupMenu m;
        for (int spc : { 1, 2, 4, 8, 16 })
            m.addItem (spc, "Each chord for " + String (spc) + (spc == 1 ? " step" : " steps"));
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (fillBtn), [this] (int r)
        {
            if (r <= 0) return;
            const auto keepStyle = pat().style, keepVar = pat().var, keepLen = pat().stepLen;
            const auto keepSwing = pat().swing;
            proc.fillPatternFromProgression (editPattern(), r, keepStyle, keepVar);
            pat().stepLen = keepLen; pat().swing = keepSwing;
            selected = 0;
            refreshControls();
            changed();
        });
    };
    clearBtn.setTooltip ("Clear all steps in this pattern");
    clearBtn.onClick = [this]
    {
        for (auto& s : pat().steps) s = SeqStep();
        changed();
    };

    addAndMakeVisible (grid);
    refreshControls();
}

StepSeqView::~StepSeqView() = default;

int StepSeqView::editPattern() const
{
    return jlimit (0, kSeqPatterns - 1, (int) proc.apvts.getRawParameterValue ("seqpattern")->load() - 1);
}

SeqPattern& StepSeqView::pat() { return proc.getSeqBank().p[editPattern()]; }

void StepSeqView::changed()
{
    proc.seqBankChanged();
    grid.repaint();
    status.setText (stepDescription (selected), dontSendNotification);
}

void StepSeqView::setPatternParam (int index)
{
    auto* prm = proc.apvts.getParameter ("seqpattern");
    prm->beginChangeGesture();
    prm->setValueNotifyingHost (prm->convertTo0to1 ((float) (index + 1)));
    prm->endChangeGesture();
    selected = jmin (selected, proc.getSeqBank().p[index].length - 1);
    refreshControls();
}

void StepSeqView::refreshControls()
{
    refreshing = true;
    auto& P = pat();
    lengthSlider.setValue (P.length, dontSendNotification);
    swingSlider.setValue (std::round (P.swing * 100.f), dontSendNotification);
    stepLenBox.setSelectedItemIndex (P.stepLen, dontSendNotification);
    const auto& st = P.steps[jlimit (0, kSeqSteps - 1, selected)];
    const bool own = st.style >= 0;
    const int style = own ? st.style : P.style, var = own ? st.var : P.var;
    styleBox.setSelectedItemIndex (style, dontSendNotification);
    varBox.clear (dontSendNotification);
    const auto& vars = getPhraseStyles()[(size_t) style].vars;
    for (size_t i = 0; i < vars.size(); ++i) varBox.addItem (String ((int) i + 1) + ". " + vars[i].name, (int) i + 1);
    varBox.setSelectedItemIndex (jlimit (0, (int) vars.size() - 1, var), dontSendNotification);
    stepStyleBtn.setToggleState (own, dontSendNotification);
    phraseLabel.setText (own ? "STEP " + String (selected + 1) + " PHRASE" : "PATTERN PHRASE", dontSendNotification);
    phraseLabel.setColour (Label::textColourId, own ? XC::violet : XC::dim);
    refreshing = false;
    lastEditPat = editPattern();
    status.setText (stepDescription (selected), dontSendNotification);
    grid.repaint();
}

void StepSeqView::selectStep (int s)
{
    selected = jlimit (0, kSeqSteps - 1, s);
    refreshControls();
}

void StepSeqView::setChord (int step, int chord)
{
    if (step < 0 || step >= kSeqSteps) return;
    if (step >= pat().length) pat().length = step + 1;
    pat().steps[step].chord = (int8_t) chord;
    lengthSlider.setValue (pat().length, dontSendNotification);
    changed();
}

Colour StepSeqView::chordColour (int i)
{
    return Colour::fromHSV (std::fmod (0.47f + i * 0.125f, 1.f), 0.55f, 0.95f, 1.f);
}

String StepSeqView::chordName (int i) const
{
    const auto& prog = proc.getUIProgression();
    if (prog.length <= 0) return String (i + 1);
    return prog.chords[i % prog.length].name;
}

String StepSeqView::stepDescription (int s) const
{
    auto& P = const_cast<StepSeqView*> (this)->pat();
    String d = "Step " + String (s + 1) + ":  ";
    const auto& st = P.steps[s];
    if (st.chord >= 0)         d << chordName (st.chord) << " (chord " << String ((int) st.chord + 1) << ")";
    else if (st.chord == kStepTie) d << "tie (holds the previous chord)";
    else                       d << "rest";
    int style, var;
    effectivePhrase (P, s, style, var);
    const auto& S = getPhraseStyles()[(size_t) style];
    d << "   |   Phrase: " << String (S.name) << " / " << String (S.vars[(size_t) var].name);
    d << (st.style >= 0 ? " (this step)" : " (inherited)");
    if (st.oct != 0) d << "   |   Octave " << (st.oct > 0 ? "+" : "") << String ((int) st.oct);
    d << "      Click a chord card to enter it here. Right-click a step for more.";
    return d;
}

void StepSeqView::chordCardClicked (int chordIndex)
{
    if (proc.apvts.getRawParameterValue ("play")->load() > 0.5f) return;   // stopped: step entry
    setChord (selected, chordIndex);
    selectStep (selected + 1 < kSeqSteps ? selected + 1 : selected);
}

void StepSeqView::handleInput (const XenochordProcessor::SeqInput& in)
{
    if (in.step >= 0 && in.pattern >= 0)    // recorded during playback
    {
        auto& P = proc.getSeqBank().p[in.pattern];
        if (in.step < P.length) P.steps[in.step].chord = (int8_t) in.chord;
        changed();
        return;
    }
    if (isShowing()) chordCardClicked (in.chord);
}

void StepSeqView::timerTick()
{
    if (editPattern() != lastEditPat) refreshControls();
    const int ps = proc.seqStepDisplay.load(), pp = proc.seqPatternDisplay.load();
    const int v = proc.progressionVersion.load();
    if (ps != lastPlayStep || pp != lastPlayPat || v != lastVersion)
    {
        lastPlayStep = ps; lastPlayPat = pp; lastVersion = v;
        grid.repaint();
        for (int i = 0; i < kSeqPatterns; ++i) patBtns[i].repaint();
    }
    const bool rec = proc.seqRecord.load();
    if (recBtn.getToggleState() != rec) recBtn.setToggleState (rec, dontSendNotification);

    const int ep = editPattern();
    for (int i = 0; i < kSeqPatterns; ++i)
    {
        const bool playingThis = ps >= 0 && pp == i;
        patBtns[i].setToggleState (i == ep, dontSendNotification);
        patBtns[i].setColour (TextButton::buttonOnColourId, XC::teal);
        patBtns[i].setColour (TextButton::textColourOffId,
                              playingThis ? XC::teal : (proc.getSeqBank().p[i].isEmpty() ? XC::dim : XC::text));
    }
}

void StepSeqView::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (XC::panel);
    g.fillRoundedRectangle (r, 10.f);
    g.setColour (Colours::white.withAlpha (0.05f));
    g.drawRoundedRectangle (r.reduced (0.5f), 10.f, 1.f);
    g.setColour (XC::magenta);
    g.fillRoundedRectangle (r.getX() + 12, r.getY() + 12, 4, 12, 2);
    g.setColour (XC::text);
    g.setFont (xfont (12.f, true));
    g.drawText ("STEP SEQUENCER", Rectangle<float> (22, 6, 200, 24), Justification::centredLeft);
    g.setColour (XC::dim);
    g.setFont (xfont (11.f));
    g.drawText ("J-6 style: chords per step, ties and a phrase (style + variation) that plays each chord",
                Rectangle<float> (150, 6, 520, 24), Justification::centredLeft);
}

void StepSeqView::resized()
{
    const int W = getWidth(), H = getHeight();
    seqOnBtn.setBounds (W - 12 - 110, 5, 110, 22);
    recBtn.setBounds (seqOnBtn.getX() - 6 - 56, 5, 56, 22);
    chainBtn.setBounds (recBtn.getX() - 6 - 66, 5, 66, 22);

    // left column
    int x = 14, y = 36;
    patLabel.setBounds (x, y, 200, 14); y += 15;
    for (int i = 0; i < kSeqPatterns; ++i)
        patBtns[i].setBounds (x + (i % 4) * 52, y + (i / 4) * 28, 48, 24);
    y += 60;
    lenLabel.setBounds (x, y, 60, 22);   lengthSlider.setBounds (x + 60, y, 144, 22); y += 28;
    stepLabel.setBounds (x, y, 60, 22);  stepLenBox.setBounds (x + 60, y, 144, 22);  y += 28;
    swingLabel.setBounds (x, y, 60, 22); swingSlider.setBounds (x + 60, y, 144, 22);

    // phrase strip + grid
    const int gx = 236;
    y = 36;
    phraseLabel.setBounds (gx, y - 1, 110, 26);
    styleBox.setBounds (gx + 112, y, 130, 24);
    varBox.setBounds (styleBox.getRight() + 6, y, 180, 24);
    stepStyleBtn.setBounds (varBox.getRight() + 10, y, 96, 24);
    clearBtn.setBounds (W - 12 - 60, y, 60, 24);
    fillBtn.setBounds (clearBtn.getX() - 6 - 56, y, 56, 24);
    tieBtn.setBounds (fillBtn.getX() - 6 - 50, y, 50, 24);

    grid.setBounds (gx, 68, W - gx - 12, H - 68 - 24);
    status.setBounds (gx - 4, H - 22, W - gx - 8, 18);
}

void StepSeqView::showStepMenu (int s)
{
    selectStep (s);
    auto& P = pat();
    const auto& st = P.steps[s];
    PopupMenu chords;
    const int L = jmax (1, proc.getUIProgression().length);
    for (int i = 0; i < L; ++i) chords.addItem (100 + i, String (i + 1) + ".  " + chordName (i), true, st.chord == i);
    chords.addSeparator();
    chords.addItem (98, "Tie (hold previous chord)", s > 0, st.chord == kStepTie);
    chords.addItem (99, "Rest (empty)", true, st.chord == kStepEmpty);

    PopupMenu phrase;
    phrase.addItem (199, "Inherit (no phrase on this step)", true, st.style < 0);
    phrase.addSeparator();
    const auto& S = getPhraseStyles();
    for (int a = 0; a < (int) S.size(); ++a)
    {
        PopupMenu sub;
        for (int b = 0; b < (int) S[(size_t) a].vars.size(); ++b)
            sub.addItem (200 + a * 10 + b, S[(size_t) a].vars[(size_t) b].name, true, st.style == a && st.var == b);
        phrase.addSubMenu (S[(size_t) a].name, sub, true, nullptr, st.style == a);
    }

    PopupMenu octave;
    for (int o = -2; o <= 2; ++o) octave.addItem (300 + o + 2, (o > 0 ? "+" : "") + String (o), true, st.oct == o);

    PopupMenu fill;
    for (int spc : { 1, 2, 4, 8, 16 }) fill.addItem (500 + spc, "Each chord for " + String (spc) + (spc == 1 ? " step" : " steps"));

    PopupMenu m;
    m.addSectionHeader ("Step " + String (s + 1));
    m.addSubMenu ("Chord", chords);
    m.addSubMenu ("Phrase", phrase);
    m.addSubMenu ("Octave", octave);
    m.addSeparator();
    m.addItem (401, "Copy step");
    m.addItem (402, "Paste step", hasClipStep);
    m.addItem (403, "Insert empty step here");
    m.addItem (404, "Delete step (shift left)");
    m.addSeparator();
    m.addSectionHeader ("Pattern " + String (editPattern() + 1));
    m.addItem (410, "Duplicate (double the length)", P.length <= kSeqSteps / 2);
    m.addItem (411, "Copy pattern");
    m.addItem (412, "Paste pattern", hasClipPattern);
    m.addSubMenu ("Fill from progression", fill);
    m.addItem (413, "Clear pattern");

    m.showMenuAsync (PopupMenu::Options(), [this, s] (int r)
    {
        if (r <= 0) return;
        auto& P = pat();
        auto& st = P.steps[s];
        if (r >= 100 && r < 108)      setChord (s, r - 100);
        else if (r == 98)             setChord (s, kStepTie);
        else if (r == 99)             setChord (s, kStepEmpty);
        else if (r == 199)            { st.style = -1; refreshControls(); changed(); }
        else if (r >= 200 && r < 300) { st.style = (int8_t) ((r - 200) / 10); st.var = (int8_t) ((r - 200) % 10); refreshControls(); changed(); }
        else if (r >= 300 && r < 305) { st.oct = (int8_t) (r - 302); changed(); }
        else if (r == 401)            { clipStep = st; hasClipStep = true; }
        else if (r == 402)            { st = clipStep; refreshControls(); changed(); }
        else if (r == 403)
        {
            for (int i = kSeqSteps - 1; i > s; --i) P.steps[i] = P.steps[i - 1];
            P.steps[s] = SeqStep();
            P.length = jmin (kSeqSteps, P.length + 1);
            refreshControls(); changed();
        }
        else if (r == 404)
        {
            for (int i = s; i < kSeqSteps - 1; ++i) P.steps[i] = P.steps[i + 1];
            P.steps[kSeqSteps - 1] = SeqStep();
            P.length = jmax (1, P.length - 1);
            refreshControls(); changed();
        }
        else if (r == 410)
        {
            for (int i = 0; i < P.length; ++i) P.steps[P.length + i] = P.steps[i];
            P.length *= 2;
            refreshControls(); changed();
        }
        else if (r == 411)            { clipPattern = P; hasClipPattern = true; }
        else if (r == 412)            { P = clipPattern; refreshControls(); changed(); }
        else if (r == 413)            { for (auto& x : P.steps) x = SeqStep(); changed(); }
        else if (r > 500 && r <= 516)
        {
            const auto keepLen = P.stepLen; const auto keepSwing = P.swing;
            proc.fillPatternFromProgression (editPattern(), r - 500, P.style, P.var);
            pat().stepLen = keepLen; pat().swing = keepSwing;
            refreshControls(); changed();
        }
    });
}

// ============================================================================
//  StepGrid
// ============================================================================
Rectangle<float> StepGrid::cellBounds (int i) const
{
    const float groupGap = 6.f;
    const float cw = (getWidth() - 3 * groupGap) / 16.f;
    const float ch = getHeight() / 4.f;
    const int col = i % 16, row = i / 16;
    return { col * cw + (col / 4) * groupGap, row * ch, cw, ch };
}

int StepGrid::cellAt (Point<int> pt) const
{
    for (int i = 0; i < kSeqSteps; ++i)
        if (cellBounds (i).contains (pt.toFloat())) return i;
    return -1;
}

void StepGrid::paint (Graphics& g)
{
    auto& P = owner.pat();
    const int playStep = owner.proc.seqStepDisplay.load();
    const bool playingThis = playStep >= 0 && owner.proc.seqPatternDisplay.load() == owner.editPattern();

    for (int i = 0; i < kSeqSteps; ++i)
    {
        auto r = cellBounds (i).reduced (2.f);
        const bool inRange = i < P.length;
        const auto& st = P.steps[i];

        g.setColour (inRange ? XC::panelHi : XC::bg.brighter (0.06f));
        g.fillRoundedRectangle (r, 5.f);

        if (inRange)
        {
            int src = i;
            const int ch = effectiveChord (P, i, &src);
            if (st.chord >= 0)
            {
                auto c = StepSeqView::chordColour (st.chord);
                g.setColour (c.withAlpha (0.26f));
                g.fillRoundedRectangle (r, 5.f);
                g.setColour (c);
                g.fillRoundedRectangle (r.withWidth (3.f), 1.5f);
                g.setFont (xfont (14.f, true));
                g.drawText (String (st.chord + 1), r.reduced (7, 3), Justification::topLeft);
                g.setColour (XC::text);
                g.setFont (xfont (10.f));
                g.drawFittedText (owner.chordName (st.chord), r.reduced (5, 3).toNearestInt(), Justification::bottomLeft, 1, 0.7f);
            }
            else if (st.chord == kStepTie && ch >= 0)
            {
                auto c = StepSeqView::chordColour (ch);
                g.setColour (c.withAlpha (0.12f));
                g.fillRoundedRectangle (r.expanded (2.f, 0), 5.f);
                g.setColour (c.withAlpha (0.8f));
                g.fillRoundedRectangle (r.getX() - 3, r.getCentreY() - 2, r.getWidth() * 0.85f + 3, 4.f, 2.f);
            }
            else
            {
                g.setColour (XC::dim.withAlpha (0.5f));
                g.fillEllipse (r.getCentreX() - 2, r.getCentreY() - 2, 4, 4);
            }

            if (st.style >= 0)   // step phrase override tag
            {
                const auto& S = getPhraseStyles()[(size_t) st.style];
                g.setColour (XC::violet);
                g.setFont (xfont (9.f, true));
                g.drawText (String (S.name.substr (0, 3)) + String (st.var + 1), r.reduced (4, 3), Justification::topRight);
            }
            if (st.oct != 0)
            {
                g.setColour (st.oct > 0 ? XC::teal : XC::magenta);
                g.setFont (xfont (9.f, true));
                g.drawText ((st.oct > 0 ? "+" : "") + String (st.oct), r.reduced (4, 3), Justification::bottomRight);
            }
        }

        if (playingThis && i == playStep)
        {
            g.setColour (XC::teal.withAlpha (0.25f));
            g.fillRoundedRectangle (r, 5.f);
            g.setColour (XC::teal);
            g.drawRoundedRectangle (r, 5.f, 2.f);
        }
        else if (i == owner.selected)
        {
            g.setColour (XC::violet);
            g.drawRoundedRectangle (r, 5.f, 2.f);
        }
    }
}

void StepGrid::mouseDown (const MouseEvent& e)
{
    const int i = cellAt (e.getPosition());
    if (i < 0) return;
    grabKeyboardFocus();
    if (e.mods.isPopupMenu()) { owner.showStepMenu (i); return; }
    owner.selectStep (i);
    dragSource = i; lastPainted = i;
    // audition the chord at this step while the mouse is held (when stopped)
    const int ch = effectiveChord (owner.pat(), i);
    if (ch >= 0 && owner.proc.apvts.getRawParameterValue ("play")->load() < 0.5f) owner.proc.setAudition (ch);
}

void StepGrid::mouseDrag (const MouseEvent& e)
{
    const int i = cellAt (e.getPosition());
    if (i < 0 || dragSource < 0 || i == lastPainted || i == dragSource) return;
    // drag from a filled step to paint its chord across other steps
    const auto src = owner.pat().steps[dragSource].chord;
    if (src == kStepEmpty) return;
    owner.setChord (i, src);
    lastPainted = i;
}

void StepGrid::mouseUp (const MouseEvent&)
{
    owner.proc.setAudition (-1);
    dragSource = -1;
}

void StepGrid::mouseDoubleClick (const MouseEvent& e)
{
    const int i = cellAt (e.getPosition());
    if (i >= 0) { owner.pat().steps[i] = SeqStep(); owner.changed(); }
}

void StepGrid::mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w)
{
    const int i = cellAt (e.getPosition());
    if (i < 0) return;
    // cycle: rest -> chord 1..L -> tie -> rest
    const int L = jmax (1, owner.proc.getUIProgression().length);
    int v = owner.pat().steps[i].chord;
    int idx = v == kStepEmpty ? 0 : v == kStepTie ? L + 1 : v + 1;
    idx = (idx + (w.deltaY > 0 ? 1 : -1) + L + 2) % (L + 2);
    owner.selectStep (i);
    owner.setChord (i, idx == 0 ? kStepEmpty : idx == L + 1 ? kStepTie : idx - 1);
}

bool StepGrid::keyPressed (const KeyPress& k)
{
    const int s = owner.selected;
    const auto c = k.getTextCharacter();
    if (c >= '1' && c <= '8') { owner.setChord (s, c - '1'); owner.selectStep (jmin (s + 1, kSeqSteps - 1)); return true; }
    if (c == 't' || c == 'T') { owner.setChord (s, kStepTie); owner.selectStep (jmin (s + 1, kSeqSteps - 1)); return true; }
    if (k == KeyPress::deleteKey || k == KeyPress::backspaceKey) { owner.pat().steps[s] = SeqStep(); owner.changed(); return true; }
    if (k == KeyPress::leftKey)  { owner.selectStep (s - 1); return true; }
    if (k == KeyPress::rightKey) { owner.selectStep (s + 1); return true; }
    if (k == KeyPress::upKey)    { owner.selectStep (s - 16); return true; }
    if (k == KeyPress::downKey)  { owner.selectStep (s + 16); return true; }
    if (c == '+' || c == '=') { auto& o = owner.pat().steps[s].oct; o = (int8_t) jmin (2, o + 1); owner.changed(); return true; }
    if (c == '-')             { auto& o = owner.pat().steps[s].oct; o = (int8_t) jmax (-2, o - 1); owner.changed(); return true; }
    return false;
}
