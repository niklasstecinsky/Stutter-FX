#include "PluginEditor.h"

namespace Palette
{
    const juce::Colour bg      { 0xff101317 };
    const juce::Colour panel   { 0xff1a1f26 };
    const juce::Colour raised  { 0xff242a34 };
    const juce::Colour accent  { 0xff2fd6c0 };  // Echo (Türkis)
    const juce::Colour accentR { 0xff7aa8ff };  // rechter Kanal
    const juce::Colour freeze  { 0xffffb02e };  // Freeze (Bernstein)
    const juce::Colour text    { 0xffeceff4 };
    const juce::Colour dim     { 0xff8a93a3 };
}

//==============================================================================
EchoLookAndFeel::EchoLookAndFeel()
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
    setColour (juce::PopupMenu::highlightedBackgroundColourId, Palette::accent.darker (0.3f));
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
    setColour (juce::TextButton::buttonColourId, Palette::raised);
    setColour (juce::TextButton::buttonOnColourId, Palette::accent);
    setColour (juce::TextButton::textColourOffId, Palette::text);
    setColour (juce::TextButton::textColourOnId, juce::Colours::white);
    setColour (juce::TooltipWindow::backgroundColourId, Palette::raised.brighter (0.1f));
    setColour (juce::TooltipWindow::textColourId, Palette::text);
    setColour (juce::TooltipWindow::outlineColourId, Palette::accent.withAlpha (0.5f));
}

void EchoLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                        float startAngle, float endAngle, juce::Slider& s)
{
    auto bounds = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (5.0f);
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) / 2.0f;
    const auto centre = bounds.getCentre();
    const float angle = startAngle + pos * (endAngle - startAngle);
    const bool bipolar = s.getProperties()["bipolar"];
    const float originAngle = bipolar ? (startAngle + endAngle) * 0.5f : startAngle;
    const auto stroke = juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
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

void EchoLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&,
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

void EchoLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    const float size = juce::jlimit (12.0f, 24.0f, (float) b.getHeight() * 0.24f);
    g.setFont (juce::FontOptions (size, juce::Font::bold));
    g.setColour (b.getToggleState() ? juce::Colour (0xff101317) : Palette::text);
    g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (4), juce::Justification::centred, 2);
}

void EchoLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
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

juce::Font EchoLookAndFeel::getComboBoxFont (juce::ComboBox&) { return juce::FontOptions (14.0f); }
juce::Font EchoLookAndFeel::getPopupMenuFont()                { return juce::FontOptions (14.0f); }

//==============================================================================
float EchoDisplay::param (const char* id) const
{
    auto* p = proc.apvts.getParameter (id);
    return p->convertFrom0to1 (p->getValue());
}

void EchoDisplay::tick()
{
    auto& ui = proc.ui;
    inLevel = ui.inLevel.load();
    outLevel = ui.outLevel.load();
    wetLevel = ui.wetLevel.load();
    duck = ui.duckGain.load();
    pulse = juce::jmax (pulse * 0.9f, juce::jlimit (0.0f, 1.0f, wetLevel * 2.0f));
    repaint();
}

