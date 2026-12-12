# cleebration Rack

Module für [VCV Rack 2](https://vcvrack.com) im cleebration-Look. Lizenz: GPL-3.0-or-later.
*Modules for VCV Rack 2 by cleebration (German panel labels, English tags).*

## In English

19 modules in five families, designed to make a whole piece from one trigger:

- **Voice** (orange): Ton (VCO), Sieb (filter), Bogen (ADSR), Pegel (4 VCAs + mixer)
- **Time** (teal): Takt (clock), Welle (LFO), Schritte (8-step sequencer), Leiter (quantizer)
- **Work** (lilac): Tango (rhythm patterns), Zufall (melody generator), Akkord (chords), Dirigent (song form AABA, ABAB … with key, chord progression and number of passes: one trigger → a whole piece)
- **Sound** (coral): Balg (bandoneon/accordion), Saite (plucked/bowed double bass), Echo (stereo delay), Raum (reverb)
- **Bridge** (blue): Mitschnitt (WAV recorder, starts/stops with the song, reverb tail), Brücke (tuner, pitch/gate/envelope from audio, auto-tune for CV hardware)

Start with `demo/Tango-Quartett mit Mitschnitt.vcv`: press START on Dirigent – the piece plays and is recorded to WAV.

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

| **Tango** | 10 | Rhythmus-Generator, 7 Muster (Marcato in 4/2, Síncopa, 3-3-2, Milonga, Vals 3/4, Yumba); TAKT = 16tel; Spuren BASS, AKZENT, AKKORD, FÜLL + STÄRKE (Dynamik) + ENDE; VARIATION streut Verzierungen ein |
| **Zufall** | 12 | Melodie-Generator: Schleife (LÄNGE 1–16) in SKALA/GRUNDTON; HALTEN = wie fest die Schleife bleibt, SPRUNG = Intervallgröße, UMFANG 1–4 Oktaven, DICHTE; NEU würfelt neu; Schleife wird im Patch gespeichert |
| **Akkord** | 10 | Akkord aus Grundton: 10 Typen oder „Tonart folgen“ (Dur / harmonisch Moll), Umkehrung, 3/4 Töne, enge/weite Lage; 4 Stimmen, ALLE (polyfon), BASS |
| **Dirigent** | 12 | Ein Trigger, ein ganzes Stück: FORM (A A B A …), ABFOLGE (Tango, Milonga, Vals, Pop, Blues), TONART, TAKTE je Teil, DURCHLÄUFE, 3/4; gibt den Takt nur weiter, solange das Stück läuft; Akkord-Grundton, Moll, Intensität, Teil, Taktstrich, ENDE; Schluss immer auf der Tonika |

| **Balg** | 12 | Akkordeon-/Bandoneon-Stimme: 5 Register (Bandoneon 8', 8'+16', Musette, Akkordeon 8'+4', Bass 16'), DRUCK/BALG-Eingang, FARBE, TREMOLO, ANSPRACHE, KÖRPER, OKTAVE; polyfon |
| **Saite** | 10 | Gezupfte/gestrichene Saite (Karplus-Strong) als Kontrabass: ZUPFEN + STÄRKE, BOGEN, DAUER, HELLIGKEIT, ANSCHLAG, KÖRPER, OKTAVE; polyfon |
| **Echo** | 8 | Stereo-Echo 1 ms–2 s, WIEDERHOLUNGEN, FARBE, MISCHUNG, PING-PONG; TAKT-Eingang → Notenwerte (1/16 … 1/1) |
| **Raum** | 10 | Stereo-Hall: GRÖSSE, NACHHALL 0,3–20 s, DÄMPFUNG, VORZEIT 0–200 ms, BREITE, MISCHUNG |
| **Mitschnitt** | 10 | WAV-Aufnahme (24 Bit, Stereo): START (Trigger, oder Gate = solange hoch), STOPP, Taster AUFNAHME, AUSKLANG 0–20 s, PEGEL, ÜBERSTEUERT-Leuchte, Ausgänge LÄUFT/FERTIG; Ordner per Rechtsklick |
| **Brücke** | 10 | Hardware ↔ Rack: Stimmgerät (Note, Cent, Hz; TIEF/OK/HOCH), TON (1 V/Okt), GATE, HÜLLE aus Audio; STIMMTON 415–466 Hz; AUTO stimmt CV-Hardware nach (V/OKT hinein → V/OKT + KORR. hinaus) |

Familien und Farben: **Stimme** (Ton, Sieb, Bogen, Pegel) orange · **Zeit** (Takt, Welle, Schritte, Leiter) türkis · **Werk** (Tango, Zufall, Akkord, Dirigent) flieder · **Klang** (Balg, Saite, Echo, Raum) koralle · **Brücke** (Mitschnitt, Brücke) blau.

Spannungen nach VCV-Norm: Audio ±5 V, Hüllkurven 0–10 V, Tonhöhe 1 V/Oktave (0 V = C4).

## Demo
- `demo/Erste Stimme.vcv` – MIDI-Keyboard → Ton → Sieb → Pegel → Audio, Bogen steuert Filter und Lautstärke.
- `demo/Takt und Schritte.vcv` – spielt nach dem Laden von selbst: Takt (104 BPM, Achtel mit Swing) → Schritte → Leiter (A-Moll-Pentatonik) → Ton → Sieb → Pegel; Welle folgt dem Takt und färbt den Klang.
- `demo/Ein Trigger – ein Stück.vcv` – START am Dirigenten spielt ein Tango-Stück in a-Moll (A A B A, 2 Durchläufe, ca. 66 s) mit Melodie (Zufall), Akkorden (Akkord) und Bass und hört von selbst auf.
- `demo/Tango-Quartett.vcv` – wie „Ein Trigger – ein Stück“, gespielt von zwei Bandoneons (Balg), Kontrabass (Saite), mit Echo und Raum.
- `demo/Tango-Quartett mit Mitschnitt.vcv` – wie oben; START am Dirigenten nimmt das ganze Stück automatisch als WAV auf (Mitschnitt), die Brücke zeigt als Stimmgerät den Melodieton.
- Hörprobe ohne Rack: `g++ -std=c++11 -O2 -o /tmp/render tools/render_demo.cpp && /tmp/render probe.wav 32` (gleiche Klangkerne); Stufe 3: `tools/render_stueck.cpp`, Stufe 4: `tools/render_quartett.cpp`.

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
