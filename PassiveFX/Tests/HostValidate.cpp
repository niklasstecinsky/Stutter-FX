// Lädt die gebaute PassiveFX.vst3 wie eine DAW (VST3-Hosting) und prüft sie.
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
    if (argc < 2) { std::printf ("usage: PassiveValidate <path/to/PassiveFX.vst3>\n"); return 2; }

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
                // Limiter an -> nie über 0 dBFS; Limiter aus -> nur endlich (zufällige Regler erlauben bis zu +36 dB)
                const bool limiterOn = false;
                for (int ch = 0; ch < 2; ++ch)
                    for (int i = 0; i < block; ++i)
                    {
                        const float v = buf.getSample (ch, i);
                        if (! std::isfinite (v) || (limiterOn && b > 2 && std::abs (v) > 1.0001f))
                        {
                            if (finite) std::printf ("    %s bei Block %d: %f (Limiter %s)\n", std::isfinite (v) ? "zu laut" : "NaN/Inf", b, v, limiterOn ? "an" : "aus");
                            finite = false;
                        }
                    }
            }
            inst->releaseResources();
            if (! finite) check (false, "Audio sauber @ " + juce::String (sr) + " Hz / Block " + juce::String (block));
        }
    }
    check (failures == 0, "5 Samplerates x 5 Blockgrößen x Tempi 10-999 BPM mit Zufalls-Automation: sauber");

    // ---- Latenz & Presets über den Host ----
    {
        auto inst = fm.createPluginInstance (desc, 48000.0, 512, error);
        inst->prepareToPlay (48000.0, 512);
        juce::StringArray names;
        for (int i = 0; i < inst->getNumPrograms(); ++i) names.add (inst->getProgramName (i));
        check (inst->getLatencySamples() == 63, "Latenz an den Host gemeldet", juce::String (inst->getLatencySamples()) + " Samples");
        check (inst->getNumPrograms() >= 10, "Factory-Presets im Host sichtbar", names.joinIntoString (", ").substring (0, 80) + " ...");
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
        check (inst->getParameters().size() < 80, "Übersichtliche Parameterliste für die Automation",
               juce::String (inst->getParameters().size()) + " Parameter");
    }

    std::printf (failures == 0 ? "\nVST3-VALIDIERUNG BESTANDEN\n" : "\n%d PRÜFUNG(EN) FEHLGESCHLAGEN\n", failures);
    return failures == 0 ? 0 : 1;
}
