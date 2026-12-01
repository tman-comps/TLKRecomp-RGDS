/* tlk_ds.c -- the bottom screen (see tlk_ds.h, docs/notes/hud.md). */
#include "tlk_ds.h"

#include "tlk_game.h"

#include "beam_frame_driver.h"
#include "common_rtl.h"
#include "snes/ppu.h"
#include "snes/snes.h"

#include <stdio.h>
#include <string.h>

/* tlk_game.c */
extern int g_tlk_hide_hud;
extern SnesBeamRasterObserver *g_tlk_raster_observer;

enum {
    W = TLK_DS_WIDTH, H = TLK_DS_HEIGHT,
    kFieldH = 224,
    kFieldTop = 16,             /* field rows 16..207 are the 192 shown */
    kLevelAddr = 0x1FF9E,       /* $7FFF9E: 0-9 levels, 10-13 bonus stages, $0E title */
    kTitle = 0x0E,
    /* The lettering: 38 glyphs of 16x16, four 4bpp tiles each (TL TR BL BR), uncompressed. */
    kFontAddr = 0x2888EF, kGlyphBytes = 0x80, kGlyphs = 38,
    kPaletteAddr = 0x7C93,      /* sprite palette 0 as the ROM stores it, until the game has set it */
    kMaxName = 32,
    kNameSettle = 8,            /* frames the name's letters must hold still before they are taken */
    kNameWindow = 600,          /* frames after the HUD appears in which a name is looked for */
    kHudHold = 180,             /* frames the HUD view outlasts the HUD's sprites (death, reload) */
    kIdleEvery = 4,             /* at the title, try for the Pride Rock picture every Nth frame */
    kMargin = 16,
};
static const char kChars[kGlyphs + 1] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789?'";

/* HUD tiles, 16x16, second sprite name table (docs/notes/hud.md). */
enum { kRoar0 = 0x1C6, kRoar1 = 0x1CC, kDigit = 0x1CE, kHead0 = 0x1E0, kHead1 = 0x1E6, kHealth0 = 0x1E8, kHealth1 = 0x1EC };

/* A level's name when its sprites were not seen (a game resumed inside the level):
 * the game's own wording, set in its lettering, one line each, centred. */
static const char *const kLevelNames[10][2] = {
    { "THE PRIDELANDS", NULL }, { "ROAR AT", "MONKEYS" }, { "THE ELEPHANT", "GRAVEYARD" }, { "THE STAMPEDE", NULL },
    { "SIMBA'S EXILE", NULL }, { "HAKUNA MATATA", NULL }, { "SIMBA'S DESTINY", NULL }, { "BE PREPARED", NULL },
    { "SIMBA'S RETURN", NULL }, { "PRIDE ROCK", NULL },
};

typedef struct Letter { int16_t x, y; uint8_t glyph; } Letter;

static const uint8_t *s_rom;
static bool s_enabled;
static uint32_t s_canvas[W * H];
static uint32_t s_field[256 * kFieldH];     /* the PPU's field drawn again, sprites left out */
static uint32_t s_scenery[W * H], s_idle[W * H];
static bool s_scenery_have, s_showing_hud;
static int s_idle_have;                     /* 0 none, 1 with the title's text, 2 the clean picture */
static bool s_idle_new;
static int s_level = -1, s_hud_age = kHudHold, s_hud_frames;
static Letter s_name[kMaxName], s_seen[kMaxName];
static int s_name_n, s_seen_n, s_seen_still;
static uint32_t s_pal[16];
static uint32_t s_sig;
static unsigned s_frame;

/* ── Pixels ─────────────────────────────────────────────────────────────── */
static uint32_t Colour(uint16_t c) {
    uint32_t r = c & 31, g = c >> 5 & 31, b = c >> 10 & 31;
    return 0xFF000000u | (r << 3 | r >> 2) << 16 | (g << 3 | g >> 2) << 8 | (b << 3 | b >> 2);
}

/* A small picture with transparency (alpha 0), which the HUD's pieces and words are built in. */
typedef struct Sheet { int w, h; uint32_t px[96 * 48]; } Sheet;

static void SheetClear(Sheet *s, int w, int h) { s->w = w; s->h = h; memset(s->px, 0, sizeof s->px); }

