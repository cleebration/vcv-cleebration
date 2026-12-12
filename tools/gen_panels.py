#!/usr/bin/env python3
"""Erzeugt die Frontplatten (res/*.svg), die Bauteil-Grafiken (res/components/*.svg)
und die Positions-Header (src/layout/*.hpp) aus EINER Layout-Beschreibung.

Text wird in Pfade umgewandelt (Rack/nanosvg kann keine <text>-Elemente).
Schrift: Inter (SIL Open Font License 1.1).

Aufruf:  python3 tools/gen_panels.py
"""
import math
import os
import sys

from fontTools.pens.svgPathPen import SVGPathPen
from fontTools.pens.transformPen import TransformPen
from fontTools.ttLib import TTFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FONT_DIR = os.environ.get("CLEE_FONT_DIR", "/usr/share/fonts/opentype/inter")

HP = 5.08
STEP_X = [7.74, 17.14, 26.54, 35.94, 45.34, 54.74, 64.14, 73.54]  # Schritte: 8 Spalten, 9,4 mm Abstand
H = 128.5

# Farben (cleebration Rack). Akzentfarbe je Familie: Stimme (Stufe 1) orange, Zeit (Stufe 2) türkis, Werk (Stufe 3) flieder, Klang (Stufe 4) koralle, Brücke (Stufe 5) blau
FAMILY_ACCENT = {"Stimme": "#f29e38", "Zeit": "#5cc8b8", "Werk": "#c79bf2", "Klang": "#ef8a6d", "Brücke": "#6fa8f2"}
# Dateiendung der Bauteil-Grafiken je Familie ("" = Standard/Stimme)
FAMILY_SUFFIX = {"Stimme": "", "Zeit": "_Zeit", "Werk": "_Werk", "Klang": "_Klang", "Brücke": "_Bruecke"}
BG = "#1f2027"
BAND = "#272932"
TEXT = "#e8e4dc"
DIM = "#8f8b83"
ACCENT = "#f29e38"
OUTBOX = "#34363f"

# Bauteilgrößen (Durchmesser in mm) – müssen zu res/components passen
SIZE = {"big": 11.0, "knob": 7.6, "trim": 6.0, "in": 8.0, "out": 8.0, "button": 6.0, "light": 2.2, "display": 0.0}


class Font:
    def __init__(self, path):
        self.f = TTFont(path)
        self.gs = self.f.getGlyphSet()
        self.cmap = self.f.getBestCmap()
        self.upm = self.f["head"].unitsPerEm
        self.hmtx = self.f["hmtx"]

    def width(self, text, size):
        w = 0
        for ch in text:
            g = self.cmap.get(ord(ch))
            if g:
                w += self.hmtx[g][0]
        return w * size / self.upm

    def path(self, text, size, x, y, anchor="middle", rotate=0.0):
        """Pfad-Daten für Text; (x,y) = Grundlinie, anchor = start|middle|end."""
        s = size / self.upm
        w = self.width(text, size)
        dx = {"start": 0, "middle": -w / 2, "end": -w}[anchor]
        out = []
        cursor = 0.0
        ca, sa = math.cos(math.radians(rotate)), math.sin(math.radians(rotate))
        for ch in text:
            g = self.cmap.get(ord(ch))
            if not g:
                continue
            pen = SVGPathPen(self.gs)
            # Glyph: Skalieren, y spiegeln, verschieben, drehen um (x,y)
            lx = dx + cursor
            t = (s * ca, s * sa, s * sa, -s * ca, 0, 0)
            # Lokale Verschiebung lx entlang der Textrichtung
            ox = x + lx * ca
            oy = y + lx * sa
            tpen = TransformPen(pen, (s * ca, s * sa, s * sa * 1, -s * ca, ox, oy)) if rotate else \
                TransformPen(pen, (s, 0, 0, -s, x + lx, y))
            self.gs[g].draw(tpen)
            d = pen.getCommands()
            if d:
                out.append(d)
            cursor += self.hmtx[g][0] * s
        return " ".join(out)


BOLD = Font(os.path.join(FONT_DIR, "Inter-Bold.otf"))
SEMI = Font(os.path.join(FONT_DIR, "Inter-SemiBold.otf"))


def text(font, s, size, x, y, color, anchor="middle", rotate=0.0):
    d = font.path(s, size, x, y, anchor, rotate)
    return f'<path fill="{color}" d="{d}"/>' if d else ""


