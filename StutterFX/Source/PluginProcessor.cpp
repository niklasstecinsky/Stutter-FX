#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    constexpr int numRates = 8;
    const double rateBeatsTable[numRates] { 2.0, 1.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125, 0.0625 };
    const int    straightRates[] { 0, 1, 2, 4, 6, 7 };            // Indizes der geraden Werte
    constexpr double minBeats = 0.0625;

    // Tempo-Bereich: FL Studio erlaubt 10-522 BPM, andere Hosts bis 999
    constexpr double minBpm = 10.0, maxBpm = 999.0;
    constexpr double maxSliceSeconds = 2.0 * 60.0 / minBpm;      // 1/2 Note bei 10 BPM = 12 s
    constexpr double maxTapeSeconds = 48.0;                       // 2 Takte 4/4 bei 10 BPM

    // Raster in Vierteln; negative Werte = Anzahl Takte (Taktart vom Host)
    const double quantizeDiv[] { 0.0, 0.25, 0.5, 1.0, 2.0, -1.0 };   // Off, 1/16, 1/8, 1/4, 1/2, 1 Bar
    const double intervalDiv[] { 1.0, 2.0, -1.0 };                    // 1 Beat, 2 Beats, 1 Bar
    const double rollDiv[]     { 0.0, 1.0, 2.0, -1.0, -2.0 };         // Off, 1 Beat, 2 Beats, 1 Bar, 2 Bars
    const double tapeDiv[]     { 0.5, 1.0, 2.0, -1.0, -2.0 };         // 1/8, 1/4, 1/2, 1 Bar, 2 Bars

    template <size_t N>
    double lookup (const double (&table)[N], float index)
    {
        return table[juce::jlimit (0, (int) N - 1, (int) index)];
    }

    // Rasterwert in Viertel umrechnen (Takte je nach Taktart)
    double resolveBeats (double v, double barBeats) { return v < 0.0 ? -v * barBeats : v; }

    // MIDI-Notenbelegung (Tonklasse -> Rate-Index). -2 = Rate vom Regler, -3 = Tape-Stop, -1 = nichts
    int midiNoteToAction (int note)
    {
        static const int map[12] { 1, -3, 2, 0, 4, 6, -2, 7, -1, 3, -1, 5 };
        return map[note % 12];
    }

    // Kubische Hermite-Interpolation in einem linearen Puffer
    inline float hermite (const float* d, int len, double pos) noexcept
    {
        const int i1 = (int) pos;
        const float f = (float) (pos - i1);
        auto at = [d, len] (int i) { return d[juce::jlimit (0, len - 1, i)]; };
        const float y0 = at (i1 - 1), y1 = at (i1), y2 = at (i1 + 1), y3 = at (i1 + 2);
        const float c1 = 0.5f * (y2 - y0);
        const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
        const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * f + c2) * f + c1) * f + y1;
    }

    // Dieselbe Interpolation in einem Ringpuffer beliebiger Größe
    inline float hermiteRing (const float* d, int size, double pos) noexcept
    {
        const double fl = std::floor (pos);
        const float f = (float) (pos - fl);
        auto base = (long long) fl % size;
        if (base < 0) base += size;
        const int i1 = (int) base;
        const int i0 = i1 == 0 ? size - 1 : i1 - 1;
        const int i2 = i1 + 1 == size ? 0 : i1 + 1;
        const int i3 = i2 + 1 == size ? 0 : i2 + 1;
        const float y0 = d[i0], y1 = d[i1], y2 = d[i2], y3 = d[i3];
        const float c1 = 0.5f * (y2 - y0);
        const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
        const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * f + c2) * f + c1) * f + y1;
    }

    juce::String freqText (float hz)
    {
        return hz >= 1000.0f ? juce::String (hz / 1000.0f, 1) + " kHz" : juce::String ((int) hz) + " Hz";
    }

    float toneToLowpass (float t)  { return 20000.0f * std::pow (0.01f, -t); } // t < 0: 20 kHz .. 200 Hz
    float toneToHighpass (float t) { return 20.0f * std::pow (200.0f, t); }    // t > 0: 20 Hz .. 4 kHz

    //==============================================================================
    struct Preset
    {
        const char* name;
        std::vector<std::pair<const char*, float>> values;
    };

    const std::vector<Preset>& factoryPresets()
    {
        static const std::vector<Preset> presets {
            { "Init",                {} },
            { "Classic 1/16 Repeat", { { "rate", 4 }, { "quantize", 1 } } },
            { "Build-Up Roll",       { { "rate", 2 }, { "roll", 1 }, { "quantize", 3 }, { "tone", 0.25f } } },
            { "Trap Hat Roll",       { { "rate", 6 }, { "gate", 0.55f }, { "quantize", 1 } } },
            { "Triplet Bounce",      { { "rate", 5 }, { "gate", 0.7f }, { "decay", 0.04f }, { "quantize", 1 } } },
            { "Tape Stop Ending",    { { "tapeLen", 3 }, { "quantize", 5 } } },
            { "Quick Tape Brake",    { { "tapeLen", 1 }, { "quantize", 3 } } },
            { "Glitch Machine",      { { "mode", 1 }, { "chance", 0.35f }, { "variation", 0.7f },
                                       { "reverse", 3 }, { "spread", 0.5f }, { "gate", 0.8f } } },
            { "Pitch Riser",         { { "rate", 4 }, { "pitchStep", 1.0f }, { "roll", 3 }, { "quantize", 3 } } },
            { "Pitch Dive",          { { "rate", 4 }, { "pitchStep", -1.0f }, { "decay", 0.04f }, { "tone", -0.3f } } },
            { "Reverse Echo",        { { "rate", 2 }, { "reverse", 1 }, { "decay", 0.2f }, { "quantize", 3 } } },
            { "Ping-Pong Chop",      { { "rate", 4 }, { "spread", 0.85f }, { "gate", 0.75f }, { "reverse", 2 } } },
            { "Lo-Fi Chop",          { { "rate", 3 }, { "gate", 0.5f }, { "tone", -0.55f }, { "pitch", -12.0f } } },
            { "Vocal Gate",          { { "rate", 2 }, { "gate", 0.35f }, { "quantize", 2 } } },
            { "Telephone Build",     { { "rate", 2 }, { "roll", 2 }, { "tone", 0.65f }, { "quantize", 5 } } },
            { "Random Stutters",     { { "mode", 1 }, { "chance", 0.25f }, { "interval", 1 }, { "variation", 0.4f } } },
        };
        return presets;
    }
}

