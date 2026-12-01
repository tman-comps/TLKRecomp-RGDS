/* tlk_ds.h -- the bottom screen of the two-screen build (Anbernic RG DS Plus).
 *
 * A 256x192 picture, meant to be shown at exactly 4x on the 1024x768 bottom
 * panel, holding what the game's HUD shows: the roar meter, the health meter
 * and lives, with the level's name, over the level's own scenery. Outside a
 * level (title, menus, cutscenes, game over, bonus stages) it shows the
 * title's Pride Rock picture.
 *
 * Every graphic is the game's own, read while it runs: the meters, Simba's
 * head and the lives digit are the HUD's sprites, decoded from the PPU's VRAM
 * and palette each frame; the lettering is the 16x16 alphabet in the ROM; the
 * scenery and the Pride Rock picture are the PPU's field drawn once more with
 * the sprites left out. Nothing here holds game data, and nothing is drawn by
 * hand. Layout: docs/notes/mockups/mockup-3-open.png.
 *
 * Presentation only: guest state is read, never written, so frame and WRAM
 * hashes, tapes and savestates are the same with it on or off. */
#ifndef TLK_DS_H
#define TLK_DS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { TLK_DS_WIDTH = 256, TLK_DS_HEIGHT = 192 };

/* The verified ROM (the lettering is read from it). Without it the module stays off. */
void TlkDsSetRom(const uint8_t *rom, size_t size);
void TlkDsEnable(bool on);
bool TlkDsEnabled(void);
/* After a reset or a state load: forget the level's scenery and name. */
void TlkDsReset(void);
/* Once per frame, after draw_ppu_frame. May draw the PPU's field once more into
 * its own buffer (the host binds its buffer again before its next draw).
 * Returns whether the picture changed. */
bool TlkDsEndFrame(void);
/* TLK_DS_WIDTH x TLK_DS_HEIGHT, XRGB8888. */
const uint32_t *TlkDsCanvas(void);
/* True while a level's HUD is what the picture shows (the host hides it on top then). */
bool TlkDsShowsHud(void);
/* Whether a sprite's OAM tile/attribute word is part of the level HUD (tlk_game.c's hide). */
bool TlkDsIsHudSprite(uint16_t tile_attr);
/* The Pride Rock picture is caught when the title shows it. A game resumed from
 * a savestate never passes the title, so the host keeps the picture in a file
 * beside its settings: load at start, save when TlkDsIdleIsNew says so. */
bool TlkDsLoadIdle(const char *path);
bool TlkDsIdleIsNew(void);
bool TlkDsSaveIdle(const char *path);

/* ── Settings on the bottom screen ──────────────────────────────────────────
 * The host's settings rows drawn here in the game's own fonts (the title in
 * the hand lettering, the rows in the options screen's 8x8 font), over the
 * Pride Rock picture, and driven by the pad: a list of sections, then a
 * section's rows. The top screen shows the paused game with nothing over it.
 * The host owns the rows and what they do; this is only how they look and
 * move. */
typedef enum TlkDsRowKind { TLK_DS_ROW_BOOL, TLK_DS_ROW_INT, TLK_DS_ROW_CHOICE, TLK_DS_ROW_ACTION } TlkDsRowKind;
typedef enum TlkDsMenuInput {
    TLK_DS_MENU_UP, TLK_DS_MENU_DOWN, TLK_DS_MENU_LEFT, TLK_DS_MENU_RIGHT,
    TLK_DS_MENU_ACCEPT, TLK_DS_MENU_BACK, TLK_DS_MENU_CLOSE
} TlkDsMenuInput;

typedef struct TlkDsRow {
    const char *section, *label;
    TlkDsRowKind kind;
    int minimum, maximum, step;
    const char *const *choices;   /* TLK_DS_ROW_CHOICE: maximum - minimum + 1 names */
} TlkDsRow;

typedef struct TlkDsMenuHost {
    int rows;
    void (*row)(int i, TlkDsRow *out);
    bool (*shown)(int i);          /* a row left out here (not for this machine, or switched off) */
    int (*get)(int i);
    void (*set)(int i, int value); /* applies and saves */
    void (*run)(int i);            /* an action row; may close the menu or set a status line */
    void (*closed)(void);          /* the menu closed itself (Back at the top, or Close) */
} TlkDsMenuHost;

void TlkDsMenuOpen(const TlkDsMenuHost *host);
void TlkDsMenuClose(void);         /* does not call host->closed */
bool TlkDsMenuIsOpen(void);
void TlkDsMenuPress(TlkDsMenuInput in);
/* One line under the rows, until the cursor moves. */
void TlkDsMenuStatus(const char *text);
/* For an action that wants a second press: false the first time (and shows prompt), true the second. */
bool TlkDsMenuConfirm(int row, const char *prompt);
/* Draws the menu into the canvas when it changed; returns whether it did. */
bool TlkDsMenuDraw(void);

#endif