static void SheetPut(Sheet *s, int x, int y, uint32_t c) {
    if (x >= 0 && y >= 0 && x < s->w && y < s->h) s->px[y * 96 + x] = c;
}

/* The box holding its ink: false when it is empty. */
static bool SheetInk(const Sheet *s, int *x0, int *y0, int *x1, int *y1) {
    *x0 = s->w; *y0 = s->h; *x1 = -1; *y1 = -1;
    for (int y = 0; y < s->h; y++)
        for (int x = 0; x < s->w; x++)
            if (s->px[y * 96 + x]) {
                if (x < *x0) *x0 = x;
                if (x > *x1) *x1 = x;
                if (y < *y0) *y0 = y;
                if (y > *y1) *y1 = y;
            }
    return *x1 >= 0;
}

/* Its ink onto the canvas at (dx, dy), each pixel scale x scale. */
static void SheetDraw(const Sheet *s, int dx, int dy, int scale) {
    int x0, y0, x1, y1;
    if (!SheetInk(s, &x0, &y0, &x1, &y1)) return;
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++) {
            uint32_t c = s->px[y * 96 + x];
            if (!c) continue;
            for (int j = 0; j < scale; j++)
                for (int i = 0; i < scale; i++) {
                    int cx = dx + (x - x0) * scale + i, cy = dy + (y - y0) * scale + j;
                    if (cx >= 0 && cy >= 0 && cx < W && cy < H) s_canvas[cy * W + cx] = c;
                }
        }
}

static int SheetInkW(const Sheet *s) { int a, b, c, d; return SheetInk(s, &a, &b, &c, &d) ? c - a + 1 : 0; }
static int SheetInkH(const Sheet *s) { int a, b, c, d; return SheetInk(s, &a, &b, &c, &d) ? d - b + 1 : 0; }

/* ── The lettering, from the ROM ────────────────────────────────────────── */
static int GlyphOf(char ch) {
    const char *p = ch ? strchr(kChars, ch) : NULL;
    return p ? (int)(p - kChars) : -1;
}

static int GlyphPixel(int glyph, int x, int y) {   /* 0..15 each: a colour index, 0 clear */
    const uint8_t *t = s_rom + kFontAddr + glyph * kGlyphBytes + ((y >> 3) * 2 + (x >> 3)) * 32;
    int r = y & 7, s = 7 - (x & 7);
    return (t[r * 2] >> s & 1) | (t[r * 2 + 1] >> s & 1) << 1 | (t[16 + r * 2] >> s & 1) << 2 | (t[17 + r * 2] >> s & 1) << 3;
}

static void GlyphSpan(int glyph, int *x0, int *x1) {   /* the columns holding its ink */
    *x0 = 16; *x1 = -1;
    for (int x = 0; x < 16; x++)
        for (int y = 0; y < 16; y++)
            if (GlyphPixel(glyph, x, y)) { if (x < *x0) *x0 = x; if (x > *x1) *x1 = x; break; }
}

static void GlyphInto(Sheet *s, int glyph, int dx, int dy) {
    for (int y = 0; y < 16; y++)
        for (int x = 0; x < 16; x++) {
            int c = GlyphPixel(glyph, x, y);
            if (c) SheetPut(s, dx + x, dy + y, s_pal[c]);
        }
}

/* A word set close: each letter cut to its ink, one pixel apart. */
static void Word(Sheet *s, const char *text) {
    SheetClear(s, 96, 16);
    int x = 0;
    for (; *text; text++) {
        int g = GlyphOf(*text), a, b;
        if (g < 0) { x += 6; continue; }
        GlyphSpan(g, &a, &b);
        GlyphInto(s, g, x - a, 0);
        x += b - a + 2;
    }
}

/* ── Sprites, from the PPU ──────────────────────────────────────────────── */
static bool Shown(const Ppu *ppu, int i) {
    unsigned y = ppu->oam[i * 2] >> 8;
    return y < 224 || y >= 240;
}

static int SpriteX(const Ppu *ppu, int i) {
    int x = ppu->oam[i * 2] & 0xFF;
    return (ppu->highOam[i >> 2] >> ((i & 3) * 2) & 1) ? x - 256 : x;
}