# ---------------------------------------------------------------------------
# Layouts. Element: (art, name, x, y, beschriftung[, extra])
# art: big | knob | trim | in | out | button | light
# ---------------------------------------------------------------------------
MODULES = {
    "Blende": {"hp": 3, "title": None, "items": []},
    "Ton": {
        "hp": 10,
        "title": "TON",
        "items": [
            ("big", "FREQ", 15.0, 28.0, "FREQ"),
            ("big", "MORPH", 35.8, 28.0, "FORM"),
            ("knob", "FINE", 15.0, 47.0, "FEIN"),
            ("knob", "PW", 35.8, 47.0, "PULS"),
            ("trim", "FM_AMT", 10.0, 63.0, "FM"),
            ("trim", "PWM_AMT", 25.4, 63.0, "PWM"),
            ("trim", "MORPH_AMT", 40.8, 63.0, "FORM"),
            ("in", "VOCT", 10.0, 80.0, "V/OKT"),
            ("in", "SYNC", 25.4, 80.0, "SYNC"),
            ("in", "FM", 40.8, 80.0, "FM"),
            ("in", "PWM", 10.0, 95.0, "PWM"),
            ("in", "MORPH", 25.4, 95.0, "FORM"),
            ("out", "MIX", 40.8, 95.0, "MIX"),
            ("out", "SIN", 8.4, 111.0, "SIN"),
            ("out", "TRI", 19.7, 111.0, "DREI"),
            ("out", "SAW", 31.1, 111.0, "SÄGE"),
            ("out", "SQR", 42.4, 111.0, "RECHT"),
        ],
    },
    "Sieb": {
        "hp": 8,
        "title": "SIEB",
        "items": [
            ("big", "FREQ", 11.0, 28.0, "FREQ"),
            ("big", "RES", 29.6, 28.0, "RESO"),
            ("knob", "DRIVE", 11.0, 48.0, "DRIVE"),
            ("knob", "MODE", 29.6, 48.0, "", "modes"),
            ("trim", "FM_AMT", 11.0, 65.0, "FM"),
            ("trim", "RES_AMT", 29.6, 65.0, "RESO"),
            ("in", "IN", 8.0, 82.0, "EIN"),
            ("in", "VOCT", 20.3, 82.0, "V/OKT"),
            ("in", "FM", 32.6, 82.0, "FM"),
            ("in", "RES", 8.0, 98.0, "RESO"),
            ("in", "DRIVE", 20.3, 98.0, "DRIVE"),
            ("out", "OUT", 32.6, 98.0, "AUS"),
        ],
    },
    "Bogen": {
        "hp": 6,
        "title": "BOGEN",
        "items": [
            ("big", "ATTACK", 9.0, 28.0, "A"),
            ("big", "DECAY", 21.5, 28.0, "D"),
            ("big", "SUSTAIN", 9.0, 48.0, "S"),
            ("big", "RELEASE", 21.5, 48.0, "R"),
            ("light", "ATTACK", 4.2, 20.0, ""),
            ("light", "DECAY", 26.3, 20.0, ""),
            ("light", "SUSTAIN", 4.2, 40.0, ""),
            ("light", "RELEASE", 26.3, 40.0, ""),
            ("button", "LOOP", 9.0, 65.5, "SCHLEIFE"),
            ("light", "LOOP", 21.5, 65.5, ""),
            ("in", "GATE", 9.0, 82.0, "GATE"),
            ("in", "RETRIG", 21.5, 82.0, "NEU"),
            ("out", "ENV", 9.0, 100.0, "HÜLLE"),
            ("out", "EOC", 21.5, 100.0, "ENDE"),
        ],
    },
    "Pegel": {
        "hp": 8,
        "title": "PEGEL",
        "header": [("EIN", 6.6), ("CV", 16.3), ("PEGEL", 25.6), ("AUS", 34.6)],
        "items": [
            *[item for i in range(4) for item in (
                ("in", f"IN{i+1}", 6.6, 26.0 + i * 16.0, ""),
                ("in", f"CV{i+1}", 16.3, 26.0 + i * 16.0, ""),
                ("knob", f"LEVEL{i+1}", 25.6, 26.0 + i * 16.0, ""),
                ("out", f"OUT{i+1}", 34.6, 26.0 + i * 16.0, ""),
            )],
            ("big", "MASTER", 12.0, 101.0, "SUMME"),
            ("out", "MIX", 30.0, 101.0, "MIX"),
        ],
    },
    # ------------------------------------------------------------ Stufe 2 – Familie „Zeit“
    "Takt": {
        "hp": 10,
        "title": "TAKT",
        "family": "Zeit",
        "items": [
            ("big", "BPM", 14.0, 28.0, "TEMPO"),
            ("knob", "SWING", 37.0, 28.0, "SWING"),
            ("light", "BEAT", 25.4, 21.0, ""),
            ("button", "RUN", 10.0, 47.0, "START"),
            ("light", "RUN", 16.4, 47.0, ""),
            ("button", "RESET", 31.0, 47.0, "RESET"),
            ("light", "RESET", 37.4, 47.0, ""),
            *[("knob", f"RATIO{i+1}", x, 63.0, "") for i, x in enumerate((8.4, 19.7, 31.1, 42.4))],
            *[("out", f"RATIO{i+1}", x, 80.0, str(i + 1)) for i, x in enumerate((8.4, 19.7, 31.1, 42.4))],
            ("in", "EXT", 8.4, 96.0, "EXT"),
            ("in", "RESET", 19.7, 96.0, "RESET"),
            ("in", "RUN", 31.1, 96.0, "START"),
            ("in", "BPM", 42.4, 96.0, "BPM"),
            ("out", "CLOCK", 8.4, 111.0, "TAKT"),
            ("out", "BPM", 19.7, 111.0, "BPM"),
            ("out", "RESET", 31.1, 111.0, "RESET"),
            ("out", "RUN", 42.4, 111.0, "LÄUFT"),
        ],
        "texts": [("TEILER / VIELFACH", 25.4, 56.6)],
    },
    "Welle": {
        "hp": 10,
        "title": "WELLE",
        "family": "Zeit",
        "items": [
            ("big", "RATE", 15.0, 28.0, "TEMPO"),
            ("big", "MORPH", 35.8, 28.0, "FORM"),
            ("light", "OUT", 25.4, 21.0, ""),
            ("button", "UNI", 10.0, 47.5, "0–10 V"),
            ("light", "UNI", 16.4, 47.5, ""),
            ("trim", "RATE_AMT", 31.1, 47.5, "TEMPO"),
            ("trim", "MORPH_AMT", 42.4, 47.5, "FORM"),
            ("in", "RATE", 8.4, 66.0, "TEMPO"),
            ("in", "MORPH", 19.7, 66.0, "FORM"),
            ("in", "CLOCK", 31.1, 66.0, "TAKT"),
            ("in", "RESET", 42.4, 66.0, "RESET"),
            ("out", "SIN", 8.4, 88.0, "SIN"),
            ("out", "TRI", 19.7, 88.0, "DREI"),
            ("out", "SAW", 31.1, 88.0, "SÄGE"),
            ("out", "SQR", 42.4, 88.0, "RECHT"),
            ("out", "MIX", 25.4, 108.0, "WELLE"),
        ],
        "texts": [("CV-TIEFE", 36.75, 40.0)],
    },
    "Schritte": {
        "hp": 16,
        "title": "SCHRITTE",
        "family": "Zeit",
        "items": [
            *[("light", f"STEP{i+1}", x, 21.0, "") for i, x in enumerate(STEP_X)],
            *[("knob", f"CV{i+1}", x, 30.0, "") for i, x in enumerate(STEP_X)],
            *[("button", f"GATE{i+1}", x, 42.0, "") for i, x in enumerate(STEP_X)],
            ("knob", "LENGTH", 12.0, 64.0, "LÄNGE"),
            ("knob", "DIR", 40.6, 64.0, "", ("modes", ["VOR", "RÜCK", "PENDEL", "ZUFALL"], "RICHTUNG")),
            ("knob", "RANGE", 66.5, 64.0, "", ("modes", ["1 V", "2 V", "5 V", "10 V"], "BEREICH")),
            ("in", "CLOCK", 8.0, 94.0, "TAKT"),
            ("in", "RESET", 19.5, 94.0, "RESET"),
            ("out", "CV", 41.0, 94.0, "CV"),
            ("out", "GATE", 52.4, 94.0, "GATE"),
            ("out", "TRIG", 63.8, 94.0, "TRIG"),
            ("out", "EOC", 75.2, 94.0, "ENDE"),
        ],
        "texts": [*[(str(i + 1), x, 49.4) for i, x in enumerate(STEP_X)]],
    },
    "Leiter": {
        "hp": 8,
        "title": "LEITER",
        "family": "Zeit",
        "items": [
            # Tastatur senkrecht, C unten. Weiße Tasten links, schwarze rechts versetzt
            *[("button", f"NOTE{n}", 10.0, 80.0 - 8.0 * i, "", "keyW") for i, n in enumerate((0, 2, 4, 5, 7, 9, 11))],
            *[("button", f"NOTE{n}", 18.0, y, "", "keyB") for n, y in ((1, 76.0), (3, 68.0), (6, 52.0), (8, 44.0), (10, 36.0))],
            ("big", "SCALE", 31.0, 32.0, "SKALA"),
            ("knob", "ROOT", 31.0, 54.0, "GRUNDTON"),
            ("in", "IN", 9.0, 99.0, "EIN"),
            ("in", "TRIG", 20.3, 99.0, "TRIG"),
            ("out", "OUT", 31.6, 99.0, "AUS"),
            ("out", "CHANGE", 31.6, 114.0, "WECHSEL"),
        ],
        "texts": [(n, 4.6, 80.0 - 8.0 * i + 0.8) for i, n in enumerate("CDEFGAH")],
    },
    # ------------------------------------------------------------ Stufe 3 – Familie „Werk“
    "Tango": {
        "hp": 10,
        "title": "TANGO",
        "family": "Werk",
        "items": [
            ("big", "PATTERN", 14.0, 28.0, "MUSTER"),
            ("big", "VAR", 36.8, 28.0, "VARIATION"),
            ("in", "CLOCK", 8.4, 66.0, "TAKT"),
            ("in", "RESET", 19.7, 66.0, "RESET"),
            ("in", "PATTERN", 31.1, 66.0, "MUSTER"),
            ("in", "VAR", 42.4, 66.0, "VARIAT."),
            *[("light", f"LANE{i+1}", x, 75.0, "") for i, x in enumerate((8.4, 19.7, 31.1, 42.4))],
            ("out", "BASS", 8.4, 89.0, "BASS"),
            ("out", "ACCENT", 19.7, 89.0, "AKZENT"),
            ("out", "CHORD", 31.1, 89.0, "AKKORD"),
            ("out", "FILL", 42.4, 89.0, "FÜLL"),
            ("out", "LEVEL", 19.7, 108.0, "STÄRKE"),
            ("out", "EOC", 31.1, 108.0, "ENDE"),
        ],
        "texts": [(t, 25.4, 40.6 + 2.35 * i) for i, t in enumerate(['1 Marcato in 4', '2 Marcato in 2', '3 Síncopa', '4 3-3-2 Habanera', '5 Milonga', '6 Vals 3/4', '7 Yumba'])],
    },
    "Zufall": {
        "hp": 12,
        "title": "ZUFALL",
        "family": "Werk",
        "items": [
            ("big", "LOCK", 11.5, 28.0, "HALTEN"),
            ("big", "JUMP", 30.5, 28.0, "SPRUNG"),
            ("big", "DENSITY", 49.5, 28.0, "DICHTE"),
            ("knob", "LENGTH", 9.5, 48.0, "LÄNGE"),
            ("knob", "RANGE", 23.0, 48.0, "UMFANG"),
            ("knob", "SCALE", 38.0, 48.0, "SKALA"),
            ("knob", "ROOT", 51.5, 48.0, "GRUNDTON"),
            ("button", "NEW", 9.5, 62.5, "NEU"),
            ("light", "GATE", 51.5, 62.5, ""),
            ("in", "CLOCK", 8.5, 80.0, "TAKT"),
            ("in", "RESET", 19.5, 80.0, "RESET"),
            ("in", "NEW", 30.5, 80.0, "NEU"),
            ("in", "KEY", 41.5, 80.0, "TONART"),
            ("in", "LOCK", 8.5, 104.0, "HALTEN"),
            ("in", "DENSITY", 19.5, 104.0, "DICHTE"),
            ("out", "CV", 30.5, 104.0, "CV"),
            ("out", "GATE", 41.5, 104.0, "GATE"),
            ("out", "TRIG", 52.5, 104.0, "TRIG"),
        ],
    },
    "Akkord": {
        "hp": 10,
        "title": "AKKORD",
        "family": "Werk",
        "items": [
            ("big", "TYPE", 14.0, 28.0, "TYP"),
            ("big", "INV", 36.8, 28.0, "UMKEHRUNG"),
            ("button", "FOUR", 8.4, 47.0, "4 TÖNE"),
            ("button", "WIDE", 19.7, 47.0, "WEIT"),
            ("button", "DIA", 31.1, 47.0, "TONART"),
            ("button", "MINOR", 42.4, 47.0, "MOLL"),
            ("knob", "KEY", 25.4, 60.0, "GRUNDTON DER TONART"),
            ("in", "ROOT", 8.4, 78.0, "GRUND"),
            ("in", "TYPE", 19.7, 78.0, "TYP"),
            ("in", "INV", 31.1, 78.0, "UMKEHR"),
            ("in", "MINOR", 42.4, 78.0, "MOLL"),
            *[("out", f"V{i+1}", x, 95.0, str(i + 1)) for i, x in enumerate((8.4, 19.7, 31.1, 42.4))],
            ("out", "POLY", 19.7, 111.0, "ALLE"),
            ("out", "BASS", 31.1, 111.0, "BASS"),
        ],
    },
    "Dirigent": {
        "hp": 12,
        "title": "DIRIGENT",
        "family": "Werk",
        "items": [
            ("button", "START", 9.5, 25.0, "START"),
            ("button", "STOP", 21.0, 25.0, "STOPP"),
            ("light", "RUN", 28.5, 25.0, ""),
            ("light", "PARTA", 38.0, 25.0, ""),
            ("light", "PARTB", 45.0, 25.0, ""),
            ("light", "PARTC", 52.0, 25.0, ""),
            ("big", "FORM", 11.5, 42.0, "FORM"),
            ("big", "PROG", 30.5, 42.0, "ABFOLGE"),
            ("knob", "KEY", 49.5, 42.0, "TONART"),
            ("knob", "BARS", 11.5, 59.0, "TAKTE"),
            ("knob", "PASSES", 30.5, 59.0, "DURCHLÄUFE"),
            ("button", "WALTZ", 49.5, 59.0, "3/4"),
            ("in", "CLOCK", 8.5, 76.0, "TAKT"),
            ("in", "START", 19.5, 76.0, "START"),
            ("in", "STOP", 30.5, 76.0, "STOPP"),
            ("out", "CLOCK", 8.5, 93.0, "TAKT"),
            ("out", "RUN", 19.5, 93.0, "LÄUFT"),
            ("out", "RESET", 30.5, 93.0, "RESET"),
            ("out", "EOC", 41.5, 93.0, "ENDE"),
            ("out", "PART", 52.5, 93.0, "TEIL"),
            ("out", "ROOT", 8.5, 110.0, "GRUND"),
            ("out", "MINOR", 19.5, 110.0, "MOLL"),
            ("out", "BAR", 30.5, 110.0, "STRICH"),
            ("out", "PARTCV", 41.5, 110.0, "TEIL V"),
            ("out", "INTENS", 52.5, 110.0, "INTENS"),
        ],
        "texts": [("A", 38.0, 21.4), ("B", 45.0, 21.4), ("C", 52.0, 21.4)],
    },
    # ------------------------------------------------------------ Stufe 4 – Familie „Klang“
    "Balg": {
        "hp": 12,
        "title": "BALG",
        "family": "Klang",
        "items": [
            ("big", "REG", 11.5, 28.0, "REGISTER"),
            ("big", "PRESS", 30.5, 28.0, "DRUCK"),
            ("big", "COLOR", 49.5, 28.0, "FARBE"),
            ("knob", "OCT", 9.5, 48.0, "OKTAVE"),
            ("knob", "TREM", 23.0, 48.0, "TREMOLO"),
            ("knob", "ATTACK", 38.0, 48.0, "ANSPRACHE"),
            ("knob", "BODY", 51.5, 48.0, "KÖRPER"),
            ("in", "VOCT", 8.5, 80.0, "V/OKT"),
            ("in", "GATE", 19.5, 80.0, "GATE"),
            ("in", "PRESS", 30.5, 80.0, "BALG"),
            ("in", "COLOR", 41.5, 80.0, "FARBE"),
            ("in", "TREM", 52.5, 80.0, "TREM."),
            ("out", "OUT", 41.5, 104.0, "AUS"),
            ("out", "POLY", 52.5, 104.0, "ALLE"),
        ],
        "texts": [("1 Bandoneon 8'  ·  2 Bandoneon 8'+16'", 30.5, 59.5), ("3 Musette  ·  4 Akkordeon 8'+4'  ·  5 Bass 16'", 30.5, 62.3)],
    },
    "Saite": {
        "hp": 10,
        "title": "SAITE",
        "family": "Klang",
        "items": [
            ("big", "DECAY", 14.0, 28.0, "DAUER"),
            ("big", "BRIGHT", 36.8, 28.0, "HELLIGKEIT"),
            ("knob", "OCT", 8.4, 48.0, "OKT."),
            ("knob", "POS", 19.7, 48.0, "ANSCHL."),
            ("knob", "BODY", 31.1, 48.0, "KÖRPER"),
            ("knob", "BOW", 42.4, 48.0, "BOGEN"),
            ("in", "VOCT", 8.4, 72.0, "V/OKT"),
            ("in", "PLUCK", 19.7, 72.0, "ZUPFEN"),
            ("in", "BOW", 31.1, 72.0, "BOGEN"),
            ("in", "DECAY", 42.4, 72.0, "DAUER"),
            ("in", "VEL", 8.4, 92.0, "STÄRKE"),
            ("out", "OUT", 31.1, 104.0, "AUS"),
            ("out", "POLY", 42.4, 104.0, "ALLE"),
        ],
    },
    "Echo": {
        "hp": 8,
        "title": "ECHO",
        "family": "Klang",
        "items": [
            ("big", "TIME", 11.0, 28.0, "ZEIT"),
            ("big", "FB", 29.6, 28.0, "WIEDERH."),
            ("knob", "COLOR", 11.0, 48.0, "FARBE"),
            ("knob", "MIX", 29.6, 48.0, "MISCHUNG"),
            ("button", "PING", 20.3, 62.0, "PING-PONG"),
            ("in", "L", 8.0, 80.0, "EIN L"),
            ("in", "R", 20.3, 80.0, "EIN R"),
            ("in", "CLOCK", 32.6, 80.0, "TAKT"),
            ("in", "TIME", 8.0, 98.0, "ZEIT"),
            ("out", "L", 20.3, 98.0, "AUS L"),
            ("out", "R", 32.6, 98.0, "AUS R"),
        ],
    },
    "Raum": {
        "hp": 10,
        "title": "RAUM",
        "family": "Klang",
        "items": [
            ("big", "SIZE", 14.0, 28.0, "GRÖSSE"),
            ("big", "DECAY", 36.8, 28.0, "NACHHALL"),
            ("knob", "DAMP", 8.4, 48.0, "DÄMPF."),
            ("knob", "PRE", 19.7, 48.0, "VORZEIT"),
            ("knob", "WIDTH", 31.1, 48.0, "BREITE"),
            ("knob", "MIX", 42.4, 48.0, "MISCH."),
            ("in", "L", 8.4, 72.0, "EIN L"),
            ("in", "R", 19.7, 72.0, "EIN R"),
            ("in", "DECAY", 31.1, 72.0, "NACHH."),
            ("in", "MIX", 42.4, 72.0, "MISCH."),
            ("out", "L", 31.1, 98.0, "AUS L"),
            ("out", "R", 42.4, 98.0, "AUS R"),
        ],
    },
    # ------------------------------------------------------------ Stufe 5 – Familie „Brücke“
    "Mitschnitt": {
        "hp": 10,
        "title": "MITSCHNITT",
        "family": "Brücke",
        "items": [
            ("display", "STATUS", 25.4, 24.5, "", (44.0, 11.0)),
            ("big", "TAIL", 14.0, 44.0, "AUSKLANG"),
            ("big", "GAIN", 36.8, 44.0, "PEGEL"),
            ("button", "REC", 10.0, 62.0, "AUFNAHME"),
            ("light", "REC", 16.4, 62.0, ""),
            ("light", "CLIP", 36.8, 62.0, ""),
            ("in", "L", 8.4, 82.0, "EIN L"),
            ("in", "R", 19.7, 82.0, "EIN R"),
            ("in", "START", 31.1, 82.0, "START"),
            ("in", "STOP", 42.4, 82.0, "STOPP"),
            ("out", "REC", 31.1, 104.0, "LÄUFT"),
            ("out", "DONE", 42.4, 104.0, "FERTIG"),
        ],
        "texts": [("ÜBERSTEUERT", 36.8, 58.4)],
    },
    "Bruecke": {
        "hp": 10,
        "title": "BRÜCKE",
        "family": "Brücke",
        "items": [
            ("display", "TUNER", 25.4, 24.5, "", (44.0, 11.0)),
            ("big", "THRESH", 14.0, 44.0, "SCHWELLE"),
            ("big", "A4", 36.8, 44.0, "STIMMTON"),
            ("button", "AUTO", 10.0, 62.0, "AUTO"),
            ("light", "FLAT", 27.0, 62.0, ""),
            ("light", "OK", 33.0, 62.0, ""),
            ("light", "SHARP", 39.0, 62.0, ""),
            ("in", "AUDIO", 8.4, 82.0, "AUDIO"),
            ("in", "VOCT", 19.7, 82.0, "V/OKT"),
            ("out", "PITCH", 31.1, 82.0, "TON"),
            ("out", "GATE", 42.4, 82.0, "GATE"),
            ("out", "ENV", 8.4, 104.0, "HÜLLE"),
            ("out", "VOCT", 31.1, 104.0, "V/OKT"),
            ("out", "CORR", 42.4, 104.0, "KORR."),
        ],
        "texts": [("TIEF", 27.0, 58.6), ("OK", 33.0, 58.6), ("HOCH", 39.0, 58.6)],
    },
}

