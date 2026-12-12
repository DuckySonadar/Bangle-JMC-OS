#!/usr/bin/env python3
"""Build host/preview.c against the firmware's UI code and lay its frames out
as docs/design/m0-screens.png (3x nearest-neighbour, true panel colours)."""
import subprocess
import sys
import tempfile
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parent.parent
UI = ROOT / "app" / "src" / "ui"
OUT = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / "docs" / "design" / "m0-screens.png"

LABELS = {
    "1_splash": ("SPLASH", "first 1.5 s after boot"),
    "2_heartbeat": ("HEARTBEAT", "uptime, battery, presses, reset"),
    "3_heartbeat_charging": ("HEARTBEAT · CHARGING", "past an hour: hours/minutes"),
    "4_diagnostics": ("SYSTEM", "short press flips to this"),
    "5_hold": ("HOLD TO REBOOT", "button held 1.5 s+"),
    "6_rebooting": ("REBOOTING", "held 5 s: reset within 5 s more"),
}

with tempfile.TemporaryDirectory() as tmp:
    exe = Path(tmp) / "preview"
    subprocess.run(
        ["cc", "-std=c11", "-Wall", "-Wextra", "-Werror", "-O1", f"-I{UI}",
         str(ROOT / "host" / "preview.c"), str(UI / "screens.c"), str(UI / "gfx.c"),
         str(UI / "fonts.c"), "-o", str(exe)],
        check=True,
    )
    subprocess.run([str(exe), tmp], check=True)
    frames = sorted(Path(tmp).glob("*.ppm"))

    S, cols, gap, pad = 3, 3, 56, 56
    dep = ImageFont.truetype(str(ROOT / "fonts" / "DepartureMono-Regular.otf"), 22)
    anton = ImageFont.truetype(str(ROOT / "fonts" / "Anton-Regular.ttf"), 44)
    cw, ch = 176 * S, 176 * S + 80
    rows = (len(frames) + cols - 1) // cols
    W = pad * 2 + cols * cw + (cols - 1) * gap
    H = 150 + rows * ch + (rows - 1) * gap + pad
    sheet = Image.new("RGB", (W, H), (0, 0, 0))
    d = ImageDraw.Draw(sheet)
    d.text((pad, 40), "JMC OS · M0 SCREENS", font=anton, fill=(245, 77, 39))
    d.text((pad, 98), "RENDERED BY THE FIRMWARE'S OWN DRAWING CODE · 176x176 · SHOWN 3X",
           font=dep, fill=(138, 138, 138))
    for i, f in enumerate(frames):
        im = Image.open(f).convert("RGB").resize((176 * S, 176 * S), Image.NEAREST)
        x = pad + (i % cols) * (cw + gap)
        y = 150 + (i // cols) * (ch + gap)
        sheet.paste(im, (x, y))
        d.rectangle([x - 1, y - 1, x + 176 * S, y + 176 * S], outline=(40, 40, 40))
        title, note = LABELS.get(f.stem, (f.stem, ""))
        d.text((x, y + 176 * S + 16), title, font=dep, fill=(255, 255, 255))
        d.text((x, y + 176 * S + 46), note.upper(), font=dep, fill=(138, 138, 138))
    OUT.parent.mkdir(parents=True, exist_ok=True)
    sheet.save(OUT)
    print(OUT)
