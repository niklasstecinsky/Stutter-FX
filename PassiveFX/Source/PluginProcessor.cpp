#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace pfx;

namespace
{
    juce::StringArray names (const float* v, size_t n)
    {
        juce::StringArray s;
        for (size_t i = 0; i < n; ++i)
            s.add (v[i] >= 1000.0f ? juce::String (v[i] / 1000.0f, v[i] == std::floor (v[i] / 1000.0f) * 1000.0f ? 0 : 1) + "k" : juce::String ((int) v[i]));
        return s;
    }

    juce::String hzText (float v)
    {
        return v >= 1000.0f ? juce::String (v / 1000.0f, v >= 10000.0f ? 1 : 2) + " kHz" : juce::String (juce::roundToInt (v)) + " Hz";
    }
}

//==============================================================================
// Presets nach Einsatzzweck. Werte: Auswahllisten als Index, Knöpfe 0-10, Drive 0-1, Frequenzen in Hz.
const std::vector<PassiveFXAudioProcessor::Preset>& PassiveFXAudioProcessor::factoryPresets()
{
    static const std::vector<Preset> p {
        { "Init", "Flat", "Neutraler Start.", {} },
        // Drums
        { "Drums", "Kick: Classic Low Trick", "Boost + Atten bei 60 Hz: mehr Sub, weniger Pappe.", { { "lowFreq", 2 }, { "lowBoost", 6 }, { "lowAtten", 4 } } },
        { "Drums", "Kick: Bounce Punch", "Low-Trick plus Klick bei 5 kHz – für Bounce-Kicks.", { { "lowFreq", 2 }, { "lowBoost", 8 }, { "lowAtten", 6 }, { "highFreq", 2 }, { "highBoost", 3 }, { "bandwidth", 3 } } },
        { "Drums", "Kick: Hard Techno Rumble", "Tiefes Gewicht bei 30 Hz, weniger Mulm bei 300 Hz, Röhren-Biss.", { { "lowFreq", 1 }, { "lowBoost", 7 }, { "lowAtten", 3 }, { "dipFreq", 1 }, { "dip", 3 }, { "drive", 0.55f }, { "hpf", 25 } } },
        { "Drums", "Snare: Crack", "Körper bei 200 Hz, Knall bei 5 kHz.", { { "highFreq", 2 }, { "highBoost", 4 }, { "bandwidth", 4 }, { "midLowFreq", 0 }, { "midLowBoost", 3 } } },
        { "Drums", "Hats: Silk", "Seidige Höhen, Bass-Bereich aufgeräumt.", { { "highFreq", 6 }, { "highBoost", 3 }, { "bandwidth", 8 }, { "attenSel", 1 }, { "highAtten", 2 }, { "hpf", 300 } } },
        { "Drums", "Drum Bus: Glue & Weight", "Etwas Gewicht und Luft, Röhre als Kleber.", { { "lowFreq", 2 }, { "lowBoost", 3 }, { "lowAtten", 2 }, { "highFreq", 5 }, { "highBoost", 2 }, { "bandwidth", 8 }, { "drive", 0.45f } } },
        // Bass
        { "Bass", "808: Thump", "Fette 808 mit weniger Mulm in den unteren Mitten.", { { "lowFreq", 2 }, { "lowBoost", 7 }, { "lowAtten", 5 }, { "dipFreq", 1 }, { "dip", 3 } } },
        { "Bass", "Sub: Weight", "Mehr Sub, Rumpeln unter 20 Hz entfernt.", { { "lowFreq", 1 }, { "lowBoost", 5 }, { "hpf", 20 } } },
        { "Bass", "Bass: Clarity", "Straffere Bassline.", { { "lowFreq", 3 }, { "lowBoost", 3 }, { "lowAtten", 4 }, { "dipFreq", 1 }, { "dip", 4 } } },
        { "Bass", "Bass: Reese Grit", "Mitten-Präsenz und Röhrensättigung für Reese/Rolling Bass.", { { "midHighFreq", 1 }, { "midHighBoost", 3 }, { "drive", 0.6f }, { "lowFreq", 3 }, { "lowBoost", 2 } } },
        // Vocals
        { "Vocals", "Vocal: Air", "Hauchige Luft bei 12 kHz, Rumpeln entfernt.", { { "highFreq", 5 }, { "highBoost", 4 }, { "bandwidth", 7 }, { "attenSel", 2 }, { "highAtten", 2 }, { "dipFreq", 1 }, { "dip", 2 }, { "hpf", 90 } } },
        { "Vocals", "Vocal: Presence", "Vocal nach vorn (3 kHz).", { { "midHighFreq", 2 }, { "midHighBoost", 3 }, { "dipFreq", 2 }, { "dip", 2 }, { "hpf", 80 } } },
        { "Vocals", "Vocal: De-Mud", "Nimmt das Pappige bei 300 Hz raus.", { { "dipFreq", 1 }, { "dip", 4 }, { "midHighFreq", 2 }, { "midHighBoost", 2 }, { "hpf", 100 } } },
        { "Vocals", "Vocal: Rap Punch", "Brust, Biss und Röhre für Rap/Hook-Vocals.", { { "midLowFreq", 0 }, { "midLowBoost", 2 }, { "midHighFreq", 2 }, { "midHighBoost", 3 }, { "highFreq", 4 }, { "highBoost", 2 }, { "bandwidth", 6 }, { "drive", 0.4f }, { "hpf", 90 } } },
        // Synths
        { "Synths", "Lead: Bite", "Setzt sich im Mix durch.", { { "highFreq", 1 }, { "highBoost", 4 }, { "bandwidth", 5 }, { "midHighFreq", 2 }, { "midHighBoost", 2 } } },
        { "Synths", "Pad: Warmth", "Warmes, rundes Pad.", { { "midLowFreq", 1 }, { "midLowBoost", 3 }, { "attenSel", 1 }, { "highAtten", 4 }, { "drive", 0.45f } } },
        { "Synths", "Pluck: Sparkle", "Glänzende Plucks ohne Mulm.", { { "highFreq", 5 }, { "highBoost", 4 }, { "bandwidth", 6 }, { "dipFreq", 1 }, { "dip", 2 } } },
        { "Synths", "Supersaw: Tame", "Nimmt die Härte aus Supersaws.", { { "attenSel", 1 }, { "highAtten", 3 }, { "dipFreq", 7 }, { "dip", 3 }, { "highFreq", 6 }, { "highBoost", 2 }, { "bandwidth", 9 } } },
        // Master / Bus
        { "Master", "Master: Sheen", "Dezentes Gewicht und Luft für den Master.", { { "lowFreq", 1 }, { "lowBoost", 2 }, { "lowAtten", 1 }, { "highFreq", 5 }, { "highBoost", 2 }, { "bandwidth", 8 }, { "drive", 0.2f } } },
        { "Master", "Master: Weight & Air", "Deutlichere Smile-Kurve.", { { "lowFreq", 2 }, { "lowBoost", 3 }, { "lowAtten", 2 }, { "highFreq", 6 }, { "highBoost", 3 }, { "bandwidth", 9 } } },
        { "Master", "Master: Club Low End", "Fokus auf Sub, unhörbares Rumpeln entfernt.", { { "lowFreq", 1 }, { "lowBoost", 3 }, { "lowAtten", 2 }, { "hpf", 22 } } },
        { "Master", "Mix Bus: Gentle Smile", "Sehr sanftes Smile für Gruppen-Busse.", { { "lowFreq", 2 }, { "lowBoost", 2 }, { "highFreq", 6 }, { "highBoost", 2 }, { "bandwidth", 9 }, { "dipFreq", 4 }, { "dip", 1.5f } } },
        // FX / Build-ups
        { "FX", "FX: Telephone", "Klassischer Telefon-/Break-Effekt.", { { "lowFreq", 3 }, { "lowAtten", 10 }, { "attenSel", 0 }, { "highAtten", 10 }, { "midHighFreq", 1 }, { "midHighBoost", 5 }, { "drive", 0.6f }, { "hpf", 300 }, { "lpf", 4000 } } },
        { "FX", "FX: Lo-Fi Radio", "Schmaler, gesättigter Radio-Sound.", { { "hpf", 500 }, { "lpf", 3500 }, { "midHighFreq", 1 }, { "midHighBoost", 4 }, { "drive", 0.8f } } },
        { "FX", "Build-up: High-Pass Sweep", "„High-Pass“ von 20 Hz bis ~600 Hz zum Drop hin automatisieren.", { { "hpf", 20 }, { "freeFreq", 1 }, { "highHz", 9000 }, { "highBoost", 2 }, { "bandwidth", 7 } } },
        { "FX", "Build-up: Resonant Sweep", "FREE-Modus: „High Boost Freq (free)“ von 2k nach 16k automatisieren.", { { "freeFreq", 1 }, { "highHz", 2000 }, { "highBoost", 6 }, { "bandwidth", 1 }, { "lowAtten", 4 }, { "lowFreq", 3 } } },
        // Mid/Side
        { "Mid/Side", "M/S: Side Air", "Luft nur auf den Seiten – breiter ohne harte Mitte.", { { "mode", 2 }, { "highFreq", 5 }, { "highBoost", 4 }, { "bandwidth", 8 } } },
        { "Mid/Side", "M/S: Mono Bass (Side HP)", "Entfernt Seiten-Anteile unter 150 Hz → club-tauglicher Mono-Bass.", { { "mode", 2 }, { "hpf", 150 } } },
    };
    return p;
}

