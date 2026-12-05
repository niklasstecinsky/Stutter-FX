# PassiveFX 1.1 – Passiver Röhren-Programm-EQ (VST3)

Ein klassischer passiver Röhren-EQ im Stil der 1950er (Programm-EQ + Mitten-EQ) mit modernem Komfort:
- ziehbare Kurve mit Analyzer
- stufenlose Frequenzen
- Hoch-/Tiefpass
- Auto-Gain, Delta, Mix
- A/B-Vergleich, Undo/Redo
- 29 Presets nach Einsatzzweck, eigene Presets

Das Design ist eigenständig, kein Nachbau eines Markenprodukts.

## Neu in 1.1
| Bereich | Neu |
|---|---|
| **Bedienung** | Punkte direkt in der Kurve ziehen (LB, LA, HB, HA, M1, D, M2, HP, LP). Shift + Ziehen = fein. Doppelklick = zurücksetzen. Mausrad auf HB = Bandbreite. |
| | Rechtsklick auf einen Regler: Wert eintippen (z. B. `+6 dB`, `2.5k`, `120 Hz`, `35 %`, `off`), Reset oder direkte Stufenwahl. |
| | Hilfezeile unten erklärt jedes Element unter der Maus. **?** zeigt eine Kurzanleitung mit Rezepten und FL-Tipps. |
| | Undo/Redo für jede Bewegung und jeden Preset-Wechsel. A/B-Vergleich mit Kopieren; beide Seiten werden im Projekt gespeichert. |
| | Fenstergröße frei skalierbar und gespeichert. Analyzer (Ausgang, rosa gewichtet) zuschaltbar. |
| **Feintuning** | **FREE FREQ**: alle Frequenzen stufenlos statt im Raster. Das Umschalten übernimmt die aktuellen Werte, der Klang springt nicht. |
| | **Input** (−12…+12 dB) treibt Röhre und Übertrager. **Mix** für Parallel-EQ (laufzeitgleich, keine Kammfilter). |
| | **Auto Gain** gleicht die Lautheit der Kurve aus. Er wird aus der Kurve berechnet (K-gewichtet wie LUFS) und pumpt deshalb nicht. Getestet: ±0,1 dB. |
| | **Delta**: Du hörst nur, was EQ und Röhre verändern. |
| **Zwecke** | **High-Pass** (10 Hz = aus … 1 kHz) und **Low-Pass** (1 kHz … 22 kHz = aus), 12 dB/Okt. Sie folgen der Analogkurve auf ±0,1 dB. |
| | 29 Presets in Kategorien: Drums, Bass, Vocals, Synths, Master, FX/Build-ups, Mid/Side. Jedes Preset hat eine Erklärung. |
| | Eigene Presets mit SAVE (Ordner `%APPDATA%\MyPlugins\PassiveFX\Presets`). Einstellungen lassen sich zwischen Instanzen kopieren und einfügen. |
| **Automation** | 33 Parameter in Gruppen (Program EQ, Mid EQ, Free Frequencies, Filters, Tube & Output). |
| | Alles ist ohne Knacksen automatisierbar, auch Frequenz-Sweeps und das Umschalten Stereo/Mid/Side (getestet). |

## Bedienung (Überblick)
| Sektion | Regler | Was er macht |
|---|---|---|
| **Low Frequency** | FREQ 20/30/60/100 Hz (FREE: 15–200 Hz) | Frequenz für Bass-Boost und -Atten |
| | BOOST (bis +13,5 dB) / ATTEN (bis −17,5 dB) | steile LC-Anhebung / flache RC-Absenkung |
| **High Frequency Boost** | FREQ 3k…16k (FREE: 2–20k), BOOST (bis +18 dB), BANDWIDTH | Höhen-Glocke, scharf bis breit |
| **High Atten** | FREQ 5k/10k/20k (FREE: 3–20k), ATTEN (bis −16 dB) | sanfte Höhenabsenkung |
| **Mid EQ** | LOW PEAK, DIP, HIGH PEAK (je ±10 dB) | Mitten formen |
| **Filters** | HIGH-PASS, LOW-PASS | Rumpeln weg, Telefon/Lo-Fi, Build-up-Sweeps |
| **Tube & Output** | INPUT, DRIVE, MIX, OUTPUT, ANALOG, VU | Röhre (vor allem 2. Oberton) + Übertrager |
| **Werkzeugleiste** | FREE FREQ, AUTO GAIN, DELTA, ANALYZER, MODE | MODE = Stereo / nur Mitte / nur Seite |