void EchoDisplay::paint (juce::Graphics& g)
{
    auto& ui = proc.ui;
    auto r = getLocalBounds().toFloat();
    g.setColour (Palette::panel);
    g.fillRoundedRectangle (r, 10.0f);

    auto meters = r.removeFromRight (64.0f).reduced (10.0f, 14.0f);
    auto area = r.reduced (14.0f, 6.0f);
    auto top = area.removeFromTop (22.0f);
    auto bottom = area.removeFromBottom (18.0f);
    auto plot = area.reduced (0.0f, 4.0f);

    // ---- Echo-Muster berechnen ----
    const float tL = ui.timeLms.load(), tR = ui.timeRms.load();
    const float fb = param ("feedback");
    const int mode = (int) param ("mode");
    const bool frozen = ui.freeze.load() > 0.5f;
    const float fz = ui.freeze.load();
    const double bpm = ui.bpm.load();
    const double beatMs = 60000.0 / bpm;

    struct Tap { float ms, level; bool right; };
    std::vector<Tap> taps;
    const float maxT = juce::jmax (tL, tR);
    const float span = juce::jlimit (50.0f, 30000.0f, maxT * 8.0f);
    auto addSeries = [&] (float first, float step, bool right, float startLevel)
    {
        float lvl = startLevel;
        for (float t = first; t <= span && taps.size() < 400; t += step)
        {
            taps.push_back ({ t, lvl, right });
            lvl *= frozen ? 1.0f : fb;
            if (lvl < 0.001f || step <= 0.0f) break;
        }
    };
    if (mode == 1)   // Ping-Pong: abwechselnd L, R, L, ...
    {
        float t = tL, lvl = 1.0f;
        for (int k = 0; t <= span && k < 400 && lvl >= 0.001f; ++k)
        {
            taps.push_back ({ t, lvl, (k % 2) == 1 });
            t += (k % 2) == 0 ? tR : tL;
            lvl *= frozen ? 1.0f : fb;
        }
    }
    else
    {
        addSeries (tL, tL, false, 1.0f);
        addSeries (tR, tR, true, 1.0f);
    }

    // ---- Beat-Raster ----
    const double gridMs = span / beatMs > 48.0 ? beatMs * ui.barBeats.load() : beatMs;
    for (double t = gridMs; t < span; t += gridMs)
    {
        const float x = plot.getX() + plot.getWidth() * (float) (t / span);
        g.setColour (juce::Colours::white.withAlpha (0.05f));
        g.drawVerticalLine ((int) x, plot.getY(), plot.getBottom());
    }
    g.setColour (juce::Colours::white.withAlpha (0.1f));
    g.drawHorizontalLine ((int) plot.getCentreY(), plot.getX(), plot.getRight());

    // Eingang bei t = 0
    g.setColour (Palette::text.withAlpha (0.7f));
    g.fillRoundedRectangle (plot.getX(), plot.getY() + 2.0f, 3.0f, plot.getHeight() - 4.0f, 1.5f);

    // ---- Echos zeichnen ----
    const float half = plot.getHeight() * 0.5f - 3.0f;
    const float barW = juce::jlimit (2.0f, 8.0f, plot.getWidth() * (juce::jmin (tL, tR) / span) * 0.35f);
    for (const auto& tap : taps)
    {
        const float x = plot.getX() + plot.getWidth() * (tap.ms / span);
        const float db = juce::Decibels::gainToDecibels (tap.level, -60.0f);
        const float h = juce::jmax (2.0f, half * (db + 60.0f) / 60.0f);
        auto c = (tap.right ? Palette::accentR : Palette::accent);
        if (frozen) c = c.interpolatedWith (Palette::freeze, fz);
        g.setColour (c.withAlpha (0.55f + 0.45f * pulse));
        if (tap.right) g.fillRoundedRectangle (x - barW * 0.5f, plot.getCentreY() + 1.0f, barW, h, 1.5f);
        else           g.fillRoundedRectangle (x - barW * 0.5f, plot.getCentreY() - 1.0f - h, barW, h, 1.5f);
    }
    g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
    g.setColour (Palette::accent.withAlpha (0.8f));
    g.drawText ("L", plot.withWidth (14.0f).translated (6.0f, 0.0f).removeFromTop (14.0f), juce::Justification::centredLeft);
    g.setColour (Palette::accentR.withAlpha (0.8f));
    g.drawText ("R", plot.withWidth (14.0f).translated (6.0f, 0.0f).removeFromBottom (14.0f), juce::Justification::centredLeft);

    // ---- Kopfzeile ----
    const bool sync = param ("sync") > 0.5f;
    auto msText = [] (float ms)
    {
        if (ms >= 1000.0f) return juce::String (ms / 1000.0f, 2) + " s";
        if (ms >= 100.0f)  return juce::String (juce::roundToInt (ms)) + " ms";
        return juce::String (ms, 1) + " ms";
    };
    juce::String title = sync ? EchoFXAudioProcessor::noteNames[(int) param ("time")] + "  \xc2\xb7  " + msText (tL) : msText (tL);
    g.setFont (juce::FontOptions (16.0f, juce::Font::bold));
    g.setColour (frozen ? Palette::freeze : Palette::text);
    g.drawText (title, top, juce::Justification::centredLeft);

    juce::String status;
    auto statusColour = Palette::dim;
    if (frozen)                 { status = "FROZEN \xe2\x88\x9e"; statusColour = Palette::freeze; }
    else if (ui.clamped.load()) { status = "MAX 24 s"; statusColour = Palette::freeze; }
    else if (std::abs (tL - tR) > 0.05f && mode != 2) status = "L " + msText (tL) + "  \xc2\xb7  R " + msText (tR);
    if (duck < 0.98f)
        status << (status.isEmpty() ? "" : "  \xc2\xb7  ") << "DUCK " << juce::String (juce::Decibels::gainToDecibels (duck), 1) << " dB";
    g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    g.setColour (statusColour);
    g.drawText (status, top, juce::Justification::centredRight);

    g.setFont (juce::FontOptions (12.0f));
    g.setColour (Palette::dim);
    g.drawText (juce::String (bpm, 1) + " BPM  \xc2\xb7  " + juce::String (span / 1000.0f, 2) + " s window",
                bottom, juce::Justification::centredLeft);

    // ---- Pegel ----
    auto drawMeter = [&g] (juce::Rectangle<float> m, float level, const juce::String& name, juce::Colour c)
    {
        auto label = m.removeFromBottom (14.0f);
        g.setColour (Palette::raised);
        g.fillRoundedRectangle (m, 3.0f);
        const float db = juce::Decibels::gainToDecibels (level, -60.0f);
        const float frac = juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f);
        auto fill = m.withTrimmedTop (m.getHeight() * (1.0f - frac));
        g.setColour (level > 0.99f ? juce::Colours::red : c);
        g.fillRoundedRectangle (fill, 3.0f);
        g.setColour (Palette::dim);
        g.setFont (juce::FontOptions (9.0f, juce::Font::bold));
        g.drawText (name, label, juce::Justification::centred);
    };
    auto mIn = meters.removeFromLeft (meters.getWidth() * 0.5f - 2.0f);
    meters.removeFromLeft (4.0f);
    drawMeter (mIn, inLevel, "IN", Palette::dim.brighter (0.3f));
    drawMeter (meters, outLevel, "OUT", Palette::accent);
}

