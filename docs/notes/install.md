# Installing on the RG DS Plus (BananaOS)

**Not yet run on a handheld.** This session had no device. The package was built, and the ARM64
program was run under emulation on a PC (qemu-user), where it passes the tapes and draws a
1024x768 picture in 4:3. Whether it starts on the device, how fast it runs and whether sound
works are the Phase 2 check still open: see "To check on the device".

The game is on the top screen; health, roar and lives are on the bottom one, and so are the
settings (bottom-screen.md). To run the top screen alone, set `bottom_screen = off` in
`tlk_sdl.ini`.

## Build

```bash
git submodule update --init
python3 scripts/generate_snesrecomp.py --rom "roms/Lion King, The (USA).sfc"
scripts/build_rgds.sh
```

Needs `gcc-aarch64-linux-gnu`, `g++-aarch64-linux-gnu`, `cmake`, `ninja-build`, `curl`,
`dpkg-deb`, `xz-utils`, `zip`, Python 3 and Rust's `cargo` (the generator builds a small
analyser). The script unpacks arm64 development files from Ubuntu packages into
`build-rgds/sysroot`, builds SDL 3.4.10 into `build-rgds/sdl3`, builds the game in
`build-rgds/game` and writes `dist/`. On 4 cores the game takes about 30 minutes the first time.
`build*/`, `generated/`, `dist/` and `roms/` are git-ignored.

## What is in `dist/`

| File | What it is |
| --- | --- |
| `The Lion King DS.sh` | Launcher, from `packaging/bananaos/` |
| `README.txt` | Short install text, from `packaging/bananaos/` |
| `lionking-ds/lionking.ds` | The game: `tlk_sdl` for ARM64, SDL3 linked in |
| `lionking-ds/tlk_sdl.ini.default` | Packaged settings, from `packaging/bananaos/tlk_sdl.ini` |
| `lionking-ds/assets/fonts/LatoLatin-Regular.ttf` | The settings menu's font |
| `lionking-ds/LICENSE-*.txt` | Licences of SDL3, Dear ImGui, the font and the project |
| `lionking-ds-<commit>.zip` | All of the above |

**Do not share the zip.** `lionking.ds` contains the game's program, translated from your ROM. It
is for your own handheld only. The ROM's graphics and sound are not in it; it reads them from the
ROM file at run time.

## Where the files go on the SD card

The ports folder is `ports` on the card, `/roms/ports` on the device. PortMaster must be
installed (BananaOS Store): the launcher uses its `control.txt`, as the Zelda 3 port's does.

```
ports/
  The Lion King DS.sh                 launcher, must stay executable
  lionking-ds/
    lionking.ds                       the game
    Lion King, The (USA).sfc          YOU add this: your own ROM
    tlk_sdl.ini.default               packaged settings; never changed by the game
    tlk_sdl.ini                       made from the default on the first start, then yours
    assets/fonts/LatoLatin-Regular.ttf
    tlk_autosave.state  .json  .png   written by the game; resumed on the next start
    tlk_slot1.state ... tlk_slot4.state   save states made in the menu
    tlk_practice_boot.state           made on a start from the title, used by Level select
    tlk_ds_idle.bin                   the bottom screen's Pride Rock picture, kept from the title
    last_session.rec                  input recording of a run started from the title
    log.txt                           written on every run
```

1. Unzip `lionking-ds-<commit>.zip` into `ports/`.
2. Copy your ROM into `ports/lionking-ds/`. Any name ending `.sfc` or `.smc` works; the game
   checks the contents. It must be the USA version, 3 MiB, no header, SHA-256
   `457abe634e0a8be03e29513a3dca8f3e9d0ddc6bf97d8931f2316094260f3712`.
3. Start **The Lion King DS** from the ports list.

If it does not start, read `ports/lionking-ds/log.txt`.

## Settings and saves

- **Menu:** Select+Start. It appears on the bottom screen; the top shows the paused game. D-pad
  moves and changes values, A selects, B goes back, Start closes. Display, sound, button mapping,
  save states, level select and Quit are there. Every change is saved to `tlk_sdl.ini` at once.
- **Packaged defaults:** fullscreen, `aspect = 4:3`, `opengl = 0`, `smooth = 0`, vsync on,
  48 kHz sound, widescreen off, touch pad off, an autosave every 60 seconds,
  `bottom_screen = auto`, `top_hud = 0`.
