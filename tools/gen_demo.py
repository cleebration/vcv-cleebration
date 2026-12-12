#!/usr/bin/env python3
"""Erzeugt die Demo-Patches in demo/:
  Erste Stimme.vcv     – spielbarer Synth aus Stufe 1 (MIDI-Keyboard)
  Takt und Schritte.vcv – Stufe 2: spielt nach dem Laden von selbst (Takt → Schritte → Leiter → Stimme)
  Ein Trigger – ein Stück.vcv – Stufe 3: START am Dirigenten spielt ein ganzes Tango-Stück und hört von selbst auf
  Tango-Quartett.vcv – Stufe 4: wie Stufe 3, mit zwei Bandoneons (Balg), Kontrabass (Saite), Echo und Raum
  Tango-Quartett mit Mitschnitt.vcv – Stufe 5: nimmt das Stück automatisch als WAV auf; Brücke als Stimmgerät
Rack 2 lädt .vcv-Dateien, die mit '{' beginnen, direkt als patch.json."""
import json
import os

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
V = "2.6.4"
ORANGE, GRAU, WEISS = "#f29e38", "#8f8b83", "#e8e4dc"


def mod(i, plugin, model, x, params=None):
    return {"id": i, "plugin": plugin, "model": model, "version": V if plugin == "Core" else "2.0.0",
            "params": [{"id": k, "value": v} for k, v in (params or {}).items()], "pos": [x, 0]}


# Parameter-IDs wie in src/*.cpp
TON = {"FREQ": 0, "FINE": 1, "MORPH": 2, "PW": 3, "FM_AMT": 4, "PWM_AMT": 5, "MORPH_AMT": 6}
SIEB = {"FREQ": 0, "RES": 1, "DRIVE": 2, "MODE": 3, "FM_AMT": 4, "RES_AMT": 5}
BOGEN = {"A": 0, "D": 1, "S": 2, "R": 3, "LOOP": 4}
PEGEL = {"LEVEL1": 0, "LEVEL2": 1, "LEVEL3": 2, "LEVEL4": 3, "MASTER": 4}

modules = [
    mod(1, "Core", "MIDIToCVInterface", 0),
    mod(2, "Cleebration", "Ton", 9, {TON["MORPH"]: 2.0, TON["PW"]: 0.5}),
    mod(3, "Cleebration", "Sieb", 19, {SIEB["FREQ"]: 0.42, SIEB["RES"]: 0.35, SIEB["DRIVE"]: 0.2,
                                        SIEB["MODE"]: 0.0, SIEB["FM_AMT"]: 0.35}),
    mod(4, "Cleebration", "Bogen", 27, {BOGEN["A"]: 0.1, BOGEN["D"]: 0.45, BOGEN["S"]: 0.4, BOGEN["R"]: 0.5}),
    mod(5, "Cleebration", "Pegel", 33, {PEGEL["LEVEL1"]: 1.0, PEGEL["MASTER"]: 0.8}),
    mod(6, "Core", "AudioInterface2", 42),
    mod(7, "Cleebration", "Blende", 52),
]
# Ausgangs-/Eingangs-IDs
cables = [
    # MIDI-CV: 0 Tonhöhe, 1 Gate
    (1, 0, 2, 0, WEISS),   # Tonhöhe → Ton V/OKT
    (1, 1, 4, 0, GRAU),    # Gate → Bogen GATE
    (2, 4, 3, 0, ORANGE),  # Ton MIX → Sieb EIN
    (1, 0, 3, 1, WEISS),   # Tonhöhe → Sieb V/OKT (Filter folgt der Tonhöhe)
    (4, 0, 3, 2, GRAU),    # Bogen HÜLLE → Sieb FM
    (4, 0, 5, 4, GRAU),    # Bogen HÜLLE → Pegel CV1 (Pegel-IDs: IN1..4 = 0..3, CV1..4 = 4..7)
    (3, 0, 5, 0, ORANGE),  # Sieb AUS → Pegel EIN 1
    (5, 4, 6, 0, ORANGE),  # Pegel MIX → Audio links (rechts folgt automatisch)
]

def write(name, modules, cables):
    patch = {
        "version": V,
        "zoom": 1.0,
        "gridOffset": [-1.0, -0.2],
        "modules": modules,
        "cables": [{"id": i + 1, "outputModuleId": o, "outputId": oi, "inputModuleId": im, "inputId": ii, "color": c}
                   for i, (o, oi, im, ii, c) in enumerate(cables)],
    }
    os.makedirs(os.path.join(ROOT, "demo"), exist_ok=True)
    out = os.path.join(ROOT, "demo", name)
    with open(out, "w") as f:
        json.dump(patch, f, indent=1, ensure_ascii=False)
    print(out)


