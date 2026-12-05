// In-Process-Tests für PassiveFX: Kurventreue, Trick, Röhre, Aliasing, M/S, Automation, Zustand, Oberfläche.
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_dsp/juce_dsp.h>
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"

using namespace pfx;

namespace
{
int failures = 0;
void check (bool ok, const juce::String& name, const juce::String& detail = {})
{
    std::printf ("  [%s] %s %s\n", ok ? "OK  " : "FAIL", name.toRawUTF8(), detail.toRawUTF8());
    if (! ok) ++failures;
}
double dbOf (double g) { return 20.0 * std::log10 (juce::jmax (1e-15, g)); }

std::unique_ptr<PassiveFXAudioProcessor> makeProc (double fs, int block = 512)
{
    auto p = std::make_unique<PassiveFXAudioProcessor>();
    p->setRateAndBufferSizeDetails (fs, block);
    p->prepareToPlay (fs, block);
    return p;
}
void setP (PassiveFXAudioProcessor& p, const juce::String& id, float v)
{
    auto* param = p.apvts.getParameter (id);
    param->setValueNotifyingHost (param->convertTo0to1 (v));
}
juce::AudioBuffer<float> run (PassiveFXAudioProcessor& p, const juce::AudioBuffer<float>& in, int block = 512)
{
    auto out = in;
    juce::MidiBuffer midi;
    for (int s = 0; s < out.getNumSamples(); s += block)
    {
        const int n = juce::jmin (block, out.getNumSamples() - s);
        juce::AudioBuffer<float> view (out.getArrayOfWritePointers(), out.getNumChannels(), s, n);
        p.processBlock (view, midi);
    }
    return out;
}
// Neuer Prozessor mit Einstellungen; vor dem Lauf einmal "einschwingen" lassen (Glättung)
std::unique_ptr<PassiveFXAudioProcessor> configured (double fs, std::vector<std::pair<const char*, float>> values)
{
    auto p = makeProc (fs);
    for (auto& [id, v] : values) setP (*p, id, v);
    p->prepareToPlay (fs, 512);   // Startwerte ohne Glättungsrampe übernehmen
    return p;
}
// Betragsgang über die Impulsantwort (FFT 2^16)
std::vector<double> magnitude (PassiveFXAudioProcessor& p, double fs)
{
    const int order = 16, size = 1 << order;
    juce::AudioBuffer<float> imp (2, size);
    imp.clear();
    imp.setSample (0, 0, 0.25f); imp.setSample (1, 0, 0.25f);
    auto out = run (p, imp);
    juce::dsp::FFT fft (order);
    std::vector<float> d ((size_t) size * 2, 0.0f);
    for (int i = 0; i < size; ++i) d[(size_t) i] = out.getSample (0, i) * 4.0f;
    fft.performFrequencyOnlyForwardTransform (d.data(), true);
    std::vector<double> m ((size_t) size / 2);
    for (int k = 0; k < size / 2; ++k) m[(size_t) k] = dbOf (d[(size_t) k]);
    juce::ignoreUnused (fs);
    return m;
}
double at (const std::vector<double>& m, double fs, double f)
{
    const double k = f * (double) (m.size() * 2) / fs;
    const int i = (int) k;
    return m[(size_t) i] + (m[(size_t) i + 1] - m[(size_t) i]) * (k - i);
}
double toneLevel (const float* x, int n, double fs, double f)
{
    const double w = 2 * juce::MathConstants<double>::pi * f / fs, c = 2 * std::cos (w);
    double s1 = 0, s2 = 0;
    for (int i = 0; i < n; ++i)
    {
        const double win = 0.5 - 0.5 * std::cos (2 * juce::MathConstants<double>::pi * i / (n - 1));
        const double s0 = x[i] * win + c * s1 - s2;
        s2 = s1; s1 = s0;
    }
    return std::sqrt (juce::jmax (0.0, s1 * s1 + s2 * s2 - c * s1 * s2)) / (n * 0.25);
}
juce::AudioBuffer<float> sine (double fs, double f, double seconds, double db)
{
    juce::AudioBuffer<float> b (2, (int) (fs * seconds));
    const double a = std::pow (10.0, db / 20.0);
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        const float v = (float) (a * std::sin (2 * juce::MathConstants<double>::pi * f * i / fs));
        b.setSample (0, i, v); b.setSample (1, i, v);
    }
    return b;
}
double maxCurvature (const juce::AudioBuffer<float>& b, int from, int to)
{
    double m = 0;
    for (int c = 0; c < b.getNumChannels(); ++c)
        for (int i = juce::jmax (2, from); i < to; ++i)
            m = juce::jmax (m, (double) std::abs (b.getSample (c, i) - 2 * b.getSample (c, i - 1) + b.getSample (c, i - 2)));
    return m;
}
void writeWav (const juce::File& f, const juce::AudioBuffer<float>& b, double fs)
{
    f.deleteFile();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (f), fs, 2, 24, {}, 0));
    w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
}
} // namespace

