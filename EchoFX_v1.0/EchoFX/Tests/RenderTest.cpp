// In-Process-Tests: prüft jede Funktion von EchoFX einzeln und rendert Demo-WAVs.
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"

namespace
{
constexpr double sr = 44100.0;

struct FakePlayHead : juce::AudioPlayHead
{
    double tempo = 120.0, ppq = 0.0;
    bool playing = true;
    int num = 4, den = 4;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo info;
        info.setBpm (tempo);
        info.setPpqPosition (ppq);
        info.setIsPlaying (playing);
        info.setTimeSignature (juce::AudioPlayHead::TimeSignature { num, den });
        return info;
    }
};

int failures = 0;
void check (bool ok, const juce::String& name, const juce::String& detail = {})
{
    std::printf ("  [%s] %s %s\n", ok ? "OK  " : "FAIL", name.toRawUTF8(), detail.toRawUTF8());
    if (! ok) ++failures;
}

void writeWav (const juce::File& f, const juce::AudioBuffer<float>& b, double rate = sr)
{
    f.deleteFile();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (f), rate,
                                                                    (unsigned) b.getNumChannels(), 24, {}, 0));
    w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
}

void setParam (EchoFXAudioProcessor& p, const char* id, float plain)
{
    auto* param = p.apvts.getParameter (id);
    param->setValueNotifyingHost (param->convertTo0to1 (plain));
}

std::unique_ptr<EchoFXAudioProcessor> makeProc (FakePlayHead& ph, double rate = sr)
{
    auto p = std::make_unique<EchoFXAudioProcessor>();
    p->setPlayHead (&ph);
    p->setRateAndBufferSizeDetails (rate, 512);
    return p;
}

// prepareToPlay erst nach dem Setzen der Parameter (wie ein Host beim Laden eines Projekts)
void prepare (EchoFXAudioProcessor& p, double rate = sr) { p.prepareToPlay (rate, 512); }

using Automation = std::function<void (int sampleStart, int blockLen)>;

juce::AudioBuffer<float> run (EchoFXAudioProcessor& p, FakePlayHead& ph, const juce::AudioBuffer<float>& in,
                              Automation automation = {}, std::vector<int> splits = {}, int block = 512, double rate = sr)
{
    auto out = in;
    std::sort (splits.begin(), splits.end());
    for (int start = 0; start < out.getNumSamples();)
    {
        int n = juce::jmin (block, out.getNumSamples() - start);
        for (int sp : splits)
            if (sp > start && sp < start + n) { n = sp - start; break; }
        if (automation) automation (start, n);
        ph.ppq = start / rate * ph.tempo / 60.0;
        juce::AudioBuffer<float> view (out.getArrayOfWritePointers(), out.getNumChannels(), start, n);
        juce::MidiBuffer midi;
        p.processBlock (view, midi);
        start += n;
    }
    return out;
}

// Weicher Impuls (Gauß), damit sich die Echo-Position auf Bruchteile eines Samples messen lässt
juce::AudioBuffer<float> makePulse (int len, int at, float amp = 0.8f, float sigma = 12.0f, bool rightToo = true)
{
    juce::AudioBuffer<float> b (2, len);
    b.clear();
    for (int i = juce::jmax (0, at - 80); i < juce::jmin (len, at + 80); ++i)
    {
        const float v = amp * std::exp (-0.5f * juce::square ((i - at) / sigma));
        b.setSample (0, i, v);
        if (rightToo) b.setSample (1, i, v);
    }
    return b;
}

struct EchoMeasure { double pos = -1.0, energy = 0.0; };

// Schwerpunkt der Energie im Fenster um 'expected'
EchoMeasure measureEcho (const juce::AudioBuffer<float>& b, int ch, double expected, int halfWindow)
{
    EchoMeasure m;
    double sum = 0.0, wsum = 0.0;
    const int from = juce::jmax (0, (int) expected - halfWindow), to = juce::jmin (b.getNumSamples() - 1, (int) expected + halfWindow);
    for (int i = from; i <= to; ++i)
    {
        const double e = juce::square ((double) b.getSample (ch, i));
        sum += e;
        wsum += e * i;
    }
    m.energy = sum;
    if (sum > 1e-12) m.pos = wsum / sum;
    return m;
}