//==============================================================================
PassiveFXAudioProcessor::PassiveFXAudioProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, &undoManager, "PARAMS", createLayout())
{
    for (int i = 0; i < getParameters().size(); ++i) presetRef.push_back (std::make_unique<std::atomic<float>> (-1.0f));
    currentPresetName = factoryPresets().front().name;
    rememberPresetReference();
}

juce::AudioProcessorValueTreeState::ParameterLayout PassiveFXAudioProcessor::createLayout()
{
    using namespace juce;
    using G = AudioProcessorParameterGroup;
    auto knob = [] (const char* id, const char* name, float def)
    {
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (0.0f, 10.0f, 0.1f), def,
            AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, 1); }));
    };
    auto hz = [] (const char* id, const char* name, float lo, float hi, float centre, float def, const char* offText = nullptr, float offAt = 0.0f, bool offAbove = false)
    {
        NormalisableRange<float> r (lo, hi);
        r.setSkewForCentre (centre);
        const String off (offText != nullptr ? offText : "");
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def,
            AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction ([off, offAt, offAbove] (float v, int)
            {
                if (off.isNotEmpty() && (offAbove ? v >= offAt : v <= offAt)) return off;
                return hzText (v);
            }));
    };
    auto choice = [] (const char* id, const char* name, StringArray c, int def)
    { return std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, c, def); };

    auto program = std::make_unique<G> ("program", "Program EQ", "|",
        std::make_unique<AudioParameterBool> (ParameterID { "eqpOn", 1 }, "Program EQ In", true),
        choice ("lowFreq", "Low Freq", names (lowFreqs().data(), 4), 2),
        knob ("lowBoost", "Low Boost", 0.0f),
        knob ("lowAtten", "Low Atten", 0.0f),
        choice ("highFreq", "High Boost Freq", names (highFreqs().data(), 7), 4),
        knob ("highBoost", "High Boost", 0.0f),
        knob ("bandwidth", "Bandwidth", 5.0f),
        choice ("attenSel", "High Atten Freq", names (attenFreqs().data(), 3), 1),
        knob ("highAtten", "High Atten", 0.0f));

    auto mid = std::make_unique<G> ("mid", "Mid EQ", "|",
        std::make_unique<AudioParameterBool> (ParameterID { "meqOn", 1 }, "Mid EQ In", true),
        choice ("midLowFreq", "Low Peak Freq", names (midLowFreqs().data(), 5), 1),
        knob ("midLowBoost", "Low Peak", 0.0f),
        choice ("dipFreq", "Dip Freq", names (dipFreqs().data(), 11), 4),
        knob ("dip", "Dip", 0.0f),
        choice ("midHighFreq", "High Peak Freq", names (midHighFreqs().data(), 5), 2),
        knob ("midHighBoost", "High Peak", 0.0f));

    // stufenlose Frequenzen: für Automation (Sweeps in Build-ups) und Feintuning
    auto freeGroup = std::make_unique<G> ("free", "Free Frequencies", "|",
        std::make_unique<AudioParameterBool> (ParameterID { "freeFreq", 1 }, "Free Frequencies", false),
        hz ("lowHz", "Low Freq (free)", 15.0f, 200.0f, 50.0f, 60.0f),
        hz ("highHz", "High Boost Freq (free)", 2000.0f, 20000.0f, 8000.0f, 10000.0f),
        hz ("attenHz", "High Atten Freq (free)", 3000.0f, 20000.0f, 9000.0f, 10000.0f),
        hz ("midLowHz", "Low Peak Freq (free)", 150.0f, 1500.0f, 450.0f, 300.0f),
        hz ("dipHz", "Dip Freq (free)", 150.0f, 8000.0f, 1000.0f, 1000.0f),
        hz ("midHighHz", "High Peak Freq (free)", 1000.0f, 8000.0f, 3000.0f, 3000.0f));

    auto filters = std::make_unique<G> ("filters", "Filters", "|",
        hz ("hpf", "High-Pass", 10.0f, 1000.0f, 100.0f, 10.0f, "Off", 10.5f, false),
        hz ("lpf", "Low-Pass", 1000.0f, 22000.0f, 6000.0f, 22000.0f, "Off", 21900.0f, true));

    auto pct = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v * 100.0f)) + " %"; });
    auto db = AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction ([] (float v, int) { return (v > 0 ? "+" : "") + String (v, 1) + " dB"; });
    auto output = std::make_unique<G> ("output", "Tube & Output", "|",
        std::make_unique<AudioParameterBool> (ParameterID { "analog", 1 }, "Analog", true),
        std::make_unique<AudioParameterFloat> (ParameterID { "input", 1 }, "Input", NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f, db),
        std::make_unique<AudioParameterFloat> (ParameterID { "drive", 1 }, "Tube Drive", NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.3f, pct),
        std::make_unique<AudioParameterFloat> (ParameterID { "mix", 1 }, "Mix", NormalisableRange<float> (0.0f, 1.0f, 0.01f), 1.0f, pct),
        std::make_unique<AudioParameterFloat> (ParameterID { "output", 1 }, "Output", NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f, db),
        std::make_unique<AudioParameterBool> (ParameterID { "autoGain", 1 }, "Auto Gain", false),
        std::make_unique<AudioParameterBool> (ParameterID { "delta", 1 }, "Delta Listen", false),
        choice ("mode", "Mode", { "Stereo", "Mid", "Side" }, 0));

    AudioProcessorValueTreeState::ParameterLayout l;
    l.add (std::move (program), std::move (mid), std::move (freeGroup), std::move (filters), std::move (output));
    return l;
}