/* One 16x16 sprite's pixel: tile is 9 bits (bit 8 the name table). */
static int TilePixel(const Ppu *ppu, unsigned tile, int x, int y) {
    unsigned base = (unsigned)(ppu->obsel & 7) << 13;   /* in words */
    if (tile & 0x100) base += ((unsigned)(ppu->obsel >> 3 & 3) + 1) << 12;
    unsigned t = (((tile & 0xF0) + ((unsigned)(y >> 3) << 4)) & 0xF0) | (((tile & 0x0F) + (unsigned)(x >> 3)) & 0x0F);
    const uint16_t *w = &ppu->vram[(base + t * 16) & 0x7FFF];
    int r = y & 7, s = 7 - (x & 7);
    uint16_t lo = w[r], hi = w[(r + 8)];
    return (lo >> s & 1) | (lo >> (8 + s) & 1) << 1 | (hi >> s & 1) << 2 | (hi >> (8 + s) & 1) << 3;
}

bool TlkDsIsHudSprite(uint16_t tile_attr) {
    unsigned attr = tile_attr >> 8, tile = tile_attr & 0x1FF;
    if ((attr & 0xFE) != 0x30) return false;   /* palette 0, priority 3, no flips */
    return (tile >= kRoar0 && tile <= kDigit && !(tile & 1)) || (tile >= kHead0 && tile <= kHealth1 && !(tile & 1));
}

/* The HUD sprites with tiles lo..hi, as the game placed them relative to one another. */
static bool Piece(const Ppu *ppu, unsigned lo, unsigned hi, Sheet *s) {
    int minx = 1 << 20, miny = 1 << 20, n = 0;
    SheetClear(s, 96, 48);
    for (int pass = 0; pass < 2; pass++)
        for (int i = 127; i >= 0; i--) {   /* a lower slot is in front */
            uint16_t ta = ppu->oam[i * 2 + 1];
            unsigned tile = ta & 0x1FF;
            if (!TlkDsIsHudSprite(ta) || tile < lo || tile > hi || !Shown(ppu, i)) continue;
            int x = SpriteX(ppu, i), y = (int)((ppu->oam[i * 2] >> 8) + 1) & 0xFF;
            if (!pass) { if (x < minx) minx = x; if (y < miny) miny = y; n++; continue; }
            for (int py = 0; py < 16; py++)
                for (int px = 0; px < 16; px++) {
                    int c = TilePixel(ppu, tile, px, py);
                    if (c) SheetPut(s, x - minx + px, y - miny + py, s_pal[c]);
                }
        }
    return n > 0;
}

/* The level name's letters on screen: sprites of palette 0, priority 3, whose
 * four tiles are a glyph of the ROM's lettering. */
static int NameSprites(const Ppu *ppu, Letter *out) {
    int n = 0;
    for (int i = 0; i < 128 && n < kMaxName; i++) {
        uint16_t ta = ppu->oam[i * 2 + 1];
        if ((ta >> 8 & 0xFE) != 0x30 || (ta & 0x100) || !Shown(ppu, i)) continue;
        if (!(ppu->highOam[i >> 2] >> ((i & 3) * 2) & 2)) continue;   /* the large size, 16x16 */
        for (int g = 0; g < kGlyphs; g++) {
            bool same = true;
            for (int y = 0; y < 16 && same; y++)
                for (int x = 0; x < 16; x++)
                    if (TilePixel(ppu, ta & 0xFF, x, y) != GlyphPixel(g, x, y)) { same = false; break; }
            if (same) {
                out[n].x = (int16_t)SpriteX(ppu, i);
                out[n].y = (int16_t)(((ppu->oam[i * 2] >> 8) + 1) & 0xFF);
                out[n++].glyph = (uint8_t)g;
                break;
            }
        }
    }
    return n;
}

/* ── The PPU's field without its sprites ────────────────────────────────── */
static void DrawField(void) {
    int hide = g_tlk_hide_hud;
    SnesBeamRasterObserver *observer = g_tlk_raster_observer;
    g_tlk_hide_hud = 2;
    g_tlk_raster_observer = NULL;   /* the widescreen compositor must not take this for the frame */
    PpuBeginDrawing(g_ppu, (uint8_t *)s_field, 256 * 4, kPpuRenderFlags_NewRenderer);
    kTlkGameInfo.draw_ppu_frame();
    g_tlk_hide_hud = hide;
    g_tlk_raster_observer = observer;
}