juce::AudioBuffer<float> makeSine (int len, double freq, float amp, int from = 0, int to = -1)
{
    if (to < 0) to = len;
    juce::AudioBuffer<float> b (2, len);
    b.clear();
    for (int i = from; i < to; ++i)
    {
        const float v = amp * (float) std::sin (juce::MathConstants<double>::twoPi * freq * i / sr);
        b.setSample (0, i, v);
        b.setSample (1, i, v);
    }
    return b;
}

juce::AudioBuffer<float> makeNoise (int len, float amp, int seed, int from = 0, int to = -1)
{
    if (to < 0) to = len;
    juce::AudioBuffer<float> b (2, len);
    b.clear();
    juce::Random r (seed);
    for (int i = from; i < to; ++i)
    {
        b.setSample (0, i, (r.nextFloat() * 2.0f - 1.0f) * amp);
        b.setSample (1, i, (r.nextFloat() * 2.0f - 1.0f) * amp);
    }
    return b;
}

// Kurze Synth-Phrase mit Pausen (Delays wirken am besten auf luftigem Material)
juce::AudioBuffer<float> makePhrase (double seconds, double bpm)
{
    juce::AudioBuffer<float> b (2, (int) (sr * seconds));
    b.clear();
    const double beat = 60.0 / bpm * sr;
    const int notes[] { 60, 63, 67, 70, 72, -1, 67, -1, 58, 62, 65, -1, -1, 72, 70, -1 };
    for (int k = 0; k < (int) (seconds * bpm / 60.0 * 2.0); ++k)
    {
        const int note = notes[k % 16];
        if (note < 0 || (k / 16) % 2 == 1) continue;   // jede zweite Runde Pause -> Echos hörbar
        const double f = 440.0 * std::pow (2.0, (note - 69) / 12.0);
        const int start = (int) (k * beat / 2.0);
        for (int i = 0; i < (int) (beat * 0.4) && start + i < b.getNumSamples(); ++i)
        {
            const double t = i / sr;
            const float env = (float) (std::exp (-t * 7.0) * juce::jmin (1.0, t * 400.0));
            const float v = env * 0.5f * (float) (std::sin (juce::MathConstants<double>::twoPi * f * t)
                                                 + 0.3 * std::sin (juce::MathConstants<double>::twoPi * 2.0 * f * t)
                                                 + 0.15 * std::sin (juce::MathConstants<double>::twoPi * 3.0 * f * t));
            b.addSample (0, start + i, v);
            b.addSample (1, start + i, v);
        }
    }
    return b;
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

double maxJump (const juce::AudioBuffer<float>& b, int from = 1, int to = -1)
{
    if (to < 0) to = b.getNumSamples();
    double m = 0;
    for (int ch = 0; ch < b.getNumChannels(); ++ch)
        for (int i = juce::jmax (1, from); i < to; ++i)
            m = juce::jmax (m, (double) std::abs (b.getSample (ch, i) - b.getSample (ch, i - 1)));
    return m;
}

// Klick-Detektor: zweite Ableitung. Ein höherer Ton erhöht sie kaum, ein Sprung im Signal stark.
double maxCurvature (const juce::AudioBuffer<float>& b, int from = 2, int to = -1)
{
    if (to < 0) to = b.getNumSamples();
    double m = 0;
    for (int ch = 0; ch < b.getNumChannels(); ++ch)
        for (int i = juce::jmax (2, from); i < to; ++i)
            m = juce::jmax (m, (double) std::abs (b.getSample (ch, i) - 2.0f * b.getSample (ch, i - 1) + b.getSample (ch, i - 2)));
    return m;
}

double rms (const juce::AudioBuffer<float>& b, int ch, int start, int len)
{
    double s = 0;
    for (int i = 0; i < len; ++i) s += juce::square ((double) b.getSample (ch, start + i));
    return std::sqrt (s / juce::jmax (1, len));
}

double db (double gain) { return 20.0 * std::log10 (juce::jmax (1e-12, gain)); }

// Standard-Testeinstellung: nur Echos (Mix 100 %), Digital, Filter aus
void wetOnly (EchoFXAudioProcessor& p, float feedback)
{
    setParam (p, "mix", 1.0f);
    setParam (p, "feedback", feedback);
}
} // namespace

