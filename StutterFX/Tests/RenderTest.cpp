// In-Process-Tests: prüft jede Funktion des Stutter-Effekts einzeln und rendert Demo-WAVs.
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"

namespace
{
constexpr double sr = 44100.0;
constexpr double bpm = 120.0;
const int beat = (int) (sr * 60.0 / bpm);          // 22050
const int s16 = (int) std::round (beat / 4.0);     // 5513 (1/16 = 5512,5 Samples, gerundet wie im Plugin)

struct FakePlayHead : juce::AudioPlayHead
{
    double tempo = bpm, ppq = 0.0;
    bool playing = true;
    int num = 4, den = 4;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo info;
        info.setBpm (tempo);
        info.setPpqPosition (ppq);
        info.setIsPlaying (playing);
        info.setTimeSignature (juce::AudioPlayHead::TimeSignature { num, den });
        const double bar = num * 4.0 / den;
        info.setPpqPositionOfLastBarStart (std::floor (ppq / bar + 1e-9) * bar);
        return info;
    }
};

int failures = 0;
void check (bool ok, const juce::String& name, const juce::String& detail = {})
{
    std::printf ("  [%s] %s %s\n", ok ? "OK  " : "FAIL", name.toRawUTF8(), detail.toRawUTF8());
    if (! ok) ++failures;
}

void writeWav (const juce::File& f, const juce::AudioBuffer<float>& b)
{
    f.deleteFile();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (f), sr,
                                                                    (unsigned) b.getNumChannels(), 24, {}, 0));
    w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
}

// Test-Beat: Kick, Snare, Hi-Hats und ein Ton, der sich jeden Beat ändert
juce::AudioBuffer<float> makeBeat (double seconds)
{
    juce::AudioBuffer<float> b (2, (int) (sr * seconds));
    juce::Random r (1);
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        const int pos = i % beat, n = i / beat;
        const double t = pos / sr;
        float v = 0.0f;
        if (n % 2 == 0) v += (float) (std::sin (juce::MathConstants<double>::twoPi * (50.0 + 140.0 * std::exp (-t * 30)) * t) * std::exp (-t * 6));
        else            v += (r.nextFloat() * 2.0f - 1.0f) * (float) std::exp (-t * 18) * 0.6f;
        v += (r.nextFloat() * 2.0f - 1.0f) * (float) std::exp (-((i % (beat / 2)) / sr) * 80) * 0.2f;
        v += 0.18f * (float) std::sin (juce::MathConstants<double>::twoPi * 220.0 * std::pow (2.0, (n % 4) / 12.0) * i / sr);
        b.setSample (0, i, v * 0.55f);
        b.setSample (1, i, v * 0.55f * (0.8f + 0.2f * (float) std::sin (i * 0.0003)));
    }
    return b;
}

void setParam (StutterFXAudioProcessor& p, const char* id, float plain)
{
    auto* param = p.apvts.getParameter (id);
    param->setValueNotifyingHost (param->convertTo0to1 (plain));
}

using Automation = std::function<void (int sampleStart, juce::MidiBuffer& midi, int blockLen)>;

// Blöcke werden an den Schaltpunkten geteilt -> Automation ist sample-genau (wie in FL Studio)
juce::AudioBuffer<float> run (StutterFXAudioProcessor& p, FakePlayHead& ph, const juce::AudioBuffer<float>& in,
                              Automation automation, std::vector<int> splits = {}, int block = 512)
{
    auto out = in;
    std::sort (splits.begin(), splits.end());
    for (int start = 0; start < out.getNumSamples();)
    {
        int n = juce::jmin (block, out.getNumSamples() - start);
        for (int sp : splits)
            if (sp > start && sp < start + n) { n = sp - start; break; }
        juce::MidiBuffer midi;
        if (automation) automation (start, midi, n);
        ph.ppq = start / sr * ph.tempo / 60.0;
        juce::AudioBuffer<float> view (out.getArrayOfWritePointers(), out.getNumChannels(), start, n);
        p.processBlock (view, midi);
        start += n;
    }
    return out;
}