static void FieldTo(uint32_t *dst) {
    for (int y = 0; y < H; y++) memcpy(dst + y * W, s_field + (y + kFieldTop) * 256, W * 4);
}

/* The title's Pride Rock picture: a full, lit field. Clean (2) when the
 * copyright lines are not on it, else with them (1); 0 for anything else
 * (the logos, a fade). */
static int IdleKind(void) {
    unsigned black = 0, white = 0;
    for (int i = 0; i < 256 * kFieldH; i++) {
        uint32_t c = s_field[i] & 0xFFFFFF;
        if (!c) black++;
        else if (i >= 170 * 256 && (c & 0xF0F0F0) == 0xF0F0F0) white++;
    }
    if (black > 256 * kFieldH / 10) return 0;
    return white < 50 ? 2 : 1;
}

/* ── Composition ────────────────────────────────────────────────────────── */
static void DrawName(void) {
    Sheet s;
    if (s_name_n) {   /* the letters where the game put them, the whole name centred */
        int x0 = 1 << 20, x1 = -(1 << 20), y0 = 1 << 20;
        for (int i = 0; i < s_name_n; i++) {
            if (s_name[i].x < x0) x0 = s_name[i].x;
            if (s_name[i].x + 16 > x1) x1 = s_name[i].x + 16;
            if (s_name[i].y < y0) y0 = s_name[i].y;
        }
        for (int i = 0; i < s_name_n; i++) {
            SheetClear(&s, 16, 16);
            GlyphInto(&s, s_name[i].glyph, 0, 0);
            int a, b, c, d;
            if (!SheetInk(&s, &a, &b, &c, &d)) continue;
            SheetDraw(&s, (W - (x1 - x0)) / 2 + s_name[i].x - x0 + a, 72 + s_name[i].y - y0 + b, 1);
        }
        return;
    }
    if (s_level < 0 || s_level > 9) return;
    for (int line = 0; line < 2 && kLevelNames[s_level][line]; line++) {
        const char *t = kLevelNames[s_level][line];
        int n = (int)strlen(t), x = (W - n * 16) / 2;
        for (int i = 0; i < n; i++) {
            int g = GlyphOf(t[i]), a, b, c, d;
            if (g < 0) continue;
            SheetClear(&s, 16, 16);
            GlyphInto(&s, g, 0, 0);
            if (SheetInk(&s, &a, &b, &c, &d)) SheetDraw(&s, x + i * 16 + a, 72 + line * 16 + b, 1);
        }
    }
}

/* Mock-up 3: two columns of one width mirrored about the middle, a label and
 * under it its meter at twice the size, centred in the column; the name; lives
 * at twice the size in the bottom left corner. */
static void DrawHud(const Ppu *ppu) {
    Sheet roar_word, health_word, roar, health, head, digit;
    memcpy(s_canvas, s_scenery, sizeof s_canvas);
    Word(&roar_word, "ROAR");
    Word(&health_word, "HEALTH");
    int wr = SheetInkW(&roar_word), wh = SheetInkW(&health_word), col = wr > wh ? wr : wh;
    col += col & 1;
    bool have_roar = Piece(ppu, kRoar0, kRoar1, &roar);   /* the game draws none in Stampede */
    if (have_roar) {
        SheetDraw(&roar_word, kMargin + (col - wr) / 2, 8, 1);
        SheetDraw(&roar, kMargin + (col - SheetInkW(&roar) * 2) / 2, 28, 2);
    }
    if (Piece(ppu, kHealth0, kHealth1, &health)) {
        SheetDraw(&health_word, W - kMargin - col + (col - wh) / 2, 8, 1);
        SheetDraw(&health, W - kMargin - col + (col - SheetInkW(&health) * 2) / 2, 28, 2);
    }
    DrawName();
    if (Piece(ppu, kHead0, kHead1, &head)) {
        int hw = SheetInkW(&head) * 2, hh = SheetInkH(&head) * 2;
        SheetDraw(&head, 8, H - 8 - hh, 2);
        if (Piece(ppu, kDigit, kDigit, &digit)) SheetDraw(&digit, 8 + hw + 4, H - 8 - SheetInkH(&digit) * 2, 2);
    }
}

