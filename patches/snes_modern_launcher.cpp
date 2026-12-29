/* =============================================================================
 * SUPER NINTENDO - Modern Setup & Configuration Launcher
 * High-impact modern visual style inspired by Sega Rally Revo / Recomp Modern UI
 * Supports adaptive High-DPI fullscreen, 16:9 / Retro / Steam Deck presets,
 * ROM detection, live gamepads, shaders and native audio.
 * ============================================================================= */

#if defined(LNG_SDL3)
  #include <SDL3/SDL.h>
  #include <SDL3/SDL_main.h>
  #include <SDL3/SDL_opengl.h>
  #include "imgui_impl_sdl3.h"
#else
  #include <SDL.h>
  #include <SDL_main.h>
  #include <SDL_opengl.h>
  #include <SDL_syswm.h>
  #include "imgui_impl_sdl2.h"
#endif

#include "imgui.h"
#include "imgui_impl_opengl3.h"
#include "recomp_launcher.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#ifdef _WIN32
#include <windows.h>
#include <commdlg.h>
#else
#include <unistd.h>
#include "launcher_files.h"
#endif

#include <stdio.h>
#include <string.h>
#include <string>

#ifndef MAX_PATH
#define MAX_PATH 1024
#endif

static bool snes_file_exists(const char *path) {
    if (!path || !path[0]) return false;
#ifdef _WIN32
    return GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES;
#else
    return access(path, F_OK) == 0;
#endif
}

#ifdef _WIN32
static UINT_PTR CALLBACK BrowseHookProc(HWND hdlg, UINT uiMsg, WPARAM wParam, LPARAM lParam) {
    if (uiMsg == WM_INITDIALOG) {
        HWND hParent = GetParent(hdlg);
        HWND target = hParent ? hParent : hdlg;
        SetWindowPos(target, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
        BringWindowToTop(target);
        SetForegroundWindow(target);
        SetActiveWindow(target);
    }
    return 0;
}

static bool prompt_browse_rom(SDL_Window *window, char *out_path, size_t max_len) {
    HWND hwnd = NULL;
#if defined(LNG_SDL3)
    if (window) {
        hwnd = (HWND)SDL_GetPointerProperty(SDL_GetWindowProperties(window), SDL_PROP_WINDOW_WIN32_HWND_POINTER, NULL);
    }
#else
    if (window) {
        SDL_SysWMinfo wmInfo;
        SDL_VERSION(&wmInfo.version);
        if (SDL_GetWindowWMInfo(window, &wmInfo)) {
            hwnd = wmInfo.info.win.window;
        }
    }
#endif
    if (!hwnd) {
        hwnd = GetActiveWindow();
        if (!hwnd) hwnd = GetForegroundWindow();
    }

    bool was_fullscreen = false;
#if defined(LNG_SDL3)
    if (window && (SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN)) {
        was_fullscreen = true;
        SDL_SetWindowFullscreen(window, false);
        SDL_Delay(50);
    }
#else
    if (window && (SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN_DESKTOP)) {
        was_fullscreen = true;
        SDL_SetWindowFullscreen(window, 0);
        SDL_Delay(50);
    }
#endif

    if (hwnd) {
        EnableWindow(hwnd, FALSE);
    }

    char file_buf[MAX_PATH] = { 0 };
    if (out_path && out_path[0]) {
        strncpy(file_buf, out_path, sizeof(file_buf) - 1);
    }

    OPENFILENAMEA ofn;
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = hwnd;
    ofn.lpstrTitle = "Select the Super Nintendo ROM (.sfc, .smc)";
    ofn.lpstrFilter = "Super Nintendo ROMs (*.sfc;*.smc)\0*.sfc;*.smc\0All files (*.*)\0*.*\0";
    ofn.lpstrFile = file_buf;
    ofn.nMaxFile = (DWORD)sizeof(file_buf);
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_EXPLORER | OFN_NOCHANGEDIR | OFN_ENABLEHOOK | OFN_ENABLESIZING;
    ofn.lpfnHook = BrowseHookProc;

    BOOL ok = GetOpenFileNameA(&ofn);

    if (hwnd) {
        EnableWindow(hwnd, TRUE);
        SetForegroundWindow(hwnd);
        SetActiveWindow(hwnd);
    }

    if (was_fullscreen) {
#if defined(LNG_SDL3)
        SDL_SetWindowFullscreen(window, true);
#else
        SDL_SetWindowFullscreen(window, SDL_WINDOW_FULLSCREEN_DESKTOP);
#endif
        SDL_Delay(50);
    }

    if (ok && file_buf[0]) {
        strncpy(out_path, file_buf, max_len - 1);
        out_path[max_len - 1] = '\0';
        return true;
    }
    return false;
}
#else
static bool prompt_browse_rom(SDL_Window *window, char *out_path, size_t max_len) {
    (void)window;
    return launcher_pick_rom(out_path, max_len);
}
#endif

static GLuint load_texture_from_bmp(const char *path, int *out_w, int *out_h) {
    SDL_Surface *surface = SDL_LoadBMP(path);
    if (!surface) return 0;

    GLuint tex_id = 0;
    glGenTextures(1, &tex_id);
    glBindTexture(GL_TEXTURE_2D, tex_id);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

#if defined(LNG_SDL3)
    SDL_Surface *rgba_surf = SDL_ConvertSurface(surface, SDL_PIXELFORMAT_RGBA32);
    if (rgba_surf) {
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, rgba_surf->w, rgba_surf->h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba_surf->pixels);
        if (out_w) *out_w = rgba_surf->w;
        if (out_h) *out_h = rgba_surf->h;
        SDL_DestroySurface(rgba_surf);
    }
    SDL_DestroySurface(surface);
#else
    GLenum format = GL_BGR;
    if (surface->format->BytesPerPixel == 4) {
        format = GL_BGRA;
    }
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, surface->w, surface->h, 0, format, GL_UNSIGNED_BYTE, surface->pixels);
    if (out_w) *out_w = surface->w;
    if (out_h) *out_h = surface->h;
    SDL_FreeSurface(surface);
#endif
    return tex_id;
}

/* CRT scanlines is an explicit choice and wins; otherwise the widescreen
 * modes use the bundled HD-2D shader and 4:3 stays unfiltered. */
static const char *launcher_shader(int display_aspect, int linear_filter, int shaders) {
    if (!shaders) return "";
    if (linear_filter == 2) return "assets/shaders/crt-soft.glslp";
    if (display_aspect == 1 || display_aspect == 2) return "assets/shaders/hd2d.glslp";
    return "";
}

static void save_snes_config(const char *config_path, int fullscreen, int window_scale, int display_aspect,
                             int widescreen, int linear_filter, int vsync, int volume, const char *shader,
                             int integer_scaling, int color_mode,
                             int shaders) {
    const char *cfg_target = (config_path && config_path[0]) ? config_path : "config.ini";
    FILE *f = fopen(cfg_target, "w");
    if (!f) return;

    const char *aspect_str = "4:3";
    if (display_aspect == 1) aspect_str = "16:9";
    else if (display_aspect == 2) aspect_str = "16:10";
    else if (display_aspect == 3) aspect_str = "1:1";

    fprintf(f, "[General]\n");
    fprintf(f, "Autosave = 0\n");
    fprintf(f, "DisableFrameDelay = 0\n");
    fprintf(f, "SkipLauncher = 0\n");
    fprintf(f, "RunAhead = 0\n\n");

    fprintf(f, "[Graphics]\n");
    fprintf(f, "DisplayAspect = %s\n", aspect_str);
    fprintf(f, "Widescreen = %d\n", (display_aspect == 1 || display_aspect == 2) ? 1 : 0);
    fprintf(f, "IgnoreAspectRatio = %d\n", (display_aspect == 3) ? 1 : 0);
    fprintf(f, "Fullscreen = %d\n", fullscreen ? 1 : 0);
    fprintf(f, "WindowScale = %d\n", window_scale);
    fprintf(f, "NewRenderer = 1\n");
    fprintf(f, "IntegerScaling = %d\n", integer_scaling ? 1 : 0);
    fprintf(f, "Shaders = %d\n", shaders ? 1 : 0);
    fprintf(f, "CrtFilter = %d\n", linear_filter == 2 ? 1 : 0);
    fprintf(f, "LinearFiltering = %d\n", (linear_filter == 1) ? 1 : 0);
    fprintf(f, "Shader = %s\n", shader ? shader : "");
    fprintf(f, "NoSpriteLimits = 1\n");
    fprintf(f, "OutputMethod = OpenGL\n");
    fprintf(f, "FrameBlend = 0\n");
    fprintf(f, "VSync = %d\n", vsync ? 1 : 0);
    fprintf(f, "Renderer = opengl\n\n");

    fprintf(f, "[Sound]\n");
    fprintf(f, "EnableAudio = 1\n");
    fprintf(f, "Volume = %d\n", volume);
    fprintf(f, "AudioFreq = 48000\n");
    fprintf(f, "AudioChannels = 2\n");
    fprintf(f, "AudioSamples = 2048\n\n");

    fprintf(f, "[KeyMap]\n");
    fprintf(f, "Fullscreen = Alt+Return\n");
    fprintf(f, "Turbo = Tab\n");
    fprintf(f, "Reset = Ctrl+r\n");
    fprintf(f, "Pause = Shift+p\n");
    fprintf(f, "ToggleWidescreen = Alt+w\n");
    fprintf(f, "SaveStateMenu = F11\n");
    fprintf(f, "Rewind = F12\n\n");

    fprintf(f, "[GamepadMap]\n");
    fprintf(f, "EnableGamepad1 = true\n");
    fprintf(f, "EnableGamepad2 = false\n");
    fprintf(f, "Controls = DpadUp, DpadDown, DpadLeft, DpadRight, Back, Start, B, A, Y, X, Lb, Rb\n");

    fclose(f);
}

