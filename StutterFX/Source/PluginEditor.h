#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"

class StutterLookAndFeel : public juce::LookAndFeel_V4
{
public:
    StutterLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&,
                               bool highlighted, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool highlighted, bool down) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh,
                       juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    juce::Font getPopupMenuFont() override;
};

//==============================================================================
// Anzeige: aufgenommener Schnipsel, Lesekopf, Status
class StutterDisplay : public juce::Component
{
public:
    explicit StutterDisplay (StutterFXAudioProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void tick();

private:
    StutterFXAudioProcessor& proc;
    std::array<float, StutterFXAudioProcessor::numPeaks> peaks {};
    float playFrac = 0.0f, loopFrac = 1.0f, flash = 0.0f;
    int lastRepeat = -1;
};

//==============================================================================
class StutterFXAudioProcessorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit StutterFXAudioProcessorEditor (StutterFXAudioProcessor&);
    ~StutterFXAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int baseWidth = 920, baseHeight = 560;
    void refreshUi();   // vom Timer aufgerufen (öffentlich für Tests)

private:
    void timerCallback() override;

    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };
    struct Choice
    {
        juce::ComboBox box;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> attachment;
    };

    void setupKnob (Knob&, const juce::String& paramId, const juce::String& name, const juce::String& tip);
    void setupChoice (Choice&, const juce::String& paramId, const juce::String& name, const juce::String& tip);
    void layoutKnob (Knob&, juce::Rectangle<int>);
    void layoutChoice (Choice&, juce::Rectangle<int>);
    void refreshPresetBox();

    StutterFXAudioProcessor& proc;
    StutterLookAndFeel lnf;

    juce::Component content;   // alles in Basisgröße, wird als Ganzes skaliert
    juce::TooltipWindow tooltips { &content, 500 };

    StutterDisplay display { proc };

    juce::TextButton stutterButton { "STUTTER" }, tapeButton { "TAPE STOP" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> stutterAttachment, tapeAttachment;

    juce::ComboBox presetBox;
    juce::TextButton prevPreset { "<" }, nextPreset { ">" };

    Choice rate, quantize, roll, reverse, mode, interval, tapeLen;
    Knob gate, decay, pitch, pitchStep, spread, chance, variation, tone, mix, output;

    struct Section { juce::String title; juce::Rectangle<int> area; };
    std::vector<Section> sections;

    juce::String statusText;
    bool statusActive = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StutterFXAudioProcessorEditor)
};