static uint32_t Fnv(uint32_t h, const void *p, size_t n) {
    const uint8_t *b = (const uint8_t *)p;
    while (n--) h = (h ^ *b++) * 16777619u;
    return h;
}

/* Everything the picture is made from: a new one is drawn only when this moves. */
static uint32_t Signature(const Ppu *ppu, bool hud) {
    uint32_t h = 2166136261u;
    uint32_t head[4] = { (uint32_t)hud, (uint32_t)s_level, (uint32_t)s_idle_have, (uint32_t)s_scenery_have };
    h = Fnv(h, head, sizeof head);
    if (!hud) return h;
    h = Fnv(h, s_name, sizeof s_name[0] * (size_t)s_name_n);
    h = Fnv(h, s_pal, sizeof s_pal);
    for (int i = 0; i < 128; i++) {
        uint16_t ta = ppu->oam[i * 2 + 1];
        if (!TlkDsIsHudSprite(ta) || !Shown(ppu, i)) continue;
        uint32_t at[3] = { ta, ppu->oam[i * 2], (uint32_t)SpriteX(ppu, i) };
        h = Fnv(h, at, sizeof at);
        for (int y = 0; y < 16; y += 8)
            for (int x = 0; x < 16; x += 8) {
                unsigned tile = ta & 0x1FF, base = (unsigned)(ppu->obsel & 7) << 13;
                if (tile & 0x100) base += ((unsigned)(ppu->obsel >> 3 & 3) + 1) << 12;
                unsigned t = (((tile & 0xF0) + ((unsigned)(y >> 3) << 4)) & 0xF0) | (((tile & 0x0F) + (unsigned)(x >> 3)) & 0x0F);
                h = Fnv(h, &ppu->vram[(base + t * 16) & 0x7FFF], 32);
            }
    }
    return h;
}

/* ── Per frame ──────────────────────────────────────────────────────────── */
void TlkDsSetRom(const uint8_t *rom, size_t size) {
    s_rom = size >= kFontAddr + (size_t)kGlyphs * kGlyphBytes ? rom : NULL;
    if (!s_rom) return;
    for (int i = 0; i < 16; i++) s_pal[i] = Colour((uint16_t)(rom[kPaletteAddr + i * 2] | rom[kPaletteAddr + i * 2 + 1] << 8));
}

void TlkDsEnable(bool on) {
    s_enabled = on && s_rom;
    s_sig = 0;
}

bool TlkDsEnabled(void) { return s_enabled; }
bool TlkDsShowsHud(void) { return s_enabled && s_showing_hud; }
const uint32_t *TlkDsCanvas(void) { return s_canvas; }

void TlkDsReset(void) {
    s_level = -1;
    s_scenery_have = false;
    s_name_n = s_seen_n = s_seen_still = 0;
    s_hud_age = kHudHold;
    s_hud_frames = 0;
    s_showing_hud = false;
    s_sig = 0;
}