extern "C" int run_snes_modern_launcher(
    const char *window_title,
    RecompLauncherCSettings *io,
    const RecompLauncherCGameInfo *game,
    const char *assets_dir,
    const char *initial_rom,
    char *out_rom_path, size_t out_rom_path_len)
{
    (void)assets_dir;

    // 1. Initialise settings from io and from config.ini if it exists
    int fullscreen = (io && io->fullscreen > 0) ? 1 : 1;
    int window_scale = (io && io->window_scale > 0) ? io->window_scale : 3;
    int widescreen = (io && io->widescreen > 0) ? 1 : 1;
    int display_aspect = (io && io->aspect_index >= 0) ? io->aspect_index : 1;
    int linear_filter = (io && io->linear_filter > 0) ? 1 : 1;
    int volume = (io && io->volume >= 0 && io->volume <= 100) ? io->volume : 100;
    int vsync = 1;
    int integer_scaling = 0;
    int shaders = 1;
    int crt_filter = 0;
    int color_mode = 1; // 1 = warm TV
    int refresh_rate = 0; // 0 = Auto monitor Hz

    const char *cfg_file = (game && game->config_path && game->config_path[0]) ? game->config_path : "config.ini";
    FILE *fcfg = fopen(cfg_file, "r");
    if (fcfg) {
        char line[256];
        while (fgets(line, sizeof(line), fcfg)) {
            int v = 0;
            char s[128];
            if (sscanf(line, "Fullscreen = %d", &v) == 1) fullscreen = v;
            else if (sscanf(line, "WindowScale = %d", &v) == 1) window_scale = v;
            else if (sscanf(line, "IntegerScaling = %d", &v) == 1) integer_scaling = v;
            else if (sscanf(line, "Shaders = %d", &v) == 1) shaders = v;
            else if (sscanf(line, "CrtFilter = %d", &v) == 1) crt_filter = v;
            else if (sscanf(line, "LinearFiltering = %d", &v) == 1) linear_filter = v;
            else if (sscanf(line, "VSync = %d", &v) == 1) vsync = v;
            else if (sscanf(line, "Volume = %d", &v) == 1) volume = v;
            else if (sscanf(line, "DisplayAspect = %127s", s) == 1) {
                if (strstr(s, "16:10") || strstr(s, "Deck") || strcmp(s, "2") == 0) display_aspect = 2;
                else if (strstr(s, "1:1") || strcmp(s, "3") == 0 || strstr(s, "Stretch")) display_aspect = 3;
                else if (strstr(s, "16:9") || strcmp(s, "1") == 0) display_aspect = 1;
                else display_aspect = 0;
            } else if (strstr(line, "crt-soft") != NULL) {
                linear_filter = 2; // CRT Scanlines
            }
        }
        fclose(fcfg);
    }
    if (crt_filter) linear_filter = 2; /* kept while shaders are off */
    widescreen = (display_aspect == 1 || display_aspect == 2) ? 1 : 0;

    char current_rom[MAX_PATH] = { 0 };
    if (initial_rom && initial_rom[0]) {
        strncpy(current_rom, initial_rom, sizeof(current_rom) - 1);
    } else {
        FILE *from = fopen("rom.cfg", "r");
        if (from) {
            if (fgets(current_rom, sizeof(current_rom), from)) {
                size_t l = strlen(current_rom);
                while (l > 0 && (current_rom[l - 1] == '\r' || current_rom[l - 1] == '\n')) {
                    current_rom[--l] = '\0';
                }
            }
            fclose(from);
        }
    }

    // Auto-detect by file name if still empty
    if (current_rom[0] == '\0') {
        const char *candidates[] = {
            "Illusion of Time (USA).sfc", "Illusion of Time.sfc", "Illusion of Gaia.sfc",
            "Terranigma (USA).sfc", "Terranigma.sfc",
            "Secret of Evermore (USA).sfc", "Secret of Evermore.sfc",
            "Ys III - Wanderers from Ys (USA).sfc", "Ys III - Wanderers from Ys (USA).smc",
            "Ys III - Wanderers from Ys.sfc", "Ys III.sfc",
            "The Legend of Zelda - A Link to the Past (USA).sfc", "The Legend of Zelda - A Link to the Past (USA).smc",
            "The Legend of Zelda - A Link to the Past.sfc", "Zelda.sfc",
            "Final Fantasy - Magic Quest (USA).smc", "Final Fantasy - Magic Quest (USA).sfc", "Final Fantasy - Mystic Quest.sfc",
            "Final Fantasy II (USA).smc", "Final Fantasy II (USA).sfc", "Final Fantasy II.sfc",
            "Final Fantasy III (USA).smc", "Final Fantasy III (USA).sfc", "Final Fantasy III.sfc",
            "Final Fantasy IV (USA).smc", "Final Fantasy IV (USA).sfc", "Final Fantasy IV.sfc",
            "Final Fantasy V (USA).smc", "Final Fantasy V (USA).sfc", "Final Fantasy V.sfc",
            "Final Fantasy VI (USA).smc", "Final Fantasy VI (USA).sfc", "Final Fantasy VI.sfc",
            "Lufia & The Fortress of Doom (USA).SMC", "Lufia & The Fortress of Doom (USA).sfc", "Lufia & The Fortress of Doom.sfc",
            "Lufia II - Rise of the Sinistrals (USA).smc", "Lufia II - Rise of the Sinistrals (USA).sfc", "Lufia II - Rise of the Sinistrals.sfc",
            "Lufia (USA).sfc", "Lufia (USA).smc", "Lufia.sfc",
            "rom.sfc", "rom.smc", NULL
        };
        for (int i = 0; candidates[i]; i++) {
            if (snes_file_exists(candidates[i])) {
                strncpy(current_rom, candidates[i], sizeof(current_rom) - 1);
                break;
            }
        }
    }

    // 2. Initialise SDL and create an adaptive fullscreen window
#if defined(LNG_SDL3)
    SDL_SetMainReady();
    SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD);
#else
    SDL_SetMainReady();
    SDL_Init(SDL_INIT_VIDEO | SDL_INIT_JOYSTICK);
#endif

    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);

    int win_w = 1920;
    int win_h = 1080;
    int detected_hz = 60;

#if defined(LNG_SDL3)
    SDL_DisplayID primary_disp = SDL_GetPrimaryDisplay();
    if (primary_disp != 0) {
        const SDL_DisplayMode *dm = SDL_GetDesktopDisplayMode(primary_disp);
        if (dm && dm->w > 0 && dm->h > 0) {
            win_w = dm->w;
            win_h = dm->h;
            if (dm->refresh_rate > 0.0f) detected_hz = (int)(dm->refresh_rate + 0.5f);
        }
    }
#else
    SDL_DisplayMode dm;
    if (SDL_GetDesktopDisplayMode(0, &dm) == 0 && dm.w > 0 && dm.h > 0) {
        win_w = dm.w;
        win_h = dm.h;
        if (dm.refresh_rate > 0) detected_hz = dm.refresh_rate;
    }
