# What carries over from the Zelda 3 port

Read on 30 Nov 2026: `tman-comps/Zelda3RDS` at `cec2f54` (its `docs/notes/`, `scripts/build.sh`,
`packaging/bananaos/`, `overlay/`), and BananaOS 0.5.3.6 (`JorreFog/BananaLinux` at `54123092`:
`buildroot/patches/sdl2/`, `system/rootfs/usr/libexec/banana/run-port` and `one-panel`, the
defconfigs). Nothing here was run on a handheld. The Zelda port's own README says the same of
itself: "Nothing has been run on a device". So its display path is read from code, not proven.

## The three findings that change the brief

1. **The Zelda port does not open the two panels itself. BananaOS's patched SDL2 does.**
   The Zelda binary opens one ordinary 2048x768 SDL2 window. The launcher sets
   `SDL_VIDEODRIVER=evdev SDL_BANANA_PANELS=side SDL_BANANA_TOP=DSI-2`, and the system
   `libSDL2` (BananaOS patches `0001-banana-panels` and `0002-banana-zero-copy-panels`) shows the
   left half on the top panel and the right half on the bottom one through raw DRM. That code is
   in the firmware's SDL2, not in the Zelda repository.
2. **BananaOS has no SDL3.** The firmware builds SDL2 2.32 only. TLKRecomp needs SDL3, so the
   port carries its own SDL3 (static, in the binary), and the `SDL_BANANA_*` variables mean
   nothing to it.
3. **Stock SDL3 can do the job without a patch.** Its KMSDRM driver lists each connector as a
   display named after it (`DSI-1`, `DSI-2`), and `SDL_VIDEO_DISPLAY_PRIORITY=DSI-2` makes the top
   panel display 0. That replaces BananaOS's `SDL_KMSDRM_FIRST`. For Phase 4 the same driver gives
   two displays, so the plan is one fullscreen window per panel instead of one 2048x768 window.
   Read from SDL 3.4.10 source (`src/video/kmsdrm/SDL_kmsdrmvideo.c:1286`, `:1376`). Untested
   on the device.

## Reuse

| From the Zelda port | How it is used here |
| --- | --- |
| Package shape: `<Name>.sh` launcher beside a `<name>/` folder, zipped, unzipped into `ports/` | Same: `The Lion King DS.sh` + `lionking-ds/` |
| Launcher skeleton: PortMaster `control.txt`, `mod_BananaOS.txt`, `get_controls`, `chmod +x`, `tee log.txt`, `$GPTOKEYB`, tty reset | Copied line for line |
| Settings shipped as `*.ini.default`, copied on first start only, so updates keep the player's settings | Same: `tlk_sdl.ini.default` to `tlk_sdl.ini` |
| Saves and settings beside the game in the port folder | Same; TLKRecomp already writes its ini and states to the working directory |
| arm64 cross build on Ubuntu 24.04 with `aarch64-linux-gnu-gcc`, and arm64 libraries unpacked from `.deb` files into a private sysroot (no multiarch on the host) | Same method, `scripts/build_rgds.sh`. The package list is longer (DRM, GBM, EGL, GLES, ALSA, udev) because SDL3 is built here |
| glibc floor check on the finished binary | Same check, in install.md |
| Bottom screen authored at 256x192 in a plain ARGB buffer, integer blits only, uploaded as one texture and shown at exactly 4x nearest | Same design for Phase 4 |
| Look: a tiled backdrop from the game, black boxes with a 2 px coloured border, every glyph and icon decoded from the game's own tiles, aligned to 8 px | Same rules for the mock-ups |
| Idle picture when no level is running | Same |
| HUD off on the top screen by default once it is on the bottom, one setting to restore it | Same; a row in the existing settings menu |
| A headless screenshot script so each step is checked against pictures | TLKRecomp already has `--dump-png` and `--dump-window` |
| Design from running the stock build first, then mock-ups, then wiring | Same order |