bool PassiveFXAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    return out == layouts.getMainInputChannelSet();
}

Settings PassiveFXAudioProcessor::currentSettings() const
{
    auto v = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    Settings s;
    s.eqpOn = v ("eqpOn") > 0.5f;
    s.meqOn = v ("meqOn") > 0.5f;
    s.analog = v ("analog") > 0.5f;
    s.lowFreq = juce::roundToInt (v ("lowFreq"));      s.lowBoost = v ("lowBoost"); s.lowAtten = v ("lowAtten");
    s.highFreq = juce::roundToInt (v ("highFreq"));    s.highBoost = v ("highBoost"); s.bandwidth = v ("bandwidth");
    s.attenSel = juce::roundToInt (v ("attenSel"));    s.highAtten = v ("highAtten");
    s.midLowFreq = juce::roundToInt (v ("midLowFreq")); s.midLowBoost = v ("midLowBoost");
    s.dipFreq = juce::roundToInt (v ("dipFreq"));      s.dip = v ("dip");
    s.midHighFreq = juce::roundToInt (v ("midHighFreq")); s.midHighBoost = v ("midHighBoost");
    s.drive = v ("drive");
    s.outputDb = v ("output");
    s.mode = juce::roundToInt (v ("mode"));
    s.freeFreq = v ("freeFreq") > 0.5f;
    s.lowHz = v ("lowHz"); s.highHz = v ("highHz"); s.attenHz = v ("attenHz");
    s.midLowHz = v ("midLowHz"); s.dipHz = v ("dipHz"); s.midHighHz = v ("midHighHz");
    s.hpf = v ("hpf"); s.lpf = v ("lpf");
    s.inputDb = v ("input");
    s.mix = v ("mix");
    s.autoGain = v ("autoGain") > 0.5f;
    s.delta = v ("delta") > 0.5f;
    return s;
}

