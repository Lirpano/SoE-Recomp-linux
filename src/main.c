/*
 * Secret of Evermore — desktop host shim.
 *
 * Identity and hooks, nothing else. The host itself is the framework's
 * (snesrecomp/runner/src/desktop/host_main.h).
 */

#include <stdio.h>
#include <sys/stat.h>
#include <time.h>

#include "host_main.h"
#include "game_rtl.h"
#include "snesrecomp_rom_identity.h"  /* generated from rom_identity.txt */
#include "desktop/config.h"
#include "snes/ppu.h"
#include "widescreen.h"

#ifndef __ANDROID__
#define SDL_MAIN_HANDLED 1
#endif
#include "desktop/sdl_compat.h"
#ifdef __ANDROID__
/* SDLActivity loads libmain.so and dlsyms its SDL_main. */
#define main SDL_main
#endif

#ifndef SNES_GAME_VERSION
#define SNES_GAME_VERSION "dev"
#endif

extern Ppu *g_ppu;
extern uint8 g_ram[0x20000];

static const char *const kSoeAspectLabels[] = {
    "4:3 (Original Classic)",
    "16:9 Widescreen",
    "16:10 Widescreen (Steam Deck)",
    "Fullscreen (Stretched)",
};

static void SoePrepareFrame(int dw, int dh, int *w, int *h)
{
    (void)dw; (void)dh;
    if (g_config.display_aspect == 1) {
        *w = 384; /* 16:9 widescreen canvas: 256 + 2 * 64 */
    } else if (g_config.display_aspect == 2) {
        *w = 352; /* 16:10 widescreen canvas: 256 + 2 * 48 (Steam Deck 1280x800) */
    } else {
        *w = 256;
    }
    *h = 224;
}

/* [Graphics] IntegerScaling is written by the launcher; the framework does not
 * know the key, so read it here (again whenever the file changes). */
static int SoeIntegerScaling(void)
{
    static time_t seen;
    static int on;
    struct stat st;
    if (stat("config.ini", &st) != 0 || st.st_mtime == seen) return on;
    seen = st.st_mtime;
    on = 0;
    FILE *f = fopen("config.ini", "r");
    if (!f) return on;
    char line[256];
    while (fgets(line, sizeof(line), f))
        if (sscanf(line, "IntegerScaling = %d", &on) == 1) break;
    fclose(f);
    return on;
}

static void SoeComputeViewport(int frame_w, int frame_h, int drawable_w, int drawable_h,
                              SnesDisplayViewport *viewport)
{
    if (!viewport) return;
    if (g_config.display_aspect != 3 && frame_w > 0 && frame_h > 0 && SoeIntegerScaling()) {
        int sx = drawable_w / frame_w, sy = drawable_h / frame_h;
        int k = sx < sy ? sx : sy;
        if (k >= 1) {
            viewport->width = frame_w * k;
            viewport->height = frame_h * k;
            viewport->x = (drawable_w - viewport->width) / 2;
            viewport->y = (drawable_h - viewport->height) / 2;
            return;
        }
    }
    if (g_config.display_aspect == 0) {
        *viewport = SnesDisplayAspect_FitViewport(4.0 / 3.0, drawable_w, drawable_h);
    } else if (g_config.display_aspect == 1) {
        *viewport = SnesDisplayAspect_FitViewport(16.0 / 9.0, drawable_w, drawable_h);
    } else if (g_config.display_aspect == 2) {
        *viewport = SnesDisplayAspect_FitViewport(16.0 / 10.0, drawable_w, drawable_h);
    } else {
        viewport->x = 0;
        viewport->y = 0;
        viewport->width = drawable_w > 0 ? drawable_w : 1;
        viewport->height = drawable_h > 0 ? drawable_h : 1;
    }
}


static void SoeBeginFrame(unsigned number)
{
    (void)number;
    if (!g_ppu) return;
    if (g_config.display_aspect != 1 && g_config.display_aspect != 2) {
        PpuSetExtraSpace(g_ppu, 0);
        return;
    }

    int budget = (g_config.display_aspect == 2) ? 48 : 64;
    PpuSetExtraSpaceCentered(g_ppu, budget);

    /* Modes 4-6 are menu/name-entry screens (5 and 6 are 512px high-res).
     * When active, clamp margins to 0 so menus are centered and 100% clean with black pillarboxes. */
    if (PPU_mode(g_ppu) >= 4 && PPU_mode(g_ppu) <= 6) {
        PpuSetExtraSideSpace(g_ppu, 0, 0, 0);
        return;
    }

    if (PPU_mode(g_ppu) == 7) {
        PpuSetExtraSpace(g_ppu, budget);
        return;
    }

    /* Mode 1 gameplay: ws_map.c sets the margins just before drawing. */
}

static const SnesDesktopHostGame kGameHost = {
    .display_name        = "Secret of Evermore",
    .window_title        = "Secret of Evermore",
    .region              = SNESRECOMP_ROM_REGION,
    .rom_file            = SNESRECOMP_ROM_FILE,
    .expected_sha256_hex = SNESRECOMP_ROM_EXPECTED_SHA256,
    .expected_crc32_hex  = SNESRECOMP_ROM_EXPECTED_CRC32,
    .game_id             = SNESRECOMP_ROM_GAME_ID,
    .build_version       = SNES_GAME_VERSION,
    .game_info           = &kGameInfo,
    .num_players         = 2,
    /* Battery-backed SRAM shows the launcher's SAVES panel. Leave NULL for a
     * title without one. The path is exe-relative. */
    .sram_path           = "saves/save.srm",
    .widescreen_supported = 1,
    .native_widescreen   = 1,
    .display_aspect_supported = 1,
    .shader_supported    = 1,
    .aspect_labels       = kSoeAspectLabels,
    .num_aspect_labels   = 4,
    .aspect_setting_label = "Screen Mode",
    .aspect_setting_help  = "Original 4:3, 16:9 widescreen, 16:10 Steam Deck, or stretched fullscreen.",
    .prepare_frame       = SoePrepareFrame,
    .compute_viewport    = SoeComputeViewport,
    .begin_sim_frame     = SoeBeginFrame,
};

#ifndef __ANDROID__
#undef main   /* desktop: keep plain main() even if SDL_main.h remapped it */
#endif
int main(int argc, char **argv)
{
    return snesrecomp_desktop_main(&kGameHost, argc, argv);
}
