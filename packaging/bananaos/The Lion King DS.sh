#!/bin/bash
# PORTMASTER: lionking-ds.zip, The Lion King DS.sh
# The Lion King (TLKRecomp) for the Anbernic RG DS Plus on BananaOS: the game on the top panel in 4:3,
# health, roar and lives on the bottom one (256x192 shown at 4x).
# The binary carries its own SDL3 (BananaOS has SDL2 only) and draws through KMSDRM and OpenGL ES.

XDG_DATA_HOME=${XDG_DATA_HOME:-$HOME/.local/share}
controlfolder="/roms/ports/PortMaster"
[ -d "$XDG_DATA_HOME/PortMaster/" ] && controlfolder="$XDG_DATA_HOME/PortMaster"
source $controlfolder/control.txt
[ -f "${controlfolder}/mod_${CFW_NAME}.txt" ] && source "${controlfolder}/mod_${CFW_NAME}.txt"
get_controls

GAMEDIR="/$directory/ports/lionking-ds"
cd $GAMEDIR
# a zip extracted on some file systems loses the executable bit
chmod +x ./lionking.ds 2>/dev/null
# first run: start from the packaged defaults. Later packages never replace tlk_sdl.ini,
# which holds the settings and button mapping chosen in the game's menu
[ -f ./tlk_sdl.ini ] || cp ./tlk_sdl.ini.default ./tlk_sdl.ini

# run-port switched the bottom panel's backlight off for a one-panel port: this one uses both
# (the same three lines as the Zelda 3 DS launcher)
. /usr/libexec/banana/one-panel
one_panel_dark top
one_panel_restore

# SDL3 reads the same controller mapping variable PortMaster fills for SDL2.
export SDL_GAMECONTROLLERCONFIG="$sdl_controllerconfig"
# The top panel is connector DSI-2. BananaOS's SDL2 picks it with SDL_KMSDRM_FIRST; stock SDL3
# names KMSDRM displays by connector and takes the first name listed here as display 0.
# The game opens on display 0 and puts the bottom screen on the other display.
# If nothing appears, set bottom_screen = off in tlk_sdl.ini to try the top panel alone.
export SDL_VIDEO_DRIVER=kmsdrm SDL_AUDIO_DRIVER=alsa
export SDL_VIDEO_DISPLAY_PRIORITY=${BANANA_TOP:-DSI-2}
export SDL_KMSDRM_REQUIRE_DRM_MASTER=0

# Your ROM: any .sfc or .smc in this folder is checked, and the right one is used.
# The game writes tlk_autosave.state every autosave_seconds of play (tlk_sdl.ini) and on
# quitting. It is loaded here, so the game resumes where it was left. An autosave this build
# cannot read (one from an older package) is skipped and a new game starts.
# To start from the title instead, delete tlk_autosave.state.
RESUME=""
[ -f ./tlk_autosave.state ] && RESUME="--load ./tlk_autosave.state"

$GPTOKEYB "lionking.ds" &
./lionking.ds --fullscreen $RESUME 2>&1 | tee ./log.txt
kill -9 $(pidof gptokeyb) 2>/dev/null
printf "\033c" >> /dev/tty1