const juce::StringArray StutterFXAudioProcessor::rateNames {
    "1/2", "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32", "1/64"
};

//==============================================================================
StutterFXAudioProcessor::StutterFXAudioProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    auto p = [this] (const char* id) { return apvts.getRawParameterValue (id); };
    pStutter = p ("stutter");   pTape = p ("tape");         pMode = p ("mode");
    pRate = p ("rate");         pQuantize = p ("quantize"); pRoll = p ("roll");
    pReverse = p ("reverse");   pGate = p ("gate");         pDecay = p ("decay");
    pPitch = p ("pitch");       pPitchStep = p ("pitchStep"); pSpread = p ("spread");
    pTone = p ("tone");         pMix = p ("mix");           pOutput = p ("output");
    pChance = p ("chance");     pInterval = p ("interval"); pVariation = p ("variation");
    pTapeLen = p ("tapeLen");
}

juce::AudioProcessorValueTreeState::ParameterLayout StutterFXAudioProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    auto percent = AudioParameterFloatAttributes().withStringFromValueFunction (
        [] (float v, int) { return String (roundToInt (v * 100.0f)) + " %"; });
    auto semis = AudioParameterFloatAttributes().withStringFromValueFunction (
        [] (float v, int) { return (v > 0.0f ? "+" : "") + String (v, std::abs (v - std::round (v)) < 0.01f ? 0 : 1) + " st"; });

    auto addChoice = [&layout] (const char* id, const char* name, StringArray choices, int def)
    {
        layout.add (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, choices, def));
    };
    auto addFloat = [&layout] (const char* id, const char* name, NormalisableRange<float> r, float def,
                               AudioParameterFloatAttributes attr)
    {
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def, attr));
    };

    // Performance
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { "stutter", 1 }, "Stutter", false));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { "tape", 1 }, "Tape Stop", false));

    // Repeat
    addChoice ("rate", "Rate", rateNames, 4);
    addChoice ("quantize", "Quantize", { "Off", "1/16", "1/8", "1/4", "1/2", "1 Bar" }, 0);
    addChoice ("roll", "Roll", { "Off", "1 Beat", "2 Beats", "1 Bar", "2 Bars" }, 0);
    addChoice ("reverse", "Reverse", { "Off", "On", "Alternate", "Random" }, 0);
    addFloat ("gate", "Gate", { 0.05f, 1.0f, 0.01f }, 1.0f, percent);
    addFloat ("decay", "Decay", { 0.0f, 0.9f, 0.01f }, 0.0f, percent);

    // Pitch & Space
    addFloat ("pitch", "Pitch", { -24.0f, 24.0f, 0.1f }, 0.0f, semis);
    addFloat ("pitchStep", "Pitch Step", { -3.0f, 3.0f, 0.05f }, 0.0f, semis);
    addFloat ("spread", "Spread", { 0.0f, 1.0f, 0.01f }, 0.0f, percent);

    // Auto
    addChoice ("mode", "Mode", { "Manual", "Auto" }, 0);
    addChoice ("interval", "Auto Length", { "1 Beat", "2 Beats", "1 Bar" }, 0);
    addFloat ("chance", "Chance", { 0.0f, 1.0f, 0.01f }, 0.3f, percent);
    addFloat ("variation", "Variation", { 0.0f, 1.0f, 0.01f }, 0.0f, percent);

    // Tape / Output
    addChoice ("tapeLen", "Tape Length", { "1/8", "1/4", "1/2", "1 Bar", "2 Bars" }, 2);
    addFloat ("tone", "Tone", { -1.0f, 1.0f, 0.01f }, 0.0f,
              AudioParameterFloatAttributes().withStringFromValueFunction ([] (float t, int)
              {
                  if (t < -0.01f) return "LP " + freqText (toneToLowpass (t));
                  if (t >  0.01f) return "HP " + freqText (toneToHighpass (t));
                  return String ("Off");
              }));
    addFloat ("mix", "Mix", { 0.0f, 1.0f, 0.01f }, 1.0f, percent);
    addFloat ("output", "Output", { -18.0f, 6.0f, 0.1f }, 0.0f,
              AudioParameterFloatAttributes().withStringFromValueFunction (
                  [] (float v, int) { return String (v, 1) + " dB"; }));
    return layout;
}