//==============================================================================
EchoFXAudioProcessorEditor::EchoFXAudioProcessorEditor (EchoFXAudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    content.setBounds (0, 0, baseWidth, baseHeight);
    content.addAndMakeVisible (display);

    freezeButton.setClickingTogglesState (true);
    freezeButton.setColour (juce::TextButton::buttonOnColourId, Palette::freeze);
    freezeButton.setTooltip ("Holds the current echoes forever and ignores new input. "
                             "FL Studio: click it, then Tools > Last tweaked > Create automation clip.");
    content.addAndMakeVisible (freezeButton);
    freezeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "freeze", freezeButton);

    syncButton.setClickingTogglesState (true);
    syncButton.setTooltip ("On: delay time in note values, locked to the project tempo. Off: free time in milliseconds.");
    content.addAndMakeVisible (syncButton);
    syncAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "sync", syncButton);

    tapButton.setTooltip ("Tap at least twice in tempo to set a free delay time.");
    tapButton.onClick = [this] { handleTap(); };
    content.addAndMakeVisible (tapButton);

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
        presetBox.setSelectedItemIndex (proc.getCurrentProgram(), juce::dontSendNotification);
    };
    prevPreset.onClick = [step] { step (-1); };
    nextPreset.onClick = [step] { step (+1); };
    for (auto* c : { (juce::Component*) &presetBox, (juce::Component*) &prevPreset, (juce::Component*) &nextPreset })
        content.addAndMakeVisible (c);
    presetBox.setSelectedItemIndex (proc.getCurrentProgram(), juce::dontSendNotification);

    setupChoice (time, "time", "TIME", "Delay time as a note value, locked to the project tempo (D = dotted, T = triplet).");
    setupChoice (mode, "mode", "MODE", "Stereo: L and R echo separately. Ping-Pong: echoes bounce left/right. Mono: centred.");
    setupChoice (character, "character", "CHARACTER",
                 "Digital: clean. Tape: warm saturation, wow & flutter. Analog: dark bucket-brigade echo. Lo-Fi: crushed.");

    setupKnob (timeMs, "timeMs", "TIME", "Free delay time in milliseconds (Sync off).");
    setupKnob (offset, "offset", "R OFFSET", "Makes the right echo longer or shorter than the left - for width and swing.");
    setupKnob (width, "width", "WIDTH", "Stereo width of the echoes (0 % = mono, 200 % = extra wide).");
    setupKnob (feedback, "feedback", "FEEDBACK", "How many repeats. 100 % = endless.");
    setupKnob (lowCut, "lowCut", "LOW CUT", "Removes bass from the echoes - keeps the mix clean. Works on every repeat.");
    setupKnob (highCut, "highCut", "HIGH CUT", "Darkens the echoes - each repeat gets a bit duller, like real tape.");
    setupKnob (diffusion, "diffusion", "DIFFUSION", "Smears the echoes into a reverb-like cloud.");
    setupKnob (drive, "drive", "DRIVE", "Saturation inside the feedback loop.");
    setupKnob (mod, "mod", "MOD", "Pitch wobble of the echoes (chorus, tape wow & flutter).");
    setupKnob (rate, "rate", "RATE", "Speed of the modulation.");
    setupKnob (duck, "duck", "DUCKING", "Echoes get quieter while the input plays and swell up in the gaps. Great for vocals.");
    setupKnob (release, "release", "RELEASE", "How fast the echoes come back after the input stops.");
    setupKnob (mix, "mix", "MIX", "Up to 50 % the original stays at full level, above that the original fades out.");
    setupKnob (output, "output", "OUTPUT", "Output level.");
    offset.slider.getProperties().set ("bipolar", true);

    setResizable (true, true);
    setResizeLimits (baseWidth * 6 / 10, baseHeight * 6 / 10, baseWidth * 2, baseHeight * 2);
    getConstrainer()->setFixedAspectRatio ((double) baseWidth / (double) baseHeight);
    setSize (baseWidth, baseHeight);

    refreshUi();
    startTimerHz (60);
}

