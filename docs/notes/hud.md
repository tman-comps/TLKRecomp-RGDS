# The HUD: where it lives, how it is drawn, how to hide it

Found on 30 Nov 2026 by running the desktop build (`build/tlk_headless`) on the play tapes and
reading its memory. Every line marked **run** was confirmed that way; the method is at the end.
Addresses are SNES addresses; in the runner `g_ram[x]` is `$7E0000 + x`.

## Summary

- The HUD is **sprites only**. No background layer is involved (BG3 is off in levels).
- Three things are shown: a **roar meter** (top left), a **health meter** (top right) and
  **lives** (bottom left: Simba's head and one digit). There are no text labels.
- Health, roar and lives are three plain values in work RAM.
- Hiding it needs no change to the game: leave the HUD's sprites out while the picture is drawn.
  A working version is in `runner/tlk_game.c`, off by default.

## Values in memory

| Value | Address | Size | Range seen | Confirmed |
| --- | --- | --- | --- | --- |
| Health | `$7E2004` | byte | 0 to 4 | **run**: correlation 0.996 with the lit pixels of the right-hand meter over 351 samples of level 1; 4 at a level start, drops by 1 per hit, 0 at death |
| Health when full | `$7FFFAC` | byte | 4 | **run** (reads 4); meaning from the devlog (`$C00201` refills health from it) |
| Roar | `$7E2002` | byte | 0 to 16 | **run**: correlation 0.96 with the left-hand meter; rises by 1 about every 32 frames, stops at 16, and drops back to 0 (the tape roars at random; which drops are a roar and which a hit was not separated) |
| Lives | `$7FFFAA` | byte | 8 down to 0 | **run**: 8 to 7 at each death on six levels; already used by the project's RAM log |
| Level | `$7FFF9E` | byte | 0 to 9 levels, 10 to 13 bonus stages, `$0E` title | **run**; already documented in `tools/re/level_select.md` |

In Stampede (level 3) the roar meter is not drawn and `$7E2002` keeps counting past 16 (52 seen),
so the bottom screen should show no roar meter there.

Not found: what the health meter looks like with more than 4 units (the game raises the maximum
when Simba eats certain bugs). No tape reached that.

## How it is drawn

Sprites are 16x16 and 8x8 (`OBSEL = $03`). All HUD sprites use **sprite palette 0** (CGRAM
128 to 143), **priority 3**, no flips, and 16x16 tiles from the **second sprite name table**.

| Piece | OAM slots | Tiles | Sprite position | Pixels actually drawn | Confirmed |
| --- | --- | --- | --- | --- | --- |
| Lives: head | 0 to 3 | `$1E0 $1E2 $1E4 $1E6` | (8,188) cub, (4,187) adult | 23x31 at (8,188) | **run**, 7 levels |
| Lives: digit | 4 | `$1CE` | (32,200) | 14x16 at (32,200) | **run** |
| Health meter | first free slots after 4 | `$1E8 $1EA $1EC` | (208,14); (208,24) in Stampede | 22x14 at (213,14) | **run** |
| Roar meter | next slots | `$1C6 $1C8 $1CA $1CC` | (16,14) | 22x14 at (21,14) | **run** |
| Level name | after the HUD | `$000` to `$028`, first name table | per level | one 16x16 letter per sprite | **run**, levels 0, 1, 2, 4 |

- Slots 0 to 4 are reserved for lives in every level. The two meters are ordinary objects with the
  "screen-fixed" bit, so their slots move (5 to 11 at rest, 14 to 24 while other objects are in
  front of them in the list). Identify them by tile, not by slot.
- The level name ("THE PRIDELANDS", "ROAR AT MONKEYS", ...) is drawn the same way for the first
  seconds of a level, in a yellow hand-lettered font, one sprite per letter. Only that level's
  letters are loaded, so it is a picture of the name, not a general font.

## Graphics and palette

| Graphic | Where the pixels come from | Confirmed |
| --- | --- | --- |
| Meter frames and bars | Composed by the game in work RAM, roar from `$7E2030`, health from `$7E2230` (4bpp tiles; the buffers' full extent was not measured), then copied to VRAM. The pieces are stored uncompressed in the ROM near file offset `$40600` | **run**: VRAM tile bytes found at those RAM addresses and at ROM `$4061F`, `$4075F`, `$407FF` |
| Lives digit | Uncompressed 4bpp in the ROM near file offset `$5FE33`, a 16x16 digit set | **run**: VRAM bytes found at `$5FE33` and `$5FE73` |
| Simba's head (cub) | Uncompressed 4bpp in the ROM at file offset `$2F8928` | **run**. The adult head's offset was not looked up |
| Palette | Sprite palette 0. The same 16 colours on levels 0, 3, 5 and 9: `218C 3F7F 1EFB 0277 01F7 0173 016F 00EB 7CE0 7DE0 7F60 0260 6F7B 00FF 03FF 1C07` (BGR555) | **run** |

For the bottom screen the simplest source is the live PPU: copy the HUD sprites' tiles from VRAM
and palette 0 from CGRAM each frame. The game has already built the right meter picture, the
right digit and the right head (cub or adult), so nothing has to be re-implemented and the two
screens cannot disagree. Reading the three RAM values is then only needed for layout decisions,
such as dropping the roar meter in Stampede.

## Hiding it on the top screen

Three ways were considered.

| Way | Verdict |
| --- | --- |
| Turn off a layer | Not possible. The HUD shares the sprite layer with Simba and every enemy |
| Skip the game's HUD draw routine | Changes game code, and the bottom screen would lose its source |
| **Leave the HUD's sprites out when the picture is drawn** | Chosen. Presentation only |

The picture is rasterised in one call after the game's frame has run (`TlkDrawPpuFrame` in
`runner/tlk_game.c`). When `g_tlk_hide_hud` is set, that function moves every HUD sprite's Y to
240 in the PPU's sprite table, draws, and puts the values back. The game never sees it: work RAM,
the game's own sprite buffer and savestates are untouched. `TLK_HIDE_HUD=1` turns it on for a
headless run; Phase 4 adds the menu row that sets the same variable.

A sprite counts as HUD when it has palette 0, priority 3, no flips and one of the twelve tiles in
the table above, and the level is 0 to 9. The level test matters: the bonus stages draw their
countdown timer with tiles `$1C6 $1C8`, and without the test the timer disappeared.

**Confirmed by running**

| Check | Result |
| --- | --- |
| 14 level tapes (random input), the pause, game-over and attract tapes, 5000 frames each, hide on against off | Work RAM hash identical on all 17 |
| Same runs, a frame compared every 100 frames | Levels 0 to 9: the only pixels that differ are the three HUD rectangles in the table above. Bonus stages 10 to 13: no difference |
| Hide off against the build before the change | Same frame and work RAM hashes |
| Looked at: Pride Lands, Stampede, Pride Rock | HUD gone, nothing else missing |

Not checked: the end-of-level and ending sequences with the HUD hidden, and whether any object
outside the HUD ever uses those twelve tiles at priority 3 in a level. None did in 85,000 frames.

`TLK_HIDE_HUD=2` leaves out every sprite. It exists to capture scenery for the mock-ups.

## How to repeat this

```bash
R="roms/Lion King, The (USA).sfc"
# frames and memory at chosen frames: hl_wram_<f>.bin (work RAM) and hl_ppu_<f>.bin
# (VRAM, CGRAM, OAM, high OAM, OBSEL) land in TLK_WRAM_DIR
TLK_WRAM_DUMP=1800,2600 TLK_WRAM_DIR=work/hud build/tlk_headless --rom "$R" \
    --input build/playtapes/l00_random.tape --frames 2600 --dump-png work/hud/f.png
```

`tools/rgds/snesgfx.py` reads the dumps: the sprite list, any sprite as an image, the sprite
tile sheet. `tools/rgds/make_mockups.py` builds the mock-ups from them. `work/` is git-ignored.