#endif

    const char *title_str = window_title ? window_title : (game && game->name ? game->name : "Super Nintendo - Modern Launcher");

#if defined(LNG_SDL3)
    SDL_Window *window = SDL_CreateWindow(
        title_str, win_w, win_h,
        SDL_WINDOW_OPENGL | SDL_WINDOW_FULLSCREEN | SDL_WINDOW_HIGH_PIXEL_DENSITY
    );
    if (!window) {
        window = SDL_CreateWindow(title_str, 1280, 720, SDL_WINDOW_OPENGL | SDL_WINDOW_HIGH_PIXEL_DENSITY);
    }
#else
    SDL_Window *window = SDL_CreateWindow(
        title_str, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, win_w, win_h,
        SDL_WINDOW_OPENGL | SDL_WINDOW_SHOWN | SDL_WINDOW_FULLSCREEN_DESKTOP | SDL_WINDOW_ALLOW_HIGHDPI
    );
    if (!window) {
        window = SDL_CreateWindow(title_str, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 1280, 720,
            SDL_WINDOW_OPENGL | SDL_WINDOW_SHOWN | SDL_WINDOW_ALLOW_HIGHDPI);
    }
#endif
    if (!window) return RECOMP_LAUNCHER_RESULT_UNAVAILABLE;

    SDL_GetWindowSize(window, &win_w, &win_h);

    SDL_GLContext gl_context = SDL_GL_CreateContext(window);
    SDL_GL_MakeCurrent(window, gl_context);
    SDL_GL_SetSwapInterval(1); // VSync on for very smooth rendering

#if defined(LNG_SDL3)
    SDL_Cursor *cursor_hand = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_POINTER);
    SDL_Cursor *cursor_arrow = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_DEFAULT);
#else
    SDL_Cursor *cursor_hand = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_HAND);
    SDL_Cursor *cursor_arrow = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_ARROW);
#endif

    // UI scale factor relative to 1080p
    float scale = (float)win_h / 1080.0f;
    if (scale < 0.80f) scale = 0.80f;
    if (scale > 2.50f) scale = 2.50f;

    // 3. Initialise Dear ImGui
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO &io_imgui = ImGui::GetIO();
    io_imgui.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io_imgui.ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;
    io_imgui.IniFilename = NULL;

    ImFont *font_title = NULL;
    ImFont *font_large = NULL;
    ImFont *font_bold = NULL;
    ImFont *font_regular = NULL;
    ImFont *font_small = NULL;

    const char *bold_candidates[] = {
        "assets/fonts/LatoLatin-Bold.ttf",
        "recomp-ui/assets/common/fonts/LatoLatin-Bold.ttf",
        "../assets/fonts/LatoLatin-Bold.ttf",
        NULL
    };
    const char *reg_candidates[] = {
        "assets/fonts/LatoLatin-Regular.ttf",
        "recomp-ui/assets/common/fonts/LatoLatin-Regular.ttf",
        "../assets/fonts/LatoLatin-Regular.ttf",
        NULL
    };

    const char *found_bold = NULL;
    for (int i = 0; bold_candidates[i]; i++) {
        if (snes_file_exists(bold_candidates[i])) {
            found_bold = bold_candidates[i];
            break;
        }
    }
    const char *found_reg = NULL;
    for (int i = 0; reg_candidates[i]; i++) {
        if (snes_file_exists(reg_candidates[i])) {
            found_reg = reg_candidates[i];
            break;
        }
    }

    if (found_bold) {
        font_title = io_imgui.Fonts->AddFontFromFileTTF(found_bold, 40.0f * scale);
        font_large = io_imgui.Fonts->AddFontFromFileTTF(found_bold, 28.0f * scale);
        font_bold  = io_imgui.Fonts->AddFontFromFileTTF(found_bold, 22.0f * scale);
    }
    if (found_reg) {
        font_regular = io_imgui.Fonts->AddFontFromFileTTF(found_reg, 19.0f * scale);
        font_small   = io_imgui.Fonts->AddFontFromFileTTF(found_reg, 15.0f * scale);
    }
    if (!font_regular) {
        io_imgui.Fonts->AddFontDefault();
    }

#if defined(LNG_SDL3)
    ImGui_ImplSDL3_InitForOpenGL(window, gl_context);
#else
    ImGui_ImplSDL2_InitForOpenGL(window, gl_context);
#endif
    ImGui_ImplOpenGL3_Init("#version 330");

    // 4. Load the game's vertical poster
    int poster_w = 0, poster_h = 0;
    const char *poster_candidates[] = {
        "assets/img/poster.bmp",
        (game && game->boxart_path) ? game->boxart_path : NULL,
        "assets/img/boxart.bmp",
        "assets/img/boxart.tga",
        "../assets/img/poster.bmp",
        NULL
    };
    GLuint poster_tex = 0;
    for (int i = 0; poster_candidates[i]; i++) {
        if (poster_candidates[i] && snes_file_exists(poster_candidates[i])) {
            poster_tex = load_texture_from_bmp(poster_candidates[i], &poster_w, &poster_h);
            if (poster_tex) break;
        }
    }

    // 5. Visual style: Deep Navy + Slate Card + Vibrant Orange (Sega Rally Revo style)
    ImGuiStyle &style = ImGui::GetStyle();
    style.WindowRounding    = 0.0f;
    style.FrameRounding     = 6.0f * scale;
    style.ItemSpacing       = ImVec2(12.0f * scale, 12.0f * scale);
    style.ItemInnerSpacing  = ImVec2(10.0f * scale, 8.0f * scale);
    style.ScrollbarRounding = 4.0f * scale;
    style.GrabRounding      = 5.0f * scale;
    style.FramePadding      = ImVec2(12.0f * scale, 8.0f * scale);

    ImVec4 *colors = style.Colors;
    colors[ImGuiCol_WindowBg]             = ImVec4(0.047f, 0.071f, 0.122f, 1.00f); // #0C121F Deep Navy
    colors[ImGuiCol_ChildBg]              = ImVec4(0.063f, 0.094f, 0.157f, 1.00f); // #101828 Slate Card
    colors[ImGuiCol_Border]               = ImVec4(0.141f, 0.200f, 0.314f, 1.00f);
    colors[ImGuiCol_FrameBg]              = ImVec4(0.090f, 0.133f, 0.220f, 1.00f);
    colors[ImGuiCol_FrameBgHovered]       = ImVec4(0.125f, 0.180f, 0.290f, 1.00f);
    colors[ImGuiCol_FrameBgActive]        = ImVec4(0.160f, 0.224f, 0.353f, 1.00f);
    colors[ImGuiCol_TitleBg]              = ImVec4(0.047f, 0.071f, 0.122f, 1.00f);
    colors[ImGuiCol_TitleBgActive]        = ImVec4(0.047f, 0.071f, 0.122f, 1.00f);
    colors[ImGuiCol_CheckMark]            = ImVec4(1.000f, 0.463f, 0.000f, 1.00f); // Vibrant Orange
    colors[ImGuiCol_SliderGrab]           = ImVec4(1.000f, 0.463f, 0.000f, 1.00f);
    colors[ImGuiCol_SliderGrabActive]     = ImVec4(1.000f, 0.600f, 0.200f, 1.00f);
    colors[ImGuiCol_Button]               = ImVec4(0.094f, 0.141f, 0.231f, 1.00f);
    colors[ImGuiCol_ButtonHovered]        = ImVec4(0.137f, 0.200f, 0.322f, 1.00f);
    colors[ImGuiCol_ButtonActive]         = ImVec4(0.180f, 0.259f, 0.412f, 1.00f);
    colors[ImGuiCol_Header]               = ImVec4(1.000f, 0.463f, 0.000f, 0.25f);
    colors[ImGuiCol_HeaderHovered]        = ImVec4(1.000f, 0.463f, 0.000f, 0.40f);
    colors[ImGuiCol_HeaderActive]         = ImVec4(1.000f, 0.463f, 0.000f, 0.60f);
    colors[ImGuiCol_Text]                 = ImVec4(0.950f, 0.960f, 0.980f, 1.00f);
    colors[ImGuiCol_TextDisabled]         = ImVec4(0.500f, 0.580f, 0.680f, 1.00f);

    int active_tab = 0; // 0: Play, 1: Picture, 2: Controls, 3: Audio
    int active_preset = (widescreen && display_aspect == 1 && window_scale >= 3) ? 0 : ((widescreen && display_aspect == 2) ? 1 : ((!widescreen || display_aspect == 0) ? 2 : 3));
    bool running = true;
    int result_action = RECOMP_LAUNCHER_RESULT_LAUNCH;

    // Detect the game title
    const char *game_display_title = (game && game->name) ? game->name : "Super Nintendo Recomp";
    bool is_iot = (strstr(game_display_title, "Illusion") != NULL);
    bool is_terra = (strstr(game_display_title, "Terranigma") != NULL);
    bool is_soe = (strstr(game_display_title, "Evermore") != NULL);
    bool is_ys = (strstr(game_display_title, "Ys") != NULL);
    bool is_zelda = (strstr(game_display_title, "Zelda") != NULL || strstr(game_display_title, "Link") != NULL);
    bool is_ff = (strstr(game_display_title, "Final Fantasy") != NULL);
    bool is_lufia = (strstr(game_display_title, "Lufia") != NULL);

    while (running) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