MODE_LABELS = ["TP24", "TP12", "BP", "HP"]
MODE_ANGLES = [-135.0, -45.0, 45.0, 135.0]  # Grad, 0 = oben (passt zu minAngle/maxAngle in components.hpp)


def screws(w):
    xs = [7.62] if w < 20 else [7.62, w - 7.62]
    out = []
    for x in xs:
        for y in (3.0, H - 3.0):
            out.append(f'<rect x="{x-2.2:.2f}" y="{y-1.1:.2f}" width="4.4" height="2.2" rx="1.1" fill="#121318"/>')
    return out


def panel_svg(name, spec):
    w = spec["hp"] * HP
    acc = FAMILY_ACCENT[spec.get("family", "Stimme")]
    el = [f'<rect width="{w:.2f}" height="{H}" fill="{BG}"/>']
    if spec["title"]:
        el.append(f'<rect width="{w:.2f}" height="14" fill="{BAND}"/>')
        el.append(f'<rect y="14" width="{w:.2f}" height="0.6" fill="{acc}"/>')
        el.append(text(BOLD, spec["title"], 5.2, w / 2, 11.0, acc))
    # Ausgangs-Felder zuerst (Hintergrund)
    for it in spec["items"]:
        art, _, x, y, label = it[:5]
        if art == "out":
            top = y - (9.6 if label else 5.2)
            el.append(f'<rect x="{x-5.0:.2f}" y="{top:.2f}" width="10" height="{y+5.0-top:.2f}" rx="1.4" fill="{OUTBOX}"/>')
    for hdr, hx in spec.get("header", []):
        el.append(text(SEMI, hdr, 2.3, hx, 19.0, acc if hdr == "AUS" else TEXT))
    for t, tx, ty in spec.get("texts", []):
        el.append(text(SEMI, t, 2.0, tx, ty, DIM))
    for it in spec["items"]:
        art, _, x, y, label = it[:5]
        extra = it[5] if len(it) > 5 else None
        r = SIZE[art] / 2
        if art == "display":
            # Textanzeige: dunkles Feld, Text zeichnet das Modul
            dw, dh = extra
            el.append(f'<rect x="{x-dw/2:.2f}" y="{y-dh/2:.2f}" width="{dw:.2f}" height="{dh:.2f}" rx="1.2" fill="#0b0c10" '
                      f'stroke="{acc}" stroke-opacity="0.35" stroke-width="0.25"/>')
            continue
        if extra == "keyB":
            # schwarze Taste: dunkler Rahmen hinter dem Taster
            el.append(f'<rect x="{x-r-0.7:.2f}" y="{y-r-0.7:.2f}" width="{2*r+1.4:.2f}" height="{2*r+1.4:.2f}" rx="1.6" fill="#0d0e12"/>')
        if extra == "keyW":
            el.append(f'<rect x="{x-r-0.7:.2f}" y="{y-r-0.7:.2f}" width="{2*r+1.4:.2f}" height="{2*r+1.4:.2f}" rx="1.6" fill="#6f6c66"/>')
        if label:
            if art == "button":
                el.append(text(SEMI, label, 2.2, x, y - r - 1.6, TEXT))
            else:
                color = acc if art == "out" else TEXT
                size = 3.0 if art == "big" and len(label) == 1 else 2.3
                el.append(text(SEMI, label, size, x, y - r - 1.6, color))
        if art in ("big", "knob"):
            # Skalenpunkte (min, max)
            for ang in (-150, 150):
                ax = x + (r + 1.0) * math.sin(math.radians(ang))
                ay = y - (r + 1.0) * math.cos(math.radians(ang))
                el.append(f'<circle cx="{ax:.2f}" cy="{ay:.2f}" r="0.35" fill="{DIM}"/>')
        if extra == "modes" or (isinstance(extra, tuple) and extra[0] == "modes"):
            labels, bottom = (MODE_LABELS, "MODUS") if extra == "modes" else (extra[1], extra[2])
            for lab, ang in zip(labels, MODE_ANGLES):
                rr = r + 2.8
                ax = x + rr * math.sin(math.radians(ang))
                ay = y - rr * math.cos(math.radians(ang)) + 0.8
                anchor = "end" if ang < 0 else "start"
                ax += -0.3 if ang < 0 else 0.3
                el.append(text(SEMI, lab, 2.0, ax, ay, TEXT, anchor))
                tx = x + (r + 0.9) * math.sin(math.radians(ang))
                ty = y - (r + 0.9) * math.cos(math.radians(ang))
                el.append(f'<circle cx="{tx:.2f}" cy="{ty:.2f}" r="0.35" fill="{acc}"/>')
            el.append(text(SEMI, bottom, 2.3, x, y + r + 4.2, TEXT))
    # Logo unten
    if spec["hp"] >= 6:
        el.append(text(SEMI, "cleebration", 2.6, w / 2, H - 6.6, DIM))
    else:
        # schmale Blende: senkrechtes Logo + Akzentpunkt
        el.append(text(BOLD, "cleebration", 4.2, w / 2 + 1.5, H / 2 + 22, DIM, "start", rotate=-90))
        el.append(f'<circle cx="{w/2:.2f}" cy="{H/2+28:.2f}" r="1.3" fill="{ACCENT}"/>')
        el.append(f'<rect x="{w/2-0.3:.2f}" y="14" width="0.6" height="{H/2-20:.2f}" fill="{BAND}"/>')
    el += screws(w)
    body = "\n  ".join(e for e in el if e)
    return (f'<?xml version="1.0" encoding="UTF-8"?>\n'
            f'<svg xmlns="http://www.w3.org/2000/svg" width="{w:.2f}mm" height="{H}mm" '
            f'viewBox="0 0 {w:.2f} {H}">\n  {body}\n</svg>\n')


