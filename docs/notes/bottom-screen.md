# The bottom screen, as built

Built on 1 Dec 2026, ahead of the first run on a handheld (the owner's call). Everything here
was run and looked at on a PC, on the desktop build and on the ARM64 build under qemu-user.
**Nothing here has run on the device.** What only the device can show is listed at the end.

Pictures, from the desktop build (committed with the owner's agreement, 1 Dec 2026):

| File in `screenshots/` | Shows |
| --- | --- |
| `both-level.png` | Both screens in level 1: the top without its HUD, the bottom with it |
| `both-title.png` | Both screens on the title |
| `both-settings.png` | The paused game on top, the settings on the bottom |
| `settings-pages.png` | All eight settings pages, at 2x |
| `bottom-all-levels.png` | The bottom screen in each of the ten levels, at 1x |

## What it does

| Moment | Top screen | Bottom screen |
| --- | --- | --- |
| In a level (0 to 9) | The game, without its HUD | Mock-up 3: ROAR and HEALTH with their meters at 2x, the level's name, Simba's head and the lives digit at 2x, over the level's own scenery |
| Stampede | Same | Same, with no roar meter (the game has none there) |
| Title, the game's menus, cutscenes, game over, bonus stages | The game, untouched | The title's Pride Rock picture |
| Select+Start | The paused game, nothing drawn over it | The settings |

The bottom picture is 256x192 and is shown at the largest whole multiple that fits: exactly 4x
on the 1024x768 panel, never smoothed. Checked: every pixel of the 1024x768 window is a
uniform 4x4 block.

## Where each graphic comes from

Nothing is drawn by hand and no game data is in the repository. All of it is read from the
running game or from your ROM at run time.

| Graphic | Source |
| --- | --- |
| Meters, head, digit | The HUD's own sprites, decoded each frame from the PPU's VRAM and sprite palette 0. The bottom screen shows exactly what the game would have drawn, including the cub or adult head |
| ROAR, HEALTH, the settings titles | The game's 16x16 hand lettering: 38 glyphs (A to Z, 0 to 9, `?`, `'`), uncompressed 4bpp in the ROM from file offset `$2888EF`, `$80` bytes each |
| Level name | The game's own name sprites, recognised by matching their tiles against that lettering, and taken once the letters have stopped moving (they fly in). Kept for the level. If the name was never seen (a game resumed inside a level), the same wording is set from a short table |
| Scenery behind the HUD | The PPU's own field drawn once more with every sprite left out, at the first lit frame the HUD is on screen. Rows 16 to 207 of it |
| Pride Rock picture | The same sprite-less draw at the title, taken when the field is fully lit and not the logos. The clean one (before the copyright lines appear) is preferred. Saved as `tlk_ds_idle.bin` beside the settings, because a game resumed from the autosave never passes the title |
| Settings rows | The options screen's 8x8 font: 2bpp, ASCII `$20` to `$5A`, uncompressed in the ROM from file offset `$04024F` |

## Settings

| Key in `tlk_sdl.ini` | Values | Meaning |
| --- | --- | --- |
| `bottom_screen` | `off`, `auto`, `window` | `auto` opens the bottom screen on a second display when there is one. `window` opens it as an ordinary window, to look at on a PC. Needs `opengl = 0`. Packaged: `auto` |
| `top_hud` | `0`, `1` | `1` keeps health, roar and lives on the top screen as well. Packaged: `0`. In the menu: Display, "HUD on the top screen" |

With a bottom screen, Select+Start opens the settings there: a list of sections, then a
section's rows. D-pad moves and changes values, A selects, B goes back, Start closes. They are
the same rows, values and actions as TLKRecomp's menu, drawn differently. Left out on the
handheld: window scale, fullscreen, menu dimming, shader, HD Mode 7, widescreen, the touch pad
rows and the About links. Without a bottom screen (every other build) TLKRecomp's own menu is
unchanged.

## How it is put together

| File | Role |
| --- | --- |
| `runner/tlk_ds.c`, `tlk_ds.h` | New. The 256x192 picture and the settings' look and movement. No SDL in it, so `tlk_headless --ds-png` can dump it |
| `runner/tlk_game.c` | The sprite hide used for both the top screen and the sprite-less draws |
| `runner/sdl_main.c` | The second window, the two ini keys, the menu row, and routing the menu to the bottom screen when there is one |

Presentation only. The module reads the PPU and work RAM and writes neither.

## Checked on the PC

| Check | Result |
| --- | --- |
| Level 1, 2600 frames, headless, bottom screen on against off | Same picture and work RAM hashes |
| Player with `bottom_screen = window` against `off`, 2300 frames | Same work RAM hash. The top picture differs only by the hidden HUD |
| All ten levels, looked at | Each has its scenery, its name, the right head; Stampede has no roar meter |
| ARM64 player under qemu, both windows dumped (before the settings were added) | Byte-identical to the desktop build's two windows |
| Cost | About 0.1 ms a frame on the PC (4000 frames: 6.9 s without, 7.3 s with) |
| Settings: every section page opened and looked at, desktop build | All eight pages draw |
| TLKRecomp's menu self-test (no bottom screen) | PASS |
| All gates on the final code: 70 play tapes and four speedruns against the interpreter, ARM64 against desktop on 70 tapes, unit tests | All pass, with the same hashes as before the bottom screen existed (`docs/devlog.md`, task DS) |

To look at it yourself on a PC:

```bash
# both windows, in a folder holding your ROM
printf 'opengl = 0\nbottom_screen = window\n' > tlk_sdl.ini
/path/to/build/tlk_sdl

# the bottom picture alone, no window
build/tlk_headless --rom "roms/Lion King, The (USA).sfc" --input build/playtapes/l00_random.tape \
    --frames 2600 --ds-png bottom.png

# both windows as PNG, and the settings (section 1 is Display)
SDL_VIDEO_DRIVER=dummy /path/to/build/tlk_sdl --no-pace --frames 2400 \
    --input build/playtapes/l00_random.tape --dump-window top.png --dump-bottom bottom.png
SDL_VIDEO_DRIVER=dummy /path/to/build/tlk_sdl --no-pace --frames 2400 \
    --input build/playtapes/l00_random.tape --menu-at 2300 --menu-page 1 \
    --dump-window top.png --dump-bottom settings.png
```

## Not known until it runs on the device

- Whether SDL3's KMSDRM driver gives two displays and lets one window open on each. If the
  second cannot open, the game carries on with the top screen alone and says so in `log.txt`.
  If opening it breaks the first, set `bottom_screen = off`.
- Which panel SDL calls the "other" display. The launcher makes the top one display 0 by name.
- Whether presenting to two panels costs frame rate. The bottom one is only redrawn when it
  changes (a meter moves, a life is lost) and once a second.
- Whether the panel's touchscreen sends events that disturb anything. Touch is not used.

## Known gaps

- The settings were driven by a test option, not by a real pad. The pad path is the same code
  TLKRecomp's menu uses, but no button was pressed by hand.
- Changing a button binding works with a pad press; the row labels still name keyboard keys too,
  as in TLKRecomp's menu.
- A level's scenery is taken once, at its start. It is a still picture, not the live level.
- The bonus stages' counter and timer stay on the top screen (owner's decision).
- Health above 4 units has not been seen. The meter is copied from the game, so it should
  follow whatever the game draws.
- The very first start shows a black bottom screen during the company logos, until the title
  appears. After that the picture is kept.
