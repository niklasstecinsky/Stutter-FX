#include "PluginEditor.h"

namespace Palette
{
    const juce::Colour bg      { 0xff121318 };
    const juce::Colour panel   { 0xff1c1e26 };
    const juce::Colour raised  { 0xff262935 };
    const juce::Colour accent  { 0xffff5c39 };  // Stutter
    const juce::Colour accent2 { 0xff3ec5ff };  // Tape
    const juce::Colour text    { 0xffeceef4 };
    const juce::Colour dim     { 0xff8a8e9e };
}

namespace
{
    juce::String beatsToName (float beats, int rateIndex)
    {
        if (juce::isPositiveAndBelow (rateIndex, StutterFXAudioProcessor::rateNames.size()))
            return StutterFXAudioProcessor::rateNames[rateIndex];
        const int denom = juce::roundToInt (4.0f / beats);
        return "1/" + juce::String (denom);
    }
}

//==============================================================================
StutterLookAndFeel::StutterLookAndFeel()
{
    setColour (juce::Slider::textBoxTextColourId, Palette::text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxHighlightColourId, Palette::accent.withAlpha (0.4f));
    setColour (juce::Label::textColourId, Palette::dim);
    setColour (juce::ComboBox::backgroundColourId, Palette::raised);
    setColour (juce::ComboBox::outlineColourId, juce::Colours::white.withAlpha (0.08f));
    setColour (juce::ComboBox::textColourId, Palette::text);
    setColour (juce::ComboBox::arrowColourId, Palette::accent);
    setColour (juce::PopupMenu::backgroundColourId, Palette::raised);
    setColour (juce::PopupMenu::textColourId, Palette::text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, Palette::accent);
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
    setColour (juce::TextButton::buttonColourId, Palette::raised);
    setColour (juce::TextButton::buttonOnColourId, Palette::accent);
    setColour (juce::TextButton::textColourOffId, Palette::text);
    setColour (juce::TextButton::textColourOnId, juce::Colours::white);
    setColour (juce::TooltipWindow::backgroundColourId, Palette::raised.brighter (0.1f));
    setColour (juce::TooltipWindow::textColourId, Palette::text);
    setColour (juce::TooltipWindow::outlineColourId, Palette::accent.withAlpha (0.5f));
}

void StutterLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                           float startAngle, float endAngle, juce::Slider& s)
{
    auto bounds = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (5.0f);
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) / 2.0f;
    const auto centre = bounds.getCentre();
    const float angle = startAngle + pos * (endAngle - startAngle);
    const bool bipolar = s.getProperties()["bipolar"];
    const float originAngle = bipolar ? (startAngle + endAngle) * 0.5f : startAngle;
    const float thickness = 4.0f;
    const auto stroke = juce::PathStrokeType (thickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
    const auto col = s.isEnabled() ? Palette::accent : Palette::dim.withAlpha (0.5f);

    juce::Path track;
    track.addCentredArc (centre.x, centre.y, radius, radius, 0.0f, startAngle, endAngle, true);
    g.setColour (Palette::raised.brighter (0.12f));
    g.strokePath (track, stroke);

    if (std::abs (angle - originAngle) > 0.01f)
    {
        juce::Path value;
        value.addCentredArc (centre.x, centre.y, radius, radius, 0.0f,
                             juce::jmin (originAngle, angle), juce::jmax (originAngle, angle), true);
        g.setColour (col);
        g.strokePath (value, stroke);
    }

    const float inner = radius - 8.0f;
    g.setGradientFill (juce::ColourGradient (Palette::raised.brighter (0.15f), centre.x, centre.y - inner,
                                             Palette::panel, centre.x, centre.y + inner, false));
    g.fillEllipse (centre.x - inner, centre.y - inner, inner * 2.0f, inner * 2.0f);

    juce::Path pointer;
    pointer.addRoundedRectangle (-1.5f, -inner + 4.0f, 3.0f, inner * 0.45f, 1.5f);
    g.setColour (s.isEnabled() ? Palette::text : Palette::dim);
    g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (centre));
}

void StutterLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&,
                                               bool highlighted, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.5f);
    const auto accent = b.findColour (juce::TextButton::buttonOnColourId);
    const bool on = b.getToggleState();
    const float corner = juce::jmin (10.0f, r.getHeight() * 0.25f);

    auto c = on ? accent : Palette::raised;
    if (highlighted) c = c.brighter (0.08f);
    if (down)        c = c.darker (0.2f);
    g.setColour (c);
    g.fillRoundedRectangle (r, corner);

    if (b.getClickingTogglesState())
    {
        if (on)
        {
            g.setColour (accent.withAlpha (0.25f));
            g.drawRoundedRectangle (r.expanded (1.0f), corner + 1.0f, 3.0f);
        }
        g.setColour (accent.withAlpha (on ? 1.0f : 0.55f));
        g.drawRoundedRectangle (r, corner, 2.0f);
    }
}

void StutterLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    const float size = juce::jlimit (12.0f, 24.0f, (float) b.getHeight() * 0.22f);
    g.setFont (juce::FontOptions (size, juce::Font::bold));
    g.setColour (b.getToggleState() ? juce::Colours::white : Palette::text);
    g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (4), juce::Justification::centred, 2);
}

void StutterLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    auto r = juce::Rectangle<float> (0.0f, 0.0f, (float) w, (float) h).reduced (0.5f);
    g.setColour (box.findColour (juce::ComboBox::backgroundColourId).withMultipliedAlpha (box.isEnabled() ? 1.0f : 0.5f));
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (box.findColour (juce::ComboBox::outlineColourId));
    g.drawRoundedRectangle (r, 5.0f, 1.0f);

    juce::Path arrow;
    const float ax = (float) w - 14.0f, ay = (float) h * 0.5f;
    arrow.startNewSubPath (ax - 4.0f, ay - 2.0f);
    arrow.lineTo (ax, ay + 2.0f);
    arrow.lineTo (ax + 4.0f, ay - 2.0f);
    g.setColour (box.isEnabled() ? Palette::accent : Palette::dim);
    g.strokePath (arrow, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

juce::Font StutterLookAndFeel::getComboBoxFont (juce::ComboBox&) { return juce::FontOptions (14.0f); }
juce::Font StutterLookAndFeel::getPopupMenuFont()                { return juce::FontOptions (14.0f); }

//==============================================================================
void StutterDisplay::tick()
{
    auto& ui = proc.ui;
    for (size_t i = 0; i < peaks.size(); ++i)
        peaks[i] = ui.peaks[i].load (std::memory_order_relaxed);
    playFrac = ui.playFrac.load();
    loopFrac = ui.loopFrac.load();

    const int rep = ui.repeat.load();
    if (rep != lastRepeat && ui.stutterActive.load())
        flash = 1.0f;
    lastRepeat = rep;
    flash *= 0.8f;
    repaint();
}

void StutterDisplay::paint (juce::Graphics& g)
{
    auto& ui = proc.ui;
    auto r = getLocalBounds().toFloat();
    g.setColour (Palette::panel);
    g.fillRoundedRectangle (r, 10.0f);

    auto wave = r.reduced (14.0f, 30.0f).withTrimmedBottom (-6.0f);
    const bool stuttering = ui.stutterActive.load();
    const bool tape = ui.tapeActive.load();
    const bool pending = ui.pending.load();

    // Rasterlinien (16 Teile des Schnipsels)
    g.setColour (juce::Colours::white.withAlpha (0.04f));
    for (int i = 1; i < 16; ++i)
    {
        const float x = wave.getX() + wave.getWidth() * (float) i / 16.0f;
        g.drawVerticalLine ((int) x, wave.getY(), wave.getBottom());
    }
    g.setColour (juce::Colours::white.withAlpha (0.08f));
    g.drawHorizontalLine ((int) wave.getCentreY(), wave.getX(), wave.getRight());

    // Wellenform des aufgenommenen Schnipsels
    float maxPeak = 0.0f;
    for (auto p : peaks) maxPeak = juce::jmax (maxPeak, p);

    if (maxPeak > 1.0e-4f)
    {
        const float norm = 1.0f / juce::jmax (0.25f, maxPeak);
        const float bw = wave.getWidth() / (float) peaks.size();
        for (size_t i = 0; i < peaks.size(); ++i)
        {
            const float frac = (float) i / (float) peaks.size();
            const float hgt = juce::jmax (1.0f, peaks[i] * norm * wave.getHeight() * 0.5f);
            const bool inLoop = frac < loopFrac;
            auto c = inLoop ? Palette::accent : Palette::dim.withAlpha (0.35f);
            if (! stuttering) c = c.withMultipliedAlpha (0.45f);
            g.setColour (c);
            g.fillRoundedRectangle (wave.getX() + (float) i * bw + 0.5f, wave.getCentreY() - hgt,
                                    juce::jmax (1.0f, bw - 1.0f), hgt * 2.0f, 1.0f);
        }

        if (stuttering)
        {
            const float x = wave.getX() + wave.getWidth() * juce::jlimit (0.0f, 1.0f, playFrac);
            g.setColour (juce::Colours::white);
            g.fillRect (x - 1.0f, wave.getY() - 4.0f, 2.0f, wave.getHeight() + 8.0f);
        }
    }
    else
    {
        g.setColour (Palette::dim);
        g.setFont (juce::FontOptions (13.0f));
        g.drawFittedText ("Click STUTTER, automate it, or play MIDI notes:  C 1/4 \xc2\xb7 D 1/8 \xc2\xb7 E 1/16 \xc2\xb7 "
                          "F 1/32 \xc2\xb7 G 1/64 \xc2\xb7 A 1/8T \xc2\xb7 B 1/16T \xc2\xb7 D# 1/2 \xc2\xb7 F# Panel \xc2\xb7 C# Tape Stop",
                          wave.toNearestInt(), juce::Justification::centred, 2);
    }

    // Kopfzeile in der Anzeige
    auto top = r.reduced (14.0f, 6.0f).removeFromTop (22.0f);
    g.setFont (juce::FontOptions (16.0f, juce::Font::bold));
    g.setColour (stuttering ? Palette::accent.interpolatedWith (juce::Colours::white, flash) : Palette::text);
    g.drawText (beatsToName (ui.rateBeats.load(), ui.rateIndex.load()), top, juce::Justification::centredLeft);

    juce::String status = "READY";
    auto statusColour = Palette::dim;
    if (tape)            { status = "TAPE STOP " + juce::String (juce::roundToInt (ui.tapeProgress.load() * 100.0f)) + "%"; statusColour = Palette::accent2; }
    else if (stuttering) { status = "REPEAT " + juce::String (ui.repeat.load()); statusColour = Palette::accent; }
    else if (pending)    { status = "WAITING FOR GRID"; statusColour = Palette::text; }
    g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    g.setColour (statusColour);
    g.drawText (status, top, juce::Justification::centredRight);

    auto bottom = r.reduced (14.0f, 6.0f).removeFromBottom (18.0f);
    g.setFont (juce::FontOptions (12.0f));
    g.setColour (Palette::dim);
    juce::String info = juce::String (ui.bpm.load(), 1) + " BPM  \xc2\xb7  " + (ui.hostPlaying.load() ? "PLAYING" : "STOPPED");
    const int note = ui.midiNote.load();
    if (note >= 0)
        info << "  \xc2\xb7  MIDI " << juce::MidiMessage::getMidiNoteName (note, true, true, 4);
    g.drawText (info, bottom, juce::Justification::centredLeft);
}

//==============================================================================
StutterFXAudioProcessorEditor::StutterFXAudioProcessorEditor (StutterFXAudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    content.setBounds (0, 0, baseWidth, baseHeight);
    content.addAndMakeVisible (display);

    // Performance-Buttons
    stutterButton.setClickingTogglesState (true);
    stutterButton.setTooltip ("Engage the stutter. FL Studio: click it, then Tools > Last tweaked > Create automation clip "
                              "(or Link to controller for a pad).");
    content.addAndMakeVisible (stutterButton);
    stutterAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "stutter", stutterButton);

    tapeButton.setClickingTogglesState (true);
    tapeButton.setColour (juce::TextButton::buttonOnColourId, Palette::accent2);
    tapeButton.setTooltip ("Slows the audio down to a halt like a stopping turntable. MIDI: C#");
    content.addAndMakeVisible (tapeButton);
    tapeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "tape", tapeButton);

    // Presets
    for (int i = 0; i < proc.getNumPrograms(); ++i)
        presetBox.addItem (proc.getProgramName (i), i + 1);
    presetBox.setJustificationType (juce::Justification::centred);
    presetBox.setTooltip ("Factory presets");
    presetBox.onChange = [this]
    {
        const int idx = presetBox.getSelectedItemIndex();
        if (idx >= 0) proc.loadFactoryPreset (idx);
    };
    auto step = [this] (int d)
    {
        const int n = proc.getNumPrograms();
        proc.loadFactoryPreset ((proc.getCurrentProgram() + d + n) % n);
        refreshPresetBox();
    };
    prevPreset.onClick = [step] { step (-1); };
    nextPreset.onClick = [step] { step (+1); };
    for (auto* c : { (juce::Component*) &presetBox, (juce::Component*) &prevPreset, (juce::Component*) &nextPreset })
        content.addAndMakeVisible (c);
    refreshPresetBox();

    // Regler
    setupChoice (rate, "rate", "RATE", "Length of the repeated slice, synced to the project tempo.");
    setupChoice (roll, "roll", "ROLL", "Build-up: halves the slice length after every chosen period (1/8 > 1/16 > 1/32 ...).");
    setupChoice (reverse, "reverse", "REVERSE", "Play repeats backwards: always, every second repeat, or randomly.");
    setupChoice (quantize, "quantize", "QUANTIZE", "Waits for the next grid line before starting (needs the song to play).");
    setupChoice (mode, "mode", "MODE", "Manual: button/automation/MIDI only. Auto: rolls the dice on every grid step.");
    setupChoice (interval, "interval", "AUTO LENGTH", "Grid for Auto mode. Each step stutters with the chosen Chance.");
    setupChoice (tapeLen, "tapeLen", "TAPE LENGTH", "How long the tape stop takes to come to a halt.");

    setupKnob (gate, "gate", "GATE", "Audible portion of each slice. Low values give choppy, gated repeats.");
    setupKnob (decay, "decay", "DECAY", "Each repeat gets quieter by this amount.");
    setupKnob (pitch, "pitch", "PITCH", "Pitch of the repeats in semitones (resampling, like a sampler).");
    setupKnob (pitchStep, "pitchStep", "PITCH STEP", "Pitch change per repeat: positive = riser, negative = dive.");
    setupKnob (spread, "spread", "SPREAD", "Alternates repeats between left and right.");
    setupKnob (chance, "chance", "CHANCE", "Probability that an Auto step stutters.");
    setupKnob (variation, "variation", "VARIATION", "Randomly picks a neighbouring rate for each new stutter.");
    setupKnob (tone, "tone", "TONE", "Filter for the repeats: left = low-pass, right = high-pass.");
    setupKnob (mix, "mix", "MIX", "Blend between the original signal and the stutter.");
    setupKnob (output, "output", "OUTPUT", "Output level.");
    for (auto* k : { &pitch, &pitchStep, &tone })
        k->slider.getProperties().set ("bipolar", true);

    // Größe & Skalierung
    setResizable (true, true);
    setResizeLimits (baseWidth * 6 / 10, baseHeight * 6 / 10, baseWidth * 2, baseHeight * 2);
    getConstrainer()->setFixedAspectRatio ((double) baseWidth / (double) baseHeight);
    setSize (baseWidth, baseHeight);

    startTimerHz (60);
}