// Schaltet einen Bool-Parameter im Bereich [on, off) ein
juce::AudioBuffer<float> runToggle (StutterFXAudioProcessor& p, FakePlayHead& ph, const juce::AudioBuffer<float>& in,
                                    const char* id, int on, int off, int block = 512)
{
    return run (p, ph, in, [&p, id, on, off] (int s, juce::MidiBuffer&, int)
    {
        auto* param = p.apvts.getParameter (id);
        const float v = s >= on && s < off ? 1.0f : 0.0f;
        if (param->getValue() != v) param->setValueNotifyingHost (v);
    }, { on, off }, block);
}

std::unique_ptr<StutterFXAudioProcessor> makeProc (FakePlayHead& ph)
{
    auto p = std::make_unique<StutterFXAudioProcessor>();
    p->setPlayHead (&ph);
    p->setRateAndBufferSizeDetails (sr, 512);
    p->prepareToPlay (sr, 512);
    return p;
}

double maxDiff (const juce::AudioBuffer<float>& a, int aStart, const juce::AudioBuffer<float>& b, int bStart, int len, int ch = 0)
{
    double d = 0;
    for (int i = 0; i < len; ++i)
        d = juce::jmax (d, (double) std::abs (a.getSample (ch, aStart + i) - b.getSample (ch, bStart + i)));
    return d;
}

double maxJump (const juce::AudioBuffer<float>& b, int from = 0, int to = -1)
{
    if (to < 0) to = b.getNumSamples();
    double m = 0;
    for (int ch = 0; ch < b.getNumChannels(); ++ch)
        for (int i = juce::jmax (1, from); i < to; ++i)
            m = juce::jmax (m, (double) std::abs (b.getSample (ch, i) - b.getSample (ch, i - 1)));
    return m;
}

bool allFinite (const juce::AudioBuffer<float>& b, float limit = 8.0f)
{
    for (int ch = 0; ch < b.getNumChannels(); ++ch)
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            const float v = b.getSample (ch, i);
            if (! std::isfinite (v) || std::abs (v) > limit) return false;
        }
    return true;
}

// Sample-Index, ab dem sich out vom Input unterscheidet
int firstDifference (const juce::AudioBuffer<float>& out, const juce::AudioBuffer<float>& in, int from = 0)
{
    for (int i = from; i < out.getNumSamples(); ++i)
        if (std::abs (out.getSample (0, i) - in.getSample (0, i)) > 1e-6f) return i;
    return -1;
}

// Jede Wiederholung startet mit Einblend-Hüllkurve 0 -> Ausgang exakt 0.0. Sucht diese Stelle nahe 'expected'.
int findRepeatStart (const juce::AudioBuffer<float>& b, double expected, int radius = 3)
{
    const int e = (int) std::floor (expected);
    for (int d = 0; d <= radius; ++d)
        for (int c : { e + d, e - d, e + 1 + d })
            if (c >= 0 && c < b.getNumSamples() && b.getSample (0, c) == 0.0f && b.getSample (1, c) == 0.0f)
                return c;
    return -1;
}

// Signal ohne Nulldurchgänge (damit nur die Wiederholungs-Starts exakt 0 sind)
juce::AudioBuffer<float> makeOffsetTone (int numSamples, double rate)
{
    juce::AudioBuffer<float> b (2, numSamples);
    for (int i = 0; i < numSamples; ++i)
    {
        const float v = 0.35f + 0.25f * (float) std::sin (juce::MathConstants<double>::twoPi * 330.0 * i / rate)
                              + 0.1f * (float) std::sin (juce::MathConstants<double>::twoPi * 3.1 * i / rate);
        b.setSample (0, i, v);
        b.setSample (1, i, v * 0.9f);
    }
    return b;
}

double rms (const juce::AudioBuffer<float>& b, int start, int len)
{
    double s = 0;
    for (int i = 0; i < len; ++i) s += b.getSample (0, start + i) * b.getSample (0, start + i);
    return std::sqrt (s / juce::jmax (1, len));
}
} // namespace

