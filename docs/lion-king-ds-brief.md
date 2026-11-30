# Lion King DS: dual-screen port brief

Nov 30, 2026 · @Tristan

## Goal

Port The Lion King (SNES) to the Anbernic RG DS Plus running BananaOS as a native dual-screen game: the game fills the top screen with no black bars, and the HUD moves to the bottom screen.

The game itself already exists as a finished static recompilation, [TLKRecomp](https://github.com/kinduff/TLKRecomp). This project adds two things to it: an ARM64 Linux build that runs on the handheld, and a bottom-screen HUD.

**Done means**

- The game is playable start to finish on the handheld at full speed, with sound and saves.
- The top screen shows the game in 4:3, filling the 1024x768 panel edge to edge.
- Health, roar and lives show on the bottom screen, drawn from the game's own graphics.
- A setting switches the top-screen HUD off entirely, and back on.
- It looks like a real DS game, not an overlay.

**Not in scope**

- Changes to gameplay, levels or difficulty.
- Touch controls. The bottom screen is display only in version 1.
- ROCKNIX, Android or stock firmware builds.
- Sharing binaries or anything generated from the ROM.

## Decisions already made

These are settled. Raise a concern if the code contradicts one, but do not change course without asking.

| Question | Decision |
| --- | --- |
| Target device | Anbernic RG DS Plus: two 1024x768 panels, RK3568, 1 GB RAM |
| Firmware | BananaOS |
| Base | TLKRecomp, unmodified where possible, pulled in as a submodule |
| Top screen | The game's existing 4:3 mode. The panel is exactly 4:3, so it fills with no bars and no cropping |
| Bottom screen | The HUD only: health, roar, lives. Display only, no touch |
| Bottom-screen resolution | Authored at 256x192, shown at exactly 4x |
| HUD on top | Hidden by default once it is on the bottom, with a setting to restore it |
| Reference project | The finished Zelda 3 port in `tman-comps/Zelda3RDS`. Reuse its display, packaging and design approach |
| Effort | As little as possible. Prefer the smallest change that works |

## What we know about TLKRecomp

Everything here comes from the project's README as read on 30 Nov 2026. None of the code has been read yet, so treat each line as a claim to confirm.

| Topic | What the README says |
| --- | --- |
| Status | The whole game is playable start to finish, including bonus stages |
| Verification | 71 recorded playthrough tapes, all matching the interpreter |
| Framework | Built with snesrecomp, a static recompiler for SNES games |
| Platforms shipped | Linux x86\_64, Windows x86\_64, macOS on Apple Silicon. No ARM64 Linux build |
| Prebuilt Linux builds | Need glibc 2.43 or newer, so expect to build from source for the handheld |
| Build tools | CMake, Ninja, gcc or clang, Python 3, SDL3. Built with `build.sh` |
| Graphics | An OpenGL 3.3 presenter, with a fallback to the plain SDL renderer |
| In-game menu | Drawn with Dear ImGui |
| Display options | 8:7, 4:3 and 1:1 aspect, integer scaling, smooth scaling, fullscreen |
| ROM required | `Lion King, The (USA).sfc`, 3 MiB, headerless, SHA-256 starting `457abe63` |
| Licence | Project code MIT. snesrecomp is PolyForm Noncommercial 1.0.0, so builds cannot be sold. Tapes are CC BY 2.0 |

**Repository layout, per the README**

| Folder | Holds |
| --- | --- |
| `recomp/` | Per-bank function lists and hints for the recompiler |
| `runner/` | Game glue, the `tlk_sdl` desktop host and the `tlk_headless` test host |
| `patches/snesrecomp/`, `cmake/runtime-patches/` | Patches to the generator and runtime |
| `tapes/` | Recorded playthroughs used as tests |
| `scripts/`, `tools/`, `docs/` | Support files |

**What matters most for us**

- The Apple Silicon build shows the generated code runs on ARM, so an ARM64 Linux build is plausible. It is untried.
- The handheld does not support desktop OpenGL 3.3. The SDL renderer fallback is the path to rely on, or a GLES presenter if the fallback is too slow.
- The headless host and tapes let an ARM64 build be tested without the handheld, for example under emulation in a cloud session.
- The snesrecomp game list describes this project as having experimental widescreen, but the README does not mention it. It is not needed, since 4:3 already fills the panel.

## Learn from the Zelda 3 port

The Zelda 3 port in `tman-comps/Zelda3RDS` already solved the hard device problems on this handheld. Read it before writing anything here, and copy its solutions instead of inventing new ones.

**Read these first in that repository**

- Its `docs/` folder and any notes on what worked and what did not.
- How it opens the display across both panels on BananaOS, and how it tells top from bottom.
- How it draws the bottom screen at 256x192 and scales it to 4x.
- Its ARM64 cross-compile setup and which libraries it bundles.
- How it is packaged as a BananaOS port: folder layout, launcher script, where saves go.
- How its hide-HUD setting is exposed to the player.

**Take from it**

| Reuse | Why |
| --- | --- |
| The BananaOS display approach | BananaOS has no window compositor, so apps draw straight to the panels. This is the part most likely to waste time if redone |
| The 256x192 bottom canvas scaled 4x | It is what makes the screen read as a DS game |
| The cross-compile toolchain and packaging | Same device, same firmware, same constraints |
| The settings pattern for HUD on or off | Keeps the two ports consistent for the player |

**Differences to expect**

|  | Zelda 3 port | This port |
| --- | --- | --- |
| Engine | Hand-written reimplementation in C | Machine-recompiled code. Game functions have addresses, not names |
| Graphics library | SDL2 | SDL3 |
| Bottom screen | Map, items, touch | A few HUD values, no touch |
| Top-screen fit | A 192-line view at 4x | The game's own 4:3 mode |

If something in the Zelda repository contradicts this brief, the working code wins. Note the difference and carry on.

**Design rules carried over**

- Author the bottom screen at 256x192 and show it at exactly 4x. Never smooth it.
- Use the game's own graphics, fonts and palette. No drawn-from-scratch art unless nothing in the game fits, and then only pixel art in the game's style.
- No gradients, drop shadows, rounded rectangles or fades.
- Keep it sparse. One resting view, no tabs, no sidebar, no settings cog on the play screen.

## Screen spec

**Top screen: the game in 4:3**

The game's picture is 256x224. In its 4:3 mode on a 1024x768 panel it scales exactly 4x across and about 3.43x down, which fills the screen with nothing cropped.

- Use the existing 4:3 option. Do not crop, and do not add widescreen.
- The uneven vertical scale can shimmer when the screen scrolls up or down. Test both of the project's scaling modes on the handheld and pick the default by eye. Keep the other as a setting.
- With the HUD moved down, hide it on the top screen. A setting brings it back.

**Bottom screen: the HUD**

| Element | Source | Notes |
| --- | --- | --- |
| Health meter | Game memory, drawn with the game's own HUD graphics | Confirm exactly what the game's HUD shows before designing |
| Roar meter | Same | Same |
| Lives | Same | The game may only show lives at certain moments. Showing them always is fine |
| Level name | Game state, in the game's own font | Optional. Include it if the game has a font that fits |
| Backdrop | Art from the game, such as a title or level-card image | Fills the space. The HUD is small, so the screen would otherwise look empty |

**Layout**

- Authored at 256x192, shown at exactly 4x on the bottom panel.
- The HUD elements sit where a DS game would put them: grouped, large enough to read at a glance, aligned to an 8x8 grid.
- No touch targets in version 1.
- When no level is running (title screen, menus, cutscenes, game over), show title art from the game, not a blank screen or a frozen HUD.

**Propose before building**

The HUD is tiny, so the layout is a taste call. Produce two or three mock-up images of the bottom screen at 256x192 scaled 4x, using real graphics pulled from the ROM, and let the project owner choose before wiring anything to live game state.

## Work plan

Five phases. Each ends in a check that either passes or stops the work. Getting the game running on the handheld comes before any second-screen work.

**Phase 1: Build it as shipped**

- [ ] Add TLKRecomp as a submodule under `upstream/`
- [ ] Build it for desktop Linux from source with the ROM
- [ ] Run the recorded tapes through the headless host

Check: the desktop build runs and every tape passes.

**Phase 2: ARM64 Linux build**

- [ ] Set up an ARM64 cross-compile, reusing the Zelda 3 port's toolchain where it fits
- [ ] Build SDL3 for ARM64 and bundle it
- [ ] Build the game with the SDL renderer path, since desktop OpenGL 3.3 is not available on the device
- [ ] Run the headless host and tapes on the ARM64 build under emulation
- [ ] Package it as a BananaOS port, laid out like the Zelda 3 port

Check: the ARM64 build passes the tapes, then runs on the handheld at full speed with sound, in 4:3, on the top screen.

This is the phase that can fail. If the SDL renderer is too slow on the device, the next step is a GLES presenter, not a redesign.

**Phase 3: Find the HUD**

- [ ] Locate health, roar and lives in game memory
- [ ] Find how the game draws its HUD: sprites, a background layer, or both
- [ ] Find which graphics and palette the HUD uses, so they can be redrawn elsewhere
- [ ] Work out the cleanest way to stop the HUD drawing on top: disable its layer, skip its draw routine, or filter its sprites

Check: a short note listing the addresses, the draw method and the chosen way to hide it, each confirmed by running the game.

**Phase 4: Bottom screen**

- [ ] Open both panels using the Zelda 3 port's display approach, adapted to SDL3
- [ ] Add the 256x192 bottom canvas, scaled 4x
- [ ] Produce the layout mock-ups and get a choice from the project owner
- [ ] Draw the chosen layout from live game state
- [ ] Hide the top-screen HUD, with a setting to restore it
- [ ] Add idle art for the title screen, menus and cutscenes

Check: both screens correct on the handheld through one full level, including taking damage, roaring, losing a life and a level change.

**Phase 5: Playthrough and polish**

- [ ] Play the full game on the handheld, noting every fault
- [ ] Confirm the tapes still pass with the HUD changes switched off
- [ ] Choose the default scaling mode by eye
- [ ] Write the install notes

Check: a complete run with no interface faults.

## Open questions and rules

**Open questions, to settle from the code**

- [ ] Does the SDL renderer fallback run at full speed on the RK3568, or is a GLES presenter needed?
- [ ] Does SDL3 on BananaOS open both panels the way the Zelda 3 port's SDL2 code does?
- [ ] Does the Dear ImGui menu work without desktop OpenGL, and is it usable with buttons only?
- [ ] Is the HUD drawn as sprites, a background layer, or both?
- [ ] Where are health, roar and lives in memory?
- [ ] Does the game fit in 1 GB of RAM alongside BananaOS?
- [ ] Is there a font in the game suitable for a level name?
- [ ] Does the experimental widescreen exist in the code? Not needed, but worth one line in the notes.

**Rules**

- Never commit the ROM or anything generated from it. Add `roms/` and all generated code and assets to `.gitignore` before doing anything else.
- Keep changes out of `upstream/`. Use the project's own patch folders or files in this repository.
- Game logic stays untouched. Every change is presentation only, and the recorded tapes must still pass with the HUD changes switched off.
- Builds are for personal use. snesrecomp's licence does not allow selling them.
- Credit TLKRecomp, snesrecomp and the Zelda 3 port's sources in the README.
- If a phase check fails, stop and report. Do not skip ahead.
- Ask before any change that contradicts the decisions table.

## First-session prompt

Attach this brief and the ROM, then paste the text below. If the Zelda 3 repository is not already available to the session, add it first.

```
I've attached two files: the project brief (Markdown) and my own ROM, "Lion King, The (USA).sfc".

First:
- Save the brief as docs/lion-king-ds-brief.md and commit it.
- Put the ROM in roms/. Before anything else, add roms/ and everything generated from the ROM to .gitignore. Never commit them.

Then read docs/lion-king-ds-brief.md in full. The "Decisions already made" table overrides anything else in it.

Before writing any code, read my finished Zelda 3 port in tman-comps/Zelda3RDS: its docs and notes, how it opens both panels on BananaOS, how it draws the 256x192 bottom screen at 4x, its ARM64 cross-compile setup, and how it is packaged. Write docs/notes/from-zelda3.md listing what we will reuse and what has to change because this project uses SDL3 and recompiled code.

Context: the target is an Anbernic RG DS Plus running BananaOS. Say whether this session has the handheld available; if not, do everything that does not need it.

This session covers Phases 1 to 3 of the brief:

1. Add kinduff/TLKRecomp as a submodule under upstream/. Build it for desktop Linux from source with my ROM and run the recorded tapes through the headless host.

2. Set up an ARM64 Linux cross-compile, bundle SDL3, and build the game using the SDL renderer path. Run the headless host and tapes on the ARM64 build under emulation. Package it as a BananaOS port in dist/, laid out like the Zelda 3 port, defaulting to the 4:3 aspect on the top screen. Write docs/notes/install.md saying exactly which files go where on the SD card.

3. Find the HUD: where health, roar and lives live in memory, how the HUD is drawn, which graphics and palette it uses, and the cleanest way to stop it drawing on the top screen. Confirm each by running the game. Write docs/notes/hud.md.

4. Using graphics pulled from the ROM, produce two or three mock-up images of the bottom screen at 256x192 scaled 4x and save them to docs/notes/mockups/. Do not wire them to the game yet. I will choose one.

5. Answer the open questions in the brief that the code can settle, and list what remains.

Rules: never commit the ROM or anything generated from it. Keep changes out of upstream/. Do not change game logic. Commit notes as you go. If a phase check fails, stop and report instead of skipping ahead. Ask before any change that contradicts the decisions table.
```

**After that session**

Copy the build to the handheld and confirm it runs at full speed in 4:3 with sound. Pick a mock-up. The second session then does Phase 4: both panels, the bottom screen wired to live game state, and the HUD hidden on top.

## References

- [TLKRecomp](https://github.com/kinduff/TLKRecomp): the Lion King recompilation this port is built on
- [snesrecomp](https://github.com/RetroPortingToolKit/snesrecomp): the recompiler framework, with its game list and licence
- `tman-comps/Zelda3RDS`: the finished Zelda 3 dual-screen port for the same handheld
- [BananaOS](https://github.com/JorreFog/BananaLinux): the target firmware
