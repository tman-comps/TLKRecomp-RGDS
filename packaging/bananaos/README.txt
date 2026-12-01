The Lion King DS for BananaOS / Anbernic RG DS Plus.

The Lion King (SNES, USA) as a native ARM64 program: kinduff's TLKRecomp, a static recompilation
built with snesrecomp, with its own SDL3. The game is on the top panel in 4:3; health, roar and
lives are on the bottom panel. Work in progress, not yet proven on a handheld. Personal use only: snesrecomp's
licence (PolyForm Noncommercial) does not allow selling builds.

Install
1. Copy "The Lion King DS.sh" and the folder lionking-ds/ into the ports folder on the SD card
   (/roms/ports on the device). PortMaster must be installed (from the BananaOS Store).
2. Put your own ROM into lionking-ds/: "Lion King, The (USA).sfc", 3 MiB, no header. It is
   checked when the game starts and is never included in this package.
3. Start "The Lion King DS" from the ports list.

Controls: the pad as on a SNES. Select+Start opens the settings menu (D-pad moves, A selects,
B goes back): display, sound, button mapping, save states, level select, quit.

Saves: the game has no battery save. tlk_autosave.state is written every minute of play and on
quitting, and loaded on the next start. Four save-state slots are in the menu.

Updating: unzip a newer package over this folder. Settings, button mapping and saves are kept.
If it stops at the start, read lionking-ds/log.txt. To try the top panel alone, set
bottom_screen = off in lionking-ds/tlk_sdl.ini (HUD back on top: top_hud = 1).
