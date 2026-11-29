#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    constexpr double minBpm = 10.0, maxBpm = 999.0;   // FL Studio: 10-522 BPM

    struct Note { const char* name; double beats; };   // beats < 0 = Anzahl Takte
    const Note notes[] {
        { "1/64", 0.0625 }, { "1/32T", 1.0 / 12.0 }, { "1/32", 0.125 }, { "1/16T", 1.0 / 6.0 },
        { "1/32D", 0.1875 }, { "1/16", 0.25 }, { "1/8T", 1.0 / 3.0 }, { "1/16D", 0.375 },
        { "1/8", 0.5 }, { "1/4T", 2.0 / 3.0 }, { "1/8D", 0.75 }, { "1/4", 1.0 },
        { "1/2T", 4.0 / 3.0 }, { "1/4D", 1.5 }, { "1/2", 2.0 }, { "1/2D", 3.0 },
        { "1 Bar", -1.0 }, { "2 Bars", -2.0 }
    };
    constexpr int numNotes = (int) std::size (notes);

    float noteIndex (const char* name)
    {
        for (int i = 0; i < numNotes; ++i)
            if (juce::String (notes[i].name) == name) return (float) i;
        jassertfalse;
        return 11.0f;
    }

    enum Mode { stereo = 0, pingPong = 1, mono = 2 };
    enum Character { digital = 0, tape = 1, analog = 2, lofi = 3 };

    struct CharSettings
    {
        float satBase, lp, hp, bias, modMs;
        bool flutter, glide, crush;
    };
    const CharSettings charSettings[] {
        { 0.0f,  0.0f,    0.0f,   0.0f,  2.0f, false, false, false },  // Digital: sauber, Zeitwechsel per Crossfade
        { 0.35f, 8500.0f, 35.0f,  0.04f, 3.0f, true,  true,  false },  // Tape: Sättigung, Höhenverlust, Wow & Flutter
        { 0.25f, 4200.0f, 60.0f,  0.02f, 4.0f, false, true,  false },  // Analog (Eimerkette): dunkel, chorusartig
        { 0.3f,  3200.0f, 120.0f, 0.0f,  3.0f, false, true,  true  },  // Lo-Fi: Samplerate & Bits reduziert
    };

    juce::String freqText (float hz)
    {
        return hz >= 1000.0f ? juce::String (hz / 1000.0f, hz >= 10000.0f ? 1 : 2) + " kHz" : juce::String (juce::roundToInt (hz)) + " Hz";
    }

    //==============================================================================
    struct Preset
    {
        const char* name;
        std::vector<std::pair<const char*, float>> values;
    };

    const std::vector<Preset>& factoryPresets()
    {
        static const std::vector<Preset> presets {
            { "Init", {} },
            { "Vocal Throw 1/4",     { { "time", noteIndex ("1/4") }, { "feedback", 0.3f }, { "duck", 0.7f }, { "release", 300.0f },
                                       { "lowCut", 250.0f }, { "highCut", 6000.0f }, { "mix", 0.35f } } },
            { "Slapback",            { { "sync", 0.0f }, { "timeMs", 95.0f }, { "feedback", 0.05f }, { "character", 1.0f },
                                       { "highCut", 7000.0f }, { "mix", 0.3f } } },
            { "Dotted Eighth",       { { "time", noteIndex ("1/8D") }, { "feedback", 0.4f }, { "highCut", 9000.0f }, { "mix", 0.3f } } },
            { "Ping-Pong 1/8",       { { "mode", 1.0f }, { "time", noteIndex ("1/8") }, { "feedback", 0.45f }, { "mix", 0.3f } } },
            { "Trap Vocal 1/8T",     { { "mode", 1.0f }, { "time", noteIndex ("1/8T") }, { "feedback", 0.35f }, { "duck", 0.6f },
                                       { "lowCut", 300.0f }, { "highCut", 7500.0f }, { "mix", 0.3f } } },
            { "Dub Tape Echo",       { { "character", 1.0f }, { "time", noteIndex ("1/8D") }, { "feedback", 0.7f }, { "drive", 0.4f },
                                       { "mod", 0.25f }, { "highCut", 4000.0f }, { "lowCut", 150.0f }, { "mix", 0.35f } } },
            { "Analog Chorus Echo",  { { "character", 2.0f }, { "time", noteIndex ("1/8") }, { "feedback", 0.35f }, { "mod", 0.5f },
                                       { "rate", 1.2f }, { "mix", 0.3f } } },
            { "Lo-Fi Echo",          { { "character", 3.0f }, { "time", noteIndex ("1/4") }, { "feedback", 0.45f }, { "drive", 0.4f },
                                       { "mix", 0.35f } } },
            { "Ambient Wash",        { { "time", noteIndex ("1/4D") }, { "feedback", 0.8f }, { "diffusion", 0.85f }, { "highCut", 5000.0f },
                                       { "lowCut", 200.0f }, { "mix", 0.4f }, { "width", 1.5f }, { "mod", 0.2f } } },
            { "Haas Widener",        { { "sync", 0.0f }, { "timeMs", 12.0f }, { "offset", 0.5f }, { "feedback", 0.0f },
                                       { "width", 2.0f }, { "mix", 0.5f } } },
            { "Big Throw 1/2",       { { "time", noteIndex ("1/2") }, { "feedback", 0.5f }, { "duck", 0.8f }, { "highCut", 5000.0f },
                                       { "diffusion", 0.3f }, { "mix", 0.4f } } },
            { "Telephone Echo",      { { "character", 2.0f }, { "time", noteIndex ("1/8") }, { "feedback", 0.4f }, { "lowCut", 900.0f },
                                       { "highCut", 2800.0f }, { "drive", 0.3f } } },
            { "Metallic Comb",       { { "sync", 0.0f }, { "timeMs", 4.0f }, { "feedback", 0.85f }, { "mix", 0.4f } } },
            { "Infinite Freeze Pad", { { "time", noteIndex ("1/2") }, { "feedback", 0.9f }, { "diffusion", 1.0f }, { "highCut", 6000.0f },
                                       { "mix", 0.5f }, { "mod", 0.15f } } },
            { "Triplet Bounce",      { { "mode", 1.0f }, { "time", noteIndex ("1/4T") }, { "feedback", 0.4f }, { "mix", 0.3f } } },
        };
        return presets;
    }
}

