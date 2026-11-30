#!/usr/bin/env python3
"""Bottom-screen mock-ups for the RG DS port: 256x192, saved at exactly 4x (1024x768).

Every graphic comes from the running game: sprites decoded from PPU dumps and
frames written by tlk_headless from your own ROM. Nothing is drawn by hand
except flat boxes and lines in colours taken from the HUD's own palette.

Make the inputs first (from the repository root, ROM in roms/):

  R="roms/Lion King, The (USA).sfc"; A=work/art; mkdir -p $A/d00
  build/tlk_headless --rom "$R" --frames 500 --dump-png $A/priderock.png
  TLK_HIDE_HUD=2 build/tlk_headless --rom "$R" --input build/playtapes/l00_idle.tape \\
      --frames 1560 --dump-png $A/scenery00.png
  TLK_WRAM_DUMP=1560 TLK_WRAM_DIR=$A/d00 build/tlk_headless --rom "$R" \\
      --input build/playtapes/l00_idle.tape --frames 1560
  mkdir -p $A/d01; TLK_WRAM_DUMP=1560 TLK_WRAM_DIR=$A/d01 build/tlk_headless --rom "$R" \\
      --input build/playtapes/l01_idle.tape --frames 1560
  TLK_WRAM_DUMP=3690 TLK_WRAM_DIR=$A/d00 build/tlk_headless --rom "$R" \\
      --input build/playtapes/l00_random.tape --frames 3690

usage: tools/rgds/make_mockups.py [ART_DIR] [OUT_DIR]
"""
import sys
from pathlib import Path

from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parent))
from snesgfx import Ppu  # noqa: E402

W, H, SCALE = 256, 192, 4
ROAR = (0x1C6, 0x1C8, 0x1CA, 0x1CC)
HEALTH = (0x1E8, 0x1EA, 0x1EC)
HEAD = (0x1E0, 0x1E2, 0x1E4, 0x1E6)
DIGIT = (0x1CE,)


def piece(ppu, pick):
    """The sprites pick() accepts, composed and cropped to what is drawn."""
    slots = [s["slot"] for s in ppu.sprites() if pick(s) and not 224 <= s["y"] < 240]
    img = ppu.draw(slots)
    return img.crop(img.getbbox())


def by_tiles(tiles):
    return lambda s: s["tile"] in tiles and s["pal"] == 0 and s["prio"] == 3


def times(img, n):
    return img.resize((img.width * n, img.height * n), Image.NEAREST)


def box(canvas, x, y, w, h, border, fill=(0, 0, 0, 255), bw=2):
    canvas.paste(border, (x, y, x + w, y + h))
    canvas.paste(fill, (x + bw, y + bw, x + w - bw, y + h - bw))


def put(canvas, img, x, y):
    canvas.alpha_composite(img, (x, y))