int main()
{

    juce::ScopedJuceInitialiser_GUI init;
    auto dir = juce::File::getCurrentWorkingDirectory().getChildFile ("renders");
    dir.createDirectory();
    const auto input = makeBeat (12.0);
    writeWav (dir.getChildFile ("00_input.wav"), input);
    const double inJump = maxJump (input);
    FakePlayHead ph;

    std::printf ("1) Manueller Stutter 1/16\n");
    {
        auto p = makeProc (ph);
        const int on = 2 * beat * 2, off = on + beat * 2;          // 2,0 s .. 3,0 s
        auto out = runToggle (*p, ph, input, "stutter", on, off);
        writeWav (dir.getChildFile ("01_manual_1-16.wav"), out);
        check (maxDiff (out, 0, input, 0, on - 1) < 1e-7, "vor dem Stutter unverändert");
        check (maxDiff (out, on, input, on, s16 - 300) < 1e-6, "erster Durchlauf = Live-Signal (keine Latenz)");
        check (maxDiff (out, on + s16 * 2 + 200, out, on + s16 * 3 + 200, s16 - 400) < 1e-6, "Wiederholungen sind exakt");
        check (maxDiff (out, on + s16 + 200, input, on + 200, s16 - 400) < 1e-6, "Wiederholung = aufgenommener Schnipsel");
        check (maxDiff (out, off + 1024, input, off + 1024, beat) < 1e-6, "nach dem Loslassen wieder Original");
        check (maxJump (out) <= inJump * 1.02, "keine Klicks", juce::String (maxJump (out), 3) + " <= " + juce::String (inJump, 3));
    }

    std::printf ("2) Quantize 1/4: Start erst auf dem nächsten Beat\n");
    {
        auto p = makeProc (ph);
        setParam (*p, "quantize", 3);
        const int press = (int) (2.1 * sr);
        auto out = runToggle (*p, ph, input, "stutter", press, 4 * beat * 2);
        const int first = firstDifference (out, input);
        const int expectedStart = 5 * beat;                        // 2,5 s
        check (first >= expectedStart, "wartet auf die Rasterlinie", "erste Änderung bei " + juce::String (first / sr, 4) + " s");
        check (maxDiff (out, expectedStart + s16 + 200, input, expectedStart + 200, s16 - 400) < 1e-6, "Schnipsel beginnt exakt auf dem Beat");
    }

    std::printf ("3) Reverse\n");
    {
        auto p = makeProc (ph);
        setParam (*p, "reverse", 1);
        const int on = 4 * beat;
        auto out = runToggle (*p, ph, input, "stutter", on, on + beat * 2);
        double d = 0;
        for (int k = 200; k < s16 - 200; ++k)
            d = juce::jmax (d, (double) std::abs (out.getSample (0, on + s16 + k) - input.getSample (0, on + s16 - 1 - k)));
        check (d < 1e-5, "Wiederholung ist rückwärts", juce::String (d));
        writeWav (dir.getChildFile ("03_reverse.wav"), out);
    }

    std::printf ("4) Pitch +12 (doppelte Geschwindigkeit)\n");
    {
        auto p = makeProc (ph);
        setParam (*p, "pitch", 12.0f);
        const int on = 4 * beat;
        auto out = runToggle (*p, ph, input, "stutter", on, on + beat);
        double d = 0;
        for (int k = 200; k < s16 / 2 - 200; ++k)
            d = juce::jmax (d, (double) std::abs (out.getSample (0, on + s16 + k) - input.getSample (0, on + 2 * k)));
        check (d < 1e-5, "Oktave höher = Schnipsel doppelt so schnell gelesen", juce::String (d));
        check (rms (out, on + s16 + s16 / 2 + 200, s16 / 2 - 400) < 1e-6, "Rest der Periode still (Inhalt zu Ende)");
    }

    std::printf ("5) Roll (Build-Up) 1/8 -> 1/16 nach 1 Beat\n");
    {
        auto p = makeProc (ph);
        setParam (*p, "rate", 2);
        setParam (*p, "roll", 1);
        const int on = 4 * beat;
        auto out = runToggle (*p, ph, input, "stutter", on, on + beat * 4);
        const int s8 = beat / 2;
        check (maxDiff (out, on + s8 + 200, out, on + 200, s8 - 400) < 1e-6, "erster Beat: 1/8-Wiederholungen");
        const int r0 = findRepeatStart (out, on + beat), r1 = findRepeatStart (out, on + beat + beat / 4.0);
        check (r0 > 0 && r1 > 0 && maxDiff (out, r0 + 200, out, r1 + 200, s16 - 400) < 1e-6, "zweiter Beat: 1/16-Wiederholungen",
               "Abstand " + juce::String (r1 - r0) + " Samples (exakt 5512,5)");
        check (maxDiff (out, on + beat + 200, input, on + 200, s16 - 400) < 1e-6, "1/16 nutzt den Anfang des Schnipsels");
        writeWav (dir.getChildFile ("05_roll_buildup.wav"), out);
        check (maxJump (out) <= inJump * 1.02, "keine Klicks");
    }

    std::printf ("6) MIDI-Steuerung (Note E = 1/16)\n");
    {
        auto p = makeProc (ph);
        setParam (*p, "rate", 1); // Regler steht auf 1/4 - MIDI soll übersteuern
        const int on = 4 * beat + 100, off = on + 2 * beat;
        auto out = run (*p, ph, input, [&] (int s, juce::MidiBuffer& m, int n)
        {
            if (on >= s && on < s + n)   m.addEvent (juce::MidiMessage::noteOn (1, 64, (juce::uint8) 100), on - s);
            if (off >= s && off < s + n) m.addEvent (juce::MidiMessage::noteOff (1, 64), off - s);
        });
        check (firstDifference (out, input) >= on, "startet sample-genau mit der Note");
        check (maxDiff (out, on + s16 + 200, input, on + 200, s16 - 400) < 1e-6, "Rate aus der MIDI-Note (1/16)");
        check (maxDiff (out, off + 1024, input, off + 1024, beat) < 1e-6, "Note-Off beendet den Stutter");
    }

    std::printf ("7) Tape-Stop (1/4 Note = 1 Beat)\n");
    {
        auto p = makeProc (ph);
        setParam (*p, "tapeLen", 1);
        const int on = 4 * beat, off = on + 2 * beat;
        auto out = runToggle (*p, ph, input, "tape", on, off);
        writeWav (dir.getChildFile ("07_tape_stop.wav"), out);
        check (allFinite (out), "keine NaN/Inf");
        check (maxDiff (out, 0, input, 0, on) < 1e-7, "vorher unverändert");
        check (rms (out, on + beat / 8, beat / 8) > 0.05, "läuft zunächst weiter (langsamer)");
        check (rms (out, on + beat * 9 / 10, beat / 10) < 0.02, "kommt zum Stillstand", juce::String (rms (out, on + beat * 9 / 10, beat / 10), 4));
        check (rms (out, on + beat + 100, beat - 200) < 1e-6, "bleibt danach still");
        check (maxDiff (out, off + 1024, input, off + 1024, beat) < 1e-6, "nach dem Loslassen wieder Original");
        check (maxJump (out) <= inJump * 1.02, "keine Klicks");
    }

    std::printf ("8) Gate, Decay, Spread, Tone\n");
    {
        auto p = makeProc (ph);
        setParam (*p, "gate", 0.5f);
        setParam (*p, "decay", 0.3f);
        setParam (*p, "spread", 1.0f);
        const int on = 4 * beat;
        auto out = runToggle (*p, ph, input, "stutter", on, on + beat * 2);
        check (rms (out, on + s16 + s16 / 2 + 100, s16 / 2 - 200) < 1e-6, "Gate 50 %: zweite Hälfte still");
        // ungerade Wiederholungen (links) vergleichen, gerade sind durch Spread links stumm
        const double r1 = rms (out, on + 1 * s16 + 200, s16 / 2 - 400), r2 = rms (out, on + 3 * s16 + 200, s16 / 2 - 400);
        check (std::abs (r2 / r1 - 0.49) < 0.01, "Decay 30 %: zwei Wiederholungen später 49 % Pegel", juce::String (r2 / r1, 3));
        double rightOnOdd = 0;
        for (int k = 200; k < s16 / 2 - 200; ++k) rightOnOdd = juce::jmax (rightOnOdd, (double) std::abs (out.getSample (1, on + s16 + k)));
        check (rightOnOdd < 1e-6, "Spread 100 %: ungerade Wiederholungen nur links");

        auto p2 = makeProc (ph);
        setParam (*p2, "tone", -1.0f); // Tiefpass 200 Hz
        auto out2 = runToggle (*p2, ph, input, "stutter", on, on + beat * 2);
        check (maxJump (out2, on + s16, on + beat) < maxJump (input, on, on + beat) * 0.3, "Tone LP: Höhen deutlich gedämpft");
    }

    std::printf ("9) Auto-Modus\n");
    {
        auto p = makeProc (ph);
        setParam (*p, "mode", 1);
        setParam (*p, "chance", 0.5f);
        setParam (*p, "variation", 0.5f);
        auto out = run (*p, ph, input, {});
        writeWav (dir.getChildFile ("09_auto_glitch.wav"), out);
        int changedBeats = 0;
        for (int b = 1; b < input.getNumSamples() / beat; ++b)
            if (maxDiff (out, b * beat + 600, input, b * beat + 600, beat - 600) > 1e-4) ++changedBeats; // ohne Ausblend-Rest
        check (changedBeats > 3 && changedBeats < 20, "löst zufällig aus", juce::String (changedBeats) + " von 23 Beats");
        check (maxJump (out) <= inJump * 1.05, "keine Klicks");

        ph.playing = false;
        auto p2 = makeProc (ph);
        setParam (*p2, "mode", 1);
        setParam (*p2, "chance", 1.0f);
        auto out2 = run (*p2, ph, input, {});
        check (maxDiff (out2, 0, input, 0, input.getNumSamples()) < 1e-7, "bei gestopptem Song inaktiv");
        ph.playing = true;
    }

    std::printf ("10) Stresstest: Zufalls-Automation, Blockgrößen, Samplerates, Tempo\n");
    {
        juce::Random r (42);
        bool finite = true;
        for (double rate : { 44100.0, 48000.0, 96000.0 })
        {
            StutterFXAudioProcessor p;
            p.setPlayHead (&ph);
            p.prepareToPlay (rate, 2048);
            juce::AudioBuffer<float> buf (2, 2048);
            double ppq = 0.0;
            for (int blockNo = 0; blockNo < 3000; ++blockNo)
            {
                const int n = r.nextInt ({ 1, 2049 });
                buf.setSize (2, n, false, false, true);
                for (int ch = 0; ch < 2; ++ch)
                    for (int i = 0; i < n; ++i)
                        buf.setSample (ch, i, (r.nextFloat() * 2.0f - 1.0f) * 0.8f);
                if (r.nextInt (8) == 0)
                    for (auto* param : p.getParameters())
                        param->setValue (r.nextFloat());
                ph.tempo = 60.0 + r.nextFloat() * 120.0;
                ph.ppq = ppq;
                ppq += n / rate * ph.tempo / 60.0;
                juce::MidiBuffer midi;
                if (r.nextInt (6) == 0)
                    midi.addEvent (r.nextBool() ? juce::MidiMessage::noteOn (1, r.nextInt (128), (juce::uint8) 100)
                                                : juce::MidiMessage::noteOff (1, r.nextInt (128)), r.nextInt (n));
                p.processBlock (buf, midi);
                finite &= allFinite (buf, 4.0f);
            }
        }
        ph.tempo = bpm;
        check (finite, "keine NaN/Inf/Übersteuerung über 9000 Zufallsblöcke");
    }

    std::printf ("11) Presets & Zustand speichern/laden\n");
    {
        auto p = makeProc (ph);
        bool presetsOk = true;
        for (int i = 0; i < p->getNumPrograms(); ++i)
        {
            p->loadFactoryPreset (i);
            auto out = runToggle (*p, ph, input, "stutter", beat * 4, beat * 8);
            presetsOk &= allFinite (out, 4.0f);
            if (i == 2) writeWav (dir.getChildFile ("11_preset_build-up.wav"), out);
            if (i == 8) writeWav (dir.getChildFile ("11_preset_pitch-riser.wav"), out);
            if (i == 11) writeWav (dir.getChildFile ("11_preset_ping-pong.wav"), out);
        }
        check (presetsOk, juce::String (p->getNumPrograms()) + " Presets laufen sauber");

        p->loadFactoryPreset (7);
        setParam (*p, "pitch", 5.5f);
        juce::MemoryBlock state;
        p->getStateInformation (state);
        StutterFXAudioProcessor q;
        q.setStateInformation (state.getData(), (int) state.getSize());
        bool same = q.getCurrentProgram() == 7;
        for (int i = 0; i < p->getParameters().size(); ++i)
            same &= std::abs (p->getParameters()[i]->getValue() - q.getParameters()[i]->getValue()) < 1e-6f;
        check (same, "Projekt speichern/laden stellt alles wieder her");
        q.setCurrentProgram (7); // Host meldet Programm erneut -> darf Werte nicht überschreiben
        check (std::abs (q.apvts.getParameter ("pitch")->convertFrom0to1 (q.apvts.getParameter ("pitch")->getValue()) - 5.5f) < 0.01f,
               "Host-Programm-Aufruf überschreibt keine Projekteinstellungen");
    }

    std::printf ("12) Performance\n");
    {
        auto p = makeProc (ph);
        setParam (*p, "stutter", 1);
        setParam (*p, "pitch", 7);
        setParam (*p, "tone", -0.4f);
        setParam (*p, "tape", 1);
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        auto out = run (*p, ph, input, {});
        const double ms = juce::Time::getMillisecondCounterHiRes() - t0;
        const double cpu = ms / (input.getNumSamples() / sr * 1000.0) * 100.0;
        check (cpu < 5.0, "CPU-Last mit allen Funktionen", juce::String (cpu, 2) + " % eines Kerns");
    }

    std::printf ("13) Tempo-Matrix: 18 Tempi x 8 Raten, Quantize 1/4, Start exakt im Songraster\n");
    {
        const double tempos[] { 10.0, 15.0, 33.33, 60.0, 72.5, 87.3, 99.99, 120.0, 128.0, 140.0, 145.5,
                                160.0, 174.0, 200.0, 280.0, 360.0, 522.0, 999.0 };
        int combos = 0, okCombos = 0, totalRepeats = 0;
        double worst = 0.0;
        juce::String failures_;
        for (double t : tempos)
        {
            for (int rate = 0; rate < 8; ++rate)
            {
                ph.tempo = t;
                const double beatsPerSample = t / 60.0 / sr;
                const double sliceBeats[] { 2.0, 1.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125, 0.0625 };
                const double L = sliceBeats[rate] / beatsPerSample;           // exakte Länge in Samples
                const int repeats = juce::jlimit (3, 64, (int) (40.0 * sr / L));
                const double pressBeat = 1.37;                                 // mitten im Beat drücken
                const double gridBeat = 2.0;                                   // -> Start auf Beat 2
                const double gridSample = gridBeat / beatsPerSample;
                const int press = (int) (pressBeat / beatsPerSample);
                const int len = (int) (gridSample + L * (repeats + 1.5)) + 64;

                auto p = makeProc (ph);
                setParam (*p, "rate", (float) rate);
                setParam (*p, "quantize", 3);
                auto in = makeOffsetTone (len, sr);
                auto out = runToggle (*p, ph, in, "stutter", press, len + 1, 4096);

                bool ok = firstDifference (out, in) >= (int) gridSample;       // nicht vor dem Beat
                const double settle = 0.012 * sr;                               // Crossfade-Zeit am Anfang
                for (int k = 1; k <= repeats; ++k)
                {
                    const double expected = gridSample + k * L;
                    if (expected - gridSample < settle) continue;
                    const int found = findRepeatStart (out, expected);
                    ++totalRepeats;
                    if (found < 0) { ok = false; break; }
                    worst = juce::jmax (worst, std::abs (found - expected));
                    if (std::abs (found - expected) > 1.0) ok = false;
                }
                ok &= allFinite (out, 2.0f);
                ++combos;
                if (ok) ++okCombos;
                else failures_ << juce::String (t) << "BPM/" << StutterFXAudioProcessor::rateNames[rate] << " ";
            }
        }
        ph.tempo = bpm;
        check (okCombos == combos, juce::String (okCombos) + "/" + juce::String (combos) + " Kombinationen im Raster",
               juce::String (totalRepeats) + " Wiederholungen geprüft, max. Abweichung " + juce::String (worst, 2)
                   + " Samples (Rundung auf ganze Samples) " + failures_);
    }

    std::printf ("14) Keine Drift bei langem Halten (8 Takte 1/64 bei 87,3 BPM)\n");
    {
        ph.tempo = 87.3;
        const double bps = ph.tempo / 60.0 / sr;
        const double L = 0.0625 / bps;
        const int len = (int) (32.0 / bps) + 2000;
        auto p = makeProc (ph);
        setParam (*p, "rate", 7);
        auto in = makeOffsetTone (len, sr);
        auto out = runToggle (*p, ph, in, "stutter", 0, len + 1);
        const int k = 500;                                                      // 500. Wiederholung
        const int found = findRepeatStart (out, k * L);
        check (found >= 0 && std::abs (found - k * L) <= 1.0, "500. Wiederholung liegt noch exakt im Raster",
               "Abweichung " + juce::String (found - k * L, 2) + " Samples");
        ph.tempo = bpm;
    }

    std::printf ("15) Tempo-Automation während des Stotterns (80 -> 160 BPM)\n");
    {
        // Host-Position wird wie in FL aus dem jeweiligen Block-Tempo aufintegriert
        const int len = (int) (sr * 6.0), block = 256;
        auto in = makeOffsetTone (len, sr);
        auto out = in;
        auto p = makeProc (ph);
        setParam (*p, "rate", 4);   // 1/16
        setParam (*p, "stutter", 1);
        std::vector<double> ppqAt (len + 1);
        double ppqNow = 0.0;
        for (int start = 0; start < len; start += block)
        {
            const int n = juce::jmin (block, len - start);
            ph.tempo = 80.0 + 80.0 * start / len;
            ph.ppq = ppqNow;
            for (int j = 0; j <= n; ++j) ppqAt[(size_t) (start + j)] = ppqNow + j * ph.tempo / 60.0 / sr;
            juce::AudioBuffer<float> view (out.getArrayOfWritePointers(), 2, start, n);
            juce::MidiBuffer midi;
            p->processBlock (view, midi);
            ppqNow += n * ph.tempo / 60.0 / sr;
        }
        int checked = 0, bad = 0;
        double worst = 0;
        for (int k = 2; ; ++k)
        {
            // Sample, an dem die Song-Position die k-te 1/16-Linie überschreitet
            const double line = k * 0.25;
            auto it = std::lower_bound (ppqAt.begin(), ppqAt.end(), line);
            if (it == ppqAt.end() || it == ppqAt.begin()) break;
            const auto idx = (int) (it - ppqAt.begin());
            const double frac = (line - ppqAt[(size_t) idx - 1]) / (ppqAt[(size_t) idx] - ppqAt[(size_t) idx - 1]);
            const double expected = idx - 1 + frac;
            const int found = findRepeatStart (out, expected);
            ++checked;
            if (found < 0 || std::abs (found - expected) > 1.0) ++bad;
            else worst = juce::jmax (worst, std::abs (found - expected));
        }
        check (bad == 0 && checked > 40, "Wiederholungen folgen dem sich ändernden Tempo",
               juce::String (checked) + " Grenzen, " + juce::String (bad) + " daneben, max. Abweichung "
                   + juce::String (worst, 2) + " Samples");
        check (maxJump (out) < 0.1, "keine Klicks bei Tempowechsel");
        ph.tempo = bpm;
    }

    std::printf ("16) Taktarten: Quantize & Tape-Stop \"1 Bar\"\n");
    {
        struct Sig { int num, den; double barBeats; };
        for (auto sig : { Sig { 3, 4, 3.0 }, Sig { 6, 8, 3.0 }, Sig { 7, 8, 3.5 }, Sig { 5, 4, 5.0 } })
        {
            ph.num = sig.num; ph.den = sig.den;
            auto p = makeProc (ph);
            setParam (*p, "quantize", 5);      // 1 Bar
            const int press = (int) (sig.barBeats * 1.4 * beat);   // mitten im 2. Takt
            auto in = makeOffsetTone ((int) (sig.barBeats * 4 * beat), sr);
            auto out = runToggle (*p, ph, in, "stutter", press, in.getNumSamples() + 1);
            const double barStart = 2.0 * sig.barBeats * beat;       // Beginn 3. Takt
            const int first = firstDifference (out, in);
            check (first >= (int) barStart && first < (int) barStart + s16 + 10,
                   juce::String (sig.num) + "/" + juce::String (sig.den) + ": Start auf dem nächsten Taktanfang",
                   "bei Beat " + juce::String (barStart / beat, 2));

            auto p2 = makeProc (ph);
            setParam (*p2, "tapeLen", 3);      // 1 Bar
            const int on = (int) (sig.barBeats * beat);
            auto out2 = runToggle (*p2, ph, in, "tape", on, in.getNumSamples() + 1);
            const int barLen = (int) (sig.barBeats * beat);
            check (rms (out2, on + barLen * 3 / 4, barLen / 8) > 0.001 && rms (out2, on + barLen + 50, barLen / 2) < 1e-6,
                   juce::String (sig.num) + "/" + juce::String (sig.den) + ": Tape-Stop dauert genau einen Takt");
        }
        ph.num = 4; ph.den = 4;
    }

    std::printf ("17) Extremtempi\n");
    {
        ph.tempo = 999.0;
        auto p = makeProc (ph);
        setParam (*p, "rate", 7);
        setParam (*p, "gate", 0.05f);
        auto in = makeOffsetTone ((int) (sr * 3), sr);
        auto out = runToggle (*p, ph, in, "stutter", (int) sr, (int) (sr * 2));
        check (allFinite (out) && maxJump (out) < 0.15, "999 BPM, 1/64, Gate 5 %: sauber, Fades passen sich an",
               "max. Sprung " + juce::String (maxJump (out), 3));

        ph.tempo = 10.0;
        auto p2 = makeProc (ph);
        setParam (*p2, "tapeLen", 4);      // 2 Takte = 48 s bei 10 BPM
        auto in2 = makeOffsetTone ((int) (sr * 52), sr);
        auto out2 = runToggle (*p2, ph, in2, "tape", 0, in2.getNumSamples() + 1);
        check (allFinite (out2) && rms (out2, (int) (sr * 20), (int) sr) > 0.05 && rms (out2, (int) (sr * 48.5), (int) sr) < 1e-6,
               "10 BPM: Tape-Stop über 2 Takte (48 s) läuft vollständig");

        auto p3 = makeProc (ph);
        setParam (*p3, "rate", 0);         // 1/2 Note = 12 s
        auto in3 = makeOffsetTone ((int) (sr * 40), sr);
        auto out3 = runToggle (*p3, ph, in3, "stutter", 0, in3.getNumSamples() + 1);
        const int f = findRepeatStart (out3, 12.0 * sr), f2 = findRepeatStart (out3, 24.0 * sr);
        check (f > 0 && f2 > 0 && maxDiff (out3, f + 1000, out3, f2 + 1000, (int) (sr * 11)) < 1e-6,
               "10 BPM: 1/2-Noten-Schnipsel (12 s) wird vollständig wiederholt");
        ph.tempo = bpm;
    }

    std::printf ("18) Oberfläche\n");
    {
        auto p = makeProc (ph);
        p->loadFactoryPreset (2);
        const int on = 4 * beat;
        auto in = makeBeat (2.6);
        runToggle (*p, ph, in, "stutter", on, in.getNumSamples() + 1);
        std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditor());
        auto* editor = dynamic_cast<StutterFXAudioProcessorEditor*> (ed.get());
        editor->refreshUi();
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
        auto file = dir.getChildFile ("gui.png");
        file.deleteFile();
        juce::FileOutputStream os (file);
        juce::PNGImageFormat().writeImageToStream (img, os);
        ed->setSize (StutterFXAudioProcessorEditor::baseWidth * 3 / 4, StutterFXAudioProcessorEditor::baseHeight * 3 / 4);
        check (ed->getWidth() > 0, "Editor öffnet, skaliert und schließt");
    }

    std::printf (failures == 0 ? "\nALLE TESTS BESTANDEN\n" : "\n%d TEST(S) FEHLGESCHLAGEN\n", failures);
    return failures == 0 ? 0 : 1;
}
