#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>
#include "EchoDSP.h"

class EchoFXAudioProcessor : public juce::AudioProcessor
{
public:
    EchoFXAudioProcessor();
    ~EchoFXAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override;

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}
    void loadFactoryPreset (int index);   // immer laden (z. B. aus der GUI)

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    juce::AudioProcessorValueTreeState apvts;

    // Notenwerte für den Sync-Modus (nach Länge sortiert)
    static const juce::StringArray noteNames;
    static double noteToBeats (int index, double barBeats);
    static constexpr double maxDelaySeconds = 24.0;

    //==============================================================================
    // Zustand für die GUI (nur lesend aus dem Message-Thread)
    struct UiState
    {
        std::atomic<double> bpm { 120.0 };
        std::atomic<double> barBeats { 4.0 };
        std::atomic<float>  timeLms { 500.0f }, timeRms { 500.0f };
        std::atomic<float>  inLevel { 0.0f }, outLevel { 0.0f }, wetLevel { 0.0f };
        std::atomic<float>  duckGain { 1.0f };
        std::atomic<float>  freeze { 0.0f };
        std::atomic<bool>   clamped { false };   // Zeit wurde auf max. 24 s begrenzt
    } ui;

private:
    struct TimeState
    {
        double cur = 0.0, next = 0.0, vel = 0.0;   // vel = Änderung pro Sample (Tape-Trägheit)
        float xf = 0.0f;
        bool fading = false, init = false;
    };

    double readDelay (int ch, double target, double mod, bool glide, float& out);

    // Parameter
    std::atomic<float>* pSync = nullptr;     std::atomic<float>* pTime = nullptr;
    std::atomic<float>* pTimeMs = nullptr;   std::atomic<float>* pOffset = nullptr;
    std::atomic<float>* pMode = nullptr;     std::atomic<float>* pFeedback = nullptr;
    std::atomic<float>* pLowCut = nullptr;   std::atomic<float>* pHighCut = nullptr;
    std::atomic<float>* pDiffusion = nullptr;std::atomic<float>* pCharacter = nullptr;
    std::atomic<float>* pDrive = nullptr;    std::atomic<float>* pMod = nullptr;
    std::atomic<float>* pRate = nullptr;     std::atomic<float>* pDuck = nullptr;
    std::atomic<float>* pRelease = nullptr;  std::atomic<float>* pWidth = nullptr;
    std::atomic<float>* pMix = nullptr;      std::atomic<float>* pOutput = nullptr;
    std::atomic<float>* pFreeze = nullptr;

    double sr = 44100.0;
    int xfadeLen = 1764;

    echo::DelayLine line[2];
    TimeState timeState[2];
    echo::Svf userFilter[2][2];          // [Kanal][0 = Low Cut, 1 = High Cut]
    echo::OnePoleLP charLP[2];
    echo::OnePoleHP charHP[2];
    echo::DcBlocker dc[2];
    echo::Allpass diffusers[2][4];
    float lofiHold[2] { 0.0f, 0.0f };
    double lofiPhase = 0.0;

    juce::LinearSmoothedValue<float> fbSmoothed, mixSmoothed, outSmoothed, widthSmoothed,
                                     diffSmoothed, driveSmoothed, modSmoothed, freezeSmoothed,
                                     lowCutSmoothed, highCutSmoothed;
    double lfoPhase = 0.0, flutterPhase = 0.0;
    float noiseState = 0.0f, noiseTarget = 0.0f;
    int noiseCounter = 0;
    juce::Random random;

    float duckEnv = 0.0f, duckGainState = 1.0f;
    float meterIn = 0.0f, meterOut = 0.0f, meterWet = 0.0f;
    int lastCharacter = -1;

    std::atomic<double> lastDelaySeconds { 0.5 };

    int currentProgram = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EchoFXAudioProcessor)
};