StutterFXAudioProcessorEditor::~StutterFXAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void StutterFXAudioProcessorEditor::setupKnob (Knob& k, const juce::String& id, const juce::String& name, const juce::String& tip)
{
    k.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 90, 20);
    k.slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    k.slider.setColour (juce::Slider::textBoxTextColourId, Palette::text);
    k.slider.setTooltip (tip);
    content.addAndMakeVisible (k.slider);
    k.label.setText (name, juce::dontSendNotification);
    k.label.setJustificationType (juce::Justification::centred);
    k.label.setFont (juce::FontOptions (12.0f, juce::Font::bold));
    content.addAndMakeVisible (k.label);
    k.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, k.slider);

    if (auto* param = proc.apvts.getParameter (id))
        k.slider.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
}

void StutterFXAudioProcessorEditor::setupChoice (Choice& c, const juce::String& id, const juce::String& name, const juce::String& tip)
{
    if (auto* param = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (id)))
        c.box.addItemList (param->choices, 1);
    c.box.setJustificationType (juce::Justification::centred);
    c.box.setTooltip (tip);
    content.addAndMakeVisible (c.box);
    c.label.setText (name, juce::dontSendNotification);
    c.label.setJustificationType (juce::Justification::centredLeft);
    c.label.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    c.label.setBorderSize ({ 0, 2, 0, 0 });
    content.addAndMakeVisible (c.label);
    c.attachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, id, c.box);
}

