// Lädt die gebaute StutterFX.vst3 wie eine DAW (VST3-Hosting) und prüft sie.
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
    double bpm = 140.0, ppq = 0.0;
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
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    if (argc < 2) { std::printf ("usage: StutterValidate <path/to/StutterFX.vst3>\n"); return 2; }

    juce::AudioPluginFormatManager fm;
    fm.addFormat (new juce::VST3PluginFormat());
    auto* vst3 = fm.getFormat (0);

    juce::OwnedArray<juce::PluginDescription> types;
    vst3->findAllTypesForFile (types, juce::File (juce::String (argv[1])).getFullPathName());
    check (types.size() == 1, "VST3-Datei wird erkannt");
    if (types.isEmpty()) return 1;
    const auto& desc = *types[0];
    std::printf ("  Plugin: %s von %s, Kategorie %s, Instrument: %s\n", desc.name.toRawUTF8(),
                 desc.manufacturerName.toRawUTF8(), desc.category.toRawUTF8(), desc.isInstrument ? "ja" : "nein");

    juce::String error;
    HostPlayHead ph;

    for (double sr : { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 })
    {
        for (int block : { 1, 64, 441, 1024, 4096 })
        {
            auto inst = fm.createPluginInstance (desc, sr, block, error);
            if (inst == nullptr) { check (false, "Instanz erzeugen", error); return 1; }
            inst->setPlayHead (&ph);
            inst->prepareToPlay (sr, block);

            auto* stutter = findParam (*inst, "Stutter");
            auto* tape = findParam (*inst, "Tape Stop");
            juce::Random r ((juce::int64) (sr + block));
            juce::AudioBuffer<float> buf (2, block);
            bool finite = true;
            const int totalBlocks = juce::jmax (40, (int) (sr * 4.0) / block);
            ph.ppq = 0.0;
            const double stressTempos[] { 10.0, 60.0, 87.3, 128.0, 174.0, 300.0, 522.0, 999.0 };
            ph.bpm = stressTempos[r.nextInt ((int) std::size (stressTempos))];
            for (int b = 0; b < totalBlocks; ++b)
            {
                for (int ch = 0; ch < 2; ++ch)
                    for (int i = 0; i < block; ++i)
                        buf.setSample (ch, i, 0.5f * std::sin (0.05f * (float) (b * block + i)) + 0.1f * (r.nextFloat() - 0.5f));
                if (b % 37 == 0 && stutter != nullptr) stutter->setValue (r.nextBool() ? 1.0f : 0.0f);
                if (b % 53 == 0 && tape != nullptr)    tape->setValue (r.nextInt (4) == 0 ? 1.0f : 0.0f);
                if (b % 97 == 0)
                    for (auto* param : inst->getParameters())
                        if (param != stutter && param != tape) param->setValue (r.nextFloat());
                juce::MidiBuffer midi;
                if (b % 29 == 0) midi.addEvent (juce::MidiMessage::noteOn (1, 60 + r.nextInt (12), (juce::uint8) 90), 0);
                if (b % 29 == 14) midi.addEvent (juce::MidiMessage::allNotesOff (1), 0);
                inst->processBlock (buf, midi);
                ph.ppq += block / sr * ph.bpm / 60.0;
                for (int ch = 0; ch < 2; ++ch)
                    for (int i = 0; i < block; ++i)
                        finite &= std::isfinite (buf.getSample (ch, i)) && std::abs (buf.getSample (ch, i)) < 4.0f;
            }
            inst->releaseResources();
            if (! finite) check (false, "Audio sauber @ " + juce::String (sr) + " Hz / Block " + juce::String (block));
        }
    }
    check (failures == 0, "5 Samplerates x 5 Blockgrößen x Tempi 10-999 BPM mit Zufalls-Automation & MIDI: sauber");
    ph.bpm = 140.0;

    // Tempo vom Host wird übernommen: 1/16 bei 140 BPM = 4725 Samples @ 44,1 kHz
    {
        auto inst = fm.createPluginInstance (desc, 44100.0, 256, error);
        inst->setPlayHead (&ph);
        inst->prepareToPlay (44100.0, 256);
        ph.ppq = 0.0;
        findParam (*inst, "Stutter")->setValue (1.0f);
        juce::AudioBuffer<float> all (2, 256 * 200), buf (2, 256);
        for (int b = 0; b < 200; ++b)
        {
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < 256; ++i)
                    buf.setSample (ch, i, std::sin (0.013f * (float) ((b * 256 + i) % 9999)) * 0.5f);
            juce::MidiBuffer midi;
            inst->processBlock (buf, midi);
            ph.ppq += 256 / 44100.0 * ph.bpm / 60.0;
            for (int ch = 0; ch < 2; ++ch) all.copyFrom (ch, b * 256, buf, ch, 0, 256);
        }
        const int period = (int) std::round (0.25 * 60.0 / ph.bpm * 44100.0);
        double d = 0;
        for (int i = 200; i < period - 200; ++i)
            d = juce::jmax (d, (double) std::abs (all.getSample (0, period * 3 + i) - all.getSample (0, period * 4 + i)));
        check (d < 1e-5, "Host-Tempo (140 BPM) wird übernommen", "Periode " + juce::String (period) + " Samples");
    }

    // Raster-Genauigkeit über den Host bei verschiedenen Tempi und Samplerates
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
                inst->setPlayHead (&ph);
                inst->prepareToPlay (sr, block);
                ph.bpm = bpm;
                ph.ppq = 0.0;
                findParam (*inst, "Stutter")->setValue (1.0f);
                if (auto* rate = findParam (*inst, "Rate")) rate->setValue (4.0f / 7.0f);   // 1/16
                const double L = 0.25 * 60.0 / bpm * sr;
                const int repeats = juce::jlimit (3, 40, (int) (20.0 * sr / L));
                const int len = (int) (L * (repeats + 1.5));
                juce::AudioBuffer<float> all (2, len), buf (2, block);
                for (int start = 0; start < len; start += block)
                {
                    const int n = juce::jmin (block, len - start);
                    buf.setSize (2, n, false, false, true);
                    for (int ch = 0; ch < 2; ++ch)
                        for (int i = 0; i < n; ++i)
                            buf.setSample (ch, i, 0.4f + 0.25f * std::sin (0.02f * (float) (start + i)));
                    juce::MidiBuffer midi;
                    inst->processBlock (buf, midi);
                    ph.ppq += n / sr * bpm / 60.0;
                    for (int ch = 0; ch < 2; ++ch) all.copyFrom (ch, start, buf, ch, 0, n);
                }
                bool good = true;
                for (int k = 1; k <= repeats; ++k)
                {
                    const double expected = k * L;
                    if (expected < 0.012 * sr) continue;    // Einblendphase
                    int found = -1;
                    for (int c = (int) expected - 2; c <= (int) expected + 3; ++c)
                        if (c >= 0 && c < len && all.getSample (0, c) == 0.0f) { found = c; break; }
                    if (found < 0 || std::abs (found - expected) > 1.0) { good = false; break; }
                    worst = juce::jmax (worst, std::abs (found - expected));
                }
                ++combos;
                if (good) ++ok;
                else bad << juce::String (bpm) << "BPM@" << juce::String (sr) << " ";
            }
        }
        check (ok == combos, "Raster-genau über VST3: " + juce::String (ok) + "/" + juce::String (combos) + " (3 Samplerates x 8 Tempi)",
               "max. Abweichung " + juce::String (worst, 2) + " Samples " + bad);
        ph.bpm = 140.0;
    }

    // Zustand über den Host speichern/laden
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
            if (pa->getName (32) == "Bypass") continue;   // gehört dem Host, nicht dem Plugin-Zustand
            // Werte rasten beim Speichern auf gültige Stufen ein -> angezeigten Wert vergleichen
            const auto ta = pa->getText (pa->getValue(), 32), tb = pb->getText (pb->getValue(), 32);
            if (ta != tb)
            {
                same = false;
                std::printf ("    Abweichung: %s  %s -> %s\n", pa->getName (32).toRawUTF8(), ta.toRawUTF8(), tb.toRawUTF8());
            }
        }
        check (same, "Zustand speichern/laden über VST3", juce::String (a->getParameters().size()) + " Parameter");
    }

    // Programme (Presets) sichtbar für den Host
    {
        auto inst = fm.createPluginInstance (desc, 44100.0, 512, error);
        juce::StringArray names;
        for (int i = 0; i < inst->getNumPrograms(); ++i) names.add (inst->getProgramName (i));
        check (inst->getNumPrograms() >= 10, "Factory-Presets im Host sichtbar", names.joinIntoString (", ").substring (0, 80) + " ...");
        check (inst->getLatencySamples() == 0, "Keine Latenz");
        check (inst->acceptsMidi(), "Nimmt MIDI an");
    }

    std::printf (failures == 0 ? "\nVST3-VALIDIERUNG BESTANDEN\n" : "\n%d PRÜFUNG(EN) FEHLGESCHLAGEN\n", failures);
    return failures == 0 ? 0 : 1;
}