const juce::StringArray EchoFXAudioProcessor::noteNames = []
{
    juce::StringArray names;
    for (const auto& n : notes) names.add (n.name);
    return names;
}();

double EchoFXAudioProcessor::noteToBeats (int index, double barBeats)
{
    const double b = notes[juce::jlimit (0, numNotes - 1, index)].beats;
    return b < 0.0 ? -b * barBeats : b;
}

//==============================================================================
EchoFXAudioProcessor::EchoFXAudioProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    auto p = [this] (const char* id) { return apvts.getRawParameterValue (id); };
    pSync = p ("sync");           pTime = p ("time");          pTimeMs = p ("timeMs");
    pOffset = p ("offset");       pMode = p ("mode");          pFeedback = p ("feedback");
    pLowCut = p ("lowCut");       pHighCut = p ("highCut");    pDiffusion = p ("diffusion");
    pCharacter = p ("character"); pDrive = p ("drive");        pMod = p ("mod");
    pRate = p ("rate");           pDuck = p ("duck");          pRelease = p ("release");
    pWidth = p ("width");         pMix = p ("mix");            pOutput = p ("output");
    pFreeze = p ("freeze");
}

juce::AudioProcessorValueTreeState::ParameterLayout EchoFXAudioProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    auto percent = AudioParameterFloatAttributes().withStringFromValueFunction (
        [] (float v, int) { return String (roundToInt (v * 100.0f)) + " %"; });

    auto skewed = [] (float lo, float hi, float centre, float interval = 0.0f)
    {
        NormalisableRange<float> r (lo, hi, interval);
        r.setSkewForCentre (centre);
        return r;
    };
    auto addFloat = [&layout] (const char* id, const char* name, NormalisableRange<float> r, float def,
                               AudioParameterFloatAttributes attr)
    {
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def, attr));
    };
    auto addChoice = [&layout] (const char* id, const char* name, StringArray choices, int def)
    {
        layout.add (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, choices, def));
    };

    // Zeit
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { "sync", 1 }, "Sync", true));
    addChoice ("time", "Time", noteNames, 11);
    addFloat ("timeMs", "Time (ms)", skewed (1.0f, 5000.0f, 300.0f, 0.1f), 375.0f,
              AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
              {
                  if (v >= 1000.0f) return String (v / 1000.0f, 2) + " s";
                  if (v >= 100.0f)  return String (roundToInt (v)) + " ms";
                  return String (v, 1) + " ms";
              }));
    addFloat ("offset", "R Offset", { -0.5f, 0.5f, 0.01f }, 0.0f,
              AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
              {
                  const int pc = roundToInt (v * 100.0f);
                  return pc == 0 ? String ("L = R") : "R " + String (pc > 0 ? "+" : "") + String (pc) + " %";
              }));
    addChoice ("mode", "Mode", { "Stereo", "Ping-Pong", "Mono" }, 0);

    // Feedback
    addFloat ("feedback", "Feedback", { 0.0f, 1.0f, 0.01f }, 0.35f, percent);
    addFloat ("lowCut", "Low Cut", skewed (20.0f, 2000.0f, 200.0f, 1.0f), 20.0f,
              AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
              { return v <= 20.5f ? String ("Off") : freqText (v); }));
    addFloat ("highCut", "High Cut", skewed (1000.0f, 20000.0f, 5000.0f, 10.0f), 20000.0f,
              AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
              { return v >= 19990.0f ? String ("Off") : freqText (v); }));
    addFloat ("diffusion", "Diffusion", { 0.0f, 1.0f, 0.01f }, 0.0f, percent);

    // Charakter
    addChoice ("character", "Character", { "Digital", "Tape", "Analog", "Lo-Fi" }, 0);
    addFloat ("drive", "Drive", { 0.0f, 1.0f, 0.01f }, 0.0f, percent);
    addFloat ("mod", "Mod Depth", { 0.0f, 1.0f, 0.01f }, 0.0f, percent);
    addFloat ("rate", "Mod Rate", skewed (0.05f, 10.0f, 1.0f, 0.01f), 0.8f,
              AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
              { return String (v, v < 1.0f ? 2 : 1) + " Hz"; }));

    // Ducking & Output
    addFloat ("duck", "Ducking", { 0.0f, 1.0f, 0.01f }, 0.0f, percent);
    addFloat ("release", "Duck Release", skewed (20.0f, 2000.0f, 250.0f, 1.0f), 250.0f,
              AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
              { return String (roundToInt (v)) + " ms"; }));
    addFloat ("width", "Width", { 0.0f, 2.0f, 0.01f }, 1.0f, percent);
    addFloat ("mix", "Mix", { 0.0f, 1.0f, 0.01f }, 0.3f, percent);
    addFloat ("output", "Output", { -18.0f, 6.0f, 0.1f }, 0.0f,
              AudioParameterFloatAttributes().withStringFromValueFunction (
                  [] (float v, int) { return String (v, 1) + " dB"; }));

    layout.add (std::make_unique<AudioParameterBool> (ParameterID { "freeze", 1 }, "Freeze", false));
    return layout;
}

