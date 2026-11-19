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

Spannungen nach VCV-Norm: Audio ±5 V, Hüllkurven 0–10 V, Tonhöhe 1 V/Oktave (0 V = C4).

## Demo
`demo/Erste Stimme.vcv` – MIDI-Keyboard → Ton → Sieb → Pegel → Audio, Bogen steuert Filter und Lautstärke.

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
