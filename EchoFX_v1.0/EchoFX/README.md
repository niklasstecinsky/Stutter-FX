# EchoFX 1.0 – Tempo-Delay mit Tape, Analog, Ducking & Freeze (VST3)

Studio-Delay für FL Studio und jede VST3-DAW. **Null Latenz**, exakt im Songraster bei 10–999 BPM,
16 Factory-Presets, frei skalierbare Oberfläche.

## Funktionen

| Bereich | Regler | Was er macht |
|---|---|---|
| **Perform** | FREEZE | Hält die aktuellen Echos endlos, neues Audio kommt nicht mehr hinein – für Übergänge und Flächen. |
| | TAP | Mindestens 2× im Takt tippen → freie Delay-Zeit. |
| | SYNC | An: Notenwerte zum Songtempo. Aus: freie Zeit in ms (1 ms – 5 s). |
| | Mode | *Stereo*, *Ping-Pong* (springt L/R), *Mono*. |
| | Character | *Digital* (sauber), *Tape* (Sättigung, Wow & Flutter, Höhenverlust), *Analog* (dunkle Eimerkette, chorusartig), *Lo-Fi* (Samplerate/Bits reduziert). |
| **Time & Space** | Time | 1/64 bis 2 Takte, inkl. punktiert (D) und Triolen (T). Takte folgen der Taktart. |
| | R Offset | Rechtes Echo länger/kürzer (±50 %) – Breite und Swing. |
| | Width | Stereobreite der Echos 0–200 %. |
| **Feedback** | Feedback | Anzahl der Wiederholungen (100 % = endlos, bleibt durch Sättigung stabil). |
| | Low Cut / High Cut | Filter **in der Schleife** – jedes Echo wird dünner/dunkler, wie bei echten Band-Echos. |
| | Diffusion | Verschmiert die Echos zu einer Hallwolke. |
| **Character** | Drive, Mod, Rate | Sättigung in der Schleife, Tonhöhen-Schwankung und deren Tempo. |
| **Ducking & Output** | Ducking, Release | Echos werden leiser, solange das Signal spielt, und kommen in den Pausen hoch (Release = wie schnell). |
| | Mix, Output | Bis 50 % bleibt das Original voll laut; ab 50 % wird es leiser. 100 % = nur Echos (für Send-Kanäle). |

**Zeitwechsel:** Im Modus *Digital* wird beim Umschalten der Zeit sanft überblendet (keine Tonhöhenänderung).
In *Tape/Analog/Lo-Fi* gleitet die Zeit mit Bandträgheit – der typische „Pitch-Bend“ eines echten Bandechos.

Doppelklick auf einen Regler = Standardwert. Fenster über die Ecke unten rechts skalierbar.

## Presets
Init · Vocal Throw 1/4 · Slapback · Dotted Eighth · Ping-Pong 1/8 · Trap Vocal 1/8T · Dub Tape Echo ·
Analog Chorus Echo · Lo-Fi Echo · Ambient Wash · Haas Widener · Big Throw 1/2 · Telephone Echo ·
Metallic Comb · Infinite Freeze Pad · Triplet Bounce

## Tipps für FL Studio
- **Als Send-Effekt:** EchoFX auf einen eigenen Mixer-Kanal, Mix auf 100 %, Spuren per Send-Regler hinschicken.
- **Vocal Throws:** Preset „Vocal Throw 1/4“ und *Mix* automatisieren (Tools > Last tweaked > Create automation clip).
- **Freeze am Ende eines Parts** automatisieren → endlose Fläche als Übergang.

## Tempo & Taktart
- 10–999 BPM (FL Studio: 10–522), auch krumme Tempi: Echos liegen auf ±0,001 Samples genau.
- Tempo-Automation wird sofort übernommen. „1 Bar“/„2 Bars“ folgen der Taktart (3/4, 6/8, 7/8 …).
- Maximale Delay-Zeit 24 s (z. B. 2 Takte bei sehr langsamen Tempi werden darauf begrenzt und angezeigt).

## Bauen
**GitHub (ohne Installation):** Projekt hochladen – der Workflow `.github/workflows/build.yml` baut
Windows + macOS, führt alle Tests aus und stellt `EchoFX.vst3` unter *Actions > Artifacts* bereit.

**Windows lokal:** Visual Studio 2022 („Desktopentwicklung mit C++“), CMake, Git installieren, dann
```
cmake -B build
cmake --build build --config Release
```
`build\EchoFX_artefacts\Release\VST3\EchoFX.vst3` nach `C:\Program Files\Common Files\VST3\` kopieren,
in FL *Options > Manage plugins > Find plugins*, Stern bei EchoFX setzen.

## Tests
```
cmake -B build -DECHO_BUILD_TESTS=ON && cmake --build build --config Release
build/EchoTest_artefacts/Release/EchoTest
build/EchoValidate_artefacts/Release/EchoValidate build/EchoFX_artefacts/Release/VST3/EchoFX.vst3
```
- **EchoTest:** Echo-Position bei 18 Tempi × 18 Notenwerten (auf Bruchteile eines Samples gemessen),
  freie Zeit, Offset, Ping-Pong, Mono, Mix bit-genau, Width, Filter, Freeze, Ducking, Stabilität bei
  100 % Feedback/Drive, Klickfreiheit bei Zeitwechseln, Tempo-Automation, Taktarten, Charakter-Modi,
  9000 Zufallsblöcke, Presets, Speichern/Laden, Tail, Mono-Spur, CPU, Oberfläche. Rendert Hörbeispiele.
- **EchoValidate:** lädt die fertige `.vst3` wie eine DAW: 5 Samplerates × 5 Blockgrößen bei
  10–999 BPM, Echo-Timing über den Host, Zustand, Presets, Latenz, Tail.