bool EchoFXAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return out == layouts.getMainInputChannelSet();
}

void EchoFXAudioProcessor::prepareToPlay (double sampleRate, int)
{
    sr = sampleRate;
    xfadeLen = juce::jmax (16, (int) (sr * 0.04));   // 40 ms Crossfade bei Zeitwechsel (Digital)

    const int maxMod = (int) (sr * 0.01);             // Reserve für Modulation
    for (auto& l : line) l.prepare ((int) (sr * maxDelaySeconds) + maxMod + 16);
    for (auto& t : timeState) t = {};

    const double apMs[] { 4.77, 7.13, 11.37, 16.91 };
    for (int ch = 0; ch < 2; ++ch)
    {
        for (int k = 0; k < 4; ++k)
            diffusers[ch][k].prepare ((int) (apMs[k] * (ch == 0 ? 1.0 : 1.07) * sr / 1000.0));
        for (auto& f : userFilter[ch]) f.reset();
        charLP[ch].reset();
        charHP[ch].reset();
        dc[ch].prepare ((float) sr);
        dc[ch].reset();
        lofiHold[ch] = 0.0f;
    }
    lastCharacter = -1;
    lofiPhase = 0.0;
    lfoPhase = flutterPhase = 0.0;
    noiseState = noiseTarget = 0.0f;
    duckEnv = 0.0f;
    duckGainState = 1.0f;

    auto init = [this] (juce::LinearSmoothedValue<float>& s, double seconds, float value)
    {
        s.reset (sr, seconds);
        s.setCurrentAndTargetValue (value);
    };
    init (fbSmoothed, 0.03, pFeedback->load());
    init (mixSmoothed, 0.03, pMix->load());
    init (outSmoothed, 0.03, juce::Decibels::decibelsToGain (pOutput->load()));
    init (widthSmoothed, 0.03, pWidth->load());
    init (diffSmoothed, 0.05, pDiffusion->load());
    init (driveSmoothed, 0.03, pDrive->load());
    init (modSmoothed, 0.05, pMod->load());
    init (freezeSmoothed, 0.05, pFreeze->load() > 0.5f ? 1.0f : 0.0f);
    init (lowCutSmoothed, 0.03, pLowCut->load());
    init (highCutSmoothed, 0.03, pHighCut->load());
    for (int ch = 0; ch < 2; ++ch)
    {
        userFilter[ch][0].setCutoff (lowCutSmoothed.getCurrentValue(), (float) sr);
        userFilter[ch][1].setCutoff (highCutSmoothed.getCurrentValue(), (float) sr);
    }
}