bool TlkDsEndFrame(void) {
    if (!s_enabled || TlkDsMenuIsOpen()) return false;   /* the settings have the picture */
    const Ppu *ppu = g_ppu;
    int level = g_ram[kLevelAddr];
    bool lit = (ppu->inidisp & 0x8F) == 0x0F, head = false;
    s_frame++;
    if (level != s_level) {
        TlkDsReset();
        s_level = level;
    }
    if (level < 10)
        for (int i = 0; i < 128 && !head; i++)
            head = (ppu->oam[i * 2 + 1] & 0x1FF) == kHead0 && TlkDsIsHudSprite(ppu->oam[i * 2 + 1]) && Shown(ppu, i);

    if (head) {
        s_hud_age = 0;
        for (int i = 0; i < 16; i++) s_pal[i] = Colour(ppu->cgram[128 + i]);
        if (!s_scenery_have && lit) {
            DrawField();
            FieldTo(s_scenery);
            s_scenery_have = true;
        }
        /* The name flies in letter by letter: take it once it has held still. */
        if (s_hud_frames++ < kNameWindow) {
            Letter now[kMaxName];
            int n = NameSprites(ppu, now);
            if (n >= 3 && n == s_seen_n && !memcmp(now, s_seen, sizeof now[0] * (size_t)n)) s_seen_still++;
            else s_seen_still = 0;
            memcpy(s_seen, now, sizeof now[0] * (size_t)n);
            s_seen_n = n;
            if (s_seen_still == kNameSettle && n > s_name_n) {
                memcpy(s_name, now, sizeof now[0] * (size_t)n);
                s_name_n = n;
            }
        }
    } else if (s_hud_age < kHudHold) s_hud_age++;

    if (level == kTitle && s_idle_have < 2 && lit && s_frame % kIdleEvery == 0) {
        DrawField();
        int kind = IdleKind();
        if (kind > s_idle_have) {
            FieldTo(s_idle);
            s_idle_have = kind;
            s_idle_new = true;
        }
    }

    bool hud = level < 10 && s_scenery_have && s_hud_age < kHudHold;
    uint32_t sig = Signature(ppu, hud);
    s_showing_hud = hud;
    if (sig == s_sig) return false;
    s_sig = sig;
    if (hud) DrawHud(ppu);
    else if (s_idle_have) memcpy(s_canvas, s_idle, sizeof s_canvas);
    else for (int i = 0; i < W * H; i++) s_canvas[i] = 0xFF000000u;
    return true;
}

/* ── The Pride Rock picture, kept between runs ──────────────────────────── */
static const char kIdleMagic[8] = "TLKDSID1";

bool TlkDsLoadIdle(const char *path) {
    FILE *f = fopen(path, "rb");
    char magic[8];
    uint8_t kind = 0;
    bool ok = f && fread(magic, 1, 8, f) == 8 && !memcmp(magic, kIdleMagic, 8) && fread(&kind, 1, 1, f) == 1 &&
              (kind == 1 || kind == 2) && fread(s_idle, 4, W * H, f) == W * H;
    if (f) fclose(f);
    if (ok) { s_idle_have = kind; s_sig = 0; }
    return ok;
}

bool TlkDsIdleIsNew(void) { return s_idle_new; }

bool TlkDsSaveIdle(const char *path) {
    FILE *f = fopen(path, "wb");
    uint8_t kind = (uint8_t)s_idle_have;
    bool ok = f && fwrite(kIdleMagic, 1, 8, f) == 8 && fwrite(&kind, 1, 1, f) == 1 && fwrite(s_idle, 4, W * H, f) == W * H;
    if (f) ok = fclose(f) == 0 && ok;
    s_idle_new = false;
    return ok;
}

/* ── Settings on the bottom screen ──────────────────────────────────────── */
enum {
    kSmallAddr = 0x04024F,     /* the options screen's 8x8 font: 2bpp, ASCII $20..$5A, uncompressed */
    kMaxSections = 12, kVisible = 8,
    kRowsTop = 40, kRowPitch = 16, kStatusY = 176,
};

static const TlkDsMenuHost *s_host;
static bool s_menu_open;
static const char *s_sections[kMaxSections];
static int s_section_n, s_section, s_cursor, s_scroll;
static bool s_in_section;
static char s_status[40];
static int s_confirm = -1;
static unsigned s_menu_serial, s_menu_drawn;

/* The hand lettering straight onto the canvas, letters cut to their ink. */
static int BigText(int x, int y, const char *text, bool draw) {
    int x0 = x;
    for (; *text; text++) {
        char ch = *text >= 'a' && *text <= 'z' ? (char)(*text - 32) : *text;
        int g = GlyphOf(ch), a, b;
        if (g < 0) { x += 6; continue; }
        GlyphSpan(g, &a, &b);
        if (draw)
            for (int py = 0; py < 16; py++)
                for (int px = a; px <= b; px++) {
                    int c = GlyphPixel(g, px, py), cx = x + px - a, cy = y + py;
                    if (c && cx >= 0 && cx < W && cy >= 0 && cy < H) s_canvas[cy * W + cx] = s_pal[c];
                }
        x += b - a + 2;
    }
    return x - x0 - (x > x0 ? 1 : 0);
}

