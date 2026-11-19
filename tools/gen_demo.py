#!/usr/bin/env python3
"""Erzeugt die Demo-Patches in demo/:
  Erste Stimme.vcv     – spielbarer Synth aus Stufe 1 (MIDI-Keyboard)
  Takt und Schritte.vcv – Stufe 2: spielt nach dem Laden von selbst (Takt → Schritte → Leiter → Stimme)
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