int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    auto dir = juce::File::getCurrentWorkingDirectory().getChildFile ("renders");
    dir.createDirectory();
    const int lat = PassiveFXAudioProcessor::latencySamples;

    std::printf ("1) Neutral & Latenz (Analog aus)\n");
    for (double fs : { 44100.0, 48000.0, 96000.0 })
    {
        auto p = configured (fs, { { "analog", 0 } });
        juce::AudioBuffer<float> imp (2, 4096);
        imp.clear(); imp.setSample (0, 100, 0.5f); imp.setSample (1, 100, 0.5f);
        auto out = run (*p, imp);
        int peakAt = 0;
        for (int i = 0; i < 4096; ++i) if (std::abs (out.getSample (0, i)) > std::abs (out.getSample (0, peakAt))) peakAt = i;
        auto p2 = configured (fs, { { "analog", 0 } });
        const auto m = magnitude (*p2, fs);
        const double top = fs > 46000 ? 20000 : 19500;
        double worst = 0;
        for (double f = 20; f <= top; f *= 1.01) worst = juce::jmax (worst, std::abs (at (m, fs, f)));
        check (peakAt == 100 + lat && p->getLatencySamples() == lat && worst < 0.02,
               juce::String ((int) fs) + " Hz: flach & Latenz exakt", "max. " + juce::String (worst, 4) + " dB bis " + juce::String ((int) top) + " Hz, Latenz " + juce::String (lat) + " Samples");
    }

    std::printf ("2) Kurventreue: digital gegen analoge Sollkurve (2x Oversampling)\n");
    {
        struct Case { const char* name; std::vector<std::pair<const char*, float>> v; };
        const std::vector<Case> cases {
            { "Low Boost 60 Hz / 10", { { "lowFreq", 2 }, { "lowBoost", 10 } } },
            { "Low Atten 20 Hz / 10", { { "lowFreq", 0 }, { "lowAtten", 10 } } },
            { "Trick 100 Hz 7/5", { { "lowFreq", 3 }, { "lowBoost", 7 }, { "lowAtten", 5 } } },
            { "High Boost 16k scharf", { { "highFreq", 6 }, { "highBoost", 10 }, { "bandwidth", 0 } } },
            { "High Boost 16k breit", { { "highFreq", 6 }, { "highBoost", 10 }, { "bandwidth", 10 } } },
            { "High Boost 5k / 6", { { "highFreq", 2 }, { "highBoost", 6 }, { "bandwidth", 5 } } },
            { "High Atten 5k / 10", { { "attenSel", 0 }, { "highAtten", 10 } } },
            { "High Atten 20k / 10", { { "attenSel", 2 }, { "highAtten", 10 } } },
            { "Mitten: 300 / 1k / 3k", { { "midLowFreq", 1 }, { "midLowBoost", 8 }, { "dipFreq", 4 }, { "dip", 6 }, { "midHighFreq", 2 }, { "midHighBoost", 7 } } },
            { "Alles zusammen", { { "lowBoost", 6 }, { "lowAtten", 4 }, { "highFreq", 5 }, { "highBoost", 5 }, { "attenSel", 1 }, { "highAtten", 3 }, { "dip", 4 }, { "midHighBoost", 3 } } },
        };
        for (double fs : { 44100.0, 48000.0, 96000.0 })
        {
            double worstAll = 0;
            juce::String worstName;
            for (const auto& c : cases)
            {
                auto v = c.v;
                v.push_back ({ "analog", 0 });
                auto p = configured (fs, v);
                const auto m = magnitude (*p, fs);
                const auto curve = Curve::fromSettings (p->currentSettings());
                double worst = 0;
                for (double f = 20; f <= (fs > 46000 ? 20000.0 : 19000.0); f *= 1.01)
                    worst = juce::jmax (worst, std::abs (at (m, fs, f) - analogMagnitudeDb (curve, f)));
                if (worst > worstAll) { worstAll = worst; worstName = c.name; }
            }
            check (worstAll < 0.3, juce::String ((int) fs) + " Hz: 10 Einstellungen folgen der Analogkurve",
                   "größte Abweichung " + juce::String (worstAll, 3) + " dB (" + worstName + ")");
        }
    }

    std::printf ("3) Der klassische Bass-Trick (60 Hz, Boost 10 + Atten 10)\n");
    {
        auto p = configured (48000.0, { { "analog", 0 }, { "lowFreq", 2 }, { "lowBoost", 10 }, { "lowAtten", 10 } });
        const auto m = magnitude (*p, 48000.0);
        double pk = -100, pkF = 0, dp = 100, dpF = 0;
        for (double f = 25; f <= 60; f *= 1.01) if (at (m, 48000, f) > pk) { pk = at (m, 48000, f); pkF = f; }
        for (double f = 70; f <= 400; f *= 1.01) if (at (m, 48000, f) < dp) { dp = at (m, 48000, f); dpF = f; }
        const double k1 = at (m, 48000, 1000);
        check (pk > 3.0 && dp < -3.0 && dpF > pkF * 1.8 && std::abs (k1) < 0.3, "mehr Sub, Senke darüber, Mitten unberührt",
               juce::String (pk, 1) + " dB @ " + juce::String ((int) pkF) + " Hz, " + juce::String (dp, 1) + " dB @ " + juce::String ((int) dpF) + " Hz, 1 kHz " + juce::String (k1, 2) + " dB");
        auto pb = configured (48000.0, { { "analog", 0 }, { "lowFreq", 0 }, { "lowBoost", 10 } });
        const auto mb = magnitude (*pb, 48000.0);
        auto ph = configured (48000.0, { { "analog", 0 }, { "highFreq", 4 }, { "highBoost", 10 } });
        const auto mh = magnitude (*ph, 48000.0);
        auto pa = configured (48000.0, { { "analog", 0 }, { "attenSel", 0 }, { "highAtten", 10 } });
        const auto ma = magnitude (*pa, 48000.0);
        double lbMax = -100;
        for (double f = 5; f < 60; f *= 1.01) lbMax = juce::jmax (lbMax, at (mb, 48000, f));
        check (std::abs (lbMax - 13.5) < 0.6 && std::abs (at (mh, 48000, 10000) - 18.0) < 0.2 && at (ma, 48000, 18000) < -12.0,
               "Maximalwerte: Low +13,5 / High +18 / High-Atten tief",
               "Low " + juce::String (lbMax, 1) + " dB, High " + juce::String (at (mh, 48000, 10000), 1) + " dB @ 10k, Atten " + juce::String (at (ma, 48000, 18000), 1) + " dB @ 18k");
        auto width = [] (const std::vector<double>& mm, double fc)
        {
            const double peak = at (mm, 48000, fc);
            double lo = fc, hi = fc;
            while (at (mm, 48000, lo) > peak - 3 && lo > 100) lo /= 1.005;
            while (at (mm, 48000, hi) > peak - 3 && hi < 23000) hi *= 1.005;
            return std::log2 (hi / lo);
        };
        auto ps = configured (48000.0, { { "analog", 0 }, { "highFreq", 2 }, { "highBoost", 8 }, { "bandwidth", 0 } });
        auto pw = configured (48000.0, { { "analog", 0 }, { "highFreq", 2 }, { "highBoost", 8 }, { "bandwidth", 10 } });
        const double ws = width (magnitude (*ps, 48000), 5000), ww = width (magnitude (*pw, 48000), 5000);
        check (ww > ws * 3, "Bandwidth: scharf vs. breit", juce::String (ws, 2) + " / " + juce::String (ww, 2) + " Oktaven (-3 dB)");
    }

    std::printf ("4) Keine Kurvenstauchung nahe Nyquist\n");
    {
        double g[3]; int k = 0;
        for (double fs : { 44100.0, 48000.0, 96000.0 })
        {
            auto p = configured (fs, { { "analog", 0 }, { "highFreq", 6 }, { "highBoost", 10 }, { "bandwidth", 10 } });
            const auto m = magnitude (*p, fs);
            g[k++] = at (m, fs, 16000);
        }
        check (std::abs (g[0] - g[2]) < 0.3 && std::abs (g[1] - g[2]) < 0.2, "16-kHz-Glocke bei 44,1 / 48 / 96 kHz gleich",
               juce::String (g[0], 2) + " / " + juce::String (g[1], 2) + " / " + juce::String (g[2], 2) + " dB");
    }

    std::printf ("5) Röhre & Übertrager\n");
    {
        const double fs = 48000.0;
        auto thd = [&] (double drive, double level, double& h2, double& h3)
        {
            auto p = configured (fs, { { "analog", 1 }, { "drive", (float) drive } });
            auto o = run (*p, sine (fs, 1000, 2, level));
            const float* x = o.getReadPointer (0) + (int) fs;
            const double f1 = toneLevel (x, 16384, fs, 1000);
            h2 = toneLevel (x, 16384, fs, 2000) / f1;
            h3 = toneLevel (x, 16384, fs, 3000) / f1;
            double sum = 0;
            for (int k = 2; k <= 9; ++k) sum += juce::square (toneLevel (x, 16384, fs, 1000.0 * k) / f1);
            return std::sqrt (sum) * 100.0;
        };
        double h2, h3;
        const double t1 = thd (0.3, -18, h2, h3);
        check (t1 < 0.3 && h2 > h3, "Standard (30 %) bei -18 dBFS: dezent, 2. Oberton vorne",
               "THD " + juce::String (t1, 3) + " %, H2 " + juce::String (dbOf (h2), 1) + " dB, H3 " + juce::String (dbOf (h3), 1) + " dB");
        const double t2 = thd (1.0, -6, h2, h3);
        check (t2 > 1.0 && t2 < 15.0, "voller Drive bei -6 dBFS: hörbar warm", "THD " + juce::String (t2, 2) + " %");

        auto pa = configured (fs, { { "analog", 1 }, { "drive", 0.3f } }), pd = configured (fs, { { "analog", 0 } });
        auto quiet = sine (fs, 1000, 1, -40);
        // hörbare Töne (100 Hz, 1 kHz, 5 kHz) bei -46 dBFS - der 4-Hz-Gleichspannungsfilter betrifft sie nicht
        juce::AudioBuffer<float> noise (2, (int) fs);
        for (int i = 0; i < noise.getNumSamples(); ++i)
        {
            const double t = i / fs, tp = 2 * juce::MathConstants<double>::pi * t;
            const float v = (float) (0.0017 * (std::sin (tp * 100) + std::sin (tp * 1000 + 1) + std::sin (tp * 5000 + 2)));
            noise.setSample (0, i, v); noise.setSample (1, i, v);
        }
        auto oa = run (*pa, noise), od = run (*pd, noise);
        double worst = 0;
        for (double f : { 100.0, 1000.0, 5000.0 })
            worst = juce::jmax (worst, std::abs (dbOf (toneLevel (oa.getReadPointer (0) + 8000, 32768, fs, f) / toneLevel (od.getReadPointer (0) + 8000, 32768, fs, f))));
        const double dist = dbOf (toneLevel (oa.getReadPointer (0) + 8000, 32768, fs, 2000) / toneLevel (oa.getReadPointer (0) + 8000, 32768, fs, 1000));
        check (worst < 0.02 && dist < -80, "leise Signale bleiben unverfärbt (Kleinsignal-Verstärkung 1)",
               "Pegelabweichung max. " + juce::String (worst, 3) + " dB, Verzerrung " + juce::String (dist, 1) + " dB");
        juce::ignoreUnused (quiet);
    }

    std::printf ("6) Aliasing (2x Oversampling)\n");
    {
        const double fs = 44100.0;
        auto p = configured (fs, { { "analog", 1 }, { "drive", 1.0f } });
        auto o = run (*p, sine (fs, 9000, 2, -3));
        const float* x = o.getReadPointer (0) + (int) fs;
        const double f1 = toneLevel (x, 16384, fs, 9000);
        double worst = -300;
        for (int k = 3; k <= 12; ++k)
        {
            double f = std::fmod (9000.0 * k, 2 * fs * 2);   // Spiegelung im 2x-Bereich, dann bei der Originalrate
            if (f > 2 * fs) f = 4 * fs - f;
            if (f > fs) continue;                              // vom Runtertast-Filter entfernt
            double fa = std::fmod (f, fs); if (fa > fs / 2) fa = fs - fa;
            if (std::abs (fa - 9000.0 * (k % 2 == 0 ? 2 : 1)) < 50) continue;
            worst = juce::jmax (worst, dbOf (toneLevel (x, 16384, fs, fa) / f1));
        }
        double alias27 = dbOf (toneLevel (x, 16384, fs, 44100 - 27000) / f1);
        check (juce::jmax (worst, alias27) < -60, "9 kHz, voller Drive, 44,1 kHz: Spiegelfrequenzen", "lautestes Alias " + juce::String (juce::jmax (worst, alias27), 1) + " dB");
    }

    std::printf ("7) Mid/Side\n");
    {
        const double fs = 48000.0;
        auto p = configured (fs, { { "analog", 0 }, { "mode", 1 }, { "highFreq", 4 }, { "highBoost", 8 } });
        juce::AudioBuffer<float> st (2, (int) fs);
        juce::Random r (3);
        for (int i = 0; i < st.getNumSamples(); ++i) { st.setSample (0, i, (r.nextFloat() - 0.5f) * 0.3f); st.setSample (1, i, (r.nextFloat() - 0.5f) * 0.3f); }
        auto o = run (*p, st);
        // Referenz: neutraler Durchlauf (gleiches Oversampling-Filter, das oberhalb von ~22 kHz dämpft)
        auto neutralP = configured (fs, { { "analog", 0 } });
        auto ref = run (*neutralP, st);
        double sideDiff = 0;
        for (int i = 2000; i < st.getNumSamples(); ++i)
        {
            const double sIn = 0.5 * (ref.getSample (0, i) - ref.getSample (1, i));
            const double sOut = 0.5 * (o.getSample (0, i) - o.getSample (1, i));
            sideDiff = juce::jmax (sideDiff, std::abs (sOut - sIn));
        }
        auto pm = configured (fs, { { "analog", 0 }, { "mode", 1 }, { "highFreq", 4 }, { "highBoost", 8 } });
        const auto m = magnitude (*pm, fs);   // Impuls in beiden Kanälen = reine Mitte
        check (sideDiff < 1e-4 && at (m, fs, 10000) > 13.0, "Modus \"Mid\": Seite unverändert, Mitte angehoben",
               "Seite max. Abweichung " + juce::String (sideDiff, 6) + ", Mitte @10k +" + juce::String (at (m, fs, 10000), 1) + " dB");
        auto off = configured (fs, { { "analog", 0 }, { "eqpOn", 0 }, { "lowBoost", 10 }, { "highBoost", 10 } });
        const auto mo = magnitude (*off, fs);
        double w = 0;
        for (double f = 20; f < 20000; f *= 1.02) w = juce::jmax (w, std::abs (at (mo, fs, f)));
        check (w < 0.02, "Sektion aus (Program EQ In = aus): neutral", juce::String (w, 4) + " dB");
    }

    std::printf ("8) Automation ohne Knacken\n");
    {
        const double fs = 48000.0;
        auto in = sine (fs, 80, 2, -12);
        const double base = maxCurvature (in, 2, in.getNumSamples());
        for (const char* what : { "boost", "freq" })
        {
            auto p = configured (fs, { { "analog", 0 }, { "lowFreq", 2 } });
            auto out = in;
            juce::MidiBuffer midi;
            for (int s = 0, blk = 0; s < out.getNumSamples(); s += 256, ++blk)
            {
                if (juce::String (what) == "boost") setP (*p, "lowBoost", blk > 100 && blk < 110 ? (float) (blk - 100) : (blk >= 110 ? 10.0f : 0.0f));
                else setP (*p, "lowFreq", blk >= 150 ? 0.0f : 2.0f);
                juce::AudioBuffer<float> view (out.getArrayOfWritePointers(), 2, s, juce::jmin (256, out.getNumSamples() - s));
                p->processBlock (view, midi);
            }
            const double c = maxCurvature (out, 4000, out.getNumSamples());
            check (c < base * 6.0, juce::String (juce::String (what) == "boost" ? "Boost 0 -> 10 in 50 ms" : "Frequenzschalter 60 -> 20 Hz"),
                   "max. Krümmung " + juce::String (c, 5) + " (Sinus allein " + juce::String (base, 5) + ")");
        }
    }

    std::printf ("9) Presets, Zustand, Stresstest, CPU\n");
    {
        bool ok = true;
        auto p = makeProc (48000.0);
        juce::Random r (5);
        juce::AudioBuffer<float> noise (2, 48000);
        for (int c = 0; c < 2; ++c) for (int i = 0; i < 48000; ++i) noise.setSample (c, i, (r.nextFloat() - 0.5f) * 0.5f);
        for (int i = 0; i < p->getNumPrograms(); ++i)
        {
            p->loadFactoryPreset (i);
            auto o = run (*p, noise);
            for (int c = 0; c < 2; ++c) for (int k = 0; k < o.getNumSamples(); ++k) ok &= std::isfinite (o.getSample (c, k)) && std::abs (o.getSample (c, k)) < 8.0f;
        }
        check (ok, juce::String (p->getNumPrograms()) + " Presets laufen sauber");

        p->loadFactoryPreset (3);
        setP (*p, "drive", 0.77f);
        juce::MemoryBlock mb;
        p->getStateInformation (mb);
        auto q = makeProc (48000.0);
        q->setStateInformation (mb.getData(), (int) mb.getSize());
        bool same = q->getCurrentProgram() == 3;
        for (int i = 0; i < p->getParameters().size(); ++i) same &= std::abs (p->getParameters()[i]->getValue() - q->getParameters()[i]->getValue()) < 1e-6f;
        check (same, "Zustand speichern/laden", juce::String (p->getParameters().size()) + " Parameter");

        bool finite = true;
        for (double rate : { 44100.0, 48000.0, 96000.0, 192000.0 })
        {
            auto s = makeProc (rate, 2048);
            juce::AudioBuffer<float> buf (2, 2048);
            for (int b = 0; b < 1200; ++b)
            {
                const int n = r.nextInt ({ 1, 2049 });
                buf.setSize (2, n, false, false, true);
                for (int c = 0; c < 2; ++c) for (int i = 0; i < n; ++i) buf.setSample (c, i, (r.nextFloat() * 2 - 1) * 0.9f);
                if (r.nextInt (5) == 0) for (auto* prm : s->getParameters()) prm->setValue (r.nextFloat());
                juce::MidiBuffer m;
                s->processBlock (buf, m);
                for (int c = 0; c < 2; ++c) for (int i = 0; i < n; ++i) finite &= std::isfinite (buf.getSample (c, i)) && std::abs (buf.getSample (c, i)) < 64.0f;
            }
        }
        check (finite, "4800 Zufallsblöcke, 4 Samplerates: keine NaN");

        auto cpu = configured (48000.0, { { "lowBoost", 5 }, { "lowAtten", 3 }, { "highBoost", 4 }, { "highAtten", 2 }, { "midLowBoost", 3 }, { "dip", 3 }, { "midHighBoost", 3 }, { "drive", 0.5f } });
        juce::AudioBuffer<float> big (2, 48000 * 20);
        for (int c = 0; c < 2; ++c) for (int i = 0; i < big.getNumSamples(); ++i) big.setSample (c, i, (r.nextFloat() - 0.5f) * 0.5f);
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        run (*cpu, big);
        const double load = (juce::Time::getMillisecondCounterHiRes() - t0) / 20000.0 * 100.0;
        check (load < 20.0, "CPU-Last (alles an, Röhre, 2x Oversampling)", juce::String (load, 2) + " % eines Kerns");
    }

    std::printf ("10) Hörbeispiel & Oberfläche\n");
    {
        const double fs = 48000.0;
        // Kick + Bass + Hats (140 BPM)
        juce::AudioBuffer<float> loop (2, (int) (fs * 8));
        juce::Random r (9);
        const double beat = 60.0 / 140.0;
        for (int i = 0; i < loop.getNumSamples(); ++i)
        {
            const double t = i / fs, bt = std::fmod (t, beat), ht = std::fmod (t + beat / 2, beat);
            const double kick = std::sin (2 * juce::MathConstants<double>::pi * (48 + 130 * std::exp (-bt * 30)) * bt) * std::exp (-bt * 6) * 0.7;
            const double bass = (bt > beat * 0.5 ? std::exp (-(bt - beat * 0.5) * 5) : 0) * std::tanh (2.5 * std::sin (2 * juce::MathConstants<double>::pi * 55 * t)) * 0.25;
            const double hat = (r.nextDouble() * 2 - 1) * std::exp (-ht * 70) * 0.12;
            const double mud = 0.06 * std::sin (2 * juce::MathConstants<double>::pi * 220 * t) * std::exp (-bt * 3);
            loop.setSample (0, i, (float) (kick + bass + hat * 0.9 + mud));
            loop.setSample (1, i, (float) (kick + bass + hat * 1.1 + mud));
        }
        auto p = makeProc (fs);
        p->loadFactoryPreset (2);   // Bounce Kick Punch
        setP (*p, "highFreq", 5); setP (*p, "highBoost", 4); setP (*p, "bandwidth", 8);
        auto o = run (*p, loop);
        juce::AudioBuffer<float> ab (2, (int) (fs * 8));
        for (int c = 0; c < 2; ++c)
        {
            ab.copyFrom (c, 0, loop, c, 0, (int) (fs * 4));
            ab.copyFrom (c, (int) (fs * 4), o, c, (int) (fs * 4) + lat, (int) (fs * 4) - lat);
        }
        writeWav (dir.getChildFile ("PassiveFX_Demo_Before_After.wav"), ab, fs);

        std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditor());
        auto* e = dynamic_cast<PassiveFXAudioProcessorEditor*> (ed.get());
        ed->setSize (PassiveFXAudioProcessorEditor::baseWidth, PassiveFXAudioProcessorEditor::baseHeight);
        for (int k = 0; k < 20; ++k) { run (*p, juce::AudioBuffer<float> (loop.getArrayOfWritePointers(), 2, k * 4096, 4096), 2048); e->refreshUi(); }
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.5f);
        auto file = dir.getChildFile ("gui.png");
        file.deleteFile();
        juce::FileOutputStream os (file);
        juce::PNGImageFormat().writeImageToStream (img, os);
        auto snap = [&] (const char* name)
        {
            e->refreshUi();
            auto im = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
            auto f = dir.getChildFile (name);
            f.deleteFile();
            juce::FileOutputStream st (f);
            juce::PNGImageFormat().writeImageToStream (im, st);
        };
        p->setFreeFrequencies (true);
        setP (*p, "hpf", 35); setP (*p, "lpf", 16000); setP (*p, "mode", 1); setP (*p, "autoGain", 1);
        for (int k = 0; k < 5; ++k) { run (*p, juce::AudioBuffer<float> (loop.getArrayOfWritePointers(), 2, k * 4096, 4096), 2048); e->refreshUi(); }
        snap ("gui_free.png");
        std::function<juce::Component* (juce::Component&)> findHelp = [&] (juce::Component& c) -> juce::Component*
        {
            if (c.getComponentID() == "helpButton") return &c;
            for (auto* ch : c.getChildren()) if (auto* r = findHelp (*ch)) return r;
            return nullptr;
        };
        if (auto* hb = dynamic_cast<juce::Button*> (findHelp (*ed))) hb->onClick();
        snap ("gui_help.png");
        ed->setSize (PassiveFXAudioProcessorEditor::baseWidth * 3 / 4, PassiveFXAudioProcessorEditor::baseHeight * 3 / 4);
        check (ed->getWidth() > 0, "Editor öffnet, skaliert und schließt; Demo gerendert");
    }

    std::printf ("11) Neu in 1.1: stufenlose Frequenzen, Filter, Auto-Gain, Mix/Delta, Bedienung\n");
    {
        // a) FREE-Frequenzen klingen exakt wie die Rasterstufen
        {
            auto ps = configured (48000.0, { { "analog", 0 }, { "lowFreq", 2 }, { "lowBoost", 6 }, { "lowAtten", 4 }, { "highFreq", 5 }, { "highBoost", 5 },
                                             { "attenSel", 0 }, { "highAtten", 3 }, { "midLowFreq", 2 }, { "midLowBoost", 4 }, { "dipFreq", 6 }, { "dip", 5 }, { "midHighFreq", 3 }, { "midHighBoost", 4 } });
            auto pf = configured (48000.0, { { "analog", 0 }, { "freeFreq", 1 }, { "lowHz", 60 }, { "lowBoost", 6 }, { "lowAtten", 4 }, { "highHz", 12000 }, { "highBoost", 5 },
                                             { "attenHz", 5000 }, { "highAtten", 3 }, { "midLowHz", 500 }, { "midLowBoost", 4 }, { "dipHz", 2000 }, { "dip", 5 }, { "midHighHz", 4000 }, { "midHighBoost", 4 } });
            const auto ms = magnitude (*ps, 48000), mf = magnitude (*pf, 48000);
            double w = 0;
            for (double f = 20; f < 20000; f *= 1.01) w = juce::jmax (w, std::abs (at (ms, 48000, f) - at (mf, 48000, f)));
            check (w < 0.001, "FREE FREQ = Rasterstufe bei gleicher Frequenz", juce::String (w, 5) + " dB");

            auto pp = configured (48000.0, { { "highFreq", 5 }, { "dipFreq", 7 }, { "lowFreq", 1 } });
            const auto before = Curve::fromSettings (pp->currentSettings());
            pp->setFreeFrequencies (true);
            const auto afterOn = Curve::fromSettings (pp->currentSettings());
            setP (*pp, "highHz", 11500);
            pp->setFreeFrequencies (false);
            const auto afterOff = Curve::fromSettings (pp->currentSettings());
            check (std::abs (afterOn.hbF - before.hbF) < 1 && std::abs (afterOn.dpF - before.dpF) < 1 && std::abs (afterOn.lbF - before.lbF) < 0.1
                   && afterOff.hbF == 12000 && pp->apvts.getRawParameterValue ("freeFreq")->load() < 0.5f,
                   "FREE an/aus übernimmt die Frequenzen (kein Klangsprung)",
                   juce::String (before.hbF) + " -> " + juce::String (afterOn.hbF) + " Hz, 11,5k -> Raster " + juce::String (afterOff.hbF));
        }
        // b) Hoch-/Tiefpass folgen der analogen Butterworth-Kurve
        for (double fs : { 44100.0, 48000.0, 96000.0 })
        {
            double worst = 0, worstDeep = 0;
            for (auto [hp, lp] : { std::pair<float, float> { 30.0f, 22000.0f }, { 120.0f, 8000.0f }, { 600.0f, 2000.0f }, { 10.0f, 3500.0f }, { 15.0f, 17000.0f } })
            {
                auto p = configured (fs, { { "analog", 0 }, { "hpf", hp }, { "lpf", lp } });
                const auto m = magnitude (*p, fs);
                const auto c = Curve::fromSettings (p->currentSettings());
                for (double f = 20; f <= (fs > 46000 ? 20000.0 : 19000.0); f *= 1.01)
                {
                    const double a = analogMagnitudeDb (c, f), d = std::abs (at (m, fs, f) - a);
                    if (a > -20) worst = juce::jmax (worst, d);
                    else if (a > -40) worstDeep = juce::jmax (worstDeep, d);
                }
            }
            check (worst < 0.15 && worstDeep < 0.5, juce::String ((int) fs) + " Hz: High-/Low-Pass = Analogkurve (12 dB/Okt.)",
                   "größte Abweichung " + juce::String (worst, 3) + " dB (bis -20 dB), " + juce::String (worstDeep, 3) + " dB (-20...-40 dB)");
        }
        {
            auto p = configured (48000.0, { { "analog", 0 }, { "hpf", 100 } });
            const auto m = magnitude (*p, 48000);
            check (std::abs (at (m, 48000, 100) + 3.01) < 0.05 && std::abs (at (m, 48000, 50) + 12.3) < 0.3, "High-Pass 100 Hz: -3 dB bei 100 Hz, Steilheit",
                   juce::String (at (m, 48000, 100), 2) + " dB @100, " + juce::String (at (m, 48000, 50), 1) + " dB @50");
        }
        // c) Auto Gain: Lautheit mit rosa Rauschen gleich wie unbearbeitet
        {
            const double fs = 48000.0;
            juce::AudioBuffer<float> pink (2, (int) fs * 6);
            juce::Random r (11);
            double b0 = 0, b1 = 0, b2 = 0, b3 = 0, b4 = 0, b5 = 0, b6 = 0;
            for (int i = 0; i < pink.getNumSamples(); ++i)
            {
                const double w = r.nextDouble() * 2 - 1;
                b0 = 0.99886 * b0 + w * 0.0555179; b1 = 0.99332 * b1 + w * 0.0750759; b2 = 0.96900 * b2 + w * 0.1538520;
                b3 = 0.86650 * b3 + w * 0.3104856; b4 = 0.55000 * b4 + w * 0.5329522; b5 = -0.7616 * b5 - w * 0.0168980;
                const double v = (b0 + b1 + b2 + b3 + b4 + b5 + b6 + w * 0.5362) * 0.02;
                b6 = w * 0.115926;
                pink.setSample (0, i, (float) v); pink.setSample (1, i, (float) v);
            }
            // Lautheit wie LUFS: K-Filter nach ITU-R BS.1770 (48 kHz), dann Effektivwert
            auto rms = [&] (const juce::AudioBuffer<float>& b)
            {
                double x1 = 0, x2 = 0, y1 = 0, y2 = 0, u1 = 0, u2 = 0, v1 = 0, v2 = 0, sum = 0;
                int n = 0;
                for (int i = 0; i < b.getNumSamples(); ++i)
                {
                    const double x = b.getSample (0, i);
                    const double y = 1.53512485958697 * x - 2.69169618940638 * x1 + 1.19839281085285 * x2 + 1.69065929318241 * y1 - 0.73248077421585 * y2;
                    x2 = x1; x1 = x; y2 = y1; y1 = y;
                    const double v = y - 2.0 * u1 + u2 + 1.99004745483398 * v1 - 0.99007225036621 * v2;
                    u2 = u1; u1 = y; v2 = v1; v1 = v;
                    if (i >= (int) fs) { sum += v * v; ++n; }
                }
                return 10.0 * std::log10 (sum / n);
            };
            auto flat = configured (fs, { { "analog", 0 } });
            const double ref = rms (run (*flat, pink));
            double worst = 0, worstRaw = 0;
            for (int preset : { 6, 20, 21, 12, 18 })
            {
                auto on = makeProc (fs); on->loadFactoryPreset (preset); setP (*on, "analog", 0); setP (*on, "autoGain", 1); on->prepareToPlay (fs, 512);
                auto off = makeProc (fs); off->loadFactoryPreset (preset); setP (*off, "analog", 0); off->prepareToPlay (fs, 512);
                worst = juce::jmax (worst, std::abs (rms (run (*on, pink)) - ref));
                worstRaw = juce::jmax (worstRaw, std::abs (rms (run (*off, pink)) - ref));
            }
            check (worst < 0.5 && worst < worstRaw, "Auto Gain hält die Lautheit (rosa Rauschen, K-gewichtet wie LUFS, 5 Presets)",
                   "Abweichung " + juce::String (worst, 2) + " dB (ohne Auto Gain " + juce::String (worstRaw, 2) + " dB)");
        }
        // d) Mix 0 = trocken (laufzeitgleich), Delta = bearbeitet minus trocken
        {
            const double fs = 48000.0;
            juce::AudioBuffer<float> st (2, (int) fs);
            juce::Random r (4);
            for (int i = 0; i < st.getNumSamples(); ++i) { st.setSample (0, i, (r.nextFloat() - 0.5f) * 0.6f); st.setSample (1, i, (r.nextFloat() - 0.5f) * 0.6f); }
            const std::vector<std::pair<const char*, float>> base { { "drive", 0.8f }, { "lowBoost", 7 }, { "highBoost", 5 }, { "dip", 4 }, { "hpf", 40 } };
            auto v0 = base; v0.push_back ({ "mix", 0.0f });
            auto o0 = run (*configured (fs, v0), st);
            double dryErr = 0;
            for (int c = 0; c < 2; ++c) for (int i = lat; i < st.getNumSamples(); ++i) dryErr = juce::jmax (dryErr, (double) std::abs (o0.getSample (c, i) - st.getSample (c, i - lat)));
            check (dryErr < 1e-6, "Mix 0 % = Originalsignal, laufzeitgleich", "max. Abweichung " + juce::String (dryErr, 8));

            auto vw = base;
            auto vd = base; vd.push_back ({ "delta", 1 });
            auto vh = base; vh.push_back ({ "mix", 0.5f });
            auto ow = run (*configured (fs, vw), st), od = run (*configured (fs, vd), st), oh = run (*configured (fs, vh), st);
            double deltaErr = 0, mixErr = 0;
            for (int c = 0; c < 2; ++c)
                for (int i = lat; i < st.getNumSamples(); ++i)
                {
                    const double dry = st.getSample (c, i - lat);
                    deltaErr = juce::jmax (deltaErr, std::abs (od.getSample (c, i) - (ow.getSample (c, i) - dry)));
                    mixErr = juce::jmax (mixErr, std::abs (oh.getSample (c, i) - 0.5 * (ow.getSample (c, i) + dry)));
                }
            check (deltaErr < 1e-5 && mixErr < 1e-5, "Delta = bearbeitet - trocken, Mix 50 % = exakte Mischung (keine Kammfilter)",
                   juce::String (deltaErr, 8) + " / " + juce::String (mixErr, 8));

            auto pi = configured (fs, { { "analog", 0 }, { "input", 6 } });
            auto oi = run (*pi, sine (fs, 1000, 1, -20));
            const double gi = dbOf (toneLevel (oi.getReadPointer (0) + 8000, 16384, fs, 1000)) + 20;
            check (std::abs (gi - 6.0) < 0.05, "Input +6 dB", juce::String (gi, 3) + " dB");
        }
        // e) Klickfrei: Moduswechsel und Frequenz-Sweeps (Automation)
        {
            const double fs = 48000.0;
            auto stereo = [&]
            {
                juce::AudioBuffer<float> b (2, (int) fs * 2);
                for (int i = 0; i < b.getNumSamples(); ++i)
                {
                    const double t = i / fs;
                    b.setSample (0, i, (float) (0.25 * std::sin (2 * juce::MathConstants<double>::pi * 70 * t)));
                    b.setSample (1, i, (float) (0.25 * std::sin (2 * juce::MathConstants<double>::pi * 90 * t + 1)));
                }
                return b;
            }();
            const std::vector<std::pair<const char*, float>> eq { { "analog", 0 }, { "lowFreq", 3 }, { "lowBoost", 10 } };
            double base = 0;
            for (float mode : { 0.0f, 1.0f, 2.0f })
            {
                auto v = eq; v.push_back ({ "mode", mode });
                base = juce::jmax (base, maxCurvature (run (*configured (fs, v), stereo), 4000, stereo.getNumSamples()));
            }
            auto p = configured (fs, eq);
            auto out = stereo;
            juce::MidiBuffer midi;
            for (int s = 0, blk = 0; s < out.getNumSamples(); s += 256, ++blk)
            {
                setP (*p, "mode", (float) ((blk / 60) % 3));
                juce::AudioBuffer<float> view (out.getArrayOfWritePointers(), 2, s, juce::jmin (256, out.getNumSamples() - s));
                p->processBlock (view, midi);
            }
            const double c = maxCurvature (out, 4000, out.getNumSamples());
            check (c < base * 1.5, "Moduswechsel Stereo/Mid/Side während der Wiedergabe", "max. Krümmung " + juce::String (c, 6) + " (statisch " + juce::String (base, 6) + ")");

            auto in = sine (fs, 80, 2, -12);
            for (const char* what : { "lowHz", "hpf", "highHz" })
            {
                const juce::String w (what);
                const float lo = w == "lowHz" ? 20.0f : (w == "hpf" ? 10.0f : 2000.0f);
                const float hi = w == "lowHz" ? 200.0f : (w == "hpf" ? 600.0f : 16000.0f);
                auto src = w == "highHz" ? sine (fs, 3000, 2, -12) : in;
                std::vector<std::pair<const char*, float>> v { { "analog", 0 }, { "freeFreq", 1 }, { "lowBoost", 10 }, { "highBoost", 10 }, { "bandwidth", 2 } };
                double stat = 0;   // statische Referenz an 16 Punkten entlang des Sweeps
                for (int k = 0; k < 16; ++k)
                {
                    auto vs = v; vs.push_back ({ what, lo * std::pow (hi / lo, (float) k / 15.0f) });
                    stat = juce::jmax (stat, maxCurvature (run (*configured (fs, vs), src), 4000, src.getNumSamples()));
                }
                auto vs = v; vs.push_back ({ what, lo });
                auto ps = configured (fs, vs);
                auto o = src;
                const int blocks = o.getNumSamples() / 256;
                for (int s = 0, blk = 0; s < o.getNumSamples(); s += 256, ++blk)
                {
                    const float t = juce::jlimit (0.0f, 1.0f, (float) (blk - 20) / (float) (blocks - 60));   // ~1,7 s Sweep
                    setP (*ps, what, lo * std::pow (hi / lo, t));
                    juce::AudioBuffer<float> view (o.getArrayOfWritePointers(), 2, s, juce::jmin (256, o.getNumSamples() - s));
                    ps->processBlock (view, midi);
                }
                const double cs = maxCurvature (o, 4000, o.getNumSamples());
                check (cs < stat * 1.5, "Automation-Sweep " + w + " " + juce::String (lo) + " -> " + juce::String (hi) + " Hz",
                       "max. Krümmung " + juce::String (cs, 6) + " (statisch " + juce::String (stat, 6) + ")");
            }
        }
        // f) Bedienung: Undo/Redo, A/B, eigene Presets, Kopieren/Einfügen, "verändert"-Anzeige
        {
            auto p = makeProc (48000.0);
            auto lb = [&] { return p->apvts.getRawParameterValue ("lowBoost")->load(); };
            p->apvts.copyState(); p->undoManager.beginNewTransaction();
            setP (*p, "lowBoost", 5);
            p->apvts.copyState(); p->undoManager.beginNewTransaction();
            setP (*p, "lowBoost", 8);
            p->apvts.copyState(); p->undoManager.beginNewTransaction();
            p->undoManager.undo(); const float u1 = lb();
            p->undoManager.undo(); const float u2 = lb();
            p->undoManager.redo(); const float r1 = lb();
            check (u1 == 5.0f && u2 == 0.0f && r1 == 5.0f, "Undo/Redo", juce::String (u1) + " / " + juce::String (u2) + " / " + juce::String (r1));

            setP (*p, "lowBoost", 3);
            p->switchAB();                       // B startet als Kopie von A
            const float bStart = lb();
            setP (*p, "lowBoost", 7); setP (*p, "mode", 2);
            p->switchAB(); const float a = lb();
            p->switchAB(); const float b = lb();
            juce::MemoryBlock mb; p->getStateInformation (mb);
            auto q = makeProc (48000.0); q->setStateInformation (mb.getData(), (int) mb.getSize());
            q->switchAB();
            const float qa = q->apvts.getRawParameterValue ("lowBoost")->load();
            check (bStart == 3.0f && a == 3.0f && b == 7.0f && q->abSlot() == 0 && qa == 3.0f, "A/B-Vergleich (auch nach Projekt-Neuladen)",
                   "A " + juce::String (a) + ", B " + juce::String (b) + ", geladen A " + juce::String (qa));

            p->loadFactoryPreset (1);
            const bool clean = ! p->isPresetModified();
            setP (*p, "highBoost", 2.5f);
            const bool dirty = p->isPresetModified();
            const juce::String name ("PassiveFX Test 1.1");
            const bool saved = p->saveUserPreset (name);
            setP (*p, "highBoost", 9); setP (*p, "lowFreq", 0);
            auto file = PassiveFXAudioProcessor::userPresetFolder().getChildFile (name + ".pfxpreset");
            const bool loaded = p->loadUserPreset (file);
            const bool restored = p->apvts.getRawParameterValue ("highBoost")->load() == 2.5f && p->apvts.getRawParameterValue ("lowFreq")->load() == 2.0f
                                  && p->currentPresetName == name && p->isUserPresetActive() && ! p->isPresetModified() && p->userPresets().contains (file);
            file.deleteFile();
            check (clean && dirty && saved && loaded && restored, "Eigene Presets speichern/laden, *-Anzeige", file.getFullPathName());

            auto r2 = makeProc (48000.0);
            const bool pasted = r2->applySettingsText (p->settingsAsText());
            bool same = pasted;
            for (int i = 0; i < p->getParameters().size(); ++i) same &= std::abs (p->getParameters()[i]->getValue() - r2->getParameters()[i]->getValue()) < 1e-6f;
            check (same && ! r2->applySettingsText ("<foo/>"), "Einstellungen kopieren/einfügen zwischen Instanzen");

            const auto& fp = PassiveFXAudioProcessor::factoryPresets();
            int bad = 0;
            juce::StringArray cats;
            for (auto& pr : fp)
            {
                cats.addIfNotAlreadyThere (pr.category);
                for (auto& [id, v] : pr.values) if (p->apvts.getParameter (id) == nullptr) ++bad;
            }
            check (bad == 0 && fp.size() >= 25, juce::String ((int) fp.size()) + " Presets in " + juce::String (cats.size()) + " Kategorien, alle Parameter gültig");
        }
    }

    std::printf (failures == 0 ? "\nALLE TESTS BESTANDEN\n" : "\n%d TEST(S) FEHLGESCHLAGEN\n", failures);
    return failures == 0 ? 0 : 1;
}