write("Erste Stimme.vcv", modules, cables)

# ---------------------------------------------------------------- Stufe 2: Takt und Schritte
TUERKIS = "#5cc8b8"
TAKT = {"BPM": 0, "SWING": 1, "RUN": 2, "RESET": 3, "RATIO1": 4, "RATIO2": 5, "RATIO3": 6, "RATIO4": 7}
WELLE = {"RATE": 0, "MORPH": 1, "UNI": 2, "RATE_AMT": 3, "MORPH_AMT": 4}
SCHRITTE = {**{f"CV{i+1}": i for i in range(8)}, **{f"GATE{i+1}": 8 + i for i in range(8)},
            "LENGTH": 16, "DIR": 17, "RANGE": 18}
LEITER = {**{f"NOTE{n}": n for n in range(12)}, "SCALE": 12, "ROOT": 13}

# Melodie (Knopf 0..1 bei BEREICH 2 V → 0–2 Oktaven); Leiter macht A-Moll-Pentatonik daraus
melodie = [0.0, 0.25, 0.30, 0.125, 0.42, 0.30, 0.60, 0.21]
gates = [1, 1, 0, 1, 1, 0, 1, 1]
penta_a_moll = [0, 2, 4, 7, 9]  # C D E G A
schritte_params = {SCHRITTE[f"CV{i+1}"]: v for i, v in enumerate(melodie)}
schritte_params.update({SCHRITTE[f"GATE{i+1}"]: g for i, g in enumerate(gates)})
schritte_params.update({SCHRITTE["LENGTH"]: 8, SCHRITTE["DIR"]: 0, SCHRITTE["RANGE"]: 1})
leiter_params = {LEITER[f"NOTE{n}"]: (1.0 if n in penta_a_moll else 0.0) for n in range(12)}
leiter_params.update({LEITER["SCALE"]: 6, LEITER["ROOT"]: 9})

m2 = [
    mod(1, "Cleebration", "Takt", 0, {TAKT["BPM"]: 104.0, TAKT["SWING"]: 0.35, TAKT["RUN"]: 1.0,
                                       TAKT["RATIO1"]: 7, TAKT["RATIO2"]: 5, TAKT["RATIO3"]: 3, TAKT["RATIO4"]: 0}),
    mod(2, "Cleebration", "Schritte", 10, schritte_params),
    mod(3, "Cleebration", "Leiter", 26, leiter_params),
    mod(4, "Cleebration", "Welle", 34, {WELLE["RATE"]: -3.0, WELLE["MORPH"]: 0.0, WELLE["UNI"]: 0.0}),
    mod(5, "Cleebration", "Ton", 44, {TON["FREQ"]: -1.0, TON["MORPH"]: 1.6, TON["MORPH_AMT"]: 0.5}),
    mod(6, "Cleebration", "Sieb", 54, {SIEB["FREQ"]: 0.38, SIEB["RES"]: 0.45, SIEB["DRIVE"]: 0.25,
                                        SIEB["MODE"]: 0.0, SIEB["FM_AMT"]: 0.4}),
    mod(7, "Cleebration", "Bogen", 62, {BOGEN["A"]: 0.05, BOGEN["D"]: 0.35, BOGEN["S"]: 0.25, BOGEN["R"]: 0.35}),
    mod(8, "Cleebration", "Pegel", 68, {PEGEL["LEVEL1"]: 1.0, PEGEL["MASTER"]: 1.0}),
    mod(9, "Core", "AudioInterface2", 76),
]
# Leiter merkt sich die geladene Skala (sonst würden die Tasten beim Laden neu gesetzt)
m2[2]["data"] = {"lastScale": 6, "lastRoot": 9}
c2 = [
    # Takt-Ausgänge: 0..3 = Ausgang 1..4, 4 TAKT, 5 BPM, 6 RESET, 7 LÄUFT
    (1, 0, 2, 0, TUERKIS),  # Takt Ausgang 1 (×2 = Achtel) → Schritte TAKT
    (1, 6, 2, 1, GRAU),     # Takt RESET → Schritte RESET
    (1, 4, 4, 2, TUERKIS),  # Takt (Viertel) → Welle TAKT (Welle folgt dem Tempo)
    (2, 0, 3, 0, WEISS),    # Schritte CV → Leiter EIN
    (3, 0, 5, 0, WEISS),    # Leiter AUS → Ton V/OKT
    (3, 0, 6, 1, WEISS),    # Leiter AUS → Sieb V/OKT
    (2, 1, 7, 0, GRAU),     # Schritte GATE → Bogen GATE
    (4, 4, 5, 4, TUERKIS),  # Welle → Ton FORM
    (5, 4, 6, 0, ORANGE),   # Ton MIX → Sieb EIN
    (7, 0, 6, 2, GRAU),     # Bogen HÜLLE → Sieb FM
    (7, 0, 8, 4, GRAU),     # Bogen HÜLLE → Pegel CV1
    (6, 0, 8, 0, ORANGE),   # Sieb AUS → Pegel EIN 1
    (8, 4, 9, 0, ORANGE),   # Pegel MIX → Audio
]
write("Takt und Schritte.vcv", m2, c2)