int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    auto dir = juce::File::getCurrentWorkingDirectory().getChildFile ("renders");
    dir.createDirectory();
    FakePlayHead ph;

    std::printf ("1) Tempo-Matrix: 18 Tempi x 18 Notenwerte, Echo-Position auf Bruchteile eines Samples gemessen\n");
    {
        const double tempos[] { 10.0, 15.0, 33.33, 60.0, 72.5, 87.3, 99.99, 120.0, 128.0, 140.0, 145.5,
                                160.0, 174.0, 200.0, 280.0, 360.0, 522.0, 999.0 };
        int combos = 0, okCombos = 0, echoes = 0, skipped = 0;
        double worst = 0.0, worstRatio = 0.0;
        juce::String bad;
        for (double t : tempos)
        {
            for (int note = 0; note < EchoFXAudioProcessor::noteNames.size(); ++note)
            {
                const double d = EchoFXAudioProcessor::noteToBeats (note, 4.0) * 60.0 / t * sr;
                if (d / sr > EchoFXAudioProcessor::maxDelaySeconds) { ++skipped; continue; }   // eigener Test (Begrenzung)
                const int K = juce::jlimit (1, 4, (int) (20.0 * sr / d));
                const int n0 = 400;
                const int len = (int) (n0 + d * (K + 0.6)) + 200;
                ph.tempo = t;
                auto p = makeProc (ph);
                wetOnly (*p, 0.5f);
                setParam (*p, "time", (float) note);
                prepare (*p);
                auto out = run (*p, ph, makePulse (len, n0), {}, {}, 4096);

                const int halfWin = juce::jlimit (8, 150, (int) (d * 0.45));
                bool ok = true;
                double prevEnergy = 0.0;
                for (int k = 1; k <= K; ++k)
                {
                    const double expected = n0 + k * d;
                    const auto m = measureEcho (out, 0, expected, halfWin);
                    const double err = std::abs (m.pos - expected);
                    worst = juce::jmax (worst, err);
                    if (m.pos < 0 || err > 0.25) ok = false;
                    if (k > 1 && d > 400.0)
                    {
                        const double ratio = std::sqrt (m.energy / prevEnergy);   // Amplitudenverhältnis = Feedback
                        worstRatio = juce::jmax (worstRatio, std::abs (ratio - 0.5));
                        if (std::abs (ratio - 0.5) > 0.01) ok = false;
                    }
                    prevEnergy = m.energy;
                    ++echoes;
                }
                ok &= allFinite (out);
                ++combos;
                if (ok) ++okCombos;
                else bad << juce::String (t) << "/" << EchoFXAudioProcessor::noteNames[note] << " ";
            }
        }
        ph.tempo = 120.0;
        check (okCombos == combos, juce::String (okCombos) + "/" + juce::String (combos) + " Kombinationen exakt",
               juce::String (echoes) + " Echos, max. Zeitfehler " + juce::String (worst, 3) + " Samples, max. Feedback-Fehler "
                   + juce::String (worstRatio * 100.0, 2) + " % (" + juce::String (skipped) + " Kombinationen > 24 s) " + bad);
    }

    std::printf ("2) Freie Zeit, Offset, Modi\n");
    {
        const int n0 = 500;
        auto p = makeProc (ph);
        wetOnly (*p, 0.5f);
        setParam (*p, "sync", 0.0f);
        setParam (*p, "timeMs", 333.3f);
        prepare (*p);
        auto out = run (*p, ph, makePulse ((int) (sr * 1.5), n0));
        const double d = 0.3333 * sr;
        const auto m = measureEcho (out, 0, n0 + d, 150);
        check (std::abs (m.pos - (n0 + d)) < 0.25, "Freie Zeit 333,3 ms", "Fehler " + juce::String (m.pos - (n0 + d), 3) + " Samples");

        auto p2 = makeProc (ph);
        wetOnly (*p2, 0.0f);
        setParam (*p2, "offset", 0.5f);
        prepare (*p2);
        auto out2 = run (*p2, ph, makePulse ((int) (sr * 1.5), n0));
        const double beat = 0.5 * sr;
        const auto mL = measureEcho (out2, 0, n0 + beat, 150), mR = measureEcho (out2, 1, n0 + beat * 1.5, 150);
        check (std::abs (mL.pos - (n0 + beat)) < 0.25 && std::abs (mR.pos - (n0 + beat * 1.5)) < 0.25,
               "R Offset +50 %: rechts 1,5-fache Zeit");

        auto p3 = makeProc (ph);
        wetOnly (*p3, 0.5f);
        setParam (*p3, "mode", 1.0f);
        prepare (*p3);
        auto out3 = run (*p3, ph, makePulse ((int) (sr * 2.2), n0));
        bool pp = true;
        for (int k = 1; k <= 4; ++k)
        {
            const double e = n0 + k * beat;
            const double eL = measureEcho (out3, 0, e, 150).energy, eR = measureEcho (out3, 1, e, 150).energy;
            pp &= (k % 2 == 1) ? (eL > 1e-3 && eR < 1e-9) : (eR > 1e-4 && eL < 1e-9);
        }
        check (pp, "Ping-Pong: Echos springen L, R, L, R");

        auto p4 = makeProc (ph);
        wetOnly (*p4, 0.5f);
        setParam (*p4, "mode", 2.0f);
        setParam (*p4, "offset", 0.3f);
        prepare (*p4);
        auto in4 = makeNoise ((int) sr * 2, 0.3f, 3, 0, (int) (sr * 0.2));
        auto out4 = run (*p4, ph, in4);
        double diff = 0;
        for (int i = 0; i < out4.getNumSamples(); ++i) diff = juce::jmax (diff, (double) std::abs (out4.getSample (0, i) - out4.getSample (1, i)));
        check (diff < 1e-6, "Mono: beide Kanäle identisch (Offset ignoriert)");
    }

    std::printf ("3) Mix, Width, Feedback 0\n");
    {
        auto in = makeNoise ((int) sr * 2, 0.4f, 5, 0, (int) sr);
        auto p = makeProc (ph);
        setParam (*p, "mix", 0.0f);
        prepare (*p);
        auto out = run (*p, ph, in);
        double d = 0;
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < in.getNumSamples(); ++i) d = juce::jmax (d, (double) std::abs (out.getSample (ch, i) - in.getSample (ch, i)));
        check (d == 0.0, "Mix 0 %: Ausgang bit-genau = Eingang (keine Latenz, keine Färbung)");

        auto p2 = makeProc (ph);
        setParam (*p2, "mix", 0.5f);
        prepare (*p2);
        auto out2 = run (*p2, ph, in);
        double d2 = 0;
        for (int i = 0; i < (int) (sr * 0.49); ++i) d2 = juce::jmax (d2, (double) std::abs (out2.getSample (0, i) - in.getSample (0, i)));
        check (d2 < 1e-7, "Mix 50 %: Original bleibt in voller Lautstärke");

        auto p3 = makeProc (ph);
        wetOnly (*p3, 0.4f);
        setParam (*p3, "width", 0.0f);
        prepare (*p3);
        auto out3 = run (*p3, ph, in);
        double d3 = 0;
        for (int i = 0; i < in.getNumSamples(); ++i) d3 = juce::jmax (d3, (double) std::abs (out3.getSample (0, i) - out3.getSample (1, i)));
        check (d3 < 1e-6, "Width 0 %: Echos mono");

        auto p4 = makeProc (ph);
        wetOnly (*p4, 0.0f);
        prepare (*p4);
        auto out4 = run (*p4, ph, makePulse ((int) (sr * 2), 500));
        check (measureEcho (out4, 0, 500 + sr * 0.5, 150).energy > 1.0 && measureEcho (out4, 0, 500 + sr, 150).energy < 1e-12,
               "Feedback 0 %: genau ein Echo");
    }

    std::printf ("4) Filter in der Feedback-Schleife\n");
    {
        auto echoLevel = [&] (double freq, float lowCut, float highCut)
        {
            auto p = makeProc (ph);
            wetOnly (*p, 0.0f);
            setParam (*p, "lowCut", lowCut);
            setParam (*p, "highCut", highCut);
            prepare (*p);
            const int len = (int) (sr * 1.2);
            auto in = makeSine (len, freq, 0.5f, 0, (int) (sr * 0.4));
            auto out = run (*p, ph, in);
            return db (rms (out, 0, (int) (sr * 0.6), (int) (sr * 0.25)) / rms (in, 0, (int) (sr * 0.1), (int) (sr * 0.25)));
        };
        const double off1k = echoLevel (1000.0, 20.0f, 20000.0f);
        check (std::abs (off1k) < 0.05, "Filter aus: Echo unverändert", juce::String (off1k, 3) + " dB");
        const double lc = echoLevel (100.0, 1000.0f, 20000.0f);
        check (lc < -30.0, "Low Cut 1 kHz dämpft 100 Hz", juce::String (lc, 1) + " dB");
        const double hc = echoLevel (8000.0, 20.0f, 2000.0f);
        check (hc < -20.0, "High Cut 2 kHz dämpft 8 kHz", juce::String (hc, 1) + " dB");
        const double pass = echoLevel (1000.0, 200.0f, 5000.0f);
        check (pass > -1.0, "Durchlassbereich bleibt erhalten", juce::String (pass, 2) + " dB");
    }

    std::printf ("5) Freeze\n");
    {
        const int len = (int) (sr * 12.0);
        auto base = makeNoise (len, 0.3f, 9, 0, (int) (sr * 1.0));
        auto withClick = base;
        for (int i = (int) (sr * 4.0); i < (int) (sr * 4.3); ++i) { withClick.setSample (0, i, 0.9f); withClick.setSample (1, i, -0.9f); }

        auto render = [&] (const juce::AudioBuffer<float>& in)
        {
            auto p = makeProc (ph);
            wetOnly (*p, 0.3f);
            prepare (*p);
            const int on = (int) (sr * 0.9), off = (int) (sr * 9.0);
            return run (*p, ph, in, [&p, on, off] (int s, int)
            {
                auto* f = p->apvts.getParameter ("freeze");
                const float v = s >= on && s < off ? 1.0f : 0.0f;
                if (f->getValue() != v) f->setValueNotifyingHost (v);
            }, { on, off });
        };
        auto a = render (base), b = render (withClick);
        const double r2 = rms (a, 0, (int) (sr * 2.0), (int) (sr * 0.5)), r8 = rms (a, 0, (int) (sr * 8.0), (int) (sr * 0.5));
        check (r2 > 0.05 && std::abs (db (r8 / r2)) < 0.5, "hält die Echos endlos", "nach 6 s: " + juce::String (db (r8 / r2), 2) + " dB");
        double d = 0;
        for (int i = (int) (sr * 1.0); i < (int) (sr * 9.0); ++i) d = juce::jmax (d, (double) std::abs (a.getSample (0, i) - b.getSample (0, i)));
        check (d < 1e-6, "neues Eingangssignal kommt im Freeze nicht hinein");
        check (rms (a, 0, (int) (sr * 11.5), (int) (sr * 0.4)) < r8 * 0.1, "nach dem Loslassen klingen die Echos wieder ab");
        // Umschaltmomente (±0,2 s) gegen den normalen Lauf vergleichen
        const int w = (int) (sr * 0.2);
        const double steady = maxJump (a, (int) (sr * 3.0), (int) (sr * 8.0));
        const double atSwitch = juce::jmax (maxJump (a, (int) (sr * 0.9) - w, (int) (sr * 0.9) + w),
                                            maxJump (a, (int) (sr * 9.0) - w, (int) (sr * 9.0) + w));
        check (atSwitch <= steady * 1.1 && allFinite (a), "keine Klicks beim Ein-/Ausschalten",
               "Umschalten " + juce::String (atSwitch, 3) + " vs. normal " + juce::String (steady, 3));
    }

    std::printf ("6) Ducking\n");
    {
        const int len = (int) (sr * 4.0);
        auto in = makeSine (len, 330.0, 0.5f, 0, (int) (sr * 2.0));
        auto render = [&] (float duck)
        {
            auto p = makeProc (ph);
            wetOnly (*p, 0.6f);
            setParam (*p, "time", 8.0f);   // 1/8
            setParam (*p, "duck", duck);
            prepare (*p);
            return run (*p, ph, in);
        };
        auto dry = render (0.0f), ducked = render (1.0f);
        const double during = db (rms (ducked, 0, (int) (sr * 1.0), (int) (sr * 0.5)) / rms (dry, 0, (int) (sr * 1.0), (int) (sr * 0.5)));
        check (during < -40.0, "Echos während des Gesangs weggeduckt", juce::String (during, 1) + " dB");
        const double after = db (rms (ducked, 0, (int) (sr * 2.6), (int) (sr * 0.4)) / rms (dry, 0, (int) (sr * 2.6), (int) (sr * 0.4)));
        check (after > -1.0, "in der Pause kommen die Echos zurück", juce::String (after, 2) + " dB");
    }

    std::printf ("7) Stabilität bei Feedback 100 %%, Drive 100 %%, Diffusion 100 %%\n");
    {
        bool ok = true;
        float worstPeak = 0.0f;
        for (int character = 0; character < 4; ++character)
        {
            auto p = makeProc (ph);
            wetOnly (*p, 1.0f);
            setParam (*p, "character", (float) character);
            setParam (*p, "drive", 1.0f);
            setParam (*p, "diffusion", 1.0f);
            setParam (*p, "mod", 1.0f);
            setParam (*p, "time", 5.0f);
            prepare (*p);
            auto out = run (*p, ph, makeNoise ((int) (sr * 30), 0.9f, character));
            ok &= allFinite (out, 4.0f);
            for (int i = 0; i < out.getNumSamples(); ++i) worstPeak = juce::jmax (worstPeak, std::abs (out.getSample (0, i)));
        }
        check (ok, "30 s Dauerlast in allen 4 Charakteren: kein Überlauf", "Spitze " + juce::String (db (worstPeak), 1) + " dBFS");
    }

    std::printf ("8) Zeitwechsel ohne Klicks\n");
    {
        const int len = (int) (sr * 4.0);
        auto in = makeSine (len, 440.0, 0.5f);
        for (int i = 0; i < (int) (sr * 0.05); ++i)        // weicher Einsatz, damit die Echos keinen Knick haben
            for (int ch = 0; ch < 2; ++ch)
                in.setSample (ch, i, in.getSample (ch, i) * (float) (0.5 - 0.5 * std::cos (juce::MathConstants<double>::pi * i / (sr * 0.05))));
        const double sineCurv = maxCurvature (in);
        for (int character : { 0, 1 })
        {
            auto p = makeProc (ph);
            wetOnly (*p, 0.4f);
            setParam (*p, "character", (float) character);
            prepare (*p);
            const int change = (int) (sr * 2.0);
            auto out = run (*p, ph, in, [&p, change] (int s, int)
            {
                auto* t = p->apvts.getParameter ("time");
                const float v = t->convertTo0to1 (s >= change ? 8.0f : 11.0f);
                if (t->getValue() != v) t->setValueNotifyingHost (v);
            }, { change });
            const double curv = maxCurvature (out, (int) (sr * 1.0));
            // Tape gleitet in der Tonhöhe (bis +60 %) -> höhere Krümmung ist gewollt; ein Klick läge bei > 0,3
            check (curv < (character == 0 ? sineCurv * 4.0 : 0.025),
                   juce::String (character == 0 ? "Digital (Crossfade)" : "Tape (Gleiten)") + ": 1/4 -> 1/8 ohne Klick",
                   "max. Krümmung " + juce::String (curv, 4) + " (Sinus allein " + juce::String (sineCurv, 4)
                       + ", ein Klick läge bei > 0,3)");
        }
    }

    std::printf ("9) Tempo-Automation 90 -> 150 BPM\n");
    {
        const int len = (int) (sr * 8.0), block = 256;
        const int pulseAt = (int) (sr * 6.0);
        auto in = makeSine (len, 220.0, 0.3f, 0, (int) (sr * 4.0));
        auto pulse = makePulse (len, pulseAt);
        for (int ch = 0; ch < 2; ++ch) in.addFrom (ch, 0, pulse, ch, 0, len);
        auto out = in;
        auto p = makeProc (ph);
        wetOnly (*p, 0.0f);
        setParam (*p, "time", 8.0f);   // 1/8
        prepare (*p);
        for (int start = 0; start < len; start += block)
        {
            const int n = juce::jmin (block, len - start);
            ph.tempo = start < (int) (sr * 4.0) ? 90.0 + 60.0 * start / (sr * 4.0) : 150.0;
            juce::AudioBuffer<float> view (out.getArrayOfWritePointers(), 2, start, n);
            juce::MidiBuffer midi;
            p->processBlock (view, midi);
        }
        const double d = 0.5 * 60.0 / 150.0 * sr;
        const auto m = measureEcho (out, 0, pulseAt + d, 150);
        check (std::abs (m.pos - (pulseAt + d)) < 0.25, "nach der Tempo-Rampe exakt auf neuem Tempo",
               "Fehler " + juce::String (m.pos - (pulseAt + d), 3) + " Samples");
        check (maxJump (out, 1, (int) (sr * 4.2)) < maxJump (in, 1, (int) (sr * 4.0)) * 2.5 && allFinite (out),
               "keine Klicks während der Rampe");
        ph.tempo = 120.0;
    }

    std::printf ("10) Taktarten & Begrenzung\n");
    {
        struct Sig { int num, den; double beats; };
        for (auto sig : { Sig { 3, 4, 3.0 }, Sig { 6, 8, 3.0 }, Sig { 7, 8, 3.5 }, Sig { 5, 4, 5.0 } })
        {
            ph.num = sig.num; ph.den = sig.den;
            auto p = makeProc (ph);
            wetOnly (*p, 0.0f);
            setParam (*p, "time", 16.0f);   // 1 Bar
            prepare (*p);
            const double d = sig.beats * 0.5 * sr;
            auto out = run (*p, ph, makePulse ((int) (d + 2000), 500));
            const auto m = measureEcho (out, 0, 500 + d, 150);
            check (std::abs (m.pos - (500 + d)) < 0.25, juce::String (sig.num) + "/" + juce::String (sig.den) + ": \"1 Bar\" = "
                   + juce::String (sig.beats) + " Viertel");
        }
        ph.num = 4; ph.den = 4;

        ph.tempo = 10.0;
        auto p = makeProc (ph);
        wetOnly (*p, 0.0f);
        setParam (*p, "time", 17.0f);  // 2 Bars bei 10 BPM = 48 s -> 24 s
        prepare (*p);
        const double d = 24.0 * sr;
        auto out = run (*p, ph, makePulse ((int) (d + 2000), 500), {}, {}, 4096);
        const auto m = measureEcho (out, 0, 500 + d, 150);
        check (std::abs (m.pos - (500 + d)) < 0.25 && p->ui.clamped.load(), "2 Takte bei 10 BPM: sauber auf 24 s begrenzt und angezeigt");
        ph.tempo = 120.0;
    }

    std::printf ("11) Charakter-Modi\n");
    {
        const int len = (int) (sr * 3.0);
        auto in = makeSine (len, 1000.0, 0.5f, 0, (int) (sr * 0.4));
        double levels[4] {};
        for (int c = 0; c < 4; ++c)
        {
            auto p = makeProc (ph);
            wetOnly (*p, 0.7f);
            setParam (*p, "character", (float) c);
            prepare (*p);
            auto out = run (*p, ph, in);
            levels[c] = db (rms (out, 0, (int) (sr * 2.1), (int) (sr * 0.3)) / rms (in, 0, (int) (sr * 0.1), (int) (sr * 0.2)));
        }
        check (levels[1] < levels[0] - 0.5 && levels[2] < levels[1] && levels[3] < levels[0] - 1.0,
               "Tape/Analog/Lo-Fi: Echos werden mit jeder Runde dunkler",
               "5. Echo bei 1 kHz: Digital " + juce::String (levels[0], 1) + " / Tape " + juce::String (levels[1], 1)
                   + " / Analog " + juce::String (levels[2], 1) + " / Lo-Fi " + juce::String (levels[3], 1) + " dB");
    }

    std::printf ("12) Stresstest: Zufalls-Automation, Blockgrößen, Samplerates, Tempo\n");
    {
        juce::Random r (42);
        bool finite = true;
        for (double rate : { 44100.0, 48000.0, 96000.0 })
        {
            EchoFXAudioProcessor p;
            p.setPlayHead (&ph);
            p.prepareToPlay (rate, 2048);
            juce::AudioBuffer<float> buf (2, 2048);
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
                ph.tempo = 10.0 + r.nextFloat() * 989.0;
                juce::MidiBuffer midi;
                p.processBlock (buf, midi);
                finite &= allFinite (buf, 6.0f);
            }
        }
        ph.tempo = 120.0;
        check (finite, "keine NaN/Inf/Übersteuerung über 9000 Zufallsblöcke");
    }

    std::printf ("13) Presets, Zustand, Tail\n");
    {
        auto phrase = makePhrase (8.0, 120.0);
        bool presetsOk = true;
        const juce::StringArray demoNames { "Dotted Eighth", "Ping-Pong 1/8", "Dub Tape Echo", "Ambient Wash", "Trap Vocal 1/8T",
                                            "Analog Chorus Echo", "Lo-Fi Echo", "Vocal Throw 1/4" };
        juce::AudioBuffer<float> reel (2, 0);
        auto pp = makeProc (ph);
        for (int i = 0; i < pp->getNumPrograms(); ++i)
        {
            auto p = makeProc (ph);
            p->loadFactoryPreset (i);
            prepare (*p);
            auto out = run (*p, ph, phrase);
            presetsOk &= allFinite (out, 4.0f);
            const auto name = p->getProgramName (i);
            if (demoNames.contains (name))
            {
                writeWav (dir.getChildFile ("preset_" + name.replaceCharacters (" /", "__") + ".wav"), out);
                const int seg = (int) (sr * 4.0), old = reel.getNumSamples();
                reel.setSize (2, old + seg, true, true);
                for (int ch = 0; ch < 2; ++ch) reel.copyFrom (ch, old, out, ch, (int) (sr * 3.5), seg);
            }
        }
        writeWav (dir.getChildFile ("EchoFX_Demo.wav"), reel);
        check (presetsOk, juce::String (pp->getNumPrograms()) + " Presets laufen sauber");

        auto p = makeProc (ph);
        p->loadFactoryPreset (6);
        setParam (*p, "timeMs", 123.4f);
        juce::MemoryBlock state;
        p->getStateInformation (state);
        EchoFXAudioProcessor q;
        q.setStateInformation (state.getData(), (int) state.getSize());
        bool same = q.getCurrentProgram() == 6;
        for (int i = 0; i < p->getParameters().size(); ++i)
            same &= std::abs (p->getParameters()[i]->getValue() - q.getParameters()[i]->getValue()) < 1e-6f;
        check (same, "Projekt speichern/laden stellt alles wieder her");
        q.setCurrentProgram (6);
        check (std::abs (q.apvts.getParameter ("timeMs")->convertFrom0to1 (q.apvts.getParameter ("timeMs")->getValue()) - 123.4f) < 0.1f,
               "Host-Programm-Aufruf überschreibt keine Projekteinstellungen");

        auto t = makeProc (ph);
        setParam (*t, "feedback", 0.5f);
        prepare (*t);
        run (*t, ph, makeNoise (2048, 0.1f, 1));
        const double tail = t->getTailLengthSeconds();
        setParam (*t, "freeze", 1.0f);
        check (tail > 6.0 && tail < 8.0 && std::isinf (t->getTailLengthSeconds()), "Ausklingzeit an den Host gemeldet",
               juce::String (tail, 2) + " s bei 1/4 & 50 %, Freeze = unendlich");
    }

    std::printf ("14) Mono-Spur & Performance\n");
    {
        EchoFXAudioProcessor p;
        p.setPlayHead (&ph);
        p.setPlayConfigDetails (1, 1, sr, 512);
        p.prepareToPlay (sr, 512);
        juce::AudioBuffer<float> mono (1, (int) sr);
        mono.clear();
        mono.setSample (0, 100, 0.8f);
        juce::MidiBuffer midi;
        for (int s = 0; s < mono.getNumSamples(); s += 512)
        {
            juce::AudioBuffer<float> view (mono.getArrayOfWritePointers(), 1, s, juce::jmin (512, mono.getNumSamples() - s));
            p.processBlock (view, midi);
        }
        check (allFinite (mono) && std::abs (mono.getSample (0, 100 + (int) (0.5 * sr))) > 0.1f, "Mono-Spur funktioniert");

        auto q = makeProc (ph);
        q->loadFactoryPreset (9);   // Ambient Wash: Diffusion, Mod, Filter
        setParam (*q, "character", 1.0f);
        setParam (*q, "duck", 0.5f);
        prepare (*q);
        auto in = makeNoise ((int) (sr * 20), 0.3f, 2);
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        run (*q, ph, in);
        const double cpu = (juce::Time::getMillisecondCounterHiRes() - t0) / 20000.0 * 100.0;
        check (cpu < 5.0, "CPU-Last mit allen Funktionen", juce::String (cpu, 2) + " % eines Kerns");
    }

    std::printf ("15) Oberfläche\n");
    {
        auto p = makeProc (ph);
        p->loadFactoryPreset (5);
        prepare (*p);
        run (*p, ph, makePhrase (2.0, 120.0));
        std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditor());
        dynamic_cast<EchoFXAudioProcessorEditor*> (ed.get())->refreshUi();
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
        auto file = dir.getChildFile ("gui.png");
        file.deleteFile();
        juce::FileOutputStream os (file);
        juce::PNGImageFormat().writeImageToStream (img, os);
        ed->setSize (EchoFXAudioProcessorEditor::baseWidth * 3 / 4, EchoFXAudioProcessorEditor::baseHeight * 3 / 4);
        check (ed->getWidth() > 0, "Editor öffnet, skaliert und schließt");
    }

    std::printf (failures == 0 ? "\nALLE TESTS BESTANDEN\n" : "\n%d TEST(S) FEHLGESCHLAGEN\n", failures);
    return failures == 0 ? 0 : 1;
}