EchoFXAudioProcessorEditor::~EchoFXAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void EchoFXAudioProcessorEditor::setupKnob (Knob& k, const juce::String& id, const juce::String& name, const juce::String& tip)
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

void EchoFXAudioProcessorEditor::setupChoice (Choice& c, const juce::String& id, const juce::String& name, const juce::String& tip)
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

void EchoFXAudioProcessorEditor::handleTap()
{
    const double now = juce::Time::getMillisecondCounterHiRes();
    if (! tapTimes.empty() && now - tapTimes.back() > 2500.0)
        tapTimes.clear();
    tapTimes.push_back (now);
    if (tapTimes.size() > 5)
        tapTimes.erase (tapTimes.begin());
    if (tapTimes.size() < 2)
        return;

    const double avg = (tapTimes.back() - tapTimes.front()) / (double) (tapTimes.size() - 1);
    if (auto* p = proc.apvts.getParameter ("timeMs"))
        p->setValueNotifyingHost (p->convertTo0to1 ((float) juce::jlimit (1.0, 5000.0, avg)));
    if (auto* s = proc.apvts.getParameter ("sync"))
        s->setValueNotifyingHost (0.0f);
}

void EchoFXAudioProcessorEditor::timerCallback()
{
    refreshUi();
}

void EchoFXAudioProcessorEditor::refreshUi()
{
    display.tick();

    const bool sync = syncButton.getToggleState();
    time.box.setVisible (sync);
    time.label.setVisible (sync);
    timeMs.slider.setVisible (! sync);
    timeMs.label.setVisible (! sync);

    const bool isMono = mode.box.getSelectedItemIndex() == 2;
    offset.slider.setEnabled (! isMono);
    width.slider.setEnabled (! isMono);

    if (presetBox.getSelectedItemIndex() != proc.getCurrentProgram())
        presetBox.setSelectedItemIndex (proc.getCurrentProgram(), juce::dontSendNotification);

    const bool frozen = freezeButton.getToggleState();
    if (frozen != lastFrozen)
    {
        lastFrozen = frozen;
        repaint();
    }
}

void EchoFXAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (Palette::bg);
    g.addTransform (content.getTransform());

    auto header = juce::Rectangle<int> (0, 0, baseWidth, 64).reduced (20, 0);
    g.setFont (juce::FontOptions (26.0f, juce::Font::bold));
    g.setColour (Palette::text);
    g.drawText ("ECHO", header, juce::Justification::centredLeft);
    g.setColour (Palette::accent);
    g.drawText ("FX", header.withTrimmedLeft (84), juce::Justification::centredLeft);
    g.setColour (Palette::dim);
    g.setFont (juce::FontOptions (11.0f));
    g.drawText ("v" JucePlugin_VersionString, header.withTrimmedLeft (122).translated (0, 4), juce::Justification::centredLeft);

    // Status-LED
    const bool frozen = lastFrozen;
    auto led = juce::Rectangle<float> (12.0f, 12.0f).withCentre ({ (float) header.getRight() - 6.0f, 32.0f });
    g.setColour (frozen ? Palette::freeze : Palette::accent);
    g.fillEllipse (led);
    g.setColour ((frozen ? Palette::freeze : Palette::accent).withAlpha (0.3f));
    g.fillEllipse (led.expanded (4.0f));
    g.setColour (Palette::text);
    g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
    g.drawText (frozen ? "FROZEN" : "ACTIVE", header.withTrimmedRight (22), juce::Justification::centredRight);

    for (const auto& s : sections)
    {
        g.setColour (Palette::panel);
        g.fillRoundedRectangle (s.area.toFloat(), 10.0f);
        g.setColour (Palette::dim);
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.drawText (s.title, s.area.reduced (12, 0).removeFromTop (24), juce::Justification::centredLeft);
    }
}

