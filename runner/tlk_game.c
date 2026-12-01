/* tlk_game.c -- The Lion King (SNES, USA) game adapter.
 *
 * Standard NTSC HiROM title, no coprocessor. Starts on the framework's
 * beam-aligned driver (runner/src/beam_frame_driver.h): one host frame is
 * one PPU field, interrupts are delivered where the beam latches them, and
 * the field is rasterized from the raster journal with real HDMA. Anything
 * not recompiled runs in the 65816 interpreter tier. */
#include "tlk_game.h"

#include "beam_frame_driver.h"
#include "tlk_ds.h"
#include "common_rtl.h"
#include "snes/ppu.h"
#include "snes/snes.h"

#include <stdlib.h>

void aot_pace_diag_frame(void);  /* aot_pace.c (TLK_HWLOG) */
static void TlkRunOneFrame(void) { aot_pace_diag_frame(); snes_beam_frame_driver_run_frame(); }
/* Set by tlk_wide.c while widescreen is on: sees each visible line's PPU state. */
SnesBeamRasterObserver *g_tlk_raster_observer;

/* The HUD shown somewhere else (the RG DS Plus's bottom screen, tlk_ds.c):
 * leave its sprites out of the picture. Presentation only. The PPU's OAM is
 * changed for the length of the draw and put back, so the game, WRAM and
 * savestates are as they were; only the pixels differ. Set by the host, or
 * TLK_HIDE_HUD=1. 2 leaves out every sprite: the scenery alone, which the
 * bottom screen draws over.
 *
 * The HUD is sprites and nothing else (docs/notes/hud.md), in levels 0-9
 * ($7FFF9E); the bonus stages draw their timer with the same tiles. */
int g_tlk_hide_hud;
static void TlkDrawPpuFrame(void) {
    Ppu *ppu = g_snes->ppu;
    uint16_t saved[128];
    uint8_t slots[128];
    int n = 0;
    const bool level = g_ram[0x1FF9E] < 10;
    if (g_tlk_hide_hud == 2 || (g_tlk_hide_hud && level))
        for (int i = 0; i < 128; i++)
            if (g_tlk_hide_hud == 2 || (level && TlkDsIsHudSprite(ppu->oam[i * 2 + 1]))) {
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
