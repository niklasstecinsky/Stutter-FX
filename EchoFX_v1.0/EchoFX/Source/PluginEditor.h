#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"

class EchoLookAndFeel : public juce::LookAndFeel_V4
{
public:
    EchoLookAndFeel();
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
// Anzeige: Echo-Muster (links oben, rechts unten), Beat-Raster, Pegel
class EchoDisplay : public juce::Component
{
public:
    explicit EchoDisplay (EchoFXAudioProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void tick();

private:
    float param (const char* id) const;
    EchoFXAudioProcessor& proc;
    float inLevel = 0.0f, outLevel = 0.0f, wetLevel = 0.0f, duck = 1.0f, pulse = 0.0f;
};

//==============================================================================
class EchoFXAudioProcessorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit EchoFXAudioProcessorEditor (EchoFXAudioProcessor&);
    ~EchoFXAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void refreshUi();   // vom Timer aufgerufen (öffentlich für Tests)

    static constexpr int baseWidth = 960, baseHeight = 580;

private:
    void timerCallback() override;
    void handleTap();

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

    EchoFXAudioProcessor& proc;
    EchoLookAndFeel lnf;

    juce::Component content;   // alles in Basisgröße, wird als Ganzes skaliert
    juce::TooltipWindow tooltips { &content, 500 };
    EchoDisplay display { proc };

    juce::TextButton freezeButton { "FREEZE" }, tapButton { "TAP" }, syncButton { "SYNC" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> freezeAttachment, syncAttachment;
    std::vector<double> tapTimes;

    juce::ComboBox presetBox;
    juce::TextButton prevPreset { "<" }, nextPreset { ">" };

    Choice time, mode, character;
    Knob timeMs, offset, width, feedback, lowCut, highCut, diffusion, drive, mod, rate, duck, release, mix, output;

    struct Section { juce::String title; juce::Rectangle<int> area; };
    std::vector<Section> sections;
    bool lastFrozen = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EchoFXAudioProcessorEditor)
};