void PassiveFXAudioProcessor::prepareToPlay (double sampleRate, int)
{
    sr = sampleRate;
    for (int c = 0; c < 2; ++c)
    {
        up[c].reset();
        down[c].reset();
        for (auto& b : stage[c]) b.reset();
        tube[c].prepare (sr * 2.0);
        dryLine[c].assign ((size_t) latencySamples + 1, 0.0);
    }
    dryPos = 0;
    curInit = false;
    subCounter = 0;
    const auto s = currentSettings();
    auto init = [this] (juce::LinearSmoothedValue<double>& v, double secs, double value) { v.reset (sr, secs); v.setCurrentAndTargetValue (value); };
    init (outGain, 0.03, juce::Decibels::decibelsToGain ((double) s.outputDb));
    init (inGain, 0.03, juce::Decibels::decibelsToGain ((double) s.inputDb));
    init (driveSmoothed, 0.05, s.drive);
    init (analogMix, 0.02, s.analog ? 1.0 : 0.0);
    init (wetMix, 0.03, s.mix);
    init (autoGain, 0.1, s.autoGain ? juce::Decibels::decibelsToGain (autoGainDb (Curve::fromSettings (s))) : 1.0);
    init (modeFade, 0.008, 1.0);
    init (deltaAmt, 0.02, s.delta ? 1.0 : 0.0);
    activeMode = s.mode;
    modeHold = 0;
    agValid = false;
    vuState = 0.0;
    setLatencySamples (latencySamples);
    bypassDelay.setSize (2, latencySamples + 1);
    bypassDelay.clear();
    bypassPos = 0;
}