bool StutterFXAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return out == layouts.getMainInputChannelSet();
}

void StutterFXAudioProcessor::prepareToPlay (double sampleRate, int)
{
    sr = sampleRate;
    fadeLen = juce::jmax (1, (int) (sr * 0.002)); // 2 ms Anti-Klick-Fades

    // Puffer für das langsamste Tempo (10 BPM) auslegen
    sliceBuffer.setSize (2, (int) (sr * maxSliceSeconds) + 16);
    sliceBuffer.clear();

    historySize = (int) (sr * (maxTapeSeconds * 0.5 + 1.0)) + 16; // Tape-Verzögerung max. halbe Dauer
    history.setSize (2, historySize);
    history.clear();
    writePos = 0;

    stutterAmount.reset (sr, 0.006); stutterAmount.setCurrentAndTargetValue (0.0f);
    tapeAmount.reset (sr, 0.008);    tapeAmount.setCurrentAndTargetValue (0.0f);
    mixSmoothed.reset (sr, 0.02);    mixSmoothed.setCurrentAndTargetValue (pMix->load());
    toneSmoothed.reset (sr, 0.03);   toneSmoothed.setCurrentAndTargetValue (pTone->load());
    outputGain.reset (sr, 0.02);     outputGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pOutput->load()));

    for (auto& f : toneFilter) f.reset();
    stutterOn = stutterPending = engaged = false;
    tapeOn = tapePending = tapeEngaged = false;
    autoActive = false;
    lastAutoGrid = lastQuantGrid = -1;
    midiStackSize = 0;
    midiTapeHeld = 0;
    declick = 0;
}

int StutterFXAudioProcessor::fadeFor (double sliceSamples) const
{
    // 2 ms, bei extrem kurzen Schnipseln (z. B. 1/64 bei 500+ BPM) höchstens ein Viertel davon
    return juce::jlimit (1, fadeLen, (int) (sliceSamples * 0.25));
}

int StutterFXAudioProcessor::requestedRateIndex() const
{
    const int panelRate = juce::jlimit (0, numRates - 1, (int) pRate->load());
    if (midiStackSize > 0)
    {
        const int action = midiNoteToAction (midiRateNoteStack[midiStackSize - 1]);
        return action >= 0 ? action : panelRate;
    }
    return panelRate;
}

