# StutterFX 2.1 – Stutter, Beat-Repeat & Tape-Stop (VST3)

Tempo-synchroner Stotter-Effekt für FL Studio und jede andere VST3-DAW.
**Null Latenz**, Anti-Klick-Fades, sample-genaue MIDI-Steuerung, 16 Factory-Presets.

## Funktionen

| Bereich | Regler | Was er macht |
|---|---|---|
| **Perform** | STUTTER | An/Aus. Automatisierbar oder per MIDI-Note. |
| | TAPE STOP | Bremst das Audio wie einen Plattenspieler bis zum Stillstand ab (bremst auch laufende Stutter ab). |
| | Tape Length | Dauer des Abbremsens: 1/8 bis 2 Takte. |
| | Quantize | Startet erst auf der nächsten Rasterlinie (1/16 bis 1 Takt) – so trifft der Stutter immer den Beat. |
| **Repeat** | Rate | Schnipsel-Länge 1/2 bis 1/64, inkl. Triolen. |
| | Roll | Build-Up: halbiert die Länge nach jeder Periode (1/8 → 1/16 → 1/32 …). |
| | Reverse | Rückwärts: immer, jede zweite Wiederholung oder zufällig. |
| | Gate | Hörbarer Anteil jedes Schnipsels (kurz = zerhackt). |
| | Decay | Jede Wiederholung wird leiser. |
| **Pitch & Space** | Pitch | Tonhöhe der Wiederholungen (±24 Halbtöne, wie ein Sampler). |
| | Pitch Step | Tonhöhe ändert sich pro Wiederholung → Riser (+) oder Dive (−). |
| | Spread | Wiederholungen springen abwechselnd links/rechts. |
| **Auto / Random** | Mode | *Manual* oder *Auto* (würfelt auf jedem Raster-Schritt, nur wenn der Song läuft). |
| | Auto Length, Chance | Raster und Wahrscheinlichkeit für Auto. |
| | Variation | Wählt pro Stutter zufällig eine benachbarte Rate. |
| **Tone & Output** | Tone | Filter für die Wiederholungen: links Tiefpass, rechts Hochpass. |
| | Mix, Output | Dry/Wet und Ausgangspegel. |

Doppelklick auf einen Regler = Standardwert. Das Fenster ist frei skalierbar (Ecke unten rechts ziehen).

## Tempo & Taktart
- **10–999 BPM** (FL Studio: 10–522). Alle Raten bleiben bei jedem Tempo exakt im Songraster –
  auch bei krummen Tempi wie 87,3 oder 145,5 BPM, wo eine 1/16 keine ganze Zahl an Samples lang ist.
- **Keine Drift:** Die Länge wird in Beats gemessen, Bruchteile von Samples werden mitgenommen.
  Auch nach hunderten Wiederholungen liegt der Stutter noch auf ±½ Sample im Raster.
- **Tempo-Automation:** Ändert sich das Tempo während des Stotterns, folgen die Wiederholungen sofort.
- **Taktarten:** „1 Bar“ / „2 Bars“ (Quantize, Roll, Auto Length, Tape Length) richten sich nach der
  Taktart des Projekts (3/4, 6/8, 7/8, 5/4 …) und starten auf dem echten Taktanfang.
- **Sehr schnell:** Bei extrem kurzen Schnipseln (1/64 bei 500+ BPM) werden die Anti-Klick-Fades
  automatisch verkürzt, damit das Timing stimmt.
- **Sehr langsam:** Puffer für 1/2-Noten bei 10 BPM (12 s) und Tape-Stops bis 48 s.
  Speicherbedarf: ca. 13 MB bei 44,1/48 kHz, ca. 56 MB bei 192 kHz.

## MIDI-Steuerung (Tonart egal, jede Oktave)

| Note | C | D | E | F | G | A | B | D# | F# | C# |
|---|---|---|---|---|---|---|---|---|---|---|
| Aktion | 1/4 | 1/8 | 1/16 | 1/32 | 1/64 | 1/8T | 1/16T | 1/2 | Rate vom Regler | Tape-Stop |

Note halten = Stutter. Mehrere Noten nacheinander (z. B. C → E → G) wechseln die Rate **ohne** neu aufzunehmen – perfekt für Rolls.

### MIDI in FL Studio an den Effekt schicken
1. StutterFX in einen Mixer-Slot laden, im Plugin-Fenster oben auf das Zahnrad → *MIDI* → **Input port** z. B. auf `1` setzen.
2. Im Channel Rack *Add > MIDI Out* hinzufügen und dort ebenfalls **Port 1** einstellen.
3. Noten in die Piano Roll des *MIDI Out*-Kanals schreiben – fertig.

### Automation in FL Studio
STUTTER oder TAPE STOP einmal anklicken, dann *Tools > Last tweaked > Create automation clip*.
Für ein Pad/Controller: *Tools > Last tweaked > Link to controller*.

## Presets
Init · Classic 1/16 Repeat · Build-Up Roll · Trap Hat Roll · Triplet Bounce · Tape Stop Ending ·
Quick Tape Brake · Glitch Machine · Pitch Riser · Pitch Dive · Reverse Echo · Ping-Pong Chop ·
Lo-Fi Chop · Vocal Gate · Telephone Build · Random Stutters

## Bauen unter Windows (für FL Studio)
1. Installieren: [Visual Studio 2022 Community](https://visualstudio.microsoft.com/) (Workload „Desktopentwicklung mit C++“), [CMake](https://cmake.org/download/), [Git](https://git-scm.com/).
2. In diesem Ordner eine Eingabeaufforderung öffnen:
   ```
   cmake -B build
   cmake --build build --config Release
   ```
3. `build\StutterFX_artefacts\Release\VST3\StutterFX.vst3` nach `C:\Program Files\Common Files\VST3\` kopieren.
4. FL Studio: *Options > Manage plugins > Find more plugins*, dann StutterFX in den Mixer laden.

**Ohne eigenen Compiler:** Projekt in ein GitHub-Repository hochladen. Der Workflow
`.github/workflows/build.yml` baut Windows + macOS, führt alle Tests aus und stellt die
`StutterFX.vst3` unter *Actions > letzter Lauf > Artifacts* bereit.

## Tests
```
cmake -B build -DSTUTTER_BUILD_TESTS=ON
cmake --build build --config Release
build/StutterTest_artefacts/Release/StutterTest
build/StutterValidate_artefacts/Release/StutterValidate build/StutterFX_artefacts/Release/VST3/StutterFX.vst3
```
- **StutterTest** prüft jede Funktion einzeln (exakte Wiederholungen, Quantize, Reverse, Pitch, Roll,
  MIDI, Tape-Stop, Gate/Decay/Spread/Tone, Auto, 9000 Zufallsblöcke, Presets, Speichern/Laden, CPU, GUI)
  und rendert Hörbeispiele nach `renders/`. Tempo-Tests: 18 Tempi (10–999 BPM) × 8 Raten mit
  Raster-Messung jeder Wiederholung, Drift nach 500 Wiederholungen, Tempo-Automation 80→160 BPM,
  Taktarten 3/4, 6/8, 7/8, 5/4, Extremtempi.
- **StutterValidate** lädt die fertige `.vst3` wie eine DAW: 5 Samplerates × 5 Blockgrößen bei
  10–999 BPM mit Zufalls-Automation und MIDI, Raster-Genauigkeit bei 3 Samplerates × 8 Tempi,
  Zustand, Presets, Latenz.
- Zusätzlich empfohlen vor einer Veröffentlichung: [pluginval](https://github.com/Tracktion/pluginval) (Strictness 10).