void PassiveFXAudioProcessor::setCoeffs (const Curve& c)
{
    const auto co = design (c, sr * 2.0);
    for (int ch = 0; ch < 2; ++ch)
        for (int k = 0; k < numStages; ++k) stage[ch][k].c = co[(size_t) k];
}

void PassiveFXAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int numCh = juce::jmin (2, buffer.getNumChannels());
    for (int c = getTotalNumInputChannels(); c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, n);
    if (n == 0 || numCh == 0) return;

    const auto s = currentSettings();
    const Curve target = Curve::fromSettings (s);
    if (! curInit) { cur = target; setCoeffs (cur); curInit = true; }
    const int wantedMode = numCh < 2 ? 0 : s.mode;
    outGain.setTargetValue (juce::Decibels::decibelsToGain ((double) s.outputDb));
    inGain.setTargetValue (juce::Decibels::decibelsToGain ((double) s.inputDb));
    driveSmoothed.setTargetValue (s.drive);
    analogMix.setTargetValue (s.analog ? 1.0 : 0.0);
    wetMix.setTargetValue (s.mix);
    deltaAmt.setTargetValue (s.delta ? 1.0 : 0.0);
    if (s.autoGain && (! agValid || ! (agCurve == target))) { agCurve = target; agCachedDb = autoGainDb (target); agValid = true; }
    const double agDb = s.autoGain ? agCachedDb : 0.0;
    autoGain.setTargetValue (juce::Decibels::decibelsToGain (agDb));
    autoGainShown.store ((float) agDb);
    // Moduswechsel (Stereo/Mid/Side): kurz zum unbearbeiteten Signal überblenden, umschalten, zurück -> kein Knacken
    if (wantedMode != activeMode && modeHold == 0) modeFade.setTargetValue (0.0);

    const double fs2 = sr * 2.0;
    const double approachPerSub = 1.0 - std::exp (-32.0 / (0.03 * fs2));   // ~30 ms Glättung
    const double vuCoef = std::exp (-1.0 / (0.3 * sr));                    // VU: 300 ms
    double blockPeak = 0.0;
    const int dsz = latencySamples + 1;

    float* data[2] { buffer.getWritePointer (0), numCh > 1 ? buffer.getWritePointer (1) : nullptr };
    const bool analyze = analyzerEnabled.load (std::memory_order_relaxed);
    int aw = analyzerWrite.load (std::memory_order_relaxed);

    for (int i = 0; i < n; ++i)
    {
        const double ig = inGain.getNextValue();
        double in[2] { data[0][i] * ig, (data[1] != nullptr ? (double) data[1][i] : (double) data[0][i]) * ig };

        // trockenes Signal laufzeitgleich mitführen (für Mix, Delta und Moduswechsel)
        double dry[2];
        for (int c = 0; c < 2; ++c)
        {
            dryLine[c][(size_t) dryPos] = in[c];
            dry[c] = dryLine[c][(size_t) ((dryPos + 1) % dsz)];
        }
        dryPos = (dryPos + 1) % dsz;

        // Moduswechsel: ausblenden -> umschalten -> so lange trocken halten, bis die Oversampling-Filter
        // durchgelaufen sind (Latenz) -> wieder einblenden. Ausgang ist dabei immer das laufzeitgleiche Original.
        const double fadeLin = modeFade.getNextValue();
        const double fade = fadeLin * fadeLin * (3.0 - 2.0 * fadeLin);   // S-Kurve: weicher Ein-/Ausstieg
        if (fadeLin <= 0.0 && modeHold == 0 && activeMode != wantedMode)
        {
            activeMode = wantedMode;
            for (auto& ch : stage) for (auto& b : ch) b.reset();
            modeHold = latencySamples + 16;
        }
        if (modeHold > 0 && --modeHold == 0)
            modeFade.setTargetValue (activeMode == wantedMode ? 1.0 : 0.0);
        const int mode = activeMode;
        if (mode != 0)
        {
            const double m = 0.5 * (in[0] + in[1]), sd = 0.5 * (in[0] - in[1]);
            in[0] = m; in[1] = sd;
        }
        const double drive = driveSmoothed.getNextValue(), amix = analogMix.getNextValue();
        double wet[2] { 0, 0 };

        for (int phase = 0; phase < 2; ++phase)   // zwei Samples bei 2x-Rate
        {
            if (++subCounter >= 32)
            {
                subCounter = 0;
                if (! (cur == target)) { cur = cur.approach (target, approachPerSub); setCoeffs (cur); }
            }
            double x[2];
            for (int c = 0; c < 2; ++c)
            {
                up[c].push (phase == 0 ? in[c] : 0.0);
                x[c] = 2.0 * up[c].output (fir);
                const bool eqThis = mode == 0 || (mode == 1 && c == 0) || (mode == 2 && c == 1);
                if (eqThis)
                    for (auto& b : stage[c]) x[c] = b.process (x[c]);
            }
            if (mode != 0)
            {
                const double l = x[0] + x[1], r = x[0] - x[1];
                x[0] = l; x[1] = r;
            }
            for (int c = 0; c < 2; ++c)
            {
                double y = x[c];
                if (amix > 0.0)
                {
                    const double t = tube[c].process (y, drive);
                    y = y + amix * (t - y);
                }
                down[c].push (y);
                if (phase == 0) wet[c] = down[c].output (fir);   // gerades Sample -> ganzzahlige Latenz
            }
        }

        const double ag = autoGain.getNextValue(), mixV = wetMix.getNextValue(), og = outGain.getNextValue(), dl = deltaAmt.getNextValue();
        double outS[2];
        for (int c = 0; c < 2; ++c)
        {
            const double w = dry[c] + (wet[c] * ag - dry[c]) * fade;   // während Moduswechsel kurz trocken
            const double diff = w - dry[c];                             // Delta: nur das, was der EQ verändert
            outS[c] = (dry[c] * (1.0 - dl) + diff * (mixV + dl * (1.0 - mixV))) * og;
        }
        if (analyze)
            analyzerBuf[(size_t) (aw++ & (analyzerSize - 1))] = (float) (numCh > 1 ? 0.5 * (outS[0] + outS[1]) : outS[0]);
        for (int c = 0; c < numCh; ++c)
        {
            data[c][i] = (float) outS[c];
            blockPeak = juce::jmax (blockPeak, std::abs (outS[c]));
        }
        const double ms = numCh > 1 ? 0.5 * (outS[0] * outS[0] + outS[1] * outS[1]) : outS[0] * outS[0];
        vuState = ms + vuCoef * (vuState - ms);
    }
    if (analyze) analyzerWrite.store (aw & 0x3fffffff, std::memory_order_release);
    vuDb.store ((float) (10.0 * std::log10 (vuState + 1e-12) + 3.01), std::memory_order_relaxed);
    peakDb.store ((float) juce::Decibels::gainToDecibels (blockPeak, -100.0), std::memory_order_relaxed);
}

