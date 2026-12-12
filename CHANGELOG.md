# Änderungen

## 2.4.2 – 2026-12-12
- Anzeige-Feld: zu lange Zeilen werden kleiner geschrieben statt über den Rand zu laufen (Mitschnitt-Dateiname)
- README: englischer Überblick

## 2.4.1 – 2026-12-12
- Modul-Tags auf die gültige VCV-Liste gebracht (Library-Prüfung ohne Tag-Warnungen)

## 2.4.0 – 2026-12-12
- Stufe 5 (Familie „Brücke“, blau): Mitschnitt (WAV-Aufnahme 24 Bit, START/STOPP/Gate, Ausklang 0–20 s, eigener Schreib-Thread), Brücke (Stimmgerät, Tonhöhe/Gate/Hülle aus Audio, Auto-Stimmen für CV-Hardware)
- Anzeige-Feld (leuchtende Schrift) für Frontplatten
- Demo-Patch „Tango-Quartett mit Mitschnitt“ (nimmt das Stück automatisch auf)

## 2.3.0 – 2026-12-12
- Stufe 4 (Familie „Klang“, koralle): Balg (Akkordeon/Bandoneon), Saite (Kontrabass), Echo, Raum
- Demo-Patch „Tango-Quartett“ + Hörprobe-Werkzeug `tools/render_quartett.cpp`

## 2.2.0 – 2026-12-12
- Stufe 3 (Familie „Werk“, flieder): Tango (Rhythmen), Zufall (Melodie), Akkord, Dirigent (ein Trigger → ganzes Stück)
- Demo-Patch „Ein Trigger – ein Stück“ + Hörprobe-Werkzeug `tools/render_stueck.cpp`

## 2.1.0 – 2026-11-19
- Stufe 2 (Familie „Zeit“, türkis): Takt (Taktgeber), Welle (LFO), Schritte (8-Schritt-Sequencer), Leiter (Quantisierer)
- Demo-Patch „Takt und Schritte“ (spielt von selbst) + Hörprobe-Werkzeug `tools/render_demo.cpp`
- Frontplatten-Generator: Familienfarben, freie Beschriftungen, Modus-Knöpfe mit eigenen Beschriftungen

## 2.0.0 – 2026-11-19
- Stufe 0: Blende (3 TE)
- Stufe 1: Ton (Oszillator), Sieb (Filter), Bogen (Hüllkurve), Pegel (4 VCAs + Mischer)
- Demo-Patch „Erste Stimme“