# ---------------------------------------------------------------- Stufe 3: Ein Trigger – ein Stück
FLIEDER = "#c79bf2"
DIRIGENT = {"START": 0, "STOP": 1, "FORM": 2, "PROG": 3, "KEY": 4, "BARS": 5, "PASSES": 6, "WALTZ": 7}
TANGO = {"PATTERN": 0, "VAR": 1}
ZUFALL = {"LOCK": 0, "JUMP": 1, "DENSITY": 2, "LENGTH": 3, "RANGE": 4, "SCALE": 5, "ROOT": 6, "NEW": 7}
AKKORD = {"TYPE": 0, "INV": 1, "FOUR": 2, "WIDE": 3, "DIA": 4, "MINOR": 5, "KEY": 6}


def at(m, x, row):
    m["pos"] = [x, row]
    return m


m3 = [
    # Reihe 0: Steuerung + Komposition
    at(mod(1, "Cleebration", "Takt", 0, {TAKT["BPM"]: 116.0, TAKT["SWING"]: 0.0, TAKT["RUN"]: 1.0,
                                          TAKT["RATIO1"]: 9, TAKT["RATIO2"]: 6, TAKT["RATIO3"]: 3, TAKT["RATIO4"]: 0}), 0, 0),
    at(mod(2, "Cleebration", "Dirigent", 0, {DIRIGENT["FORM"]: 0, DIRIGENT["PROG"]: 0, DIRIGENT["KEY"]: 9,
                                              DIRIGENT["BARS"]: 1, DIRIGENT["PASSES"]: 1, DIRIGENT["WALTZ"]: 0}), 10, 0),
    at(mod(3, "Cleebration", "Tango", 0, {TANGO["PATTERN"]: 0, TANGO["VAR"]: 0.25}), 22, 0),
    at(mod(4, "Cleebration", "Zufall", 0, {ZUFALL["LOCK"]: 0.85, ZUFALL["JUMP"]: 0.3, ZUFALL["DENSITY"]: 0.0,
                                            ZUFALL["LENGTH"]: 8, ZUFALL["RANGE"]: 2, ZUFALL["SCALE"]: 3, ZUFALL["ROOT"]: 9}), 32, 0),
    at(mod(5, "Cleebration", "Akkord", 0, {AKKORD["TYPE"]: 1, AKKORD["INV"]: 1, AKKORD["FOUR"]: 1, AKKORD["WIDE"]: 0,
                                            AKKORD["DIA"]: 1, AKKORD["MINOR"]: 1, AKKORD["KEY"]: 9}), 44, 0),
    at(mod(15, "Core", "Notes", 0), 54, 0),
    # Reihe 1: drei Stimmen + Mischpult
    at(mod(6, "Cleebration", "Ton", 0, {TON["FREQ"]: -1.0, TON["MORPH"]: 2.0}), 0, 1),              # Akkorde
    at(mod(9, "Cleebration", "Bogen", 0, {BOGEN["A"]: 0.06, BOGEN["D"]: 0.3, BOGEN["S"]: 0.25, BOGEN["R"]: 0.3}), 10, 1),
    at(mod(12, "Cleebration", "Sieb", 0, {SIEB["FREQ"]: 0.45, SIEB["RES"]: 0.2, SIEB["DRIVE"]: 0.1, SIEB["MODE"]: 0.0,
                                           SIEB["FM_AMT"]: 0.3}), 16, 1),
    at(mod(7, "Cleebration", "Ton", 0, {TON["FREQ"]: 0.0, TON["MORPH"]: 0.8}), 24, 1),               # Melodie
    at(mod(10, "Cleebration", "Bogen", 0, {BOGEN["A"]: 0.03, BOGEN["D"]: 0.3, BOGEN["S"]: 0.4, BOGEN["R"]: 0.3}), 34, 1),
    at(mod(8, "Cleebration", "Ton", 0, {TON["FREQ"]: -2.0, TON["MORPH"]: 1.0}), 40, 1),              # Bass
    at(mod(11, "Cleebration", "Bogen", 0, {BOGEN["A"]: 0.01, BOGEN["D"]: 0.35, BOGEN["S"]: 0.3, BOGEN["R"]: 0.2}), 50, 1),
    at(mod(13, "Cleebration", "Pegel", 0, {PEGEL["LEVEL1"]: 0.8, PEGEL["LEVEL2"]: 0.6, PEGEL["LEVEL3"]: 0.9,
                                            PEGEL["MASTER"]: 0.8}), 56, 1),
    at(mod(14, "Core", "AudioInterface2", 0), 64, 1),
]
m3[5]["data"] = {"text": "EIN TRIGGER – EIN STÜCK\n\nDrück START am Dirigenten.\n\nDer Dirigent spielt ein Tango-Stück in a-Moll "
                          "(Form A A B A, 2 Durchläufe) und hört am Schluss von selbst auf.\n\nTango = Rhythmus, Zufall = Melodie, "
                          "Akkord = Harmonien. Zufall → NEU würfelt eine neue Melodie."}
