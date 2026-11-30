"""Read the PPU dumps tlk_headless writes (TLK_WRAM_DUMP: hl_ppu_<frame>.bin, hl_wram_<frame>.bin)
and decode sprites from them. Used by the RG DS port's HUD notes and mock-ups; nothing here
holds game data."""
import struct
from pathlib import Path

from PIL import Image


class Ppu:
    def __init__(self, path):
        d = Path(path).read_bytes()
        self.vram = d[:0x10000]
        self.cgram = struct.unpack("<256H", d[0x10000:0x10200])
        self.oam = d[0x10200:0x10400]
        self.high = d[0x10400:0x10420]
        self.obsel = d[0x10420]

    def colour(self, i):
        c = self.cgram[i]
        r, g, b = c & 31, c >> 5 & 31, c >> 10 & 31
        return (r << 3 | r >> 2, g << 3 | g >> 2, b << 3 | b >> 2, 255)

    def obj_base(self, name):
        """Byte address in VRAM of sprite name table 0 or 1."""
        base = (self.obsel & 7) << 14
        if name:
            base += ((self.obsel >> 3 & 3) + 1) << 13
        return base & 0xFFFF

    def sizes(self):
        return [(8, 16), (8, 32), (8, 64), (16, 32), (16, 64), (32, 64), (16, 32), (16, 32)][self.obsel >> 5]

    def tile4(self, addr):
        """One 8x8 4bpp tile at a VRAM byte address: 64 colour indices."""
        v = self.vram
        out = []
        for y in range(8):
            p0, p1 = v[(addr + y * 2) & 0xFFFF], v[(addr + y * 2 + 1) & 0xFFFF]
            p2, p3 = v[(addr + 16 + y * 2) & 0xFFFF], v[(addr + 17 + y * 2) & 0xFFFF]
            for x in range(8):
                s = 7 - x
                out.append((p0 >> s & 1) | (p1 >> s & 1) << 1 | (p2 >> s & 1) << 2 | (p3 >> s & 1) << 3)
        return out

    def sprites(self):
        """OAM as dicts: slot, x (signed), y, tile (9 bits), pal, prio, hflip, vflip, size."""
        small, large = self.sizes()
        out = []
        for i in range(128):
            x, y, t, a = self.oam[i * 4:i * 4 + 4]
            hi = self.high[i >> 2] >> (i & 3) * 2 & 3
            if hi & 1:
                x -= 256
            out.append(dict(slot=i, x=x, y=y, tile=t | (a & 1) << 8, pal=a >> 1 & 7, prio=a >> 4 & 3,
                            hflip=bool(a & 0x40), vflip=bool(a & 0x80), size=large if hi & 2 else small))
        return out

    def sprite_image(self, s):
        """One sprite as an RGBA image (colour 0 transparent)."""
        n = s["size"]
        img = Image.new("RGBA", (n, n), (0, 0, 0, 0))
        px = img.load()
        base = self.obj_base(s["tile"] >> 8)
        t = s["tile"] & 0xFF
        cells = n // 8
        for cy in range(cells):
            for cx in range(cells):
                tile = ((t & 0xF0) + (cy << 4) & 0xF0) | ((t & 0x0F) + cx & 0x0F)
                pix = self.tile4(base + tile * 32)
                for y in range(8):
                    for x in range(8):
                        c = pix[y * 8 + x]
                        if not c:
                            continue
                        dx = n - 1 - (cx * 8 + x) if s["hflip"] else cx * 8 + x
                        dy = n - 1 - (cy * 8 + y) if s["vflip"] else cy * 8 + y
                        px[dx, dy] = self.colour(128 + s["pal"] * 16 + c)
        return img

    def draw(self, slots, size=(256, 224)):
        """The given OAM slots composed as the PPU orders them (lower slot on top)."""
        img = Image.new("RGBA", size, (0, 0, 0, 0))
        sp = self.sprites()
        for i in sorted(slots, reverse=True):
            s = sp[i]
            if s["y"] >= 224 and s["y"] < 256 - s["size"]:
                continue
            y = s["y"] + 1 if s["y"] < 224 else s["y"] - 255
            im = self.sprite_image(s)
            img.alpha_composite(im, (max(s["x"], 0), max(y, 0)), (max(-s["x"], 0), max(-y, 0)))
        return img

    def obj_sheet(self, pal=0):
        """Both sprite name tables, 16 tiles a row, in one sprite palette."""
        img = Image.new("RGBA", (128, 256), (0, 0, 0, 255))
        px = img.load()
        for name in range(2):
            base = self.obj_base(name)
            for t in range(256):
                pix = self.tile4(base + t * 32)
                for i, c in enumerate(pix):
                    if c:
                        px[(t & 15) * 8 + i % 8, name * 128 + (t >> 4) * 8 + i // 8] = self.colour(128 + pal * 16 + c)
        return img


def wram(path):
    return Path(path).read_bytes()