/* The 8x8 font: its white in ink, its shadow black. Lower case is shown as
 * capitals; a character the font lacks is a space. */
static void SmallText(int x, int y, const char *text, int max, uint32_t ink) {
    for (int n = 0; *text && n < max; text++, n++, x += 8) {
        unsigned ch = (unsigned char)*text;
        if (ch >= 'a' && ch <= 'z') ch -= 32;
        if (ch < 0x21 || ch > 0x5A || ch == 0x40) continue;
        const uint8_t *t = s_rom + kSmallAddr + (ch - 0x20) * 16;
        for (int py = 0; py < 8; py++)
            for (int px = 0; px < 8; px++) {
                int c = (t[py * 2] >> (7 - px) & 1) | (t[py * 2 + 1] >> (7 - px) & 1) << 1;
                int cx = x + px, cy = y + py;
                if (c && cx >= 0 && cx < W && cy >= 0 && cy < H) s_canvas[cy * W + cx] = c == 3 ? ink : 0xFF000000u;
            }
    }
}

static int SectionRows(int section, int *out) {   /* the shown rows of a section, in order */
    int n = 0;
    for (int i = 0; i < s_host->rows; i++) {
        TlkDsRow r;
        s_host->row(i, &r);
        if (!strcmp(r.section, s_sections[section]) && s_host->shown(i)) {
            if (out) out[n] = i;
            n++;
        }
    }
    return n;
}

static void Sections(void) {
    s_section_n = 0;
    for (int i = 0; i < s_host->rows; i++) {
        TlkDsRow r;
        s_host->row(i, &r);
        if (!s_host->shown(i)) continue;
        bool have = false;
        for (int k = 0; k < s_section_n; k++) have = have || !strcmp(s_sections[k], r.section);
        if (!have && s_section_n < kMaxSections) s_sections[s_section_n++] = r.section;
    }
}

static void Moved(void) {
    s_status[0] = 0;
    s_confirm = -1;
    s_menu_serial++;
}

void TlkDsMenuOpen(const TlkDsMenuHost *host) {
    if (!s_enabled || !host || s_menu_open) return;
    s_host = host;
    Sections();
    s_menu_open = s_section_n > 0;
    s_in_section = false;
    s_section = s_cursor = s_scroll = 0;
    Moved();
}

void TlkDsMenuClose(void) {
    s_menu_open = false;
    s_sig = 0;   /* the HUD or the idle picture is drawn again */
}

bool TlkDsMenuIsOpen(void) { return s_menu_open; }

void TlkDsMenuStatus(const char *text) {
    snprintf(s_status, sizeof s_status, "%s", text ? text : "");
    s_menu_serial++;
}

bool TlkDsMenuConfirm(int row, const char *prompt) {
    if (s_confirm == row) { s_confirm = -1; return true; }
    TlkDsMenuStatus(prompt);
    s_confirm = row;
    return false;
}

static void Step(int row, int dir) {   /* dir 0: the accept button */
    TlkDsRow r;
    s_host->row(row, &r);
    int v = r.kind == TLK_DS_ROW_ACTION ? 0 : s_host->get(row), step = r.step > 0 ? r.step : 1;
    switch (r.kind) {
    case TLK_DS_ROW_BOOL: s_host->set(row, !v); break;
    case TLK_DS_ROW_INT:
        if (!dir) return;
        v += dir * step;
        s_host->set(row, v < r.minimum ? r.minimum : v > r.maximum ? r.maximum : v);
        break;
    case TLK_DS_ROW_CHOICE:
        v += dir ? dir : 1;
        s_host->set(row, v > r.maximum ? r.minimum : v < r.minimum ? r.maximum : v);
        break;
    case TLK_DS_ROW_ACTION:
        if (!dir) s_host->run(row);
        return;   /* its status line, or its second-press prompt, stays */
    }
    s_status[0] = 0;
    s_confirm = -1;
}