## Has to change

| Topic | Zelda 3 port | This port | Why |
| --- | --- | --- | --- |
| SDL | System SDL2, dynamically linked, patched by BananaOS | Own SDL3 3.4.10, static | Firmware has no SDL3 |
| Video driver | `SDL_VIDEODRIVER=evdev` + `SDL_BANANA_PANELS=side` (BananaOS's driver, software frames to DRM) | `SDL_VIDEO_DRIVER=kmsdrm`, OpenGL ES through Mesa Panfrost | The BananaOS variables are SDL2-only |
| Which panel is the top | `SDL_BANANA_TOP=DSI-2` | `SDL_VIDEO_DISPLAY_PRIORITY=DSI-2` | Stock SDL3 hint |
| Two panels (Phase 4) | One 2048x768 window, split by the firmware | Two fullscreen windows, one per KMSDRM display, or one renderer per panel | No firmware help for SDL3. Fallback if SDL3 cannot drive both: port BananaOS's 300-line raw DRM presenter into the runner |
| Bottom backlight | Launcher calls `one_panel_dark top; one_panel_restore` to turn the bottom panel back on | Not needed yet: `run-port` already leaves the bottom panel dark for one-panel ports. Phase 4 adds the same two lines | Phase 2 uses the top panel only |
| Renderer | `OutputMethod = SDL-Software` | `opengl = 0`: SDL_Renderer on OpenGL ES 2 | Desktop OpenGL 3.3 does not exist on the device. SDL software rendering stays as a fallback (`SDL_RENDER_DRIVER=software`) |
| Top-screen fit | 192 lines at 4x, camera patched | The game's own 4:3 option: 256x224 to 1024x768 | Decisions table. No camera changes |
| Engine changes | Overlay + `patches/engine.patch` over a submodule | In-tree: this repository is TLKRecomp. New files where possible | Owner's decision of 30 Nov 2026, see below |
| Game state | Named C variables (`link_x_coord`, save block copy) | WRAM addresses (`$7E2004` health, `$7FFFAA` lives) and OAM | Recompiled code has addresses, not names |
| HUD source | BG3 tilemap the engine builds each frame | Sprites: OAM slots 0-4 and two screen-fixed objects | See hud.md |
| Hide HUD | One hunk in the NMI handler blanks 165 BG3 tiles | Drop the HUD's sprites when the top picture is drawn; game untouched | See hud.md |
| Settings | Bottom-screen touch rows, own `.cfg` | The existing Dear ImGui menu (Select+Start), `tlk_sdl.ini` | No touch in version 1; the menu already works with buttons |
| Save data | `saves/sram.dat` | No battery save in this game: save states and an autosave | |
| Touch | Bottom half of the window | None | Decisions table |
| Assets file | `zelda3_assets.dat`, made from the ROM, copied by the player | The ROM itself, copied by the player and checked by SHA-256 at start | TLKRecomp reads graphics from the ROM at run time |

## Differences from the brief, noted and carried on

- **Base.** The brief says to add `kinduff/TLKRecomp` as a submodule under `upstream/`. This
  repository already is TLKRecomp, and it is 44 commits ahead of the public `main` (`3e5e202`):
  the Android (ARM64) port, the settings menu drawn through SDL_Renderer without OpenGL, save
  states and the autosave. The owner chose on 30 Nov 2026 to build on this tree in place. So
  there is no `upstream/` folder; "keep changes out of `upstream/`" becomes "add new files, and
  touch existing TLKRecomp files only where there is no other way". Phases 1 to 3 changed none.
- **"The finished Zelda 3 port … already solved the hard device problems."** It has not been run
  on a device, and its display solution is the firmware's SDL2.
- **Reference toolchain.** The Zelda port downloads two SDL2 `.deb` files by pinned version. Here
  the newest version in the Ubuntu index is taken, so the script does not break when the mirror
  drops an old point release.