double EchoFXAudioProcessor::getTailLengthSeconds() const
{
    const double fb = pFeedback->load();
    if (pFreeze->load() > 0.5f || fb >= 0.995)
        return std::numeric_limits<double>::infinity();
    const double t = lastDelaySeconds.load();
    if (fb < 0.001)
        return t + 0.1;
    // Zeit bis die Echos auf -80 dB abgeklungen sind
    return juce::jmin (120.0, t * (1.0 + std::log (1.0e-4) / std::log (fb)) + 0.5);
}

double EchoFXAudioProcessor::readDelay (int ch, double target, double mod, bool glide, float& out)
{
    auto& t = timeState[ch];
    auto& l = line[ch];
    const double maxD = (double) l.size - 8.0;
    auto clampD = [maxD] (double d) { return juce::jlimit (3.0, maxD, d); };

    if (! t.init)
    {
        t.cur = target;
        t.init = true;
    }

    if (glide)
    {
        // Tape/Analog: Zeitwechsel gleitet (Tonhöhe ändert sich wie bei einem echten Bandecho)
        if (t.fading) { t.cur = t.next; t.fading = false; }
        // Ziel-Geschwindigkeit (max. ±60 % Tonhöhe), mit Trägheit angefahren wie ein echtes Band
        const double coef = 1.0 - std::exp (-1.0 / (0.12 * sr));
        const double inertia = 1.0 - std::exp (-1.0 / (0.015 * sr));
        const double desired = juce::jlimit (-0.6, 0.6, (target - t.cur) * coef);
        t.vel += (desired - t.vel) * inertia;
        t.cur += t.vel;
        out = l.read (clampD (t.cur + mod));
    }
    else
    {
        // Digital: Zeitwechsel per Crossfade zwischen zwei Leseköpfen (keine Tonhöhenänderung)
        if (! t.fading && std::abs (target - t.cur) > 0.5)
        {
            t.next = target;
            t.fading = true;
            t.xf = 0.0f;
        }
        if (t.fading)
        {
            t.xf += 1.0f / (float) xfadeLen;
            if (t.xf >= 1.0f)
            {
                t.cur = t.next;
                t.fading = false;
                out = l.read (clampD (t.cur + mod));
            }
            else
            {
                const float a = l.read (clampD (t.cur + mod));
                const float b = l.read (clampD (t.next + mod));
                out = a + (b - a) * t.xf;
            }
        }
        else
        {
            out = l.read (clampD (t.cur + mod));
        }
    }
    return t.fading ? t.next : t.cur;
}