- **Saves:** the game has no battery save. The autosave is written every minute of play inside a
  level and on quitting, and the launcher loads it on the next start. Delete
  `tlk_autosave.state` to start from the title. Four save-state slots are in the menu.
- **Updating:** unzip a newer package over the folder. `tlk_sdl.ini` and the saves are not in
  the zip, so they are kept. A save state from an older build cannot be read by a newer one: the
  game says so and starts a new game. To go back to the packaged settings, delete `tlk_sdl.ini`.

## How the launcher differs from the Zelda 3 port's

The Zelda port uses BananaOS's own SDL2, which has the firmware's two-panel code. This game needs
SDL3, which BananaOS does not have, so the binary carries SDL3 and the launcher sets:

| Variable | Why |
| --- | --- |
| `SDL_VIDEO_DRIVER=kmsdrm` | Draw straight to the panel through DRM and OpenGL ES |
| `SDL_VIDEO_DISPLAY_PRIORITY=DSI-2` | The top panel's connector becomes display 0. Replaces BananaOS's SDL2-only `SDL_KMSDRM_FIRST`. `BANANA_TOP` overrides the name, as in BananaOS |
| `SDL_KMSDRM_REQUIRE_DRM_MASTER=0` | Same as BananaOS's `run-port` sets for SDL2 |
| `SDL_AUDIO_DRIVER=alsa` | BananaOS has ALSA and no sound server |
| `SDL_GAMECONTROLLERCONFIG` | PortMaster's mapping for the built-in pad; SDL3 reads the same variable |

BananaOS's `run-port` switches the bottom panel's backlight off for every port, so the launcher
turns it back on with the same three lines the Zelda 3 DS launcher uses (`one-panel`).

## What the binary needs from the device

| Check | Result |
| --- | --- |
| Architecture | aarch64 PIE, dynamically linked |
| Libraries it is linked to | `libc.so.6`, `libm.so.6`, `ld-linux-aarch64.so.1`. Nothing else: SDL3 and the C++ runtime are inside |
| Newest glibc symbol | 2.38. BananaOS 0.5.3.6 is built with Buildroot 2026.02 and Bootlin's "glibc stable" toolchain; its glibc version was not read off a device |
| Libraries SDL3 opens at run time | `libdrm.so.2`, `libgbm.so.1`, `libEGL.so.1`, `libGLESv2.so.2`, `libasound.so.2`, `libudev.so.1` (optional). BananaOS builds libdrm, Mesa Panfrost (EGL, GLES, GBM) and alsa-lib |
| OpenGL | None needed. The desktop OpenGL presenter is compiled in but cannot start on the device; ten GL calls it names are linked as empty stand-ins (`cmake/rgds_gl_stub.c`) |
| SDL drivers in the binary | video: `kmsdrm offscreen dummy evdev`; audio: `alsa disk dummy` (`lionking.ds --list-drivers`) |
| Memory | 45 MiB peak on the desktop build with no window; expect more with a GPU context, far below 1 GB |

## To check on the device

- [ ] It starts and shows the title on the **top** panel. If the picture is on the bottom panel,
      the connector name is wrong: try `BANANA_TOP=DSI-1` in the launcher
- [ ] The picture fills the panel edge to edge, no bars
- [ ] The bottom panel lights up and shows the Pride Rock picture, then the HUD inside a level
- [ ] Health, roar and lives on the bottom follow the game; the top screen has no HUD
- [ ] Select+Start shows the settings on the bottom panel, and they work with the pad
- [ ] If the bottom panel stays dark or the game does not start: set `bottom_screen = off`, try again, and send `log.txt` from both tries
- [ ] Full speed: no slow music, no stutter. On quitting, `log.txt` ends with `fps=`, `audio_underruns=` and `late_resyncs=`
- [ ] Sound plays
- [ ] The pad works
- [ ] Quit from the menu returns to BananaOS, and the next start resumes the level
- [ ] Try `smooth = 1` against `smooth = 0` while the screen scrolls up and down; say which looks better
- [ ] Write down the BananaOS version

If it does not start, the most useful thing to send back is `log.txt`. Likely causes, in order:
SDL3's KMSDRM not getting the display from the BananaOS menu, a missing run-time library, glibc
older than 2.38. If the picture is slow, `SDL_RENDER_DRIVER=opengles2` (or `software`) in the
launcher picks the renderer by hand.