void StutterFXAudioProcessor::handleMidi (const juce::MidiMessage& m)
{
    if (m.isAllNotesOff() || m.isAllSoundOff())
    {
        midiStackSize = 0;
        midiTapeHeld = 0;
        return;
    }
    if (! (m.isNoteOn() || m.isNoteOff()))
        return;

    const int note = m.getNoteNumber();
    const int action = midiNoteToAction (note);
    if (action == -1)
        return;

    if (action == -3)
    {
        midiTapeHeld = m.isNoteOn() ? midiTapeHeld + 1 : juce::jmax (0, midiTapeHeld - 1);
        return;
    }

    // Note aus dem Stack entfernen (falls vorhanden), bei Note-On oben neu ablegen
    int w = 0;
    for (int r = 0; r < midiStackSize; ++r)
        if (midiRateNoteStack[r] != note)
            midiRateNoteStack[w++] = midiRateNoteStack[r];
    midiStackSize = w;

    if (m.isNoteOn() && midiStackSize < (int) std::size (midiRateNoteStack))
        midiRateNoteStack[midiStackSize++] = note;

    if (requestedRateIndex() != activeRateIndex)
        rateChangeRequested = true;
}

void StutterFXAudioProcessor::beginCapture (double beatsPerSample, float variation, double startOffsetBeats)
{
    const bool wasAudible = engaged && stutterAmount.getCurrentValue() > 0.0f;

    activeRateIndex = requestedRateIndex();
    rateChangeRequested = false;
    int rateIndex = activeRateIndex;

    // Variation: zufällig auf eine benachbarte gerade Rate springen
    if (variation > 0.0f && random.nextFloat() < variation)
    {
        int pos = 0;
        for (int i = 0; i < (int) std::size (straightRates); ++i)
            if (rateBeatsTable[straightRates[i]] >= rateBeatsTable[rateIndex] - 1e-9) pos = i;
        int step = random.nextInt (4) - 2;  // -2, -1, 0, +1
        if (step >= 0) ++step;              // -> -2, -1, +1, +2
        rateIndex = straightRates[juce::jlimit (1, (int) std::size (straightRates) - 1, pos + step)];
    }

    currentBeats = rateBeatsTable[rateIndex];
    ui.rateIndex.store (rateIndex);
    ui.rateBeats.store ((float) currentBeats);

    startSlice (beatsPerSample, startOffsetBeats);

    if (wasAudible)
    {
        // Retrigger während hörbarer Wiederholung: kurz vom letzten Wert überblenden
        declick = fadeLen;
        heldWet[0] = lastWet[0];
        heldWet[1] = lastWet[1];
    }
    else
    {
        declick = 0;
        for (auto& f : toneFilter) f.reset();
    }
}

void StutterFXAudioProcessor::startSlice (double beatsPerSample, double startOffsetBeats)
{
    // Neue Aufnahme von currentBeats. startOffsetBeats = wie weit die Rasterlinie schon
    // zurückliegt (Bruchteil eines Samples) -> Schnipsel-Grenzen liegen exakt im Songraster.
    engaged = true;
    phase = 0;
    repeat = 0;
    recordedLen = 0;
    repeatGain = 1.0f;
    beatsElapsed = 0.0;
    beatsInSlice = juce::jmax (0.0, startOffsetBeats);
    nextRollAt = blockRollBeats;

    const double len = currentBeats / beatsPerSample;
    capturedLen = juce::jlimit (1, sliceBuffer.getNumSamples() - 8, (int) std::lround (len));
    curL = capturedLen;
    curFade = fadeFor (len);
    curSpeed = 1.0;
    curReverse = false;
    curPanL = curPanR = 1.0f;

    for (auto& p : ui.peaks) p.store (0.0f, std::memory_order_relaxed);
}

void StutterFXAudioProcessor::updateRepeatSettings (float pitch, float pitchStep, int reverseMode, float spread)
{
    const double semis = juce::jlimit (-36.0, 36.0, (double) pitch + (double) pitchStep * (repeat - 1));
    curSpeed = std::pow (2.0, semis / 12.0);

    switch (reverseMode)
    {
        case 1:  curReverse = true; break;
        case 2:  curReverse = (repeat % 2) == 1; break;
        case 3:  curReverse = random.nextBool(); break;
        default: curReverse = false; break;
    }

    const float pan = ((repeat % 2) == 1 ? -1.0f : 1.0f) * spread;
    curPanL = pan > 0.0f ? 1.0f - pan : 1.0f;
    curPanR = pan < 0.0f ? 1.0f + pan : 1.0f;
}