#if defined(LNG_SDL3)
            ImGui_ImplSDL3_ProcessEvent(&event);
            if (event.type == SDL_EVENT_QUIT) {
                running = false;
                result_action = RECOMP_LAUNCHER_RESULT_QUIT;
            } else if (event.type == SDL_EVENT_KEY_DOWN) {
                if (event.key.scancode == SDL_SCANCODE_ESCAPE) {
                    running = false;
                    result_action = RECOMP_LAUNCHER_RESULT_QUIT;
                } else if (event.key.scancode == SDL_SCANCODE_RETURN || event.key.scancode == SDL_SCANCODE_KP_ENTER) {
                    running = false;
                    result_action = RECOMP_LAUNCHER_RESULT_LAUNCH;
                } else if (event.key.scancode == SDL_SCANCODE_F11 ||
                           (event.key.scancode == SDL_SCANCODE_RETURN && (event.key.mod & SDL_KMOD_ALT))) {
                    Uint32 wflags = SDL_GetWindowFlags(window);
                    if (wflags & SDL_WINDOW_FULLSCREEN) {
                        SDL_SetWindowFullscreen(window, false);
                        SDL_SetWindowSize(window, (int)(1280 * scale), (int)(720 * scale));
                        SDL_SetWindowPosition(window, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
                    } else {
                        SDL_SetWindowFullscreen(window, true);
                    }
                }
            } else if (event.type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED || event.type == SDL_EVENT_WINDOW_RESIZED) {
                win_w = event.window.data1;
                win_h = event.window.data2;
            }
#else
            ImGui_ImplSDL2_ProcessEvent(&event);
            if (event.type == SDL_QUIT) {
                running = false;
                result_action = RECOMP_LAUNCHER_RESULT_QUIT;
            } else if (event.type == SDL_KEYDOWN) {
                if (event.key.keysym.scancode == SDL_SCANCODE_ESCAPE) {
                    running = false;
                    result_action = RECOMP_LAUNCHER_RESULT_QUIT;
                } else if (event.key.keysym.scancode == SDL_SCANCODE_RETURN || event.key.keysym.scancode == SDL_SCANCODE_KP_ENTER) {
                    running = false;
                    result_action = RECOMP_LAUNCHER_RESULT_LAUNCH;
                } else if (event.key.keysym.scancode == SDL_SCANCODE_F11 ||
                           (event.key.keysym.scancode == SDL_SCANCODE_RETURN && (event.key.mod & KMOD_ALT))) {
                    Uint32 wflags = SDL_GetWindowFlags(window);
                    if (wflags & SDL_WINDOW_FULLSCREEN_DESKTOP) {
                        SDL_SetWindowFullscreen(window, 0);
                        SDL_SetWindowSize(window, (int)(1280 * scale), (int)(720 * scale));
                        SDL_SetWindowPosition(window, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
                    } else {
                        SDL_SetWindowFullscreen(window, SDL_WINDOW_FULLSCREEN_DESKTOP);
                    }
                }
            } else if (event.type == SDL_WINDOWEVENT && event.window.event == SDL_WINDOWEVENT_RESIZED) {
                win_w = event.window.data1;
                win_h = event.window.data2;
            }
#endif
        }

        ImGui_ImplOpenGL3_NewFrame();
#if defined(LNG_SDL3)
        ImGui_ImplSDL3_NewFrame();
#else
        ImGui_ImplSDL2_NewFrame();
#endif
        ImGui::NewFrame();

        if (io_imgui.DisplaySize.x > 0 && io_imgui.DisplaySize.y > 0) {
            win_w = (int)io_imgui.DisplaySize.x;
            win_h = (int)io_imgui.DisplaySize.y;
        }

        // Main fullscreen canvas
        ImGui::SetNextWindowPos(ImVec2(0, 0));
        ImGui::SetNextWindowSize(ImVec2((float)win_w, (float)win_h));
        ImGui::Begin("SNESLauncherMain", NULL,
                     ImGuiWindowFlags_NoTitleBar |
                     ImGuiWindowFlags_NoResize |
                     ImGuiWindowFlags_NoMove |
                     ImGuiWindowFlags_NoScrollbar |
                     ImGuiWindowFlags_NoBringToFrontOnFocus);

        ImDrawList *draw = ImGui::GetWindowDrawList();

        // ── Background: the cover painting, whole and without lettering ──
        float banner_h = 24.0f * scale;
        float footer_h = 100.0f * scale;
        if (poster_tex && poster_w > 0 && poster_h > 0) {
            // The part of the box that holds only the painting.
            const ImVec2 uv0(0.0f, 0.185f), uv1(0.711f, 0.782f);
            float art = ((uv1.x - uv0.x) * poster_w) / ((uv1.y - uv0.y) * poster_h);
            // Fit inside the window: never zoom past it, never stretch.
            float img_w = (float)win_w, img_h = img_w / art;
            if (img_h > (float)win_h) { img_h = (float)win_h; img_w = img_h * art; }
            ImVec2 p0(((float)win_w - img_w) * 0.5f, ((float)win_h - img_h) * 0.5f);
            ImVec2 p1(p0.x + img_w, p0.y + img_h);
            draw->AddImage((ImTextureID)(intptr_t)poster_tex, p0, p1, uv0, uv1);
            // Fade the picture's edges into the window colour.
            const ImU32 bg = IM_COL32(12, 18, 31, 255), none = IM_COL32(12, 18, 31, 0);
            float fx = img_w * 0.10f, fy = img_h * 0.10f;
            if (p0.x > 0.5f) {
                draw->AddRectFilledMultiColor(p0, ImVec2(p0.x + fx, p1.y), bg, none, none, bg);
                draw->AddRectFilledMultiColor(ImVec2(p1.x - fx, p0.y), p1, none, bg, bg, none);
            }
            if (p0.y > 0.5f) {
                draw->AddRectFilledMultiColor(p0, ImVec2(p1.x, p0.y + fy), bg, bg, none, none);
                draw->AddRectFilledMultiColor(ImVec2(p0.x, p1.y - fy), p1, none, none, bg, bg);
            }
        }

        // ── Below: settings and presets ──────────────────────────────
        float right_w = (float)win_w - 48.0f * scale;
        if (right_w > 1040.0f * scale) right_w = 1040.0f * scale;
        float panel_x = ((float)win_w - right_w) * 0.5f;
        draw->AddRectFilled(ImVec2(panel_x - 20.0f * scale, banner_h - 12.0f * scale),
                            ImVec2(panel_x + right_w + 4.0f * scale, (float)win_h - 10.0f * scale),
                            IM_COL32(12, 18, 31, 185), 14.0f * scale);
        ImGui::SetCursorPos(ImVec2(panel_x, banner_h));
        ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
        ImGui::BeginChild("RightPanel", ImVec2(right_w, (float)win_h - banner_h - footer_h), false);
        ImGui::PopStyleColor();

        // Tabs (Play, Picture, Controls, Audio)
        const char *tabs[] = { "Play", "Picture", "Controls", "Audio" };
        if (font_large) ImGui::PushFont(font_large);
        for (int t = 0; t < 4; t++) {
            if (t > 0) ImGui::SameLine(0, 24.0f * scale);
            bool is_selected = (active_tab == t);
            if (is_selected) {
                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.50f, 0.05f, 1.0f));
            } else {
                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.70f, 0.76f, 0.85f, 1.0f));
            }

            if (ImGui::Button(tabs[t], ImVec2(0, 36.0f * scale))) {
                active_tab = t;
            }
            ImGui::PopStyleColor();

            if (is_selected) {
                ImVec2 bmin = ImGui::GetItemRectMin();
                ImVec2 bmax = ImGui::GetItemRectMax();
                draw->AddLine(ImVec2(bmin.x, bmax.y + 2), ImVec2(bmax.x, bmax.y + 2), IM_COL32(255, 120, 0, 255), 3.0f * scale);
            }
        }
        if (font_large) ImGui::PopFont();

        ImVec2 sep_pos = ImGui::GetCursorScreenPos();
        draw->AddLine(ImVec2(sep_pos.x, sep_pos.y + 8 * scale), ImVec2(sep_pos.x + right_w - 40.0f * scale, sep_pos.y + 8 * scale), IM_COL32(36, 51, 80, 255), 1.5f);
        ImGui::Dummy(ImVec2(0, 18.0f * scale));

        auto shader_switch = [&](float height) {
            ImGui::Text("Shaders:");
            ImGui::SameLine(320.0f * scale);
            for (int on = 0; on < 2; on++) {
                if (on) ImGui::SameLine(0, 8.0f * scale);
                bool cur = (shaders != 0) == (on != 0);
                if (cur) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(1.0f, 0.45f, 0.0f, 0.95f));
                if (ImGui::Button(on ? "On##shader_on" : "Off##shader_off", ImVec2(75.0f * scale, height * scale)))
                    shaders = on;
                if (cur) ImGui::PopStyleColor();
            }
        };

        // ── TAB 0: PLAY ─────────────────────────────────────────────
        if (active_tab == 0) {
            if (font_bold) ImGui::PushFont(font_bold);
            ImGui::TextColored(ImVec4(0.78f, 0.84f, 0.92f, 1.0f), "Super Nintendo ROM file:");
            if (font_bold) ImGui::PopFont();

            if (font_regular) ImGui::PushFont(font_regular);
            float input_w = right_w - 180.0f * scale;
            if (input_w < 300.0f) input_w = 300.0f;
            ImGui::PushItemWidth(input_w);
            ImGui::InputText("##snes_rom_path", current_rom, sizeof(current_rom), ImGuiInputTextFlags_ReadOnly);
            ImGui::PopItemWidth();

            ImGui::SameLine();
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.12f, 0.18f, 0.30f, 1.0f));
            ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(1.0f, 0.46f, 0.0f, 0.8f));
            ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1.0f);
            if (ImGui::Button("Browse...", ImVec2(120.0f * scale, 0))) {
                char picked[MAX_PATH] = { 0 };
                if (prompt_browse_rom(window, picked, sizeof(picked))) {
                    strncpy(current_rom, picked, sizeof(current_rom) - 1);
                }
            }
            ImGui::PopStyleVar();
            ImGui::PopStyleColor(2);

            if (current_rom[0] != '\0' && snes_file_exists(current_rom)) {
                ImGui::TextColored(ImVec4(0.20f, 0.88f, 0.45f, 1.0f), "ROM found: %s [OK]", current_rom);
            } else {
                ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.20f, 1.0f), "Notice: copy your ROM (.sfc/.smc) into the game folder or click Browse.");
            }
            if (font_regular) ImGui::PopFont();

            ImGui::Dummy(ImVec2(0, 16.0f * scale));

            // Look presets
            if (font_bold) ImGui::PushFont(font_bold);
            ImGui::TextColored(ImVec4(0.90f, 0.93f, 0.98f, 1.0f), "Look presets:");
            if (font_bold) ImGui::PopFont();

            struct PresetCard {
                const char *badge;
                const char *title;
                const char *sub1;
                const char *sub2;
            } cards[4] = {
                { "Experimental", "Modern", "1920x1080 (16:9)", "144 Hz, Wide FOV, Smooth" },
                { NULL, "Steam Deck", "1280x800 (16:10)", "60 Hz, Native 16:10 FOV" },
                { "Recommended", "Original 1994", "1280x960 (4:3)", "60 Hz, Sharp Pixels / Retro" },
                { NULL, "Custom", "Adjustable", "Set up in Picture or Play" }
            };

            float card_w = 210.0f * scale;
            float card_h = 135.0f * scale;

            for (int i = 0; i < 4; i++) {
                if (i > 0) ImGui::SameLine(0, 16.0f * scale);
                bool sel = (active_preset == i);

                ImGui::PushID(i);
                ImVec2 p_min = ImGui::GetCursorScreenPos();
                ImVec2 p_max = ImVec2(p_min.x + card_w, p_min.y + card_h);

                bool clicked = ImGui::InvisibleButton("##card_btn", ImVec2(card_w, card_h));
                bool card_hovered = ImGui::IsItemHovered();
                if (card_hovered) {
                    ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                }

                ImU32 bg_col = sel ? IM_COL32(20, 34, 58, 255) : (card_hovered ? IM_COL32(22, 32, 52, 255) : IM_COL32(15, 23, 38, 255));
                ImU32 border_col = sel ? IM_COL32(255, 115, 0, 255) : (card_hovered ? IM_COL32(255, 150, 40, 255) : IM_COL32(40, 58, 90, 255));

                draw->AddRectFilled(p_min, p_max, bg_col, 8.0f * scale);
                draw->AddRect(p_min, p_max, border_col, 8.0f * scale, 0, sel ? 2.5f * scale : (card_hovered ? 2.0f * scale : 1.0f));

                if (cards[i].badge) {
                    if (font_small) ImGui::PushFont(font_small);
                    draw->AddText(ImVec2(p_min.x + 14.0f * scale, p_min.y + 12.0f * scale), IM_COL32(255, 120, 0, 255), cards[i].badge);
                    if (font_small) ImGui::PopFont();
                }

                float text_y = cards[i].badge ? 38.0f * scale : 20.0f * scale;
                if (font_bold) ImGui::PushFont(font_bold);
                draw->AddText(ImVec2(p_min.x + 14.0f * scale, p_min.y + text_y), IM_COL32(255, 255, 255, 255), cards[i].title);
                if (font_bold) ImGui::PopFont();

                if (font_regular) ImGui::PushFont(font_regular);
                draw->AddText(ImVec2(p_min.x + 14.0f * scale, p_min.y + text_y + 30.0f * scale), IM_COL32(148, 163, 184, 255), cards[i].sub1);
                if (font_regular) ImGui::PopFont();

                if (font_small) ImGui::PushFont(font_small);
                draw->AddText(ImVec2(p_min.x + 14.0f * scale, p_min.y + text_y + 54.0f * scale), IM_COL32(100, 116, 139, 255), cards[i].sub2);
                if (font_small) ImGui::PopFont();

                if (clicked) {
                    active_preset = i;
                    if (i == 0) { // Modern
                        fullscreen = 1; window_scale = 3; widescreen = 1; display_aspect = 1; linear_filter = 1; vsync = 1; refresh_rate = 0; integer_scaling = 0; color_mode = 1;
                    } else if (i == 1) { // Steam Deck
                        fullscreen = 1; window_scale = 2; widescreen = 1; display_aspect = 2; linear_filter = 1; vsync = 1; refresh_rate = 60; integer_scaling = 0; color_mode = 1;
                    } else if (i == 2) { // Original 1994
                        fullscreen = 0; window_scale = 3; widescreen = 0; display_aspect = 0; linear_filter = 0; vsync = 1; refresh_rate = 60; integer_scaling = 1; color_mode = 1;
                    }
                }
                ImGui::PopID();
            }

            ImGui::Dummy(ImVec2(0, 18.0f * scale));

            // Enhancements and options
            if (font_bold) ImGui::PushFont(font_bold);
            ImGui::TextColored(ImVec4(0.90f, 0.93f, 0.98f, 1.0f), "Engine Enhancements:");
            if (font_bold) ImGui::PopFont();

            // Widescreen Mode (True FOV)
            if (font_regular) ImGui::PushFont(font_regular);
            ImGui::TextColored(ImVec4(0.75f, 0.80f, 0.90f, 1.0f), "Widescreen Mode (True FOV):");
            ImGui::SameLine(320.0f * scale);
            const char *ws_modes[] = { "16:9 (PC/TV)", "16:10 (Deck)", "4:3 Original" };
            for (int m = 0; m < 3; m++) {
                if (m > 0) ImGui::SameLine(0, 8.0f * scale);
                int m_aspect = (m == 0) ? 1 : ((m == 1) ? 2 : 0);
                bool is_cur = (display_aspect == m_aspect);
                float bw = (m == 0) ? 130.0f * scale : ((m == 1) ? 130.0f * scale : 110.0f * scale);
                if (is_cur) {
                    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(1.0f, 0.45f, 0.0f, 0.95f));
                    ImGui::Button(ws_modes[m], ImVec2(bw, 36.0f * scale));
                    ImGui::PopStyleColor();
                } else {
                    if (ImGui::Button(ws_modes[m], ImVec2(bw, 36.0f * scale))) {
                        display_aspect = m_aspect;
                        widescreen = (m_aspect == 1 || m_aspect == 2) ? 1 : 0;
                        active_preset = 3;
                    }
                }
            }
            ImGui::TextColored(ImVec4(0.55f, 0.63f, 0.74f, 1.0f),
                               "Widens the camera's view to native 16:9 or 16:10 without distorting sprites or stretching the image.");

            shader_switch(36.0f);
            ImGui::TextColored(ImVec4(0.55f, 0.63f, 0.74f, 1.0f),
                               "HD-2D in widescreen, or CRT scanlines if chosen under Picture.");

            ImGui::Dummy(ImVec2(0, 6.0f * scale));

            // Refresh rate (Hz)
            ImGui::TextColored(ImVec4(0.75f, 0.80f, 0.90f, 1.0f), "Refresh Rate (Hz):");
            ImGui::SameLine(320.0f * scale);
            int hz_options[] = { 60, 144, 240, 360, 0 };
            for (int h = 0; h < 5; h++) {
                if (h > 0) ImGui::SameLine(0, 8.0f * scale);
                bool is_cur = (refresh_rate == hz_options[h]);
                char hlabel[48];
                if (hz_options[h] == 0) {
                    snprintf(hlabel, sizeof(hlabel), "Auto (%d Hz)##hz_auto", detected_hz);
                } else {
                    snprintf(hlabel, sizeof(hlabel), "%d Hz##hz_%d", hz_options[h], hz_options[h]);
                }
                float btn_w = (hz_options[h] == 0) ? 140.0f * scale : 75.0f * scale;
                if (is_cur) {
                    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(1.0f, 0.45f, 0.0f, 0.95f));
                    ImGui::Button(hlabel, ImVec2(btn_w, 36.0f * scale));
                    ImGui::PopStyleColor();
                } else {
                    if (ImGui::Button(hlabel, ImVec2(btn_w, 36.0f * scale))) {
                        refresh_rate = hz_options[h];
                        active_preset = 3;
                    }
                }
            }
            ImGui::TextColored(ImVec4(0.55f, 0.63f, 0.74f, 1.0f),
                               "Camera and frame sync: 60Hz classic, 144/240/360Hz gaming, or Auto (your display's %d Hz).", detected_hz);
            if (font_regular) ImGui::PopFont();
        }

        // ── TAB 1: PICTURE ───────────────────────────────────────
        else if (active_tab == 1) {
            if (font_large) ImGui::PushFont(font_large);
            ImGui::TextColored(ImVec4(0.90f, 0.93f, 0.98f, 1.0f), "Display & Motion Settings");
            if (font_large) ImGui::PopFont();
            ImGui::Dummy(ImVec2(0, 6.0f * scale));

            if (font_regular) ImGui::PushFont(font_regular);

            if (font_bold) ImGui::PushFont(font_bold);
            ImGui::TextColored(ImVec4(1.0f, 0.50f, 0.05f, 1.0f), "Display");
            if (font_bold) ImGui::PopFont();

            // Fullscreen
            ImGui::Text("Fullscreen:");
            ImGui::SameLine(320.0f * scale);
            if (fullscreen) {
                if (ImGui::Button("Off##fs_off", ImVec2(75.0f * scale, 30.0f * scale))) { fullscreen = 0; active_preset = 3; }
                ImGui::SameLine();
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(1.0f, 0.45f, 0.0f, 0.95f));
                ImGui::Button("On##fs_on", ImVec2(75.0f * scale, 30.0f * scale));
                ImGui::PopStyleColor();
            } else {
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.20f, 0.28f, 0.42f, 0.95f));
                ImGui::Button("Off##fs_off", ImVec2(75.0f * scale, 30.0f * scale));
                ImGui::PopStyleColor();
                ImGui::SameLine();
                if (ImGui::Button("On##fs_on", ImVec2(75.0f * scale, 30.0f * scale))) { fullscreen = 1; active_preset = 3; }
            }

            // VSync
            ImGui::Text("VSync (vertical sync):");
            ImGui::SameLine(320.0f * scale);
            if (vsync) {
                if (ImGui::Button("Off##vs_off", ImVec2(75.0f * scale, 30.0f * scale))) { vsync = 0; active_preset = 3; }
                ImGui::SameLine();
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(1.0f, 0.45f, 0.0f, 0.95f));
                ImGui::Button("On##vs_on", ImVec2(75.0f * scale, 30.0f * scale));
                ImGui::PopStyleColor();
            } else {
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.20f, 0.28f, 0.42f, 0.95f));
                ImGui::Button("Off##vs_off", ImVec2(75.0f * scale, 30.0f * scale));
                ImGui::PopStyleColor();
                ImGui::SameLine();
                if (ImGui::Button("On##vs_on", ImVec2(75.0f * scale, 30.0f * scale))) { vsync = 1; active_preset = 3; }
            }

            // Aspect
            ImGui::Text("Screen Mode / Aspect:");
            ImGui::SameLine(320.0f * scale);
            const char *asp_opts[] = { "4:3 Classic", "16:9 Widescreen", "16:10 Steam Deck", "Stretch to Fill" };
            for (int a = 0; a < 4; a++) {
                if (a > 0) ImGui::SameLine(0, 8.0f * scale);
                bool is_a = (display_aspect == a);
                float btn_w = (a == 1) ? 165.0f * scale : ((a == 2) ? 150.0f * scale : 120.0f * scale);
                if (is_a) {
                    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(1.0f, 0.45f, 0.0f, 0.95f));
                    ImGui::Button(asp_opts[a], ImVec2(btn_w, 30.0f * scale));
                    ImGui::PopStyleColor();
                } else {
                    if (ImGui::Button(asp_opts[a], ImVec2(btn_w, 30.0f * scale))) {
                        display_aspect = a;
                        widescreen = (a == 1 || a == 2) ? 1 : 0;
                        active_preset = 3;
                    }
                }
            }

            // Graphics filter
            ImGui::Text("Graphics Filter:");
            ImGui::SameLine(320.0f * scale);
            const char *filter_labels[] = { "Sharp", "Smooth", "CRT Scanlines" };
            for (int f = 0; f < 3; f++) {
                if (f > 0) ImGui::SameLine();
                bool f_cur = (linear_filter == f);
                float f_w = (f == 2) ? 140.0f * scale : 120.0f * scale;
                if (f_cur) {
                    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(1.0f, 0.45f, 0.0f, 0.95f));
                    ImGui::Button(filter_labels[f], ImVec2(f_w, 30.0f * scale));
                    ImGui::PopStyleColor();
                } else {
                    if (ImGui::Button(filter_labels[f], ImVec2(f_w, 30.0f * scale))) {
                        linear_filter = f;
                        active_preset = 3;
                    }
                }
            }

            shader_switch(30.0f);

            // Integer scaling
            ImGui::Text("Integer scaling:");
            ImGui::SameLine(320.0f * scale);
            if (integer_scaling) {
                if (ImGui::Button("Off##is_off", ImVec2(75.0f * scale, 30.0f * scale))) { integer_scaling = 0; active_preset = 3; }
                ImGui::SameLine();
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(1.0f, 0.45f, 0.0f, 0.95f));
                ImGui::Button("On##is_on", ImVec2(75.0f * scale, 30.0f * scale));
                ImGui::PopStyleColor();
            } else {
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.20f, 0.28f, 0.42f, 0.95f));
                ImGui::Button("Off##is_off", ImVec2(75.0f * scale, 30.0f * scale));
                ImGui::PopStyleColor();
                ImGui::SameLine();
                if (ImGui::Button("On##is_on", ImVec2(75.0f * scale, 30.0f * scale))) { integer_scaling = 1; active_preset = 3; }
            }

            // Colour palette
            ImGui::Text("Colours:");
            ImGui::SameLine(320.0f * scale);
            if (color_mode) {
                if (ImGui::Button("Raw (Original)##col_raw", ImVec2(130.0f * scale, 30.0f * scale))) { color_mode = 0; active_preset = 3; }
                ImGui::SameLine();
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(1.0f, 0.45f, 0.0f, 0.95f));
                ImGui::Button("As on a TV (Warm)##col_tv", ImVec2(165.0f * scale, 30.0f * scale));
                ImGui::PopStyleColor();
            } else {
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.20f, 0.28f, 0.42f, 0.95f));
                ImGui::Button("Raw (Original)##col_raw", ImVec2(130.0f * scale, 30.0f * scale));
                ImGui::PopStyleColor();
                ImGui::SameLine();
                if (ImGui::Button("As on a TV (Warm)##col_tv", ImVec2(165.0f * scale, 30.0f * scale))) { color_mode = 1; active_preset = 3; }
            }

            // Internal resolution scale
            ImGui::Text("Internal Resolution / Scale:");
            ImGui::SameLine(320.0f * scale);
            const char *scales[] = { "1x (256x224)", "2x (720p)", "3x (1080p)", "4x (1440p 2K)", "5x (2160p 4K)" };
            int cur_scale_idx = window_scale - 1;
            if (cur_scale_idx < 0) cur_scale_idx = 0;
            if (cur_scale_idx > 4) cur_scale_idx = 4;
            ImGui::PushItemWidth(200.0f * scale);
            if (ImGui::Combo("##win_scale", &cur_scale_idx, scales, 5)) {
                window_scale = cur_scale_idx + 1;
                active_preset = 3;
            }
            ImGui::PopItemWidth();

            ImGui::Dummy(ImVec2(0, 8.0f * scale));

            if (font_bold) ImGui::PushFont(font_bold);
            ImGui::TextColored(ImVec4(1.0f, 0.50f, 0.05f, 1.0f), "Motion");
            if (font_bold) ImGui::PopFont();

            ImGui::Text("Refresh Rate / High Frame Rate:");
            ImGui::SameLine(320.0f * scale);
            int hz_opts_pic[] = { 60, 144, 240, 360, 0 };
            for (int h = 0; h < 5; h++) {
                if (h > 0) ImGui::SameLine();
                bool is_c = (refresh_rate == hz_opts_pic[h]);
                char h_lbl[48];
                if (hz_opts_pic[h] == 0) {
                    snprintf(h_lbl, sizeof(h_lbl), "Auto (%d Hz)##hz_pic_auto", detected_hz);
                } else {
                    snprintf(h_lbl, sizeof(h_lbl), "%d Hz##hz_pic_%d", hz_opts_pic[h], hz_opts_pic[h]);
                }
                float b_w = (hz_opts_pic[h] == 0) ? 140.0f * scale : 75.0f * scale;
                if (is_c) {
                    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(1.0f, 0.45f, 0.0f, 0.95f));
                    ImGui::Button(h_lbl, ImVec2(b_w, 30.0f * scale));
                    ImGui::PopStyleColor();
                } else {
                    if (ImGui::Button(h_lbl, ImVec2(b_w, 30.0f * scale))) {
                        refresh_rate = hz_opts_pic[h];
                        active_preset = 3;
                    }
                }
            }
            ImGui::TextColored(ImVec4(0.55f, 0.63f, 0.74f, 1.0f),
                               "Auto syncs to your monitor's detected refresh rate (%d Hz).", detected_hz);

            if (font_regular) ImGui::PopFont();
        }

        // ── TAB 2: CONTROLS ─────────────────────────────────────
        else if (active_tab == 2) {
            if (font_large) ImGui::PushFont(font_large);
            ImGui::TextColored(ImVec4(0.90f, 0.93f, 0.98f, 1.0f), "Gamepad and Keyboard Mapping");
            if (font_large) ImGui::PopFont();
            ImGui::Dummy(ImVec2(0, 8.0f * scale));

            if (font_regular) ImGui::PushFont(font_regular);
            const char *pad_name = NULL;
#if defined(LNG_SDL3)
            int pad_count = 0;
            SDL_JoystickID *pads = SDL_GetGamepads(&pad_count);
            if (pad_count > 0 && pads) {
                pad_name = SDL_GetGamepadNameForID(pads[0]);
            }
#else
            int pad_count = SDL_NumJoysticks();
            if (pad_count > 0) {
                pad_name = SDL_JoystickNameForIndex(0);
            }
#endif
            if (pad_name && pad_name[0]) {
                ImGui::TextColored(ImVec4(0.20f, 0.88f, 0.45f, 1.0f), "Gamepad detected: %s", pad_name);
            } else {
                ImGui::TextColored(ImVec4(0.70f, 0.76f, 0.85f, 1.0f),
                                   "Keyboard active (connect any Xbox, PlayStation or Switch controller over USB/Bluetooth).");
            }
#if defined(LNG_SDL3)
            if (pads) SDL_free(pads);
#endif

            ImGui::Dummy(ImVec2(0, 10.0f * scale));

            if (ImGui::BeginTable("KeymapTable", 3, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg)) {
                ImGui::TableSetupColumn("In-Game Action", ImGuiTableColumnFlags_WidthFixed, 240.0f * scale);
                ImGui::TableSetupColumn("Keyboard", ImGuiTableColumnFlags_WidthFixed, 300.0f * scale);
                ImGui::TableSetupColumn("Gamepad (Xbox / PlayStation / Switch)", ImGuiTableColumnFlags_WidthStretch);
                ImGui::TableHeadersRow();

                const char *actions_iot[][3] = {
                    { "Move character", "Arrow keys / W A S D", "D-Pad and Left Stick" },
                    { "Attack / Run", "Z  /  Space", "A button (PlayStation Cross)" },
                    { "Flute / Talk", "X", "B button (PlayStation Circle)" },
                    { "Telekinetic defence", "C  /  V", "LB / RB shoulders (L / R)" },
                    { "Menu / Inventory", "Enter", "Start / Options button" },
                    { "Change transformation", "Shift / S", "Y / X button" },
                    { "Fullscreen", "Alt + Enter  /  F11", "Guide / Touchpad" },
                    { "Quit Game", "Escape (Esc)", "Back / Select button" }
                };

                const char *actions_terra[][3] = {
                    { "Move Ark", "Arrow keys / W A S D", "D-Pad and Left Stick" },
                    { "Attack / Strike", "Z  /  Space", "A button (PlayStation Cross)" },
                    { "Jump", "X", "B button (PlayStation Circle)" },
                    { "Run / Push", "A  /  Shift", "X button (PlayStation Square)" },
                    { "Block / Shield", "C  /  V", "LB / RB shoulders (L / R)" },
                    { "Pandora's Box / Items", "Right Shift", "Select / Share button" },
                    { "Weapon Menu", "Enter", "Start / Options button" },
                    { "Quit Game", "Escape (Esc)", "Back / Select button" }
                };

                const char *actions_soe[][3] = {
                    { "Move the Boy or the Dog", "Arrow keys", "D-Pad and Left Stick" },
                    { "Attack / Confirm (SNES B)", "Z", "A button (PlayStation Cross)" },
                    { "Run / Cancel (SNES A)", "X", "B button (PlayStation Circle)" },
                    { "Ring Menu (SNES Y)", "A", "X button (PlayStation Square)" },
                    { "Switch Boy / Dog (SNES X)", "S", "Y button (PlayStation Triangle)" },
                    { "Start / Pause", "Enter", "Start / Options button" },
                    { "Fullscreen", "Alt + Enter", "-" },
                    { "Quit Game", "Escape (Esc)", "-" }
                };

                const char *actions_ys[][3] = {
                    { "Move Adol", "Arrow keys / W A S D", "D-Pad and Left Stick" },
                    { "Sword attack", "Z  /  Space", "A button (PlayStation Cross)" },
                    { "Jump", "X", "B button (PlayStation Circle)" },
                    { "Crouch / Defend", "Down Arrow / S", "D-Pad Down / Stick Down" },
                    { "Use Ring / Magic", "A  /  Shift", "X button (PlayStation Square)" },
                    { "Status / Item Menu", "Enter", "Start / Options button" },
                    { "Fullscreen", "Alt + Enter  /  F11", "Guide / Touchpad" },
                    { "Quit Game", "Escape (Esc)", "Back / Select button" }
                };

                const char *actions_zelda[][3] = {
                    { "Move Link", "Arrow keys / W A S D", "D-Pad and Left Stick" },
                    { "Sword / Spin Attack", "Z  /  Space", "A button (PlayStation Cross)" },
                    { "Use Secondary Item", "X", "B button (PlayStation Circle)" },
                    { "Run (Boots) / Grab", "A  /  Shift", "X button (PlayStation Square)" },
                    { "Talk / Lift", "C  /  V", "Y button (PlayStation Triangle)" },
                    { "World Map", "Right Shift", "Select / Share button" },
                    { "Inventory Menu", "Enter", "Start / Options button" },
                    { "Quit Game", "Escape (Esc)", "Back / Select button" }
                };

                const char *actions_rpg[][3] = {
                    { "Move character", "Arrow keys / W A S D", "D-Pad and Left Stick" },
                    { "Confirm / Talk / Action", "Z  /  Space", "A button (PlayStation Cross)" },
                    { "Cancel / Run / Back", "X", "B button (PlayStation Circle)" },
                    { "Item / Magic Menu", "C  /  V", "Y button (PlayStation Triangle)" },
                    { "Change leader / Row", "A  /  Shift", "LB / RB shoulders (L / R)" },
                    { "Main Menu / Pause", "Enter", "Start / Options button" },
                    { "Fullscreen", "Alt + Enter  /  F11", "Guide / Touchpad" },
                    { "Quit Game", "Escape (Esc)", "Back / Select button" }
                };

                const char *(*act_table)[3] = is_iot ? actions_iot :
                                              (is_terra ? actions_terra :
                                              (is_soe ? actions_soe :
                                              (is_ys ? actions_ys :
                                              (is_zelda ? actions_zelda : actions_rpg))));

                for (int r = 0; r < 8; r++) {
                    ImGui::TableNextRow();
                    ImGui::TableSetColumnIndex(0);
                    if (r == 7) {
                        ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.0f, 1.0f), "%s", act_table[r][0]);
                    } else {
                        ImGui::Text("%s", act_table[r][0]);
                    }
                    ImGui::TableSetColumnIndex(1);
                    if (r == 7) {
                        ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.0f, 1.0f), "%s", act_table[r][1]);
                    } else {
                        ImGui::Text("%s", act_table[r][1]);
                    }
                    ImGui::TableSetColumnIndex(2);
                    ImGui::Text("%s", act_table[r][2]);
                }
                ImGui::EndTable();
            }

            ImGui::Dummy(ImVec2(0, 10.0f * scale));
            ImGui::TextColored(ImVec4(0.55f, 0.63f, 0.74f, 1.0f),
                               "Tip: press Escape (Esc) at any time during the game to quit instantly.");
            if (font_regular) ImGui::PopFont();
        }

        // ── TAB 3: AUDIO ────────────────────────────────────────────────────
        else if (active_tab == 3) {
            if (font_large) ImGui::PushFont(font_large);
            ImGui::TextColored(ImVec4(0.90f, 0.93f, 0.98f, 1.0f), "Audio Settings");
            if (font_large) ImGui::PopFont();
            ImGui::Dummy(ImVec2(0, 12.0f * scale));

            if (font_regular) ImGui::PushFont(font_regular);
            ImGui::Text("Master Volume:");
            ImGui::PushItemWidth(450.0f * scale);
            ImGui::SliderInt("##vol_slider", &volume, 0, 100, "%d%%");
            ImGui::PopItemWidth();

            ImGui::Dummy(ImVec2(0, 14.0f * scale));
            ImGui::TextColored(ImVec4(0.70f, 0.76f, 0.85f, 1.0f),
                               "Audio output: 48,000 Hz / 16-bit stereo (native SNES S-DSP + SPC700).");
            ImGui::TextColored(ImVec4(0.55f, 0.63f, 0.74f, 1.0f),
                               "Real-time x64 audio mixing and synthesis with minimal latency.");
            if (font_regular) ImGui::PopFont();
        }

        ImGui::EndChild();

        // ── FOOTER BAR (PLAY + QUIT) ───────────────────────────
        ImGui::SetCursorPos(ImVec2(panel_x, (float)win_h - 95.0f * scale));
        if (font_small) ImGui::PushFont(font_small);
        ImGui::TextColored(ImVec4(0.55f, 0.63f, 0.74f, 1.0f),
                           "Settings are saved automatically when you click Play. Press Alt+Enter or F11 to toggle windowed mode.");
        if (font_small) ImGui::PopFont();

        ImGui::SetCursorPos(ImVec2(panel_x, (float)win_h - 68.0f * scale));

        // Play button
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(1.000f, 0.463f, 0.000f, 1.00f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(1.000f, 0.580f, 0.150f, 1.00f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.850f, 0.380f, 0.000f, 1.00f));
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 6.0f * scale);

        if (font_large) ImGui::PushFont(font_large);
        if (ImGui::Button("  PLAY  ", ImVec2(240.0f * scale, 56.0f * scale))) {
            running = false;
            result_action = RECOMP_LAUNCHER_RESULT_LAUNCH;
        }
        if (font_large) ImGui::PopFont();

        ImGui::PopStyleVar();
        ImGui::PopStyleColor(4);

        ImGui::SameLine(0, 20.0f * scale);

        // Quit button
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.12f, 0.16f, 0.25f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.18f, 0.24f, 0.36f, 1.0f));
        if (font_bold) ImGui::PushFont(font_bold);
        if (ImGui::Button("Quit", ImVec2(130.0f * scale, 56.0f * scale))) {
            running = false;
            result_action = RECOMP_LAUNCHER_RESULT_QUIT;
        }
        if (font_bold) ImGui::PopFont();
        ImGui::PopStyleColor(2);

        ImGui::End();

        // Update the mouse cursor
        bool is_hovering = ImGui::IsAnyItemHovered() || ImGui::IsAnyItemActive() || (ImGui::GetMouseCursor() == ImGuiMouseCursor_Hand);
        if (is_hovering) {
            SDL_SetCursor(cursor_hand);
        } else {
            SDL_SetCursor(cursor_arrow);
        }

        ImGui::Render();
        glViewport(0, 0, (int)io_imgui.DisplaySize.x, (int)io_imgui.DisplaySize.y);
        glClearColor(0.047f, 0.071f, 0.122f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        SDL_GL_SwapWindow(window);
    }

    // 6. Cleanup and save
    if (poster_tex) {
        glDeleteTextures(1, &poster_tex);
    }

    ImGui_ImplOpenGL3_Shutdown();