void EchoFXAudioProcessorEditor::layoutKnob (Knob& k, juce::Rectangle<int> r)
{
    k.label.setBounds (r.removeFromTop (16));
    k.slider.setBounds (r.reduced (4, 0));
}

void EchoFXAudioProcessorEditor::layoutChoice (Choice& c, juce::Rectangle<int> r)
{
    c.label.setBounds (r.removeFromTop (15));
    c.box.setBounds (r.removeFromTop (26));
}

void EchoFXAudioProcessorEditor::resized()
{
    content.setTransform (juce::AffineTransform::scale ((float) getWidth() / (float) baseWidth));

    prevPreset.setBounds (346, 18, 28, 28);
    presetBox.setBounds (378, 18, 236, 28);
    nextPreset.setBounds (618, 18, 28, 28);

    display.setBounds (16, 72, baseWidth - 32, 150);

    sections.clear();
    auto addSection = [this] (const juce::String& title, juce::Rectangle<int> area)
    {
        sections.push_back ({ title, area });
        return area.withTrimmedTop (24).reduced (10, 0);
    };

    const int top = 234, rowH = 164, gap = 8;

    // Linke Spalte
    auto perf = addSection ("PERFORM", { 16, top, 200, rowH * 2 + gap });
    freezeButton.setBounds (perf.removeFromTop (112));
    perf.removeFromTop (8);
    {
        auto row = perf.removeFromTop (48);
        tapButton.setBounds (row.removeFromLeft (row.getWidth() / 2 - 4));
        row.removeFromLeft (8);
        syncButton.setBounds (row);
    }
    perf.removeFromTop (10);
    layoutChoice (mode, perf.removeFromTop (44));
    perf.removeFromTop (6);
    layoutChoice (character, perf.removeFromTop (44));

    const int x0 = 232, w0 = 308, x1 = x0 + w0 + 12, w1 = baseWidth - 16 - x1;

    // Reihe 1: Zeit | Feedback
    auto timeArea = addSection ("TIME & SPACE", { x0, top, w0, rowH });
    {
        const int w = timeArea.getWidth() / 3;
        auto first = timeArea.removeFromLeft (w).withTrimmedBottom (8);
        layoutKnob (timeMs, first);
        // Notenwert-Auswahl: Beschriftung auf Höhe der Regler-Beschriftungen, Box mittig
        time.label.setBounds (first.getX(), first.getY(), first.getWidth(), 16);
        time.label.setJustificationType (juce::Justification::centred);
        time.box.setBounds (first.getX() + 2, first.getY() + 16 + (first.getHeight() - 16 - 20) / 2 - 15, first.getWidth() - 4, 30);
        layoutKnob (offset, timeArea.removeFromLeft (w).withTrimmedBottom (8));
        layoutKnob (width, timeArea.withTrimmedBottom (8));
    }
    auto fbArea = addSection ("FEEDBACK", { x1, top, w1, rowH });
    {
        const int w = fbArea.getWidth() / 4;
        layoutKnob (feedback, fbArea.removeFromLeft (w).withTrimmedBottom (8));
        layoutKnob (lowCut, fbArea.removeFromLeft (w).withTrimmedBottom (8));
        layoutKnob (highCut, fbArea.removeFromLeft (w).withTrimmedBottom (8));
        layoutKnob (diffusion, fbArea.withTrimmedBottom (8));
    }

    // Reihe 2: Charakter | Ducking & Output
    auto charArea = addSection ("CHARACTER", { x0, top + rowH + gap, w0, rowH });
    {
        const int w = charArea.getWidth() / 3;
        layoutKnob (drive, charArea.removeFromLeft (w).withTrimmedBottom (8));
        layoutKnob (mod, charArea.removeFromLeft (w).withTrimmedBottom (8));
        layoutKnob (rate, charArea.withTrimmedBottom (8));
    }
    auto outArea = addSection ("DUCKING & OUTPUT", { x1, top + rowH + gap, w1, rowH });
    {
        const int w = outArea.getWidth() / 4;
        layoutKnob (duck, outArea.removeFromLeft (w).withTrimmedBottom (8));
        layoutKnob (release, outArea.removeFromLeft (w).withTrimmedBottom (8));
        layoutKnob (mix, outArea.removeFromLeft (w).withTrimmedBottom (8));
        layoutKnob (output, outArea.withTrimmedBottom (8));
    }
    repaint();
}