void StutterFXAudioProcessorEditor::refreshPresetBox()
{
    presetBox.setSelectedItemIndex (proc.getCurrentProgram(), juce::dontSendNotification);
}

void StutterFXAudioProcessorEditor::timerCallback()
{
    refreshUi();
}

void StutterFXAudioProcessorEditor::refreshUi()
{
    display.tick();

    const bool autoMode = mode.box.getSelectedItemIndex() == 1;
    chance.slider.setEnabled (autoMode);
    interval.box.setEnabled (autoMode);

    if (presetBox.getSelectedItemIndex() != proc.getCurrentProgram())
        refreshPresetBox();

    juce::String newStatus = "IDLE";
    bool active = false;
    if (proc.ui.tapeActive.load())         { newStatus = "TAPE STOP"; active = true; }
    else if (proc.ui.stutterActive.load()) { newStatus = "STUTTERING"; active = true; }
    else if (proc.ui.pending.load())       { newStatus = "ARMED"; active = true; }

    if (newStatus != statusText || active != statusActive)
    {
        statusText = newStatus;
        statusActive = active;
        repaint();
    }
}

void StutterFXAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (Palette::bg);
    g.addTransform (content.getTransform());

    // Kopfzeile
    auto header = juce::Rectangle<int> (0, 0, baseWidth, 64).reduced (20, 0);
    g.setFont (juce::FontOptions (26.0f, juce::Font::bold));
    g.setColour (Palette::text);
    g.drawText ("STUTTER", header, juce::Justification::centredLeft);
    g.setColour (Palette::accent);
    g.drawText ("FX", header.withTrimmedLeft (118), juce::Justification::centredLeft);
    g.setColour (Palette::dim);
    g.setFont (juce::FontOptions (11.0f));
    g.drawText ("v" JucePlugin_VersionString, header.withTrimmedLeft (156).translated (0, 4), juce::Justification::centredLeft);

    // Status-LED
    const auto ledColour = proc.ui.tapeActive.load() ? Palette::accent2 : Palette::accent;
    auto led = juce::Rectangle<float> (12.0f, 12.0f).withCentre ({ (float) header.getRight() - 6.0f, 32.0f });
    g.setColour (statusActive ? ledColour : Palette::raised.brighter (0.2f));
    g.fillEllipse (led);
    if (statusActive)
    {
        g.setColour (ledColour.withAlpha (0.3f));
        g.fillEllipse (led.expanded (4.0f));
    }
    g.setColour (statusActive ? Palette::text : Palette::dim);
    g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
    g.drawText (statusText, header.withTrimmedRight (22), juce::Justification::centredRight);

    // Sektionen
    for (const auto& s : sections)
    {
        auto r = s.area.toFloat();
        g.setColour (Palette::panel);
        g.fillRoundedRectangle (r, 10.0f);
        g.setColour (Palette::dim);
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.drawText (s.title, s.area.reduced (12, 0).removeFromTop (24), juce::Justification::centredLeft);
    }
}