//==============================================================================
void StutterFXAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;

    const int numCh = juce::jmin (buffer.getNumChannels(), 2);
    const int numSamples = buffer.getNumSamples();
    for (int ch = getTotalNumInputChannels(); ch < buffer.getNumChannels(); ++ch)
        buffer.clear (ch, 0, numSamples);
    if (numCh == 0 || numSamples == 0)
        return;

    // ---- Host-Infos (Tempo, Position, Taktart, Transport) ----
    double bpm = 120.0, ppq = 0.0, barBeats = 4.0, lastBarStart = 0.0;
    bool playing = false, hasPpq = false;
    if (auto* ph = getPlayHead())
    {
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) bpm = *b;
            if (auto p = pos->getPpqPosition()) { ppq = *p; hasPpq = std::isfinite (ppq); }
            if (auto ts = pos->getTimeSignature())
                if (ts->numerator > 0 && ts->denominator > 0)
                    barBeats = ts->numerator * 4.0 / ts->denominator;   // z. B. 3/4 -> 3, 6/8 -> 3, 7/8 -> 3,5
            if (auto lb = pos->getPpqPositionOfLastBarStart()) lastBarStart = *lb;
            playing = pos->getIsPlaying();
        }
    }
    if (! std::isfinite (bpm)) bpm = 120.0;
    bpm = juce::jlimit (minBpm, maxBpm, bpm);
    barBeats = juce::jlimit (0.25, 64.0, barBeats);
    // Taktanfang als konstanter Rasterursprung (Rest modulo Taktlänge)
    const double barOrigin = std::isfinite (lastBarStart) ? lastBarStart - std::floor (lastBarStart / barBeats) * barBeats : 0.0;

    const bool gridOk = playing && hasPpq;
    const double beatsPerSample = bpm / 60.0 / sr;

    // ---- Parameter ----
    const bool  autoMode   = pMode->load() > 0.5f;
    const float gate       = pGate->load();
    const float decay      = pDecay->load();
    const float chance     = pChance->load();
    const float variation  = pVariation->load();
    const float pitch      = pPitch->load();
    const float pitchStep  = pPitchStep->load();
    const float spread     = numCh > 1 ? pSpread->load() : 0.0f;
    const int   reverseMode = (int) pReverse->load();

    const double qRaw = lookup (quantizeDiv, pQuantize->load());
    const double qBeats = resolveBeats (qRaw, barBeats);
    const double qOrigin = qRaw < 0.0 ? barOrigin : 0.0;
    const double aRaw = lookup (intervalDiv, pInterval->load());
    const double autoBeats = resolveBeats (aRaw, barBeats);
    const double autoOrigin = aRaw < 0.0 ? barOrigin : 0.0;
    blockRollBeats = resolveBeats (lookup (rollDiv, pRoll->load()), barBeats);
    const double tapeBeatsNow = resolveBeats (lookup (tapeDiv, pTapeLen->load()), barBeats);

    mixSmoothed.setTargetValue (pMix->load());
    toneSmoothed.setTargetValue (pTone->load());
    outputGain.setTargetValue (juce::Decibels::decibelsToGain (pOutput->load()));

    if (requestedRateIndex() != activeRateIndex)
        rateChangeRequested = true;

    if (! autoMode || ! gridOk)
    {
        autoActive = false;
        lastAutoGrid = -1;
    }

    auto updateTone = [this] (float t)
    {
        const float fc = t < 0.0f ? juce::jmin (toneToLowpass (t), (float) sr * 0.45f) : toneToHighpass (t);
        for (auto& f : toneFilter) f.setCutoff (fc, (float) sr);
    };
    updateTone (toneSmoothed.getCurrentValue());

    // Rasterlinie: Index und wie weit sie zurückliegt (in Beats)
    auto gridIndex = [] (double ppqNow, double div, double origin)
    {
        return (long long) std::floor ((ppqNow - origin) / div + 1e-9);
    };
    auto edgeOffset = [beatsPerSample] (double ppqNow, double div, double origin, long long idx)
    {
        const double d = ppqNow - (origin + (double) idx * div);
        return d >= 0.0 && d < 2.0 * beatsPerSample ? d : 0.0;   // bei Sprüngen (Loop) nicht verschieben
    };

    const int maxSlice = sliceBuffer.getNumSamples() - 8;
    auto midiIt = midi.cbegin();
    const auto midiEnd = midi.cend();

    for (int i = 0; i < numSamples; ++i)
    {
        // ---- MIDI sample-genau ----
        while (midiIt != midiEnd && (*midiIt).samplePosition <= i)
        {
            handleMidi ((*midiIt).getMessage());
            ++midiIt;
        }

        const double ppqNow = ppq + i * beatsPerSample;

        // ---- Auto-Modus: auf jedem Raster-Schritt würfeln ----
        bool autoRetrigger = false;
        double autoOffset = 0.0;
        if (autoMode && gridOk)
        {
            const auto grid = gridIndex (ppqNow, autoBeats, autoOrigin);
            if (grid != lastAutoGrid)
            {
                if (lastAutoGrid >= 0)
                {
                    autoActive = random.nextFloat() < chance;
                    autoRetrigger = autoActive;
                    autoOffset = edgeOffset (ppqNow, autoBeats, autoOrigin, grid);
                }
                lastAutoGrid = grid;
            }
        }

        // ---- Quantisierung: Start erst auf der nächsten Rasterlinie ----
        bool quantEdge = true;
        double quantOffset = 0.0;
        if (qBeats > 0.0 && gridOk)
        {
            const auto grid = gridIndex (ppqNow, qBeats, qOrigin);
            quantEdge = grid != lastQuantGrid;
            if (quantEdge && lastQuantGrid >= 0)
                quantOffset = edgeOffset (ppqNow, qBeats, qOrigin, grid);
            lastQuantGrid = grid;
        }
        else
        {
            lastQuantGrid = -1;
        }

        // ---- Stutter-Logik ----
        const bool manualWanted = pStutter->load (std::memory_order_relaxed) > 0.5f || midiStackSize > 0;
        const bool wanted = manualWanted || autoActive;

        if (! wanted)
        {
            stutterOn = false;
            stutterPending = false;
        }
        else if (! stutterOn && ! stutterPending)
        {
            stutterPending = true;
        }

        if (stutterPending && (quantEdge || autoRetrigger))
        {
            stutterPending = false;
            stutterOn = true;
            beginCapture (beatsPerSample, variation, autoRetrigger ? autoOffset : quantOffset);
        }
        else if (stutterOn && autoRetrigger && ! manualWanted)
        {
            beginCapture (beatsPerSample, variation, autoOffset);
        }

        stutterAmount.setTargetValue (stutterOn ? 1.0f : 0.0f);
        const float s   = stutterAmount.getNextValue();
        const float mix = mixSmoothed.getNextValue();
        const float out = outputGain.getNextValue();

        if (toneSmoothed.isSmoothing())
            updateTone (toneSmoothed.getNextValue());
        const float tone = toneSmoothed.getCurrentValue();

        // ---- Stutter-Engine ----
        if (engaged)
        {
            const bool first = repeat == 0;
            // Länge dieses Schnipsels aus den verbleibenden Beats -> folgt auch Tempo-Automation
            const double remaining = juce::jmax (0.0, (currentBeats - beatsInSlice) / beatsPerSample);
            const int sliceLenNow = juce::jlimit (1, maxSlice, (int) std::lround ((double) phase + remaining));
            const int L = first ? sliceLenNow : curL;
            int contentLen = first ? sliceLenNow : (int) std::floor ((L - 1) / curSpeed) + 1;
            // Wiederholung 1-2 Samples länger als die Aufnahme (Bruchteile der Tempo-Rasterung):
            // bis zur Grenze durchspielen statt ein Sample Stille einzufügen
            const bool nearlyFull = ! first && curSpeed == 1.0 && sliceLenNow > L && sliceLenNow - L <= 2;
            if (nearlyFull)
                contentLen = sliceLenNow;
            const int gateLen = juce::jmax (curFade * 2, juce::jmin ((int) (sliceLenNow * gate), contentLen));

            float env = 0.0f;
            if (phase < gateLen)
            {
                const float fadeOut = juce::jmin (1.0f, (float) (gateLen - phase) / (float) curFade);
                const float fadeIn  = first ? 1.0f : juce::jmin (1.0f, (float) phase / (float) curFade);
                env = fadeIn * fadeOut;
            }

            double readPos = first ? (double) phase : phase * curSpeed;
            if (curReverse && ! first)
                readPos = (double) (L - 1) - readPos;
            const bool inRange = nearlyFull ? (readPos >= -2.0 && readPos <= (double) (L + 1))
                                            : (readPos >= 0.0 && readPos <= (double) (L - 1));

            const float declickRamp = declick > 0 ? 1.0f - (float) declick / (float) fadeLen : 1.0f;

            for (int ch = 0; ch < numCh; ++ch)
            {
                float* data = buffer.getWritePointer (ch);
                float* slice = sliceBuffer.getWritePointer (ch);
                const float dry = data[i];

                float raw;
                if (first)
                {
                    slice[phase] = dry;  // erster Durchlauf: aufnehmen und live durchlassen
                    raw = dry;
                }
                else
                {
                    raw = inRange ? hermite (slice, L, readPos) : 0.0f;
                }

                const float pan = ch == 0 ? curPanL : curPanR;
                float wet = raw * env * repeatGain * (numCh > 1 ? pan : 1.0f);

                if (std::abs (tone) > 0.01f)
                {
                    float lp, hp;
                    toneFilter[ch].process (wet, lp, hp);
                    wet = tone < 0.0f ? lp : hp;
                }

                if (declick > 0)
                    wet = wet * declickRamp + heldWet[ch] * (1.0f - declickRamp);
                lastWet[ch] = wet;

                data[i] = dry * (1.0f - mix * s) + wet * mix * s;
            }

            if (declick > 0)
                --declick;

            // UI: Wellenform während der Aufnahme sammeln, Lesekopf melden
            if (first)
            {
                recordedLen = phase + 1;
                const int bin = juce::jlimit (0, numPeaks - 1, (int) ((int64_t) phase * numPeaks / juce::jmax (1, capturedLen)));
                float peak = std::abs (sliceBuffer.getSample (0, phase));
                if (numCh > 1) peak = juce::jmax (peak, std::abs (sliceBuffer.getSample (1, phase)));
                if (peak > ui.peaks[(size_t) bin].load (std::memory_order_relaxed))
                    ui.peaks[(size_t) bin].store (peak, std::memory_order_relaxed);
            }
            if ((i & 63) == 0)
            {
                ui.playFrac.store ((float) (readPos / juce::jmax (1, capturedLen)), std::memory_order_relaxed);
                ui.loopFrac.store ((float) L / (float) juce::jmax (1, capturedLen), std::memory_order_relaxed);
            }

            // ---- Schnipsel-Grenze: in Beats gemessen, Rest wird übertragen -> keine Drift ----
            ++phase;
            beatsInSlice += beatsPerSample;
            if (beatsInSlice >= currentBeats - 0.5 * beatsPerSample || phase >= maxSlice)
            {
                // Rest übertragen - auch negativ (Grenze lag bis zu ½ Sample vor der exakten Position)
                beatsInSlice -= currentBeats;
                if (beatsInSlice < -beatsPerSample || beatsInSlice > beatsPerSample)
                    beatsInSlice = 0.0;   // nur bei erzwungener Grenze (Puffer voll)
                phase = 0;
                ++repeat;
                repeatGain *= (1.0f - decay);
                beatsElapsed += currentBeats;

                if (rateChangeRequested)
                {
                    const int idx = requestedRateIndex();
                    activeRateIndex = idx;
                    currentBeats = rateBeatsTable[idx];
                    ui.rateIndex.store (idx);
                    rateChangeRequested = false;
                    nextRollAt = beatsElapsed + blockRollBeats;
                }
                else if (blockRollBeats > 0.0 && beatsElapsed >= nextRollAt - 1e-6)
                {
                    currentBeats = juce::jmax (minBeats, currentBeats * 0.5);
                    nextRollAt += blockRollBeats;
                    ui.rateIndex.store (-1);
                }

                const double newLen = currentBeats / beatsPerSample;
                if (newLen > recordedLen * 1.02 + 2.0)
                {
                    // Deutlich länger als aufgenommen (längere Rate / Tempo stark gesunken) -> neu aufnehmen
                    startSlice (beatsPerSample, beatsInSlice);
                }
                else
                {
                    // Gleich lang (±1 Sample durch Bruchteile) -> komplette Aufnahme; kürzer (Roll) -> Anfang davon
                    curL = newLen < recordedLen - 2.0 ? juce::jmax (1, (int) std::lround (newLen)) : recordedLen;
                    curFade = fadeFor (newLen);
                    updateRepeatSettings (pitch, pitchStep, reverseMode, spread);
                }
                ui.rateBeats.store ((float) currentBeats, std::memory_order_relaxed);
            }

            if (! stutterOn && s <= 0.0f)
                engaged = false;
        }
        else
        {
            lastWet[0] = lastWet[1] = 0.0f;
        }

        // ---- Tape-Stop (nach dem Stutter, damit auch Stutter abgebremst werden kann) ----
        for (int ch = 0; ch < numCh; ++ch)
            history.setSample (ch, writePos, buffer.getSample (ch, i));

        const bool tapeWanted = pTape->load (std::memory_order_relaxed) > 0.5f || midiTapeHeld > 0;
        if (! tapeWanted)
        {
            tapeOn = false;
            tapePending = false;
        }
        else if (! tapeOn && ! tapePending)
        {
            tapePending = true;
        }
        if (tapePending && quantEdge)
        {
            tapePending = false;
            tapeOn = true;
            tapeEngaged = true;
            tapeT = 0.0;
            tapeDelay = 0.0;
            tapeLen = juce::jlimit (sr * 0.03, sr * maxTapeSeconds, tapeBeatsNow * 60.0 / bpm * sr);
        }
        tapeAmount.setTargetValue (tapeOn ? 1.0f : 0.0f);
        const float ta = tapeAmount.getNextValue();

        if (tapeEngaged)
        {
            const double progress = juce::jmin (1.0, tapeT / tapeLen);
            const double speed = 1.0 - progress;                       // gleichmäßige Abbremsung
            const float amp = (float) juce::jmin (1.0, speed * 5.0);   // die letzten 20 % ausblenden
            const double readPos = (double) writePos - 2.0 - tapeDelay;

            for (int ch = 0; ch < numCh; ++ch)
            {
                const float tapeOut = hermiteRing (history.getReadPointer (ch), historySize, readPos) * amp;
                const float cur = buffer.getSample (ch, i);
                buffer.setSample (ch, i, cur * (1.0f - ta) + tapeOut * ta);
            }

            tapeDelay += 1.0 - speed;
            tapeT += 1.0;
            if (! tapeOn && ta <= 0.0f)
                tapeEngaged = false;
            if ((i & 63) == 0)
                ui.tapeProgress.store ((float) progress, std::memory_order_relaxed);
        }

        if (++writePos >= historySize)
            writePos = 0;

        // ---- Output-Gain ----
        for (int ch = 0; ch < numCh; ++ch)
            buffer.getWritePointer (ch)[i] *= out;
    }

    // Mono-Eingang auf Stereo-Ausgang (falls Host das so anbietet)
    for (int ch = numCh; ch < buffer.getNumChannels(); ++ch)
        buffer.copyFrom (ch, 0, buffer, 0, 0, numSamples);

    // ---- GUI-Status ----
    ui.stutterActive.store (stutterOn && engaged);
    ui.pending.store (stutterPending || tapePending);
    ui.tapeActive.store (tapeOn);
    ui.repeat.store (repeat);
    ui.bpm.store (bpm);
    ui.hostPlaying.store (playing);
    ui.midiNote.store (midiStackSize > 0 ? midiRateNoteStack[midiStackSize - 1] : (midiTapeHeld > 0 ? 1 : -1));
    if (! engaged)
        ui.rateBeats.store ((float) rateBeatsTable[requestedRateIndex()]);
}

