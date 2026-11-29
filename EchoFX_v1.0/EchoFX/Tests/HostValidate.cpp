// Lädt die gebaute EchoFX.vst3 wie eine DAW (VST3-Hosting) und prüft sie.
#include <juce_audio_processors/juce_audio_processors.h>

namespace
{
int failures = 0;
void check (bool ok, const juce::String& name, const juce::String& detail = {})
{
    std::printf ("  [%s] %s %s\n", ok ? "OK  " : "FAIL", name.toRawUTF8(), detail.toRawUTF8());
    if (! ok) ++failures;
}

struct HostPlayHead : juce::AudioPlayHead
{
    double bpm = 120.0, ppq = 0.0;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo info;
        info.setBpm (bpm);
        info.setPpqPosition (ppq);
        info.setIsPlaying (true);
        info.setTimeSignature (juce::AudioPlayHead::TimeSignature { 4, 4 });
        return info;
    }
};

juce::AudioProcessorParameter* findParam (juce::AudioPluginInstance& p, const juce::String& name)
{
    for (auto* param : p.getParameters())
        if (param->getName (64) == name) return param;
    return nullptr;
}

void setPlain (juce::AudioProcessorParameter* p, const juce::String& text)
{
    if (p != nullptr) p->setValue (p->getValueForText (text));
}
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    if (argc < 2) { std::printf ("usage: EchoValidate <path/to/EchoFX.vst3>\n"); return 2; }

    juce::AudioPluginFormatManager fm;
    fm.addFormat (new juce::VST3PluginFormat());
    auto* vst3 = fm.getFormat (0);

    juce::OwnedArray<juce::PluginDescription> types;
    vst3->findAllTypesForFile (types, juce::File (juce::String (argv[1])).getFullPathName());
    check (types.size() == 1, "VST3-Datei wird erkannt");
    if (types.isEmpty()) return 1;
    const auto& desc = *types[0];
    std::printf ("  Plugin: %s von %s, Kategorie %s\n", desc.name.toRawUTF8(), desc.manufacturerName.toRawUTF8(), desc.category.toRawUTF8());

    juce::String error;
    HostPlayHead ph;

    // ---- Stresstest ----
    for (double sr : { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 })
    {
        for (int block : { 1, 64, 441, 1024, 4096 })
        {
            auto inst = fm.createPluginInstance (desc, sr, block, error);
            if (inst == nullptr) { check (false, "Instanz erzeugen", error); return 1; }
            inst->setPlayHead (&ph);
            inst->prepareToPlay (sr, block);
            auto* freeze = findParam (*inst, "Freeze");
            juce::Random r ((juce::int64) (sr + block));
            const double tempos[] { 10.0, 60.0, 87.3, 128.0, 174.0, 300.0, 522.0, 999.0 };
            ph.bpm = tempos[r.nextInt ((int) std::size (tempos))];
            juce::AudioBuffer<float> buf (2, block);
            bool finite = true;
            const int totalBlocks = juce::jmax (40, (int) (sr * 3.0) / block);
            for (int b = 0; b < totalBlocks; ++b)
            {
                for (int ch = 0; ch < 2; ++ch)
                    for (int i = 0; i < block; ++i)
                        buf.setSample (ch, i, 0.5f * std::sin (0.05f * (float) (b * block + i)) + 0.2f * (r.nextFloat() - 0.5f));
                if (b % 53 == 0 && freeze != nullptr) freeze->setValue (r.nextInt (4) == 0 ? 1.0f : 0.0f);
                if (b % 97 == 0)
                    for (auto* param : inst->getParameters())
                        if (param != freeze && param->getName (32) != "Bypass") param->setValue (r.nextFloat());
                juce::MidiBuffer midi;
                inst->processBlock (buf, midi);
                ph.ppq += block / sr * ph.bpm / 60.0;
                for (int ch = 0; ch < 2; ++ch)
                    for (int i = 0; i < block; ++i)
                        finite &= std::isfinite (buf.getSample (ch, i)) && std::abs (buf.getSample (ch, i)) < 6.0f;
            }
            inst->releaseResources();
            if (! finite) check (false, "Audio sauber @ " + juce::String (sr) + " Hz / Block " + juce::String (block));
        }
    }
    check (failures == 0, "5 Samplerates x 5 Blockgrößen x Tempi 10-999 BPM mit Zufalls-Automation: sauber");

    // ---- Echo-Timing über den Host ----
    {
        int combos = 0, ok = 0;
        double worst = 0.0;
        juce::String bad;
        for (double sr : { 44100.0, 48000.0, 96000.0 })
        {
            for (double bpm : { 10.0, 33.3, 87.3, 120.0, 128.0, 174.0, 522.0, 999.0 })
            {
                const int block = 480;
                auto inst = fm.createPluginInstance (desc, sr, block, error);
                setPlain (findParam (*inst, "Mix"), "100");
                setPlain (findParam (*inst, "Feedback"), "50");
                if (auto* t = findParam (*inst, "Time")) t->setValue (t->getValueForText ("1/8D"));
                inst->setPlayHead (&ph);
                inst->prepareToPlay (sr, block);
                ph.bpm = bpm;
                ph.ppq = 0.0;
                const double d = 0.75 * 60.0 / bpm * sr;
                const int n0 = 300;
                const int len = (int) (n0 + d * 2.6) + block;
                juce::AudioBuffer<float> all (2, len), buf (2, block);
                all.clear();
                for (int start = 0; start < len; start += block)
                {
                    const int n = juce::jmin (block, len - start);
                    buf.setSize (2, n, false, false, true);
                    for (int ch = 0; ch < 2; ++ch)
                        for (int i = 0; i < n; ++i)
                            buf.setSample (ch, i, 0.8f * std::exp (-0.5f * juce::square ((start + i - n0) / 12.0f)));
                    juce::MidiBuffer midi;
                    inst->processBlock (buf, midi);
                    ph.ppq += n / sr * bpm / 60.0;
                    for (int ch = 0; ch < 2; ++ch) all.copyFrom (ch, start, buf, ch, 0, n);
                }
                bool good = true;
                for (int k = 1; k <= 2; ++k)
                {
                    const double expected = n0 + k * d;
                    const int hw = juce::jlimit (8, 150, (int) (d * 0.45));
                    double sum = 0, wsum = 0;
                    for (int i = (int) expected - hw; i <= (int) expected + hw; ++i)
                    {
                        const double e = juce::square ((double) all.getSample (0, i));
                        sum += e;
                        wsum += e * i;
                    }
                    const double pos = sum > 0 ? wsum / sum : -1.0;
                    worst = juce::jmax (worst, std::abs (pos - expected));
                    if (std::abs (pos - expected) > 0.25) good = false;
                }
                ++combos;
                if (good) ++ok;
                else bad << juce::String (bpm) << "BPM@" << juce::String (sr) << " ";
            }
        }
        check (ok == combos, "Echo-Timing über VST3: " + juce::String (ok) + "/" + juce::String (combos) + " (3 Samplerates x 8 Tempi, 1/8D)",
               "max. Abweichung " + juce::String (worst, 3) + " Samples " + bad);
    }

    // ---- Zustand ----
    {
        auto a = fm.createPluginInstance (desc, 48000.0, 512, error);
        juce::Random r (7);
        for (auto* p : a->getParameters()) p->setValue (r.nextFloat());
        juce::MemoryBlock state;
        a->getStateInformation (state);
        auto b = fm.createPluginInstance (desc, 48000.0, 512, error);
        b->setStateInformation (state.getData(), (int) state.getSize());
        bool same = a->getParameters().size() == b->getParameters().size();
        for (int i = 0; i < a->getParameters().size() && i < b->getParameters().size(); ++i)
        {
            auto* pa = a->getParameters()[i];
            auto* pb = b->getParameters()[i];
            if (pa->getName (32) == "Bypass") continue;
            const auto ta = pa->getText (pa->getValue(), 32), tb = pb->getText (pb->getValue(), 32);
            if (ta != tb)
            {
                same = false;
                std::printf ("    Abweichung: %s  %s -> %s\n", pa->getName (32).toRawUTF8(), ta.toRawUTF8(), tb.toRawUTF8());
            }
        }
        check (same, "Zustand speichern/laden über VST3", juce::String (a->getParameters().size()) + " Parameter");
    }

    // ---- Host-Infos ----
    {
        auto inst = fm.createPluginInstance (desc, 44100.0, 512, error);
        juce::StringArray names;
        for (int i = 0; i < inst->getNumPrograms(); ++i) names.add (inst->getProgramName (i));
        check (inst->getNumPrograms() >= 10, "Factory-Presets im Host sichtbar", names.joinIntoString (", ").substring (0, 80) + " ...");
        check (inst->getLatencySamples() == 0, "Keine Latenz");
        check (inst->getTailLengthSeconds() > 0.5, "Ausklingzeit wird gemeldet", juce::String (inst->getTailLengthSeconds(), 2) + " s");
        check (inst->getParameters().size() < 30, "Übersichtliche Parameterliste für die Automation",
               juce::String (inst->getParameters().size()) + " Parameter");
    }

    std::printf (failures == 0 ? "\nVST3-VALIDIERUNG BESTANDEN\n" : "\n%d PRÜFUNG(EN) FEHLGESCHLAGEN\n", failures);
    return failures == 0 ? 0 : 1;
}
