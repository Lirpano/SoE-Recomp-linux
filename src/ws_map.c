/*
 * Secret of Evermore widescreen: side tiles from the map in WRAM.
 *
 * Format, as read by the game's scroll-strip builder at $90:999C/$90:99FB
 * (the strips are DMA'd to VRAM by $80:840B):
 *   $7E:08EE        map width in 16x16 cells
 *   $7F:0000        one word per cell, row-major: offset of a record in $7F
 *   $7F:record+0/2  BG1 / BG2 tilemap entry
 *   $7E:010E/0110   BG1 scroll X/Y     $7E:0112/0114  BG2 scroll X/Y
 */
#include "ws_map.h"

#include <stdint.h>
#include <string.h>

#include "desktop/config.h"
#include "snes/ppu.h"
#include "snes/ws_shadow.h"

extern Ppu *g_ppu;
extern uint8_t g_ram[0x20000];

/* World keys are unsigned, but the camera can sit at Y = -1. Shift by a
 * multiple of the 512 px tilemap period so the pixel phase is unchanged. */
enum { kBias = 1024, kBiasCells = kBias / 16 };

static uint16_t Rd16(uint32_t a)
{
    return (uint16_t)(g_ram[a & 0x1ffff] | (g_ram[(a + 1) & 0x1ffff] << 8));
}

static uint16_t MapEntry(int layer, int tx, int ty, int width)
{
    uint16_t record = Rd16(0x10000 + (uint16_t)((ty * width + tx) * 2));
    return Rd16(0x10000 + (uint16_t)(record + 2 * layer));
}

/* The PPU register is the scroll modulo 1024; the game's variable says which
 * multiple we are in. */
static int Unwrap(uint16_t reg, uint16_t game)
{
    int diff = (int)((reg - game) & 0x3ff);
    if (diff >= 0x200) diff -= 0x400;
    return (int16_t)game + diff;
}

/* Is the map really what is on screen? Menus and cutscene cards also use
 * mode 1; on those the decode does not match and we must not widen. */
static int MapMatchesScreen(int layer, int x, int y, int width)
{
    const int base = PPU_bgTilemapAdr(g_ppu, layer);
    int cells = 0, bad = 0;
    for (int ty = (y + 1) >> 4; ty < ((y + 1) >> 4) + 14; ty++) {
        for (int tx = x >> 4; tx < (x >> 4) + 16; tx++) {
            if (tx < 0 || ty < 0 || tx >= width) continue;
            cells++;
            if (g_ppu->vram[(base + (ty & 31) * 32 + (tx & 31)) & 0x7fff] !=
                MapEntry(layer, tx, ty, width))
                bad++;
        }
    }
    /* Allow a few cells the game patches directly (doors, animations). */
    return cells > 0 && bad * 10 <= cells;
}

void SoeWidescreenApply(void)
{
    if (!g_ppu || !g_ppu->extraLeftRight || PPU_mode(g_ppu) != 1) return;

    const int budget = g_ppu->extraLeftRight;
    const int width = Rd16(0x8ee);
    int x[2], y[2];
    int ok = width >= 16 && width <= 255;

    for (int l = 0; l < 2 && ok; l++) {
        ok = PPU_bigTiles(g_ppu, l);
        if (!ok) break;
        x[l] = Unwrap(g_ppu->hScroll[l], Rd16(0x10e + 4 * l));
        y[l] = Unwrap(g_ppu->vScroll[l], Rd16(0x110 + 4 * l));
        ok = MapMatchesScreen(l, x[l], y[l], width);
    }
    if (!ok) {
        PpuSetExtraSideSpace(g_ppu, 0, 0, 0);
        WsShadowReset();
        return;
    }

    /* Never show past either edge of the map, on either layer. */
    int left = budget, right = budget;
    for (int l = 0; l < 2; l++) {
        if (x[l] < left) left = x[l];
        if (width * 16 - 256 - x[l] < right) right = width * 16 - 256 - x[l];
    }
    if (left < 0) left = 0;
    if (right < 0) right = 0;
    PpuSetExtraSideSpace(g_ppu, left, right, 0);

    for (int l = 0; l < 2; l++) {
        WsShadowSetWorld(l, (uint32_t)(x[l] + kBias), (uint32_t)(y[l] + kBias));
        WsShadowSetScroll(l, g_ppu->hScroll[l], g_ppu->vScroll[l]);
    }
    WsShadowFrame(g_ppu);

    for (int l = 0; l < 2; l++) {
        const int tx0 = (x[l] - budget) >> 4, tx1 = (x[l] + 255 + budget) >> 4;
        const int ty0 = y[l] >> 4, ty1 = (y[l] + 224) >> 4;
        for (int ty = ty0; ty <= ty1; ty++) {
            for (int tx = tx0; tx <= tx1; tx++) {
                if (tx < 0 || tx >= width) continue;
                WsShadowForceTile(l, (uint32_t)(tx + kBiasCells),
                                  (uint32_t)(ty + kBiasCells),
                                  MapEntry(l, tx, ty < 0 ? 0 : ty, width));
            }
        }
    }
}

void SoeWidescreenBlankUnused(void)
{
    if (!g_ppu || !g_ppu->extraLeftRight || !g_ppu->renderBuffer) return;
    const int extra = g_ppu->extraLeftRight;
    const int left = extra - g_ppu->extraLeftCur;
    const int right = extra - g_ppu->extraRightCur;
    for (int y = 0; y < 224; y++) {
        uint32_t *row = (uint32_t *)&g_ppu->renderBuffer[y * g_ppu->renderPitch];
        memset(row, 0, (size_t)left * 4);
        memset(row + extra + 256 + g_ppu->extraRightCur, 0, (size_t)right * 4);
    }
}