#if defined(LNG_SDL3)
    ImGui_ImplSDL3_Shutdown();
#else
    ImGui_ImplSDL2_Shutdown();
#endif
    ImGui::DestroyContext();
#if defined(LNG_SDL3)
    SDL_GL_DestroyContext(gl_context);
    SDL_DestroyWindow(window);
    if (cursor_hand) SDL_DestroyCursor(cursor_hand);
    if (cursor_arrow) SDL_DestroyCursor(cursor_arrow);
#else
    SDL_GL_DeleteContext(gl_context);
    SDL_DestroyWindow(window);
    if (cursor_hand) SDL_FreeCursor(cursor_hand);
    if (cursor_arrow) SDL_FreeCursor(cursor_arrow);
#endif

    // Save the chosen settings
    save_snes_config(cfg_file, fullscreen, window_scale, display_aspect, widescreen,
                     linear_filter, vsync, volume,
                     launcher_shader(display_aspect, linear_filter, shaders), integer_scaling, color_mode,
                     shaders);

    // Save rom.cfg
    if (current_rom[0] != '\0') {
        FILE *from = fopen("rom.cfg", "w");
        if (from) {
            fprintf(from, "%s\n", current_rom);
            fclose(from);
        }
    }

    // Update io and out_rom_path for the host_main caller
    if (io) {
        io->fullscreen = fullscreen;
        io->window_scale = window_scale;
        io->aspect_index = display_aspect;
        io->widescreen = widescreen;
        io->linear_filter = (linear_filter == 1) ? 1 : 0;
        io->volume = volume;
        io->vsync = vsync;
        /* The host rewrites config.ini from io after we return; anything not
         * passed back here would overwrite what was just saved. */
        io->ignore_aspect = (display_aspect == 3) ? 1 : 0;
        io->renderer = 1; /* host's list: 0 = Auto, 1 = OpenGL (shaders need it) */
        io->output_method = 2;
        snprintf(io->shader_path, sizeof(io->shader_path), "%s",
                 launcher_shader(display_aspect, linear_filter, shaders));
    }
    if (out_rom_path && out_rom_path_len > 0 && current_rom[0] != '\0') {
        strncpy(out_rom_path, current_rom, out_rom_path_len - 1);
        out_rom_path[out_rom_path_len - 1] = '\0';
    }

    return result_action;
}