void PassiveFXAudioProcessor::processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    const int size = latencySamples + 1;
    for (int i = 0; i < buffer.getNumSamples(); ++i)
    {
        for (int c = 0; c < juce::jmin (2, buffer.getNumChannels()); ++c)
        {
            bypassDelay.setSample (c, bypassPos, buffer.getSample (c, i));
            buffer.setSample (c, i, bypassDelay.getSample (c, (bypassPos + 1) % size));
        }
        bypassPos = (bypassPos + 1) % size;
    }
}

//==============================================================================
int PassiveFXAudioProcessor::getNumPrograms() { return (int) factoryPresets().size(); }

const juce::String PassiveFXAudioProcessor::getProgramName (int i)
{
    return juce::isPositiveAndBelow (i, (int) factoryPresets().size()) ? factoryPresets()[(size_t) i].name : "";
}

void PassiveFXAudioProcessor::setCurrentProgram (int i) { if (i != getCurrentProgram()) loadFactoryPreset (i); }

void PassiveFXAudioProcessor::setParam (const juce::String& id, float value)
{
    if (auto* p = apvts.getParameter (id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (value));
        p->endChangeGesture();
    }
}

void PassiveFXAudioProcessor::rememberPresetReference()
{
    const auto& params = getParameters();
    for (int i = 0; i < params.size() && i < (int) presetRef.size(); ++i)
        presetRef[(size_t) i]->store (params[i]->getValue());
}

