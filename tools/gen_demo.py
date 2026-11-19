#!/usr/bin/env python3
"""Erzeugt presets/../demo/Erste Stimme.vcv – ein spielbarer Synth aus Stufe 1.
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
patch = {
    "version": V,
    "zoom": 1.0,
    "gridOffset": [-1.0, -0.2],
    "modules": modules,
    "cables": [{"id": i + 1, "outputModuleId": o, "outputId": oi, "inputModuleId": im, "inputId": ii, "color": c}
               for i, (o, oi, im, ii, c) in enumerate(cables)],
}
os.makedirs(os.path.join(ROOT, "demo"), exist_ok=True)
out = os.path.join(ROOT, "demo", "Erste Stimme.vcv")
with open(out, "w") as f:
    json.dump(patch, f, indent=1, ensure_ascii=False)
print(out)
