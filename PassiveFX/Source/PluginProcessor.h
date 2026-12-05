#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "PassiveDSP.h"

class PassiveFXAudioProcessor : public juce::AudioProcessor
{
public:
    PassiveFXAudioProcessor();
    ~PassiveFXAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.05; }

    // ---- Factory-Presets (auch im Host sichtbar) ----
    struct Preset { const char* category; const char* name; const char* hint; std::vector<std::pair<const char*, float>> values; };
    static const std::vector<Preset>& factoryPresets();
    int getNumPrograms() override;
    int getCurrentProgram() override { return juce::jmax (0, currentProgram); }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}
    void loadFactoryPreset (int index);

    // ---- eigene Presets ----
    static juce::File userPresetFolder();
    juce::Array<juce::File> userPresets() const;
    bool saveUserPreset (const juce::String& name);
    bool loadUserPreset (const juce::File& file);
    juce::String currentPresetName;
    bool isUserPresetActive() const { return currentProgram < 0; }
    bool isPresetModified() const;
    juce::String settingsAsText() const;
    bool applySettingsText (const juce::String& text);

    // Rasterstufen <-> stufenlose Frequenzen umschalten, ohne dass sich der Klang ändert
    void setFreeFrequencies (bool on);
    void setParam (const juce::String& id, float value);

    // ---- A/B-Vergleich ----
    int abSlot() const { return abCurrent; }
    void switchAB();
    void copyToOtherSlot();

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    juce::UndoManager undoManager;
    juce::AudioProcessorValueTreeState apvts;

    pfx::Settings currentSettings() const;
    double getOversampledRate() const { return sr * 2.0; }
    static constexpr int latencySamples = pfx::Halfband::latency;

    // für die Anzeige
    std::atomic<float> vuDb { -60.0f }, peakDb { -100.0f }, autoGainShown { 0.0f };
    // Analyzer (Ausgang, mono): Ringpuffer, wird vom Editor gelesen
    static constexpr int analyzerSize = 16384;
    std::array<float, analyzerSize> analyzerBuf {};
    std::atomic<int> analyzerWrite { 0 };
    std::atomic<bool> analyzerEnabled { false };
    // Editor-Einstellungen (werden im Projekt gespeichert)
    float uiScale = 0.9f;
    bool showAnalyzer = true;

private:
    void applyParameterTree (const juce::ValueTree& params);
    juce::ValueTree parameterSnapshot() const;
    void rememberPresetReference();
    std::vector<std::unique_ptr<std::atomic<float>>> presetRef;

    double sr = 44100.0;
    pfx::Halfband fir;
    pfx::FirLine up[2], down[2];
    pfx::Biquad stage[2][pfx::numStages];
    pfx::TubeStage tube[2];
    pfx::Curve cur;
    bool curInit = false;
    int subCounter = 0;
    juce::LinearSmoothedValue<double> outGain, inGain, driveSmoothed, analogMix, wetMix, autoGain, modeFade, deltaAmt;
    int activeMode = 0, modeHold = 0;
    pfx::Curve agCurve;
    double agCachedDb = 0.0;
    bool agValid = false;
    double vuState = 0.0;
    std::vector<double> dryLine[2];
    int dryPos = 0;
    juce::AudioBuffer<float> bypassDelay;
    int bypassPos = 0;
    int currentProgram = 0;
    std::array<juce::ValueTree, 2> abSlots;
    int abCurrent = 0;

    void setCoeffs (const pfx::Curve& c);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PassiveFXAudioProcessor)
};