void TlkDsMenuPress(TlkDsMenuInput in) {
    if (!s_menu_open) return;
    int rows[64], n = s_in_section ? SectionRows(s_section, rows) : s_section_n;
    if (n > 64) n = 64;
    s_menu_serial++;
    switch (in) {
    case TLK_DS_MENU_CLOSE:
        TlkDsMenuClose();
        s_host->closed();
        return;
    case TLK_DS_MENU_BACK:
        if (!s_in_section) { TlkDsMenuClose(); s_host->closed(); return; }
        s_in_section = false;
        s_cursor = s_section;
        s_scroll = 0;
        Moved();
        return;
    case TLK_DS_MENU_UP: case TLK_DS_MENU_DOWN:
        if (n) s_cursor = (s_cursor + (in == TLK_DS_MENU_UP ? n - 1 : 1)) % n;
        Moved();
        break;
    case TLK_DS_MENU_ACCEPT:
        if (!s_in_section) {
            s_section = s_cursor;
            s_in_section = true;
            s_cursor = s_scroll = 0;
            Moved();
            return;
        }
        if (s_cursor < n) Step(rows[s_cursor], 0);
        break;
    case TLK_DS_MENU_LEFT: case TLK_DS_MENU_RIGHT:
        if (s_in_section && s_cursor < n) Step(rows[s_cursor], in == TLK_DS_MENU_LEFT ? -1 : 1);
        break;
    }
    if (s_cursor < s_scroll) s_scroll = s_cursor;
    if (s_cursor >= s_scroll + kVisible) s_scroll = s_cursor - kVisible + 1;
}

bool TlkDsMenuDraw(void) {
    if (!s_menu_open || !s_host) return false;
    /* A value can change under the menu (a slot's label after a save): rows are cheap, draw on any change of state. */
    if (s_menu_drawn == s_menu_serial) return false;
    s_menu_drawn = s_menu_serial;
    const uint32_t white = 0xFFFFFFFFu, gold = s_pal[14];
    if (s_idle_have) memcpy(s_canvas, s_idle, sizeof s_canvas);
    else for (int i = 0; i < W * H; i++) s_canvas[i] = 0xFF000000u;
    const char *title = s_in_section ? s_sections[s_section] : "OPTIONS";
    BigText((W - BigText(0, 0, title, false)) / 2, 8, title, true);
    int rows[64], n = s_in_section ? SectionRows(s_section, rows) : s_section_n;
    if (n > 64) n = 64;
    for (int k = 0; k < kVisible && s_scroll + k < n; k++) {
        int at = s_scroll + k, y = kRowsTop + k * kRowPitch;
        uint32_t ink = at == s_cursor ? gold : white;
        if (!s_in_section) {
            int len = (int)strlen(s_sections[at]);
            SmallText((W - len * 8) / 2 / 8 * 8, y, s_sections[at], 30, ink);
            continue;
        }
        TlkDsRow r;
        char value[24] = "";
        s_host->row(rows[at], &r);
        if (r.kind == TLK_DS_ROW_BOOL) snprintf(value, sizeof value, "%s", s_host->get(rows[at]) ? "ON" : "OFF");
        else if (r.kind == TLK_DS_ROW_INT) snprintf(value, sizeof value, "%d", s_host->get(rows[at]));
        else if (r.kind == TLK_DS_ROW_CHOICE) {
            int v = s_host->get(rows[at]);
            if (r.choices && v >= r.minimum && v <= r.maximum) snprintf(value, sizeof value, "%.23s", r.choices[v - r.minimum]);
        }
        int vlen = (int)strlen(value);
        SmallText(16, y, r.label, 28 - (vlen ? vlen + 1 : 0), ink);
        SmallText(W - 16 - vlen * 8, y, value, vlen, ink);
    }
    if (n > kVisible) {   /* where the cursor is in a list longer than the screen */
        char at[24];
        snprintf(at, sizeof at, "%d/%d", s_cursor + 1, n);
        SmallText(W - 16 - (int)strlen(at) * 8, 28, at, 12, white);
    }
    const char *help = s_status[0] ? s_status : s_in_section ? "A SELECT   B BACK" : "A SELECT   B CLOSE";
    int len = (int)strlen(help);
    if (len > 30) len = 30;
    SmallText((W - len * 8) / 2 / 8 * 8, kStatusY, help, 30, s_status[0] ? gold : white);
    return true;
}