void StutterFXAudioProcessorEditor::layoutKnob (Knob& k, juce::Rectangle<int> r)
{
    k.label.setBounds (r.removeFromTop (16));
    k.slider.setBounds (r.reduced (4, 0));
}

void StutterFXAudioProcessorEditor::layoutChoice (Choice& c, juce::Rectangle<int> r)
{
    c.label.setBounds (r.removeFromTop (15));
    c.box.setBounds (r.removeFromTop (26));
}

void StutterFXAudioProcessorEditor::resized()
{
    const float scale = (float) getWidth() / (float) baseWidth;
    content.setTransform (juce::AffineTransform::scale (scale));

    // Ab hier alles in Basis-Koordinaten
    prevPreset.setBounds (330, 18, 28, 28);
    presetBox.setBounds (362, 18, 236, 28);
    nextPreset.setBounds (602, 18, 28, 28);

    display.setBounds (16, 72, baseWidth - 32, 128);

    sections.clear();
    auto addSection = [this] (const juce::String& title, juce::Rectangle<int> area)
    {
        sections.push_back ({ title, area });
        return area.withTrimmedTop (24).reduced (10, 0);
    };

    // Linke Spalte: Performance
    auto perf = addSection ("PERFORM", { 16, 212, 200, 336 });
    stutterButton.setBounds (perf.removeFromTop (120));
    perf.removeFromTop (8);
    tapeButton.setBounds (perf.removeFromTop (56));
    perf.removeFromTop (8);
    layoutChoice (tapeLen, perf.removeFromTop (44));
    perf.removeFromTop (6);
    layoutChoice (quantize, perf.removeFromTop (44));

    const int rowH = 164;
    const int leftX = 232, leftW = 340, rightX = 584, rightW = baseWidth - 16 - 584;

    // Reihe 1
    auto repeatArea = addSection ("REPEAT", { leftX, 212, leftW, rowH });
    {
        auto combos = repeatArea.removeFromLeft (120);
        layoutChoice (rate, combos.removeFromTop (44));
        combos.removeFromTop (2);
        layoutChoice (roll, combos.removeFromTop (44));
        combos.removeFromTop (2);
        layoutChoice (reverse, combos.removeFromTop (44));
        repeatArea.removeFromLeft (8);
        const int w = repeatArea.getWidth() / 2;
        layoutKnob (gate, repeatArea.removeFromLeft (w).withTrimmedBottom (8));
        layoutKnob (decay, repeatArea.withTrimmedBottom (8));
    }
    auto pitchArea = addSection ("PITCH & SPACE", { rightX, 212, rightW, rowH });
    {
        const int w = pitchArea.getWidth() / 3;
        layoutKnob (pitch, pitchArea.removeFromLeft (w).withTrimmedBottom (8));
        layoutKnob (pitchStep, pitchArea.removeFromLeft (w).withTrimmedBottom (8));
        layoutKnob (spread, pitchArea.withTrimmedBottom (8));
    }

    // Reihe 2
    auto autoArea = addSection ("AUTO / RANDOM", { leftX, 212 + rowH + 8, leftW, rowH });
    {
        auto combos = autoArea.removeFromLeft (120);
        layoutChoice (mode, combos.removeFromTop (44));
        combos.removeFromTop (2);
        layoutChoice (interval, combos.removeFromTop (44));
        autoArea.removeFromLeft (8);
        const int w = autoArea.getWidth() / 2;
        layoutKnob (chance, autoArea.removeFromLeft (w).withTrimmedBottom (8));
        layoutKnob (variation, autoArea.withTrimmedBottom (8));
    }
    auto outArea = addSection ("TONE & OUTPUT", { rightX, 212 + rowH + 8, rightW, rowH });
    {
        const int w = outArea.getWidth() / 3;
        layoutKnob (tone, outArea.removeFromLeft (w).withTrimmedBottom (8));
        layoutKnob (mix, outArea.removeFromLeft (w).withTrimmedBottom (8));
        layoutKnob (output, outArea.withTrimmedBottom (8));
    }

    repaint();
}