c3 = [
    (1, 0, 2, 0, FLIEDER),   # Takt Ausgang 1 (×4 = 16tel) → Dirigent TAKT
    (2, 0, 3, 0, FLIEDER),   # Dirigent TAKT (nur solange das Stück läuft) → Tango TAKT
    (2, 0, 4, 0, FLIEDER),   # → Zufall TAKT
    (2, 2, 3, 1, GRAU),      # Dirigent RESET → Tango RESET
    (2, 2, 4, 1, GRAU),      # → Zufall RESET
    (2, 5, 5, 0, WEISS),     # Dirigent GRUND → Akkord GRUND
    (2, 5, 8, 0, WEISS),     # → Bass-Ton V/OKT
    (2, 6, 5, 3, GRAU),      # Dirigent MOLL → Akkord MOLL
    (2, 9, 4, 5, FLIEDER),   # Dirigent INTENS → Zufall DICHTE
    (5, 4, 6, 0, WEISS),     # Akkord ALLE (polyfon) → Akkord-Ton V/OKT
    (4, 0, 7, 0, WEISS),     # Zufall CV → Melodie-Ton V/OKT
    (3, 2, 9, 0, GRAU),      # Tango AKKORD → Bogen (Akkorde)
    (4, 1, 10, 0, GRAU),     # Zufall GATE → Bogen (Melodie)
    (3, 0, 11, 0, GRAU),     # Tango BASS → Bogen (Bass)
    (6, 4, 12, 0, ORANGE),   # Akkord-Ton MIX → Sieb
    (9, 0, 12, 2, GRAU),     # Bogen (Akkorde) → Sieb FM
    (7, 1, 13, 0, ORANGE),   # Melodie-Ton DREI → Pegel 1
    (10, 0, 13, 4, GRAU),    # Bogen (Melodie) → Pegel CV1
    (12, 0, 13, 1, ORANGE),  # Sieb → Pegel 2
    (9, 0, 13, 5, GRAU),     # Bogen (Akkorde) → Pegel CV2
    (8, 1, 13, 2, ORANGE),   # Bass-Ton DREI → Pegel 3
    (11, 0, 13, 6, GRAU),    # Bogen (Bass) → Pegel CV3
    (13, 4, 14, 0, ORANGE),  # Pegel MIX → Audio links
    (13, 4, 14, 1, ORANGE),  # Pegel MIX → Audio rechts
]
write("Ein Trigger – ein Stück.vcv", m3, c3)

# ---------------------------------------------------------------- Stufe 4: Tango-Quartett
KORALLE = "#ef8a6d"
BALG = {"REG": 0, "PRESS": 1, "COLOR": 2, "OCT": 3, "TREM": 4, "ATTACK": 5, "BODY": 6}
SAITE = {"DECAY": 0, "BRIGHT": 1, "OCT": 2, "POS": 3, "BODY": 4, "BOW": 5}
ECHO = {"TIME": 0, "FB": 1, "COLOR": 2, "MIX": 3, "PING": 4}
RAUM = {"SIZE": 0, "DECAY": 1, "DAMP": 2, "PRE": 3, "WIDTH": 4, "MIX": 5}

