#!/usr/bin/env python3
"""Build host/preview.c against the firmware's UI code and lay its frames out
as docs/design/m2-screens.png (3x nearest-neighbour, true panel colours).
Fails if any screen draws in the outermost two pixels (text running off).
docs/design/m0-screens.png and m1-screens.png are the records of earlier
milestones and are not rebuilt."""
import subprocess
import sys
import tempfile
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parent.parent
UI = ROOT / "app" / "src" / "ui"
SRC = ROOT / "app" / "src"
OUT = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / "docs" / "design" / "m2-screens.png"

LABELS = {
    "01_splash": ("SPLASH", "first 1.5 s after boot"),
    "02_face": ("WATCH FACE", "linked, synced 2 min ago"),
    "03_face_away_charging": ("FACE · PHONE AWAY", "bonded, not connected; charging"),
    "04_face_first_boot": ("FACE · FIRST BOOT", "no time yet, nothing paired"),
    "05_pair_confirm": ("PAIRING", "press if it matches the iphone"),
    "06_pair_wait": ("PAIRING · CONFIRMED", "waiting for the iphone"),
    "07_pair_done": ("PAIRED", "shown for a few seconds"),
    "08_pair_failed": ("NOT PAIRED", "codes rejected, timeout, cancel"),
    "09_pair_just_works": ("PAIRING · NO CODE", "phone without a display"),
    "10_status": ("STATUS", "two short presses from the face"),
    "11_status_old_pairing": ("STATUS · OLD PAIRING", "iphone still has espruino's bond"),
    "12_face_old_pairing": ("FACE · RE-PAIR", "encryption failed: see status"),
    "13_system": ("SYSTEM", "three presses from the face"),
    "14_hold": ("HOLD", "held 1.5 s; release to turn off"),
    "15_reboot": ("REBOOTING", "held 5 s"),
    "16_off": ("TURNING OFF", "then the panel blanks"),
    "17_face_messages": ("FACE · MESSAGES", "unread count in the top slot"),
    "18_card_message": ("NOTIFICATION", "press: next · press twice: clear"),
    "19_card_long": ("NOTIFICATION · LONG", "subtitle, folded quotes, emoji dropped"),
    "20_call": ("INCOMING CALL", "press: answer · twice: decline"),
    "21_call_number": ("CALL · NUMBER", "no contact name"),
    "22_inbox": ("INBOX", "a page after the face; twice: read"),
    "23_inbox_not_linked": ("INBOX · NOT LINKED", "no iphone connection"),
}

with tempfile.TemporaryDirectory() as tmp:
    exe = Path(tmp) / "preview"
    subprocess.run(
        ["cc", "-std=c11", "-Wall", "-Wextra", "-Werror", "-O1", f"-I{UI}", f"-I{SRC}",
         str(ROOT / "host" / "preview.c"), str(UI / "screens.c"), str(UI / "gfx.c"),
         str(UI / "fonts.c"), str(UI / "caltime.c"), str(SRC / "inbox.c"), "-o", str(exe)],
        check=True,
    )
    edge_check = subprocess.run([str(exe), tmp]).returncode
    frames = sorted(Path(tmp).glob("*.ppm"))

    S, cols, gap, pad = 3, 4, 56, 56
    dep = ImageFont.truetype(str(ROOT / "fonts" / "DepartureMono-Regular.otf"), 22)
    anton = ImageFont.truetype(str(ROOT / "fonts" / "Anton-Regular.ttf"), 44)
    cw, ch = 176 * S, 176 * S + 80
    rows = (len(frames) + cols - 1) // cols
    W = pad * 2 + cols * cw + (cols - 1) * gap
    H = 150 + rows * ch + (rows - 1) * gap + pad
    sheet = Image.new("RGB", (W, H), (0, 0, 0))
    d = ImageDraw.Draw(sheet)
    d.text((pad, 40), "JMC OS · M2 SCREENS", font=anton, fill=(245, 77, 39))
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
    if edge_check:
        sys.exit("some screens draw at the edge (see above)")
