# cleebration Rack

Module für [VCV Rack 2](https://vcvrack.com) im cleebration-Look. Lizenz: GPL-3.0-or-later.
*Modules for VCV Rack 2 by cleebration (German panel labels, English tags).*

## Module

| Modul | TE | Was es tut |
|---|---|---|
| **Blende** | 3 | Leerplatte mit Logo |
| **Ton** | 10 | Oszillator: Sinus, Dreieck, Säge, Rechteck, stufenloser Formwechsel (FORM), Pulsbreite, exponentielle FM, harte Sync, 16 Stimmen |
| **Sieb** | 8 | Filter: Tiefpass 24 dB (Ladder), Tiefpass 12 dB, Bandpass, Hochpass; Resonanz bis Selbstoszillation; Drive; 1 V/Okt |
| **Bogen** | 6 | Hüllkurve ADSR (1 ms – 10 s), SCHLEIFE = Auf-Ab-Zyklus (ohne Gate frei laufend → LFO), ENDE-Trigger, NEU = Retrigger |
| **Pegel** | 8 | 4 VCAs + Mischer; CV-Buchse offen = 10 V; Einzelausgänge + MIX |
| **Takt** | 10 | Taktgeber 30–300 BPM, Swing, START/RESET (Taster + Eingänge), 4 Ausgänge mit Teiler/Vielfach ÷16 … ×16, externer Takt (1 Impuls je Viertel), BPM-Ausgang (0 V = 120 BPM) |
| **Welle** | 10 | LFO 0,016–64 Hz: Sinus, Dreieck, Säge, Rechteck + FORM-Morph; ±5 V oder 0–10 V; TAKT-Eingang: Tempo folgt dem Takt (TEMPO-Knopf = ÷16 … ×16); RESET; polyfon |
| **Schritte** | 16 | 8-Schritt-Sequencer: Spannung + Gate je Schritt, LÄNGE 1–8, RICHTUNG vor/rück/pendel/zufall, BEREICH 1/2/5/10 V; CV, GATE (folgt dem Takt), TRIG, ENDE; Reset: nächster Takt = Schritt 1 |
| **Leiter** | 8 | Quantisierer: 12 Tasten (C … H), SKALA (10 Skalen) + GRUNDTON setzen die Tasten; TRIG = nur bei Trigger übernehmen; WECHSEL-Trigger; polyfon |

Familien und Farben: **Stimme** (Ton, Sieb, Bogen, Pegel) orange · **Zeit** (Takt, Welle, Schritte, Leiter) türkis.

Spannungen nach VCV-Norm: Audio ±5 V, Hüllkurven 0–10 V, Tonhöhe 1 V/Oktave (0 V = C4).

## Demo
- `demo/Erste Stimme.vcv` – MIDI-Keyboard → Ton → Sieb → Pegel → Audio, Bogen steuert Filter und Lautstärke.
- `demo/Takt und Schritte.vcv` – spielt nach dem Laden von selbst: Takt (104 BPM, Achtel mit Swing) → Schritte → Leiter (A-Moll-Pentatonik) → Ton → Sieb → Pegel; Welle folgt dem Takt und färbt den Klang.
- Hörprobe ohne Rack: `g++ -std=c++11 -O2 -o /tmp/render tools/render_demo.cpp && /tmp/render probe.wav 32` (gleiche Klangkerne).

## Bauen
```
export RACK_DIR=<Pfad zum Rack-SDK>
make            # Plugin bauen
make install    # in den Rack-Benutzerordner kopieren
make test       # Klangkern-Tests (ohne Rack)
make panels     # Frontplatten neu erzeugen (python3 + fonttools)
```

Frontplatten, Bauteil-Grafiken und Positionen kommen aus `tools/gen_panels.py` (eine Quelle).
Schrift: Inter (SIL Open Font License 1.1), als Pfade eingebettet. Keine Component-Library-Grafiken.