m4 = [
    at(mod(1, "Cleebration", "Takt", 0, {TAKT["BPM"]: 116.0, TAKT["SWING"]: 0.0, TAKT["RUN"]: 1.0,
                                          TAKT["RATIO1"]: 9, TAKT["RATIO2"]: 6, TAKT["RATIO3"]: 3, TAKT["RATIO4"]: 0}), 0, 0),
    at(mod(2, "Cleebration", "Dirigent", 0, {DIRIGENT["FORM"]: 0, DIRIGENT["PROG"]: 0, DIRIGENT["KEY"]: 9,
                                              DIRIGENT["BARS"]: 1, DIRIGENT["PASSES"]: 1, DIRIGENT["WALTZ"]: 0}), 10, 0),
    at(mod(3, "Cleebration", "Tango", 0, {TANGO["PATTERN"]: 0, TANGO["VAR"]: 0.25}), 22, 0),
    at(mod(4, "Cleebration", "Zufall", 0, {ZUFALL["LOCK"]: 0.85, ZUFALL["JUMP"]: 0.3, ZUFALL["DENSITY"]: 0.0,
                                            ZUFALL["LENGTH"]: 8, ZUFALL["RANGE"]: 2, ZUFALL["SCALE"]: 3, ZUFALL["ROOT"]: 9}), 32, 0),
    at(mod(5, "Cleebration", "Akkord", 0, {AKKORD["TYPE"]: 1, AKKORD["INV"]: 1, AKKORD["FOUR"]: 1, AKKORD["WIDE"]: 0,
                                            AKKORD["DIA"]: 1, AKKORD["MINOR"]: 1, AKKORD["KEY"]: 9}), 44, 0),
    at(mod(15, "Core", "Notes", 0), 54, 0),
    at(mod(6, "Cleebration", "Balg", 0, {BALG["REG"]: 0, BALG["PRESS"]: 0.85, BALG["COLOR"]: 0.6, BALG["OCT"]: -1,
                                          BALG["TREM"]: 0.0, BALG["ATTACK"]: 0.3, BALG["BODY"]: 0.5}), 0, 1),   # Melodie: Bandoneon
    at(mod(7, "Cleebration", "Balg", 0, {BALG["REG"]: 1, BALG["PRESS"]: 0.7, BALG["COLOR"]: 0.4, BALG["OCT"]: 0,
                                          BALG["TREM"]: 0.0, BALG["ATTACK"]: 0.15, BALG["BODY"]: 0.6}), 12, 1),  # Akkorde: Bandoneon 8'+16'
    at(mod(8, "Cleebration", "Saite", 0, {SAITE["DECAY"]: 0.35, SAITE["BRIGHT"]: 0.35, SAITE["OCT"]: -3, SAITE["POS"]: 0.18,
                                           SAITE["BODY"]: 0.6, SAITE["BOW"]: 0.0}), 24, 1),                      # Kontrabass
    at(mod(13, "Cleebration", "Pegel", 0, {PEGEL["LEVEL1"]: 0.85, PEGEL["LEVEL2"]: 0.75, PEGEL["LEVEL3"]: 1.0,
                                            PEGEL["MASTER"]: 1.0}), 34, 1),
    at(mod(9, "Cleebration", "Echo", 0, {ECHO["TIME"]: 4 / 9, ECHO["FB"]: 0.3, ECHO["COLOR"]: 0.4, ECHO["MIX"]: 0.18,
                                          ECHO["PING"]: 1.0}), 42, 1),
    at(mod(10, "Cleebration", "Raum", 0, {RAUM["SIZE"]: 0.6, RAUM["DECAY"]: 0.5, RAUM["DAMP"]: 0.45, RAUM["PRE"]: 0.1,
                                           RAUM["WIDTH"]: 1.0, RAUM["MIX"]: 0.25}), 50, 1),
    at(mod(14, "Core", "AudioInterface2", 0), 60, 1),
]
m4[5]["data"] = {"text": "TANGO-QUARTETT\n\nDrück START am Dirigenten.\n\nZwei Bandoneons (Balg: Melodie und Akkorde) und ein "
                          "Kontrabass (Saite) spielen ein Tango-Stück in a-Moll, mit Echo und Raum. Es hört von selbst auf.\n\n"
                          "Zufall → NEU würfelt eine neue Melodie."}