### Der Bass-Trick
BOOST und ATTEN **gleichzeitig** auf derselben Frequenz ergeben **mehr Sub und eine Senke knapp darüber**.
Beispiel 60 Hz, 10/10: +4,3 dB bei 39 Hz, −4,9 dB bei 95 Hz, die Mitten bleiben unberührt.
Fertige Presets dafür: „Kick: Classic Low Trick“ und „Kick: Bounce Punch“.

## In FL Studio
1. Mixer → Insert → freier Slot → **PassiveFX**. Für Drums und Bass gern auf den Gruppen-Bus.
2. **Automation:** Regler bewegen → *Tools › Last tweaked › Create automation clip*.
   Alternativ im Plugin-Menü (Pfeil oben links) › *Browse parameters*.
3. **Build-up:** „High-Pass“ von Off/20 Hz auf 300–600 Hz fahren und im Drop zurück.
   Für Frequenz-Sweeps FREE FREQ einschalten und „High Boost Freq (free)“ o. Ä. automatisieren.
4. **Hardware-Controller:** Regler bewegen → *Tools › Last tweaked › Link to controller*.
5. Die Latenz (63 Samples, 2x Oversampling) gleicht FL automatisch aus.

## Qualität
- Alle Filter laufen mit **2x Oversampling** und nach dem **„Matched“-Verfahren (Vicanek 2016)**.
  Die Kurven folgen der analogen Sollkurve auf ±0,06 dB bis 19–20 kHz, auch bei 44,1 kHz.
- Röhre: 0,2 % Klirr bei Standard-Drive (−18 dBFS). Die Kleinsignal-Verstärkung ist exakt 1, Aliasing −130 dB.
- CPU-Last: ca. 4 % eines Kerns mit allem an.

*Ehrlich:* Die Kurven bilden das dokumentierte Verhalten passiver LC/RC-Netzwerke nach.
Es ist keine Bauteil-für-Bauteil-Simulation einer bestimmten Originalschaltung.

## Bauen
**GitHub:** Projekt hochladen. `.github/workflows/build.yml` baut Windows und macOS und führt alle Tests aus.
`PassiveFX.vst3` liegt danach unter *Actions › Artifacts*.

**Windows lokal:** Visual Studio 2022 („Desktopentwicklung mit C++“), CMake und Git installieren, dann:
```
cmake -B build
cmake --build build --config Release
```
`PassiveFX.vst3` nach `C:\Program Files\Common Files\VST3\` kopieren, in FL *Find plugins* ausführen und den Stern setzen.

## Tests
```
cmake -B build -DPASSIVE_BUILD_TESTS=ON && cmake --build build --config Release
build/PassiveTest_artefacts/Release/PassiveTest
build/PassiveValidate_artefacts/Release/PassiveValidate build/PassiveFX_artefacts/Release/VST3/PassiveFX.vst3
```
42 Prüfungen, unter anderem:
- Neutralität und Latenz, Kurventreue (Analogkurve, 3 Samplerates), Bass-Trick, Nyquist-Verhalten
- Röhren-Klirr, Aliasing, Mid/Side
- FREE = Raster, Hoch-/Tiefpass gegen die Analogkurve, Auto-Gain (K-gewichtet)
- Mix/Delta exakt, Input
- klickfreie Moduswechsel und Frequenz-Sweeps
- Undo/Redo, A/B, eigene Presets, Kopieren/Einfügen
- Stresstest, CPU, Oberfläche
- dazu eine VST3-Host-Prüfung