def layout_hpp(name, spec):
    lines = ["// Automatisch erzeugt von tools/gen_panels.py – nicht von Hand ändern.",
             "#pragma once", "", f"namespace layout {{ namespace {name.lower()} {{", "",
             "struct P { float x, y; };",
             f"static const float WIDTH_HP = {spec['hp']};"]
    seen = set()
    for it in spec["items"]:
        art, key, x, y = it[:4]
        if art == "display":
            lines.append(f"static const P {key}_DISPLAY = {{{x:.2f}f, {y:.2f}f}};")
            lines.append(f"static const P {key}_DISPLAY_SIZE = {{{it[5][0]:.2f}f, {it[5][1]:.2f}f}};")
            continue
        cname = f"{key}_{'LIGHT' if art == 'light' else {'in': 'IN', 'out': 'OUT'}.get(art, 'PARAM')}"
        if cname in seen:
            continue
        seen.add(cname)
        lines.append(f"static const P {cname} = {{{x:.2f}f, {y:.2f}f}};")
    lines += ["", "}} // namespace", ""]
    return "\n".join(lines)


def knob_svg(d, cap, ring, line, lw):
    r = d / 2
    return (f'<?xml version="1.0" encoding="UTF-8"?>\n'
            f'<svg xmlns="http://www.w3.org/2000/svg" width="{d}mm" height="{d}mm" viewBox="0 0 {d} {d}">\n'
            f'  <circle cx="{r}" cy="{r}" r="{r}" fill="{ring}"/>\n'
            f'  <circle cx="{r}" cy="{r}" r="{r*0.84:.3f}" fill="{cap}"/>\n'
            f'  <line x1="{r}" y1="{r*0.35:.3f}" x2="{r}" y2="{r*0.9:.3f}" stroke="{line}" stroke-width="{lw}" stroke-linecap="round"/>\n'
            f'</svg>\n')