//==============================================================================
void EchoFXAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numCh = juce::jmin (buffer.getNumChannels(), 2);
    const int numSamples = buffer.getNumSamples();
    for (int ch = getTotalNumInputChannels(); ch < buffer.getNumChannels(); ++ch)
        buffer.clear (ch, 0, numSamples);
    if (numCh == 0 || numSamples == 0)
        return;

    // ---- Host-Infos ----
    double bpm = 120.0, barBeats = 4.0;
    if (auto* ph = getPlayHead())
    {
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) bpm = *b;
            if (auto ts = pos->getTimeSignature())
                if (ts->numerator > 0 && ts->denominator > 0)
                    barBeats = ts->numerator * 4.0 / ts->denominator;
        }
    }
    if (! std::isfinite (bpm)) bpm = 120.0;
    bpm = juce::jlimit (minBpm, maxBpm, bpm);
    barBeats = juce::jlimit (0.25, 64.0, barBeats);

    // ---- Parameter ----
    const int mode = numCh < 2 ? stereo : (int) pMode->load();
    const int character = juce::jlimit (0, 3, (int) pCharacter->load());
    const auto& cs = charSettings[character];

    double seconds = pSync->load() > 0.5f ? noteToBeats ((int) pTime->load(), barBeats) * 60.0 / bpm
                                          : pTimeMs->load() / 1000.0;
    const bool clamped = seconds > maxDelaySeconds;
    seconds = juce::jlimit (0.0001, maxDelaySeconds, seconds);
    const double offset = mode == mono ? 0.0 : (double) pOffset->load();
    const double secondsR = juce::jlimit (0.0001, maxDelaySeconds, seconds * (1.0 + offset));
    const double targetL = seconds * sr, targetR = secondsR * sr;
    lastDelaySeconds.store (juce::jmax (seconds, secondsR));

    fbSmoothed.setTargetValue (pFeedback->load());
    mixSmoothed.setTargetValue (pMix->load());
    outSmoothed.setTargetValue (juce::Decibels::decibelsToGain (pOutput->load()));
    widthSmoothed.setTargetValue (mode == mono ? 1.0f : pWidth->load());
    diffSmoothed.setTargetValue (pDiffusion->load());
    driveSmoothed.setTargetValue (pDrive->load());
    modSmoothed.setTargetValue (pMod->load());
    freezeSmoothed.setTargetValue (pFreeze->load() > 0.5f ? 1.0f : 0.0f);
    lowCutSmoothed.setTargetValue (pLowCut->load());
    highCutSmoothed.setTargetValue (pHighCut->load());

    if (character != lastCharacter)
    {
        for (int ch = 0; ch < 2; ++ch)
        {
            charLP[ch].setCutoff (cs.lp > 0.0f ? cs.lp : 20000.0f, (float) sr);
            charHP[ch].setCutoff (cs.hp > 0.0f ? cs.hp : 5.0f, (float) sr);
        }
        lastCharacter = character;
    }

    const float rate = pRate->load();
    const float duckAmount = pDuck->load();
    // Ducking in zwei Stufen: schneller Pegelverfolger + Gain, der mit "Release" zurückkommt
    const float envAttack  = std::exp (-1.0f / (0.001f * (float) sr));
    const float envRelease = std::exp (-1.0f / (0.04f * (float) sr));
    const float gainDown   = std::exp (-1.0f / (0.005f * (float) sr));
    const float gainUp     = std::exp (-1.0f / (pRelease->load() * 0.00025f * (float) sr));   // ~ganz zurück nach "Release"
    const float modSamplesPerUnit = cs.modMs * (float) sr / 1000.0f;
    const double lfoInc = rate / sr, flutterInc = 6.3 / sr, lofiInc = 11025.0 / sr;
    const double twoPi = juce::MathConstants<double>::twoPi;
    const float apGain = 0.62f;

    float* dataL = buffer.getWritePointer (0);
    float* dataR = numCh > 1 ? buffer.getWritePointer (1) : nullptr;
    float peakIn = 0.0f, peakOut = 0.0f, peakWet = 0.0f;
    double curL = targetL, curR = targetR;

    for (int i = 0; i < numSamples; ++i)
    {
        const float inL = dataL[i];
        const float inR = dataR != nullptr ? dataR[i] : inL;
        const float inMono = 0.5f * (inL + inR);

        const float fb    = fbSmoothed.getNextValue();
        const float mix   = mixSmoothed.getNextValue();
        const float outG  = outSmoothed.getNextValue();
        const float width = widthSmoothed.getNextValue();
        const float diff  = diffSmoothed.getNextValue();
        const float drive = driveSmoothed.getNextValue();
        const float mod   = modSmoothed.getNextValue();
        const float fz    = freezeSmoothed.getNextValue();

        if (lowCutSmoothed.isSmoothing() || highCutSmoothed.isSmoothing() || i == 0)
        {
            const float lc = lowCutSmoothed.getNextValue(), hc = highCutSmoothed.getNextValue();
            for (int ch = 0; ch < 2; ++ch)
            {
                userFilter[ch][0].setCutoff (lc, (float) sr);
                userFilter[ch][1].setCutoff (hc, (float) sr);
            }
        }
        const float lowCut = lowCutSmoothed.getCurrentValue(), highCut = highCutSmoothed.getCurrentValue();
        const float lcBlend = juce::jlimit (0.0f, 1.0f, (lowCut - 20.0f) / 10.0f);      // 20 Hz = aus
        const float hcBlend = juce::jlimit (0.0f, 1.0f, (20000.0f - highCut) / 4000.0f); // 20 kHz = aus

        // ---- Modulation (LFO + Tape-Flutter) ----
        lfoPhase += lfoInc;
        if (lfoPhase >= 1.0) lfoPhase -= 1.0;
        float mL = (float) std::sin (twoPi * lfoPhase);
        float mR = (float) std::sin (twoPi * (lfoPhase + 0.25));
        if (cs.flutter)
        {
            flutterPhase += flutterInc;
            if (flutterPhase >= 1.0) flutterPhase -= 1.0;
            if (++noiseCounter >= 64) { noiseCounter = 0; noiseTarget = random.nextFloat() * 2.0f - 1.0f; }
            noiseState += (noiseTarget - noiseState) * 0.002f;
            const float extra = 0.15f * (float) std::sin (twoPi * flutterPhase) + 0.25f * noiseState;
            mL += extra;
            mR += extra;
        }
        const double modL = mod * modSamplesPerUnit * mL;
        const double modR = mod * modSamplesPerUnit * mR;

        // ---- Lesen ----
        float raw[2];
        curL = readDelay (0, targetL, modL, cs.glide, raw[0]);
        curR = readDelay (1, mode == mono ? targetL : targetR, modR, cs.glide, raw[1]);

        // ---- Echo-Bearbeitung (liegt in der Feedback-Schleife -> jedes Echo wird weiter verändert) ----
        bool lofiTick = false;
        if (cs.crush)
        {
            lofiPhase += lofiInc;
            if (lofiPhase >= 1.0) { lofiPhase -= 1.0; lofiTick = true; }
        }
        const float satAmount = cs.satBase + drive * (1.0f - cs.satBase);
        const bool saturating = character != digital || drive > 0.001f;
        const float threshold = 1.2f - satAmount;
        const float bias = cs.bias * satAmount;
        const float q = std::pow (2.0f, 9.0f - 4.0f * drive);

        float echoOut[2];
        for (int ch = 0; ch < 2; ++ch)
        {
            float y = raw[ch];

            // Diffusion: Allpass-Kette, stufenlos eingeblendet
            float a = y;
            for (auto& ap : diffusers[ch]) a = ap.process (a, apGain);
            y += (a - y) * diff;

            float lp, hp;
            userFilter[ch][0].process (y, lp, hp);
            y += (hp - y) * lcBlend;
            userFilter[ch][1].process (y, lp, hp);
            y += (lp - y) * hcBlend;

            if (character != digital)
            {
                y = charHP[ch].process (y);
                y = charLP[ch].process (y);
            }
            if (saturating)
                y = echo::saturate (y, threshold, bias);
            if (cs.crush)
            {
                if (lofiTick) lofiHold[ch] = std::round (y * q) / q;
                y = lofiHold[ch];
            }
            if (character != digital)
                y = dc[ch].process (y);

            // Freeze: unverändert im Kreis laufen lassen
            echoOut[ch] = y + (raw[ch] - y) * fz;
        }

        // ---- Schreiben (Routing je nach Modus) ----
        const float fbGain = fb + (1.0f - fb) * fz;
        const float inGain = 1.0f - fz;
        float wL, wR;
        switch (mode)
        {
            case pingPong: wL = inMono * inGain + echoOut[1] * fbGain; wR = echoOut[0] * fbGain; break;
            case mono:     wL = wR = inMono * inGain + echoOut[0] * fbGain; break;
            default:       wL = inL * inGain + echoOut[0] * fbGain; wR = inR * inGain + echoOut[1] * fbGain; break;
        }
        line[0].push (echo::softLimit (wL));
        line[1].push (echo::softLimit (wR));

        // ---- Stereo-Breite ----
        const float mid = 0.5f * (echoOut[0] + echoOut[1]);
        const float side = 0.5f * (echoOut[0] - echoOut[1]) * width;
        float wetL = mid + side, wetR = mid - side;

        // ---- Ducking: Echos leiser, solange das Eingangssignal laut ist ----
        const float level = juce::jmax (std::abs (inL), std::abs (inR));
        duckEnv = level > duckEnv ? level + envAttack * (duckEnv - level) : level + envRelease * (duckEnv - level);
        const float envDb = juce::Decibels::gainToDecibels (duckEnv, -100.0f);
        const float targetGain = 1.0f - duckAmount * juce::jlimit (0.0f, 1.0f, (envDb + 45.0f) / 30.0f);
        duckGainState = targetGain + (targetGain < duckGainState ? gainDown : gainUp) * (duckGainState - targetGain);
        const float duckGain = duckGainState;
        wetL *= duckGain;
        wetR *= duckGain;

        // ---- Mix: bis 50 % bleibt das Original voll, ab 50 % die Echos ----
        const float dryG = juce::jmin (1.0f, 2.0f * (1.0f - mix));
        const float wetG = juce::jmin (1.0f, 2.0f * mix);
        const float oL = (inL * dryG + wetL * wetG) * outG;
        const float oR = (inR * dryG + wetR * wetG) * outG;

        dataL[i] = oL;
        if (dataR != nullptr) dataR[i] = oR;

        peakIn = juce::jmax (peakIn, level);
        peakOut = juce::jmax (peakOut, std::abs (oL), std::abs (oR));
        peakWet = juce::jmax (peakWet, std::abs (wetL), std::abs (wetR));
        if (i == numSamples - 1) ui.duckGain.store (duckGain);
    }

    // Sicherheitsnetz: sollte je etwas Ungültiges entstehen, Leitungen leeren statt Krach
    if (! std::isfinite (peakOut))
    {
        for (auto& l : line) l.clear();
        for (auto& d : diffusers) for (auto& ap : d) ap.clear();
        for (auto& f : userFilter) for (auto& s : f) s.reset();
        buffer.clear();
        peakOut = peakWet = 0.0f;
    }

    // ---- GUI-Status ----
    auto decay = [] (float& m, float peak) { m = juce::jmax (peak, m * 0.85f); return m; };
    ui.inLevel.store (decay (meterIn, peakIn));
    ui.outLevel.store (decay (meterOut, peakOut));
    ui.wetLevel.store (decay (meterWet, peakWet));
    ui.bpm.store (bpm);
    ui.barBeats.store (barBeats);
    ui.timeLms.store ((float) (curL / sr * 1000.0));
    ui.timeRms.store ((float) (curR / sr * 1000.0));
    ui.freeze.store (freezeSmoothed.getCurrentValue());
    ui.clamped.store (clamped);
}

