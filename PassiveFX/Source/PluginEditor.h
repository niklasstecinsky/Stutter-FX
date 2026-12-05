#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include "PluginProcessor.h"

class VintageLookAndFeel : public juce::LookAndFeel_V4
{
public:
    VintageLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool, bool) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool, int, int, int, int, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override { return juce::FontOptions (13.0f); }
    juce::Font getPopupMenuFont() override { return juce::FontOptions (14.0f); }
};

// Drehknopf mit Skala oder Stufenschalter.
// Bedienung: Ziehen, Shift+Ziehen = fein, Mausrad, Doppelklick/Alt+Klick = Standardwert, Rechtsklick = Menü
class Dial : public juce::Slider
{
public:
    struct Mark { float pos; juce::String text; };
    Dial (bool isSelector, std::vector<Mark> marks, int ticks);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    std::function<void()> onRightClick;
    const bool selector;
    std::vector<Mark> marks;
    int ticks;
private:
    bool menuClick = false;
};

// Frequenzgang mit ziehbaren Punkten und Analyzer
class CurveDisplay : public juce::Component
{
public:
    explicit CurveDisplay (PassiveFXAudioProcessor& p);
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void updateSpectrum();
    juce::String currentHelp() const;
    bool showSpectrum = true;

    struct Node { const char* tag; const char* name; const char* stepId; const char* freeId; const char* gainId; int polarity; double maxDb; double xFactor; int section; const char* help; };
    static const std::array<Node, 9>& nodes();

private:
    juce::Rectangle<float> plotArea() const;
    float xOf (double f) const;
    float yOf (double db) const;
    double nodeFreq (int i, const pfx::Curve&) const;    // tatsächliche Bandfrequenz
    double nodeDb (int i) const;                          // Knopfstellung in dB (Vorzeichen = Richtung)
    juce::Point<float> nodePos (int i, const pfx::Curve&) const;
    std::vector<int> hitNodes (juce::Point<float>) const;
    void startDrag (int node, juce::Point<float> anchor);
    void finishDrag();
    void setFreq (int node, double f);
    void setGainMag (int node, double mag);
    float raw (const char* id) const;
    const char* freqParamId (int node) const;

    PassiveFXAudioProcessor& proc;
    int hover = -1, active = -1;
    std::vector<int> pending;
    juce::Point<float> anchorPos;
    double startFreq = 0, startMag = 0;
    bool fine = false;

    juce::dsp::FFT fft { 12 };
    std::vector<float> fftData, window, specDb;
    int lastWrite = -1;
    bool specValid = false;
};

class VuMeter : public juce::Component
{
public:
    explicit VuMeter (PassiveFXAudioProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void tick();
private:
    PassiveFXAudioProcessor& proc;
    float needle = -20.0f, peakHold = 0.0f;
};

// Hilfezeile unten: erklärt das Element unter der Maus
class HelpBar : public juce::Component
{
public:
    void setText (const juce::String& t) { if (t != text) { text = t; repaint(); } }
    void paint (juce::Graphics&) override;
private:
    juce::String text;
};

// Anleitung / Rezepte / FL-Studio-Tipps
class HelpOverlay : public juce::Component
{
public:
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override { setVisible (false); }
};

class PassiveFXAudioProcessorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit PassiveFXAudioProcessorEditor (PassiveFXAudioProcessor&);
    ~PassiveFXAudioProcessorEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void refreshUi();

    static constexpr int baseWidth = 1240, baseHeight = 700;

private:
    void timerCallback() override;

    struct Control
    {
        std::unique_ptr<Dial> dial;
        juce::String id, title;
        int freeMode = 0;   // 0 immer, 1 nur Raster, 2 nur FREE
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };
    Control& add (const juce::String& id, const juce::String& title, bool selector, std::vector<Dial::Mark> marks, int ticks,
                  const char* help, int freeMode = 0);
    juce::String readout (const Control& c) const;
    void showDialMenu (Control& c);
    void enterValue (const juce::String& id);
    void showPresetMenu();
    void stepPreset (int delta);
    void savePresetDialog();
    void updateHelp();
    void setHelp (juce::Component& c, const char* text);

    PassiveFXAudioProcessor& proc;
    VintageLookAndFeel lnf;
    juce::Component content;
    CurveDisplay curve { proc };
    VuMeter vu { proc };
    HelpBar helpBar;
    HelpOverlay overlay;
    std::vector<std::unique_ptr<Control>> controls;

    juce::TextButton eqpButton { "PROGRAM EQ" }, meqButton { "MID EQ" }, analogButton { "ANALOG" };
    juce::TextButton freeButton { "FREE FREQ" }, autoGainButton { "AUTO GAIN" }, deltaButton { "DELTA" }, analyzerButton { "ANALYZER" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> eqpAtt, meqAtt, analogAtt, autoGainAtt, deltaAtt;
    juce::ComboBox modeBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> modeAtt;
    juce::TextButton prevPreset { "<" }, nextPreset { ">" }, presetButton, saveButton { "SAVE" };
    juce::TextButton aButton { "A" }, bButton { "B" }, copyButton, undoButton { "UNDO" }, redoButton { "REDO" }, helpButton { "?" };

    struct Panel { juce::String title; juce::Rectangle<int> area; };
    std::vector<Panel> panels;
    std::vector<juce::String> lastReadouts;
    bool lastFree = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PassiveFXAudioProcessorEditor)
};