def components():
    c = {}
    for fam, suf in FAMILY_SUFFIX.items():
        acc = FAMILY_ACCENT[fam]
        c[f"KnobGross{suf}.svg"] = knob_svg(SIZE["big"], "#2c2e37", "#121318", acc, 0.9)
        c[f"Knob{suf}.svg"] = knob_svg(SIZE["knob"], "#2c2e37", "#121318", acc, 0.75)
        d = SIZE["button"]
        for i, fill in enumerate(("#3a3c46", acc)):
            c[f"Taster{i}{suf}.svg"] = (f'<?xml version="1.0" encoding="UTF-8"?>\n'
                                        f'<svg xmlns="http://www.w3.org/2000/svg" width="{d}mm" height="{d}mm" viewBox="0 0 {d} {d}">\n'
                                        f'  <rect width="{d}" height="{d}" rx="1.2" fill="#121318"/>\n'
                                        f'  <rect x="0.6" y="0.6" width="{d-1.2}" height="{d-1.2}" rx="0.9" fill="{fill}"/>\n'
                                        f'</svg>\n')
    c["Trimmer.svg"] = knob_svg(SIZE["trim"], "#5a5c66", "#2a2b31", TEXT, 0.6)
    d = SIZE["in"]
    r = d / 2
    c["Buchse.svg"] = (f'<?xml version="1.0" encoding="UTF-8"?>\n'
                       f'<svg xmlns="http://www.w3.org/2000/svg" width="{d}mm" height="{d}mm" viewBox="0 0 {d} {d}">\n'
                       f'  <circle cx="{r}" cy="{r}" r="{r}" fill="#121318"/>\n'
                       f'  <circle cx="{r}" cy="{r}" r="{r*0.82:.3f}" fill="#c9c6bf"/>\n'
                       f'  <circle cx="{r}" cy="{r}" r="{r*0.6:.3f}" fill="#77746e"/>\n'
                       f'  <circle cx="{r}" cy="{r}" r="{r*0.42:.3f}" fill="#0b0b0e"/>\n'
                       f'</svg>\n')
    return c


def main():
    os.makedirs(os.path.join(ROOT, "res", "components"), exist_ok=True)
    os.makedirs(os.path.join(ROOT, "src", "layout"), exist_ok=True)
    for name, spec in MODULES.items():
        with open(os.path.join(ROOT, "res", f"{name}.svg"), "w") as f:
            f.write(panel_svg(name, spec))
        with open(os.path.join(ROOT, "src", "layout", f"{name}.hpp"), "w") as f:
            f.write(layout_hpp(name, spec))
    for fn, svg in components().items():
        with open(os.path.join(ROOT, "res", "components", fn), "w") as f:
            f.write(svg)
    print("ok:", ", ".join(MODULES))


if __name__ == "__main__":
    sys.exit(main())