//==============================================================================
int EchoFXAudioProcessor::getNumPrograms()
{
    return (int) factoryPresets().size();
}

const juce::String EchoFXAudioProcessor::getProgramName (int index)
{
    const auto& presets = factoryPresets();
    return juce::isPositiveAndBelow (index, (int) presets.size()) ? presets[(size_t) index].name : "";
}

void EchoFXAudioProcessor::setCurrentProgram (int index)
{
    // Hosts rufen das u. a. beim Wiederherstellen eines Projekts auf -> nur bei echtem Wechsel laden
    if (index != currentProgram)
        loadFactoryPreset (index);
}

void EchoFXAudioProcessor::loadFactoryPreset (int index)
{
    const auto& presets = factoryPresets();
    if (! juce::isPositiveAndBelow (index, (int) presets.size()))
        return;

    currentProgram = index;
    for (auto* param : getParameters())
        if (auto* p = dynamic_cast<juce::RangedAudioParameter*> (param))
            if (p->paramID != "freeze")
                p->setValueNotifyingHost (p->getDefaultValue());

    for (const auto& [id, value] : presets[(size_t) index].values)
        if (auto* p = apvts.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void EchoFXAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("program", currentProgram, nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void EchoFXAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml (*xml);
            currentProgram = juce::jlimit (0, getNumPrograms() - 1, (int) tree.getProperty ("program", 0));
            apvts.replaceState (tree);
        }
}

juce::AudioProcessorEditor* EchoFXAudioProcessor::createEditor()
{
    return new EchoFXAudioProcessorEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new EchoFXAudioProcessor();
}
