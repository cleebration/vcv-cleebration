#!/usr/bin/env python3
"""Vorschau-PNG: Frontplatte + Bauteile an ihren Positionen (ohne Rack).
Aufruf: python3 tools/preview.py [ausgabe.png]"""
import io
import os
import subprocess
import sys

from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gen_panels as g  # noqa: E402

DPI = 200
PX = DPI / 25.4


def render(path):
    png = subprocess.run(["rsvg-convert", "-d", str(DPI), "-p", str(DPI), path], capture_output=True, check=True).stdout
    return Image.open(io.BytesIO(png)).convert("RGBA")


COMP = {"big": "KnobGross.svg", "knob": "Knob.svg", "trim": "Trimmer.svg", "in": "Buchse.svg",
        "out": "Buchse.svg", "button": "Taster1.svg"}


def module_image(name, spec):
    img = render(os.path.join(g.ROOT, "res", f"{name}.svg"))
    fam = spec.get("family", "Stimme")
    suf = g.FAMILY_SUFFIX[fam]
    acc = g.FAMILY_ACCENT[fam].lstrip("#")
    rgb = tuple(int(acc[i:i + 2], 16) for i in (0, 2, 4))
    for it in spec["items"]:
        art, _, x, y = it[:4]
        if art == "display":
            continue
        if art == "light":
            r = g.SIZE["light"] / 2 * PX
            from PIL import ImageDraw
            d = ImageDraw.Draw(img)
            d.ellipse([x * PX - r, y * PX - r, x * PX + r, y * PX + r], fill=rgb + (255,))
            continue
        fn = COMP[art]
        if art in ("big", "knob", "button"):
            fn = fn.replace(".svg", f"{suf}.svg")
        c = render(os.path.join(g.ROOT, "res", "components", fn))
        img.alpha_composite(c, (int(x * PX - c.width / 2), int(y * PX - c.height / 2)))
    return img


def main():
    out = sys.argv[1] if len(sys.argv) > 1 else "/tmp/preview.png"
    only = sys.argv[2].split(",") if len(sys.argv) > 2 else None
    ims = [module_image(n, s) for n, s in g.MODULES.items() if not only or n in only]
    W = sum(i.width for i in ims) + 12 * (len(ims) + 1)
    H = max(i.height for i in ims) + 24
    canvas = Image.new("RGBA", (W, H), (70, 70, 74, 255))
    x = 12
    for i in ims:
        canvas.alpha_composite(i, (x, 12))
        x += i.width + 12
    canvas.convert("RGB").save(out)
    print(out, canvas.size)


if __name__ == "__main__":
    main()