//==============================================================================
int StutterFXAudioProcessor::getNumPrograms()
{
    return (int) factoryPresets().size();
}

const juce::String StutterFXAudioProcessor::getProgramName (int index)
{
    const auto& presets = factoryPresets();
    return juce::isPositiveAndBelow (index, (int) presets.size()) ? presets[(size_t) index].name : "";
}

void StutterFXAudioProcessor::setCurrentProgram (int index)
{
    // Hosts rufen das u. a. beim Wiederherstellen eines Projekts auf -> nur bei echtem Wechsel laden
    if (index != currentProgram)
        loadFactoryPreset (index);
}

void StutterFXAudioProcessor::loadFactoryPreset (int index)
{
    const auto& presets = factoryPresets();
    if (! juce::isPositiveAndBelow (index, (int) presets.size()))
        return;

    currentProgram = index;

    // Alles außer den Performance-Schaltern auf Standard zurücksetzen, dann Preset-Werte setzen
    for (auto* param : getParameters())
        if (auto* p = dynamic_cast<juce::RangedAudioParameter*> (param))
            if (p->paramID != "stutter" && p->paramID != "tape")
                p->setValueNotifyingHost (p->getDefaultValue());

    for (const auto& [id, value] : presets[(size_t) index].values)
        if (auto* p = apvts.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void StutterFXAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("program", currentProgram, nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void StutterFXAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml (*xml);
            currentProgram = juce::jlimit (0, getNumPrograms() - 1, (int) tree.getProperty ("program", 0));
            apvts.replaceState (tree);
        }
}

juce::AudioProcessorEditor* StutterFXAudioProcessor::createEditor()
{
    return new StutterFXAudioProcessorEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new StutterFXAudioProcessor();
}