bool PassiveFXAudioProcessor::isPresetModified() const
{
    const auto& params = getParameters();
    for (int i = 0; i < params.size() && i < (int) presetRef.size(); ++i)
        if (std::abs (params[i]->getValue() - presetRef[(size_t) i]->load()) > 1.0e-4f) return true;
    return false;
}

void PassiveFXAudioProcessor::setFreeFrequencies (bool on)
{
    undoManager.beginNewTransaction ("Free frequencies");
    const auto c = Curve::fromSettings (currentSettings());
    auto nearest = [] (const float* list, int n, double f)
    {
        int best = 0;
        for (int i = 1; i < n; ++i)
            if (std::abs (std::log (list[i] / f)) < std::abs (std::log (list[best] / f))) best = i;
        return (float) best;
    };
    struct Pair { const char* step; const char* free; double f; const float* list; int n; };
    const Pair pairs[] {
        { "lowFreq", "lowHz", c.lbF, lowFreqs().data(), 4 },
        { "highFreq", "highHz", c.hbF, highFreqs().data(), 7 },
        { "attenSel", "attenHz", c.haF, attenFreqs().data(), 3 },
        { "midLowFreq", "midLowHz", c.mlF, midLowFreqs().data(), 5 },
        { "dipFreq", "dipHz", c.dpF, dipFreqs().data(), 11 },
        { "midHighFreq", "midHighHz", c.mhF, midHighFreqs().data(), 5 },
    };
    for (const auto& p : pairs)
    {
        if (on) setParam (p.free, (float) p.f);
        else    setParam (p.step, nearest (p.list, p.n, p.f));
    }
    setParam ("freeFreq", on ? 1.0f : 0.0f);
}

juce::String PassiveFXAudioProcessor::settingsAsText() const
{
    auto t = parameterSnapshot();
    t.setProperty ("plugin", "PassiveFX", nullptr);
    return t.toXmlString();
}

bool PassiveFXAudioProcessor::applySettingsText (const juce::String& text)
{
    auto xml = juce::parseXML (text);
    if (xml == nullptr || ! xml->hasTagName ("PARAMS") || xml->getStringAttribute ("plugin") != "PassiveFX") return false;
    applyParameterTree (juce::ValueTree::fromXml (*xml));
    return true;
}

void PassiveFXAudioProcessor::loadFactoryPreset (int index)
{
    if (! juce::isPositiveAndBelow (index, (int) factoryPresets().size())) return;
    undoManager.beginNewTransaction ("Preset");
    currentProgram = index;
    currentPresetName = factoryPresets()[(size_t) index].name;
    for (auto* param : getParameters())
        if (auto* p = dynamic_cast<juce::RangedAudioParameter*> (param))
            p->setValueNotifyingHost (p->getDefaultValue());
    for (const auto& [id, v] : factoryPresets()[(size_t) index].values)
        if (auto* p = apvts.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (v));
    rememberPresetReference();
}

juce::ValueTree PassiveFXAudioProcessor::parameterSnapshot() const
{
    juce::ValueTree t ("PARAMS");
    for (auto* param : getParameters())
        if (auto* p = dynamic_cast<juce::RangedAudioParameter*> (param))
        {
            juce::ValueTree c ("PARAM");
            c.setProperty ("id", p->paramID, nullptr);
            c.setProperty ("value", p->convertFrom0to1 (p->getValue()), nullptr);
            t.addChild (c, -1, nullptr);
        }
    return t;
}