c4 = [
    (1, 0, 2, 0, FLIEDER),   # Takt ×4 → Dirigent TAKT
    (1, 4, 9, 2, KORALLE),   # Takt (Viertel) → Echo TAKT
    (2, 0, 3, 0, FLIEDER),   # Dirigent TAKT → Tango
    (2, 0, 4, 0, FLIEDER),   # → Zufall
    (2, 2, 3, 1, GRAU),      # Dirigent RESET → Tango
    (2, 2, 4, 1, GRAU),      # → Zufall
    (2, 5, 5, 0, WEISS),     # Dirigent GRUND → Akkord
    (2, 5, 8, 0, WEISS),     # → Saite V/OKT (Kontrabass)
    (2, 6, 5, 3, GRAU),      # Dirigent MOLL → Akkord
    (2, 9, 4, 5, FLIEDER),   # Dirigent INTENS → Zufall DICHTE
    (4, 0, 6, 0, WEISS),     # Zufall CV → Balg (Melodie) V/OKT
    (4, 1, 6, 1, GRAU),      # Zufall GATE → Balg (Melodie) GATE
    (5, 4, 7, 0, WEISS),     # Akkord ALLE → Balg (Akkorde) V/OKT
    (3, 2, 7, 1, GRAU),      # Tango AKKORD → Balg (Akkorde) GATE
    (3, 0, 8, 1, GRAU),      # Tango BASS → Saite ZUPFEN
    (6, 0, 13, 0, KORALLE),  # Balg (Melodie) → Pegel 1
    (7, 0, 13, 1, KORALLE),  # Balg (Akkorde) → Pegel 2
    (8, 0, 13, 2, KORALLE),  # Saite → Pegel 3
    (13, 4, 9, 0, ORANGE),   # Pegel MIX → Echo
    (9, 0, 10, 0, KORALLE),  # Echo L → Raum L
    (9, 1, 10, 1, KORALLE),  # Echo R → Raum R
    (10, 0, 14, 0, ORANGE),  # Raum L → Audio links
    (10, 1, 14, 1, ORANGE),  # Raum R → Audio rechts
]
write("Tango-Quartett.vcv", m4, c4)

# ---------------------------------------------------------------- Stufe 5: Tango-Quartett mit Mitschnitt
# Wie Stufe 4, dazu Mitschnitt (startet mit START am Dirigenten, hört 4 s nach dem Schluss auf) und Brücke als
# Stimmgerät an der Melodie. Mitschnitt-Ordner: Umgebungsvariable MITSCHNITT_ORDNER (sonst Rack-Standard).
MITSCHNITT = {"TAIL": 0, "GAIN": 1, "REC": 2}
BRUECKE = {"THRESH": 0, "A4": 1, "AUTO": 2}
import copy
m5 = copy.deepcopy(m4)
for m in m5:
    if m["id"] == 14:
        m["pos"] = [70, 1]
    if m["id"] == 15:
        m["data"] = {"text": "TANGO-QUARTETT MIT MITSCHNITT\n\nDrück START am Dirigenten.\n\nDas Stück wird automatisch als WAV "
                             "aufgenommen (Mitschnitt, 4 s Ausklang) und landet im Mitschnitt-Ordner (Rechtsklick auf Mitschnitt).\n\n"
                             "Die Brücke zeigt als Stimmgerät, welchen Ton die Melodie gerade spielt."}
m5.append(at(mod(16, "Cleebration", "Mitschnitt", 0, {MITSCHNITT["TAIL"]: 4.0, MITSCHNITT["GAIN"]: 1.0}), 60, 1))
m5.append(at(mod(17, "Cleebration", "Bruecke", 0, {BRUECKE["THRESH"]: -40.0, BRUECKE["A4"]: 440.0, BRUECKE["AUTO"]: 0.0}), 64, 0))
if os.environ.get("MITSCHNITT_ORDNER"):
    m5[-2]["data"] = {"ordner": os.environ["MITSCHNITT_ORDNER"]}
BLAU = "#6fa8f2"
c5 = c4 + [
    (10, 0, 16, 0, BLAU),   # Raum L → Mitschnitt L
    (10, 1, 16, 1, BLAU),   # Raum R → Mitschnitt R
    (2, 1, 16, 2, BLAU),    # Dirigent LÄUFT → Mitschnitt START (Gate: Aufnahme solange das Stück läuft)
    (6, 0, 17, 0, BLAU),    # Balg (Melodie) → Brücke AUDIO (Stimmgerät)
]
write("Tango-Quartett mit Mitschnitt.vcv", m5, c5)
