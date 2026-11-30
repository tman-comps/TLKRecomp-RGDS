/* tlk_game.c -- The Lion King (SNES, USA) game adapter.
 *
 * Standard NTSC HiROM title, no coprocessor. Starts on the framework's
 * beam-aligned driver (runner/src/beam_frame_driver.h): one host frame is
 * one PPU field, interrupts are delivered where the beam latches them, and
 * the field is rasterized from the raster journal with real HDMA. Anything
 * not recompiled runs in the 65816 interpreter tier. */
#include "tlk_game.h"

#include "beam_frame_driver.h"
#include "common_rtl.h"
#include "snes/ppu.h"
#include "snes/snes.h"

#include <stdlib.h>

void aot_pace_diag_frame(void);  /* aot_pace.c (TLK_HWLOG) */
static void TlkRunOneFrame(void) { aot_pace_diag_frame(); snes_beam_frame_driver_run_frame(); }
/* Set by tlk_wide.c while widescreen is on: sees each visible line's PPU state. */
SnesBeamRasterObserver *g_tlk_raster_observer;

/* The HUD shown somewhere else (the RG DS Plus's bottom screen): leave its
 * sprites out of the picture. Presentation only. The PPU's OAM is changed for
 * the length of the draw and put back, so the game, WRAM and savestates are as
 * they were; only the pixels differ. Set by the host, or TLK_HIDE_HUD=1.
 * 2 leaves out every sprite: scenery alone, for art captures.
 *
 * The HUD is sprites and nothing else (docs/notes/hud.md): the lives head and
 * digit in OAM slots 0-4, the roar box and the health box as screen-fixed
 * objects after them. All use sprite palette 0 at priority 3, unflipped, with
 * these 16x16 tiles of the second name table, in every level 0-9. */
int g_tlk_hide_hud;
static bool TlkIsHudSprite(uint16_t tile_attr) {
    unsigned attr = tile_attr >> 8, tile = tile_attr & 0x1FF;
    if ((attr & 0xFE) != 0x30) return false;             /* palette 0, priority 3, no flips */
    return tile == 0x1C6 || tile == 0x1C8 || tile == 0x1CA || tile == 0x1CC ||   /* roar box */
           tile == 0x1CE ||                                                      /* lives digit */
           (tile >= 0x1E0 && tile <= 0x1EC && !(tile & 1));                      /* lives head, health box */
}
static void TlkDrawPpuFrame(void) {
    Ppu *ppu = g_snes->ppu;
    uint16_t saved[128];
    uint8_t slots[128];
    int n = 0;
    /* Levels 0-9 only ($7FFF9E): the bonus stages draw their timer with the same tiles. */
    if (g_tlk_hide_hud && g_ram[0x1FF9E] < 10)
        for (int i = 0; i < 128; i++)
            if (g_tlk_hide_hud == 2 || TlkIsHudSprite(ppu->oam[i * 2 + 1])) {
                slots[n] = (uint8_t)i;
                saved[n++] = ppu->oam[i * 2];
                ppu->oam[i * 2] = (uint16_t)((ppu->oam[i * 2] & 0xFF) | 0xF000);   /* y = 240: below the picture */
            }
    snes_beam_frame_driver_draw_ppu_frame_observed(g_tlk_raster_observer, NULL);
    while (n--) ppu->oam[slots[n] * 2] = saved[n];
}
static void TlkSessionReset(void) { snes_beam_frame_driver_reset(); }

void TlkDecompInstall(void);  /* tlk_decomp.c */
/* Runs inside SnesInit, after the interpreter bridge exists. */
void aot_pace_diag_init(void);
static void TlkInitialize(void) {
    TlkDecompInstall();
    aot_pace_diag_init();
    const char *hide = getenv("TLK_HIDE_HUD");
    if (hide) g_tlk_hide_hud = atoi(hide);
}

const RtlGameInfo kTlkGameInfo = {
    .title            = "tlk",
    .initialize       = &TlkInitialize,
    .run_frame        = &TlkRunOneFrame,
    .draw_ppu_frame   = &TlkDrawPpuFrame,
    .save_name_prefix = "tlk",
    .session_reset    = &TlkSessionReset,
};