void PassiveFXAudioProcessor::applyParameterTree (const juce::ValueTree& params)
{
    undoManager.beginNewTransaction();
    for (int i = 0; i < params.getNumChildren(); ++i)
    {
        const auto c = params.getChild (i);
        if (auto* p = apvts.getParameter (c.getProperty ("id").toString()))
            p->setValueNotifyingHost (p->convertTo0to1 ((float) c.getProperty ("value")));
    }
}

juce::File PassiveFXAudioProcessor::userPresetFolder()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
               .getChildFile ("MyPlugins").getChildFile ("PassiveFX").getChildFile ("Presets");
}

juce::Array<juce::File> PassiveFXAudioProcessor::userPresets() const
{
    auto files = userPresetFolder().findChildFiles (juce::File::findFiles, false, "*.pfxpreset");
    files.sort();
    return files;
}

bool PassiveFXAudioProcessor::saveUserPreset (const juce::String& name)
{
    const auto clean = juce::File::createLegalFileName (name.trim());
    if (clean.isEmpty()) return false;
    userPresetFolder().createDirectory();
    auto tree = parameterSnapshot();
    tree.setProperty ("name", name.trim(), nullptr);
    auto xml = tree.createXml();
    const bool ok = xml != nullptr && xml->writeTo (userPresetFolder().getChildFile (clean + ".pfxpreset"));
    if (ok) { currentPresetName = name.trim(); currentProgram = -1; rememberPresetReference(); }
    return ok;
}

bool PassiveFXAudioProcessor::loadUserPreset (const juce::File& file)
{
    auto xml = juce::XmlDocument::parse (file);
    if (xml == nullptr || ! xml->hasTagName ("PARAMS")) return false;
    applyParameterTree (juce::ValueTree::fromXml (*xml));
    currentPresetName = xml->getStringAttribute ("name", file.getFileNameWithoutExtension());
    currentProgram = -1;
    rememberPresetReference();
    return true;
}

void PassiveFXAudioProcessor::switchAB()
{
    abSlots[(size_t) abCurrent] = parameterSnapshot();
    abCurrent = 1 - abCurrent;
    if (abSlots[(size_t) abCurrent].isValid()) applyParameterTree (abSlots[(size_t) abCurrent]);
}

void PassiveFXAudioProcessor::copyToOtherSlot()
{
    abSlots[(size_t) (1 - abCurrent)] = parameterSnapshot();
}

void PassiveFXAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("program", currentProgram, nullptr);
    state.setProperty ("presetName", currentPresetName, nullptr);
    state.setProperty ("abCurrent", abCurrent, nullptr);
    state.setProperty ("uiScale", uiScale, nullptr);
    state.setProperty ("analyzer", showAnalyzer, nullptr);
    for (int k = 0; k < 2; ++k)
        if (abSlots[(size_t) k].isValid())
        {
            auto slot = abSlots[(size_t) k].createCopy();
            slot.setProperty ("slot", k, nullptr);
            juce::ValueTree wrap ("ABSLOT");
            wrap.setProperty ("slot", k, nullptr);
            wrap.addChild (slot, -1, nullptr);
            state.addChild (wrap, -1, nullptr);
        }
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void PassiveFXAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml (*xml);
            currentProgram = (int) tree.getProperty ("program", 0);
            currentPresetName = tree.getProperty ("presetName", "").toString();
            abCurrent = juce::jlimit (0, 1, (int) tree.getProperty ("abCurrent", 0));
            uiScale = juce::jlimit (0.6f, 2.0f, (float) tree.getProperty ("uiScale", uiScale));
            showAnalyzer = (bool) tree.getProperty ("analyzer", showAnalyzer);
            abSlots = {};
            for (int i = tree.getNumChildren(); --i >= 0;)
            {
                auto c = tree.getChild (i);
                if (c.hasType ("ABSLOT"))
                {
                    abSlots[(size_t) juce::jlimit (0, 1, (int) c.getProperty ("slot"))] = c.getChild (0).createCopy();
                    tree.removeChild (i, nullptr);
                }
            }
            apvts.replaceState (tree);
            undoManager.clearUndoHistory();
            rememberPresetReference();
        }
}

juce::AudioProcessorEditor* PassiveFXAudioProcessor::createEditor() { return new PassiveFXAudioProcessorEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PassiveFXAudioProcessor(); }
