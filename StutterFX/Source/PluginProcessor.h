#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>

//==============================================================================
// Kleiner TPT-State-Variable-Filter (Zavalishin), liefert LP und HP gleichzeitig.
struct SvfFilter
{
    float a1 = 0.0f, a2 = 0.0f, a3 = 0.0f, k = 1.41421356f;
    float ic1 = 0.0f, ic2 = 0.0f;

    void setCutoff (float fc, float sampleRate) noexcept
    {
        const float g = std::tan (juce::MathConstants<float>::pi * fc / sampleRate);
        a1 = 1.0f / (1.0f + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }
    void reset() noexcept { ic1 = ic2 = 0.0f; }

    void process (float v0, float& lp, float& hp) noexcept
    {
        const float v3 = v0 - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;
        lp = v2;
        hp = v0 - k * v1 - v2;
    }
};

//==============================================================================
class StutterFXAudioProcessor : public juce::AudioProcessor
{
public:
    StutterFXAudioProcessor();
    ~StutterFXAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    juce::AudioProcessorValueTreeState apvts;

    static const juce::StringArray rateNames;
    void loadFactoryPreset (int index); // immer laden (z. B. aus der GUI)

    //==============================================================================
    // Zustand für die GUI (nur lesend aus dem Message-Thread)
    static constexpr int numPeaks = 160;
    struct UiState
    {
        std::atomic<bool>   stutterActive { false };
        std::atomic<bool>   pending { false };
        std::atomic<bool>   tapeActive { false };
        std::atomic<int>    repeat { 0 };
        std::atomic<int>    rateIndex { -1 };    // -1 = Roll/Variation-Zwischenwert
        std::atomic<float>  rateBeats { 0.25f };
        std::atomic<float>  playFrac { 0.0f };   // Leseposition im aufgenommenen Schnipsel
        std::atomic<float>  loopFrac { 1.0f };   // aktiver Bereich (bei Roll kürzer)
        std::atomic<float>  tapeProgress { 0.0f };
        std::atomic<double> bpm { 120.0 };
        std::atomic<bool>   hostPlaying { false };
        std::atomic<int>    midiNote { -1 };
        std::array<std::atomic<float>, numPeaks> peaks {};
    } ui;

private:
    void handleMidi (const juce::MidiMessage&);
    void beginCapture (double beatsPerSample, float variation, double startOffsetBeats);
    void startSlice (double beatsPerSample, double startOffsetBeats);
    int  fadeFor (double sliceSamples) const;
    int  requestedRateIndex() const;
    void updateRepeatSettings (float pitch, float pitchStep, int reverseMode, float spread);

    // Parameter
    std::atomic<float>* pStutter = nullptr;  std::atomic<float>* pTape = nullptr;
    std::atomic<float>* pMode = nullptr;     std::atomic<float>* pRate = nullptr;
    std::atomic<float>* pQuantize = nullptr; std::atomic<float>* pRoll = nullptr;
    std::atomic<float>* pReverse = nullptr;  std::atomic<float>* pGate = nullptr;
    std::atomic<float>* pDecay = nullptr;    std::atomic<float>* pPitch = nullptr;
    std::atomic<float>* pPitchStep = nullptr;std::atomic<float>* pSpread = nullptr;
    std::atomic<float>* pTone = nullptr;     std::atomic<float>* pMix = nullptr;
    std::atomic<float>* pOutput = nullptr;   std::atomic<float>* pChance = nullptr;
    std::atomic<float>* pInterval = nullptr; std::atomic<float>* pVariation = nullptr;
    std::atomic<float>* pTapeLen = nullptr;

    double sr = 44100.0;
    int fadeLen = 88;

    // ---- Stutter-Engine ----
    juce::AudioBuffer<float> sliceBuffer;
    juce::LinearSmoothedValue<float> stutterAmount, mixSmoothed, outputGain, toneSmoothed;
    bool stutterOn = false, stutterPending = false, engaged = false;
    int  recordedLen = 0, capturedLen = 1, phase = 0, repeat = 0;
    double beatsInSlice = 0.0;   // Position im aktuellen Schnipsel in Beats (driftfrei, folgt dem Tempo)
    int  curL = 1;               // abspielbare Länge der Wiederholung in Samples
    int  curFade = 88;           // Fade-Länge, passt sich bei sehr kurzen Schnipseln an
    double blockRollBeats = 0.0;
    int  activeRateIndex = 4;
    bool rateChangeRequested = false;
    double currentBeats = 0.25, beatsElapsed = 0.0, nextRollAt = 0.0;
    float repeatGain = 1.0f;
    double curSpeed = 1.0;
    bool  curReverse = false;
    float curPanL = 1.0f, curPanR = 1.0f;
    int   declick = 0;
    float heldWet[2] { 0.0f, 0.0f };   // Declick: gehaltener Wert beim Retrigger
    float lastWet[2] { 0.0f, 0.0f };
    SvfFilter toneFilter[2];

    // ---- Auto-Modus / Quantisierung ----
    bool autoActive = false;
    long long lastAutoGrid = -1, lastQuantGrid = -1;
    juce::Random random;

    // ---- MIDI ----
    int midiRateNoteStack[16] {}; int midiStackSize = 0;
    int midiTapeHeld = 0;

    // ---- Tape-Stop ----
    juce::AudioBuffer<float> history;
    int  historySize = 1, writePos = 0;
    bool tapeOn = false, tapePending = false, tapeEngaged = false;
    double tapeT = 0.0, tapeLen = 1.0, tapeDelay = 0.0;
    juce::LinearSmoothedValue<float> tapeAmount;

    int currentProgram = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StutterFXAudioProcessor)
};