def centre(canvas, img, x, y, w, h):
    put(canvas, img, x + (w - img.width) // 2, y + (h - img.height) // 2)


def backdrop(path, top=16):
    """Rows top..top+191 of a 256x224 frame."""
    return Image.open(path).convert("RGBA").crop((0, top, W, top + H))


def name_letters(ppu, text):
    """The level-name sprites, one 16x16 letter each, paired with the name's letters in
    reading order: {letter: image cropped to its ink}."""
    sp = [s for s in ppu.sprites() if s["tile"] < 0x40 and s["pal"] == 0 and s["prio"] == 3 and s["y"] < 100]
    sp.sort(key=lambda s: (s["y"], s["x"]))
    assert len(sp) == len(text), (len(sp), text)
    out = {}
    for s, ch in zip(sp, text):
        img = ppu.sprite_image(s)
        out.setdefault(ch, img.crop((img.getbbox()[0], 0, img.getbbox()[2], 16)))
    return out


def word(letters, text, gap=1):
    """A word set from those letters, close together."""
    imgs = [letters[ch] for ch in text]
    img = Image.new("RGBA", (sum(i.width for i in imgs) + gap * (len(imgs) - 1), 16), (0, 0, 0, 0))
    x = 0
    for i in imgs:
        img.alpha_composite(i, (x, 0))
        x += i.width + gap
    return img.crop(img.getbbox())


def main():
    art = Path(sys.argv[1] if len(sys.argv) > 1 else "work/art")
    out = Path(sys.argv[2] if len(sys.argv) > 2 else "docs/notes/mockups")
    out.mkdir(parents=True, exist_ok=True)
    start = Ppu(art / "d00/hl_ppu_1560.bin")   # level start: name on screen, health 4 of 4
    later = Ppu(art / "d00/hl_ppu_3690.bin")   # roar meter full
    # Labels: the game has no ROAR or HEALTH text, so they are set from its level-name
    # lettering, which two level names between them can spell.
    letters = name_letters(Ppu(art / "d01/hl_ppu_1560.bin"), "ROARATMONKEYS")
    letters.update(name_letters(start, "THEPRIDELANDS"))
    name = piece(start, lambda s: s["tile"] < 0x40 and s["pal"] == 0 and s["prio"] == 3 and s["y"] < 100)
    head, digit = piece(start, by_tiles(HEAD)), piece(start, by_tiles(DIGIT))
    health, roar = piece(start, by_tiles(HEALTH)), piece(later, by_tiles(ROAR))
    # Colours from the HUD's own sprite palette: the meter frame's purple, the digit's gold.
    purple = max(health.getcolors(), key=lambda c: c[0] if c[1][3] else 0)[1]
    gold = max(digit.getcolors(), key=lambda c: c[0] if c[1][3] else 0)[1]
    black = (0, 0, 0, 255)
    pride, scenery = backdrop(art / "priderock.png"), backdrop(art / "scenery00.png")
    pride_high = backdrop(art / "priderock.png", 32)   # the ledge clear of the band
    shots = {}

    # 1. Band: Pride Rock fills the screen; one black band holds the three values.
    c = pride_high.copy()
    put(c, name, (W - name.width) // 2, 16)
    c.paste(gold, (0, 136, W, 138))
    c.paste(black, (0, 138, W, H))
    centre(c, head, 8, 138, 32, 54)
    put(c, digit, 44, 138 + (54 - digit.height) // 2)
    centre(c, times(roar, 2), 80, 138, 80, 54)
    centre(c, times(health, 2), 168, 138, 80, 54)
    shots["mockup-1-band"] = c

    # 2. Panels: the level's scenery behind black boxes with 2 px frames, as on the Zelda port.
    c = scenery.copy()
    box(c, 8, 8, 240, 32, gold)
    centre(c, name, 8, 8, 240, 32)
    box(c, 8, 128, 72, 56, purple)
    centre(c, head, 12, 128, 36, 56)
    put(c, digit, 52, 128 + (56 - digit.height) // 2)
    box(c, 88, 128, 160, 56, purple)
    centre(c, times(roar, 2), 88, 128, 80, 56)
    centre(c, times(health, 2), 168, 128, 80, 56)
    shots["mockup-2-panels"] = c

    # 3. Open: no boxes. The game's own corner arrangement, twice the size, on the scenery,
    # each meter named above it in the level-name lettering.
    c = scenery.copy()
    lr, lh = word(letters, "ROAR"), word(letters, "HEALTH")
    # Two columns of the same width, mirrored about the middle; label and meter centred in each.
    col = max(lr.width, lh.width) + (max(lr.width, lh.width) & 1)
    for x, label, meter in ((16, lr, roar), (W - 16 - col, lh, health)):
        put(c, label, x + (col - label.width) // 2, 8)
        put(c, times(meter, 2), x + (col - meter.width * 2) // 2, 28)
    put(c, name, (W - name.width) // 2, 72)
    put(c, times(head, 2), 8, H - 8 - head.height * 2)
    put(c, times(digit, 2), 8 + head.width * 2 + 4, H - 8 - digit.height * 2)
    shots["mockup-3-open"] = c

    # Idle (title, menus, cutscenes, game over): the title's Pride Rock picture alone.
    shots["idle"] = pride.copy()

    for stem, img in shots.items():
        assert img.size == (W, H)
        times(img, SCALE).convert("RGB").save(out / f"{stem}.png")
        print(out / f"{stem}.png")


if __name__ == "__main__":
    main()
