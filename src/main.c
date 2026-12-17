#include <psp2/ctrl.h>
#include <psp2/gxm.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/power.h>
#include <psp2/rtc.h>
#include <psp2/touch.h>
#include <vita2d.h>

#include <math.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef SCE_GXM_TRIANGLES
#define SCE_GXM_TRIANGLES SCE_GXM_PRIMITIVE_TRIANGLES
#endif

/* Native PS Vita Aufloesung: 960 x 544 */
#define SCREEN_W 960.0f
#define SCREEN_H 544.0f

#define MAX_GAMES 10
#define MAX_PROFILES 3
#define MAX_APPS 7
#define BOOT_DURATION_FRAMES 150

/* Analog-Stick Schwellenwerte (0..255, Mitte ~128) */
#define STICK_CENTER 128
#define STICK_DEADZONE 42
#define STICK_REPEAT_DELAY 14

/* Farben im QUiK-OS-Stil (RGBA8888) */
#define COL_BG_BLACK      RGBA8(0x05, 0x05, 0x07, 0xFF)
#define COL_SURFACE_DARK  RGBA8(0x10, 0x10, 0x14, 0xFC)
#define COL_SURFACE_CARD  RGBA8(0x13, 0x13, 0x17, 0xFC)
#define COL_SURFACE_CHIP  RGBA8(0x17, 0x17, 0x1D, 0xF5)
#define COL_BORDER_SUBTLE RGBA8(0x2E, 0x30, 0x38, 0xFF)
#define COL_BORDER_LIGHT  RGBA8(0xE8, 0xE8, 0xEE, 0xE0)
#define COL_ACCENT_CORAL  RGBA8(0xFF, 0x9A, 0x8E, 0xFF)
#define COL_TEXT_WHITE    RGBA8(0xF8, 0xF8, 0xFC, 0xFF)
#define COL_TEXT_MUTED    RGBA8(0x9C, 0x9E, 0xA8, 0xFF)
#define COL_TEXT_DIM      RGBA8(0x6C, 0x6E, 0x78, 0xFF)

typedef enum {
    SCREEN_BOOT = 0,
    SCREEN_HOME,
    SCREEN_LIBRARY
} ScreenMode;

typedef enum {
    MODAL_NONE = 0,
    MODAL_GAME_DETAIL,
    MODAL_PROFILE_EDIT,
    MODAL_SETTINGS,
    MODAL_APP_INFO
} ModalMode;

typedef enum {
    FILTER_ALL = 0,
    FILTER_FAVORITES,
    FILTER_SHOOTER,
    FILTER_COZY,
    FILTER_RACING,
    FILTER_ACTION,
    FILTER_ADVENTURE,
    FILTER_COUNT
} GameFilter;

typedef enum {
    GRID_5X5 = 0,
    GRID_3X3,
    GRID_2X2,
    GRID_COUNT
} GridMode;

typedef enum {
    EMBLEM_NONE = 0,
    EMBLEM_FLOWER,
    EMBLEM_ARROW_UP_RIGHT,
    EMBLEM_DIAMOND,
    EMBLEM_STARBURST,
    EMBLEM_CHEVRONS,
    EMBLEM_SUNBURST,
    EMBLEM_RINGS
} EmblemType;

typedef struct {
    char id[32];
    char title[48];
    char genre_label[24];
    unsigned int category_mask;
    bool favorite;
    bool played;
    unsigned int accent_col;
    unsigned int bg_tint_col;
    unsigned int card_grad_col;
    EmblemType emblem;
    const char *asset_path;
    vita2d_texture *tex;
} GameItem;

typedef struct {
    char name[32];
    bool has_custom_avatar;
} ProfileItem;

typedef struct {
    const char *id;
    const char *label;
    const char *subtitle;
    int icon_kind;
} ConsoleAppItem;

enum {
    CAT_SHOOTER   = 1 << 0,
    CAT_COZY      = 1 << 1,
    CAT_RACING    = 1 << 2,
    CAT_ACTION    = 1 << 3,
    CAT_ADVENTURE = 1 << 4
};

static GameItem g_games[MAX_GAMES] = {
    {
        .id = "red-horizon",
        .title = "Red Horizon",
        .genre_label = "SHOOTER",
        .category_mask = CAT_SHOOTER,
        .favorite = true,
        .played = true,
        .accent_col = RGBA8(0xD9, 0x2B, 0x1E, 0xFF),
        .bg_tint_col = RGBA8(0x52, 0x0B, 0x08, 0xFF),
        .card_grad_col = RGBA8(0x1E, 0x07, 0x06, 0xFF),
        .emblem = EMBLEM_NONE,
        .asset_path = "app0:assets/orbit-1.png",
        .tex = NULL
    },
    {
        .id = "moonveil",
        .title = "Moonveil",
        .genre_label = "ADVENTURE",
        .category_mask = CAT_ADVENTURE,
        .favorite = true,
        .played = false,
        .accent_col = RGBA8(0x7C, 0x4D, 0xFF, 0xFF),
        .bg_tint_col = RGBA8(0x26, 0x15, 0x4E, 0xFF),
        .card_grad_col = RGBA8(0x12, 0x0B, 0x24, 0xFF),
        .emblem = EMBLEM_NONE,
        .asset_path = "app0:assets/orbit-2.png",
        .tex = NULL
    },
    {
        .id = "sandfall",
        .title = "Sandfall",
        .genre_label = "ACTION",
        .category_mask = CAT_ACTION,
        .favorite = false,
        .played = false,
        .accent_col = RGBA8(0xE0, 0x86, 0x24, 0xFF),
        .bg_tint_col = RGBA8(0x4A, 0x29, 0x09, 0xFF),
        .card_grad_col = RGBA8(0x1E, 0x12, 0x06, 0xFF),
        .emblem = EMBLEM_NONE,
        .asset_path = "app0:assets/orbit-0.png",
        .tex = NULL
    },
    {
        .id = "little-acres",
        .title = "Little Acres",
        .genre_label = "COZY",
        .category_mask = CAT_COZY,
        .favorite = true,
        .played = false,
        .accent_col = RGBA8(0x4B, 0x7A, 0x5E, 0xFF),
        .bg_tint_col = RGBA8(0x16, 0x29, 0x1E, 0xFF),
        .card_grad_col = RGBA8(0x22, 0x38, 0x2B, 0xFF),
        .emblem = EMBLEM_FLOWER,
        .asset_path = NULL,
        .tex = NULL
    },
    {
        .id = "afterburn",
        .title = "Afterburn",
        .genre_label = "RACING",
        .category_mask = CAT_RACING,
        .favorite = false,
        .played = false,
        .accent_col = RGBA8(0x39, 0x67, 0x8E, 0xFF),
        .bg_tint_col = RGBA8(0x11, 0x21, 0x30, 0xFF),
        .card_grad_col = RGBA8(0x1A, 0x2F, 0x42, 0xFF),
        .emblem = EMBLEM_ARROW_UP_RIGHT,
        .asset_path = NULL,
        .tex = NULL
    },
    {
        .id = "black-signal",
        .title = "Black Signal",
        .genre_label = "SHOOTER",
        .category_mask = CAT_SHOOTER,
        .favorite = false,
        .played = false,
        .accent_col = RGBA8(0x7A, 0x6A, 0x96, 0xFF),
        .bg_tint_col = RGBA8(0x22, 0x1D, 0x2B, 0xFF),
        .card_grad_col = RGBA8(0x35, 0x2E, 0x42, 0xFF),
        .emblem = EMBLEM_DIAMOND,
        .asset_path = NULL,
        .tex = NULL
    },
    {
        .id = "velvet-valley",
        .title = "Velvet Valley",
        .genre_label = "COZY",
        .category_mask = CAT_COZY,
        .favorite = false,
        .played = false,
        .accent_col = RGBA8(0x9A, 0x6A, 0x7A, 0xFF),
        .bg_tint_col = RGBA8(0x2C, 0x1C, 0x22, 0xFF),
        .card_grad_col = RGBA8(0x45, 0x2E, 0x36, 0xFF),
        .emblem = EMBLEM_STARBURST,
        .asset_path = NULL,
        .tex = NULL
    },
    {
        .id = "apex-drift",
        .title = "Apex Drift",
        .genre_label = "RACING",
        .category_mask = CAT_RACING,
        .favorite = false,
        .played = false,
        .accent_col = RGBA8(0x3D, 0x73, 0x6B, 0xFF),
        .bg_tint_col = RGBA8(0x12, 0x24, 0x21, 0xFF),
        .card_grad_col = RGBA8(0x1C, 0x36, 0x32, 0xFF),
        .emblem = EMBLEM_CHEVRONS,
        .asset_path = NULL,
        .tex = NULL
    },
    {
        .id = "iron-bloom",
        .title = "Iron Bloom",
        .genre_label = "ACTION",
        .category_mask = CAT_ACTION,
        .favorite = false,
        .played = false,
        .accent_col = RGBA8(0x9E, 0x56, 0x3B, 0xFF),
        .bg_tint_col = RGBA8(0x2E, 0x17, 0x0F, 0xFF),
        .card_grad_col = RGBA8(0x47, 0x25, 0x19, 0xFF),
        .emblem = EMBLEM_SUNBURST,
        .asset_path = NULL,
        .tex = NULL
    },
    {
        .id = "far-meridian",
        .title = "Far Meridian",
        .genre_label = "ADVENTURE",
        .category_mask = CAT_ADVENTURE,
        .favorite = false,
        .played = false,
        .accent_col = RGBA8(0x58, 0x74, 0x8F, 0xFF),
        .bg_tint_col = RGBA8(0x18, 0x21, 0x2B, 0xFF),
        .card_grad_col = RGBA8(0x28, 0x35, 0x42, 0xFF),
        .emblem = EMBLEM_RINGS,
        .asset_path = NULL,
        .tex = NULL
    }
};

static ProfileItem g_profiles[MAX_PROFILES] = {
    { .name = "Noah", .has_custom_avatar = false },
    { .name = "Mika", .has_custom_avatar = false },
    { .name = "Gast", .has_custom_avatar = false }
};

static const ConsoleAppItem g_apps[MAX_APPS] = {
    { "settings",      "Einstellungen", "Bedientoene & Bewegung reduzieren", 0 },
    { "notifications", "Mitteilungen",  "Keine neuen Systemhinweise",      1 },
    { "news",          "News",          "QUiK OS v1.4 System-Update bereit", 2 },
    { "shop",          "Shop",          "10 Titel im Katalog verfuegbar",    3 },
    { "gallery",       "Galerie",       "3 Orbit-Artworks gespeichert",     4 },
    { "chat",          "Game Chat",     "Party-Sprachchat bereit",          5 },
    { "customize",     "Customize",     "Akzent & Hintergrund-Stil",        6 }
};

static const char *g_preset_names[] = {
    "Noah", "Thomas", "Mika", "Gast", "Alex", "Leo"
};

/* UI-Zustand */
static vita2d_pgf *g_pgf = NULL;
static vita2d_texture *g_logo_tex = NULL;
static vita2d_texture *g_avatar_tex = NULL;

static ScreenMode g_screen = SCREEN_BOOT;
static ModalMode g_modal = MODAL_NONE;
static int g_boot_frames = 0;

static int g_carousel_idx = 0;
static int g_active_profile = 0;
static bool g_profile_menu_open = false;
static bool g_apps_drawer_open = false;
static int g_apps_focus_idx = 0;

/* Profil-Bearbeiten-Dialog */
static char g_edit_name[32] = "Noah";
static bool g_edit_custom_avatar = false;
static int g_edit_focus = 0;

/* Spiel-Detail-Dialog */
static int g_detail_game_idx = 0;
static int g_detail_focus = 0;

/* Einstellungen */
static bool g_sound_effects = true;
static bool g_reduce_motion = false;
static int g_settings_focus = 0;

/* Library */
static GameFilter g_filter = FILTER_ALL;
static GridMode g_grid_mode = GRID_5X5;
static int g_lib_focus_idx = 0;
static int g_lib_zone = 1;
static float g_lib_scroll_y = 0.0f;

/* Toast unten rechts */
static char g_toast_text[96] = "";
static int g_toast_frames = 0;

/* Eingabezustand (Buttons + Sticks + Touch) */
static SceCtrlData g_pad_prev;
static bool g_pad_init = false;
static int g_stick_cooldown_x = 0;
static int g_stick_cooldown_y = 0;

static bool g_touch_down_prev = false;
static float g_touch_start_x = 0.0f;
static float g_touch_start_y = 0.0f;
static float g_touch_last_y = 0.0f;
static bool g_touch_dragged = false;
static int g_tap_cooldown = 0;

static void show_toast(const char *fmt, ...) {
    va_list args;
    va_start(args, fmt);
    vsnprintf(g_toast_text, sizeof(g_toast_text), fmt, args);
    va_end(args);
    g_toast_frames = 180;
}

static void play_ui_cue(void) {
    if (g_sound_effects) {
        scePowerRequestDisplayOn();
    }
}

static bool point_in_rect(float px, float py, float x, float y, float w, float h) {
    return (px >= x && px <= x + w && py >= y && py <= y + h);
}

static bool matches_filter(const GameItem *g, GameFilter f) {
    switch (f) {
        case FILTER_ALL:       return true;
        case FILTER_FAVORITES: return g->favorite;
        case FILTER_SHOOTER:   return (g->category_mask & CAT_SHOOTER) != 0;
        case FILTER_COZY:      return (g->category_mask & CAT_COZY) != 0;
        case FILTER_RACING:    return (g->category_mask & CAT_RACING) != 0;
        case FILTER_ACTION:    return (g->category_mask & CAT_ACTION) != 0;
        case FILTER_ADVENTURE: return (g->category_mask & CAT_ADVENTURE) != 0;
        default:               return true;
    }
}

static const char *filter_label(GameFilter f) {
    switch (f) {
        case FILTER_ALL:       return "ALL";
        case FILTER_FAVORITES: return "FAVORITES";
        case FILTER_SHOOTER:   return "SHOOTER";
        case FILTER_COZY:      return "COZY";
        case FILTER_RACING:    return "RACING";
        case FILTER_ACTION:    return "ACTION";
        case FILTER_ADVENTURE: return "ADVENTURE";
        default:               return "ALL";
    }
}

static const char *grid_label(GridMode m) {
    switch (m) {
        case GRID_5X5: return "5 x 5";
        case GRID_3X3: return "3 x 3";
        case GRID_2X2: return "2 x 2";
        default:       return "5 x 5";
    }
}

static int grid_cols(GridMode m) {
    switch (m) {
        case GRID_5X5: return 5;
        case GRID_3X3: return 3;
        case GRID_2X2: return 2;
        default:       return 5;
    }
}

static float grid_card_height(GridMode m) {
    switch (m) {
        case GRID_5X5: return 134.0f;
        case GRID_3X3: return 168.0f;
        case GRID_2X2: return 196.0f;
        default:       return 134.0f;
    }
}

static float grid_gap(GridMode m) {
    return (m == GRID_5X5) ? 12.0f : 16.0f;
}

static int collect_filtered_indices(int *out_indices, int max_out) {
    int count = 0;
    for (int i = 0; i < MAX_GAMES && count < max_out; i++) {
        if (matches_filter(&g_games[i], g_filter)) {
            out_indices[count++] = i;
        }
    }
    return count;
}

static void clamp_library_scroll(int item_count) {
    int cols = grid_cols(g_grid_mode);
    float card_h = grid_card_height(g_grid_mode);
    float gap = grid_gap(g_grid_mode);
    float grid_top = 172.0f;
    float grid_bottom = SCREEN_H - 52.0f;
    float view_h = grid_bottom - grid_top;

    int rows = (item_count + cols - 1) / cols;
    float content_h = (rows > 0) ? (rows * (card_h + gap) - gap) : 0.0f;
    float max_scroll = content_h - view_h;
    if (max_scroll < 0.0f) max_scroll = 0.0f;

    if (g_lib_scroll_y < 0.0f) g_lib_scroll_y = 0.0f;
    if (g_lib_scroll_y > max_scroll) g_lib_scroll_y = max_scroll;
}

static void open_profile_edit(void) {
    snprintf(g_edit_name, sizeof(g_edit_name), "%s", g_profiles[g_active_profile].name);
    g_edit_custom_avatar = g_profiles[g_active_profile].has_custom_avatar;
    g_edit_focus = g_edit_custom_avatar ? 2 : 0;
    g_profile_menu_open = false;
    g_apps_drawer_open = false;
    g_modal = MODAL_PROFILE_EDIT;
}

static void save_profile_edit(void) {
    if (g_edit_name[0] == '\0') {
        snprintf(g_edit_name, sizeof(g_edit_name), "Profil");
    }
    snprintf(g_profiles[g_active_profile].name, sizeof(g_profiles[g_active_profile].name), "%s", g_edit_name);
    g_profiles[g_active_profile].has_custom_avatar = g_edit_custom_avatar;
    g_modal = MODAL_NONE;
    play_ui_cue();
    show_toast("Profil gespeichert.");
}

/* Zeichenhilfen */
static void draw_filled_triangle(float x0, float y0, float x1, float y1, float x2, float y2, unsigned int col) {
    if ((col & 0xFF) == 0) return;
    vita2d_color_vertex *verts = (vita2d_color_vertex *)vita2d_pool_memalign(
        3 * sizeof(vita2d_color_vertex),
        sizeof(vita2d_color_vertex)
    );
    if (!verts) return;
    verts[0].x = x0; verts[0].y = y0; verts[0].z = 0.5f; verts[0].color = col;
    verts[1].x = x1; verts[1].y = y1; verts[1].z = 0.5f; verts[1].color = col;
    verts[2].x = x2; verts[2].y = y2; verts[2].z = 0.5f; verts[2].color = col;
    vita2d_draw_array(SCE_GXM_TRIANGLES, verts, 3);
}

static void reset_clip_fullscreen(void) {
    vita2d_set_clip_rectangle(0, 0, (int)SCREEN_W, (int)SCREEN_H);
}

static int clamp_i(int v, int lo, int hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

/* Zeichnet nur einen 90°-Bogen im Quadrant (qx in {-1,+1}, qy in {-1,+1}) */
static void draw_corner_arc(float corner_x, float corner_y, float r, float thickness,
                            int qx, int qy, unsigned int col) {
    if ((col & 0xFF) == 0 || r <= 0.5f) return;

    int cx0 = clamp_i((int)floorf((qx < 0) ? corner_x : corner_x - r - 2.0f), 0, (int)SCREEN_W);
    int cy0 = clamp_i((int)floorf((qy < 0) ? corner_y : corner_y - r - 2.0f), 0, (int)SCREEN_H);
    int cx1 = clamp_i((int)ceilf((qx < 0) ? corner_x + r + 2.0f : corner_x), 0, (int)SCREEN_W);
    int cy1 = clamp_i((int)ceilf((qy < 0) ? corner_y + r + 2.0f : corner_y), 0, (int)SCREEN_H);
    if (cx1 <= cx0 || cy1 <= cy0) return;

    vita2d_set_clip_rectangle(cx0, cy0, cx1, cy1);

    const int segs = 12;
    float r_in = r - thickness;
    if (r_in < 0.0f) r_in = 0.0f;

    float base_ang = 0.0f;
    if (qx > 0 && qy > 0) base_ang = 0.0f;
    else if (qx < 0 && qy > 0) base_ang = (float)M_PI * 0.5f;
    else if (qx < 0 && qy < 0) base_ang = (float)M_PI;
    else base_ang = (float)M_PI * 1.5f;

    for (int i = 0; i < segs; i++) {
        float a0 = base_ang + ((float)M_PI * 0.5f * i) / segs;
        float a1 = base_ang + ((float)M_PI * 0.5f * (i + 1)) / segs;
        float x0o = corner_x + cosf(a0) * r,    y0o = corner_y + sinf(a0) * r;
        float x1o = corner_x + cosf(a1) * r,    y1o = corner_y + sinf(a1) * r;
        float x0i = corner_x + cosf(a0) * r_in, y0i = corner_y + sinf(a0) * r_in;
        float x1i = corner_x + cosf(a1) * r_in, y1i = corner_y + sinf(a1) * r_in;
        draw_filled_triangle(x0o, y0o, x1o, y1o, x1i, y1i, col);
        draw_filled_triangle(x0o, y0o, x1i, y1i, x0i, y0i, col);
    }

    reset_clip_fullscreen();
}

static void draw_corner_fill(float corner_x, float corner_y, float r, int qx, int qy, unsigned int col) {
    if ((col & 0xFF) == 0 || r <= 0.5f) return;

    int cx0 = clamp_i((int)floorf((qx < 0) ? corner_x : corner_x - r - 1.0f), 0, (int)SCREEN_W);
    int cy0 = clamp_i((int)floorf((qy < 0) ? corner_y : corner_y - r - 1.0f), 0, (int)SCREEN_H);
    int cx1 = clamp_i((int)ceilf((qx < 0) ? corner_x + r + 1.0f : corner_x), 0, (int)SCREEN_W);
    int cy1 = clamp_i((int)ceilf((qy < 0) ? corner_y + r + 1.0f : corner_y), 0, (int)SCREEN_H);
    if (cx1 <= cx0 || cy1 <= cy0) return;

    vita2d_set_clip_rectangle(cx0, cy0, cx1, cy1);

    const int segs = 12;
    for (int i = 0; i < segs; i++) {
        float a0 = (2.0f * (float)M_PI * i) / (segs * 4);
        float a1 = (2.0f * (float)M_PI * (i + 1)) / (segs * 4);
        if (qx > 0 && qy > 0) {
        } else if (qx < 0 && qy > 0) {
            a0 += (float)M_PI * 0.5f;
            a1 += (float)M_PI * 0.5f;
        } else if (qx < 0 && qy < 0) {
            a0 += (float)M_PI;
            a1 += (float)M_PI;
        } else {
            a0 += (float)M_PI * 1.5f;
            a1 += (float)M_PI * 1.5f;
        }
        draw_filled_triangle(
            corner_x, corner_y,
            corner_x + cosf(a0) * r, corner_y + sinf(a0) * r,
            corner_x + cosf(a1) * r, corner_y + sinf(a1) * r,
            col
        );
    }

    reset_clip_fullscreen();
}

static void draw_rect_outline(float x, float y, float w, float h, float t, unsigned int col) {
    if ((col & 0xFF) == 0) return;
    vita2d_draw_rectangle(x, y, w, t, col);
    vita2d_draw_rectangle(x, y + h - t, w, t, col);
    vita2d_draw_rectangle(x, y + t, t, h - 2.0f * t, col);
    vita2d_draw_rectangle(x + w - t, y + t, t, h - 2.0f * t, col);
}

static void draw_filled_circle(float cx, float cy, float r, unsigned int col) {
    if ((col & 0xFF) == 0 || r <= 0.1f) return;
    const int segs = 24;
    for (int i = 0; i < segs; i++) {
        float a0 = (2.0f * (float)M_PI * i) / segs;
        float a1 = (2.0f * (float)M_PI * (i + 1)) / segs;
        draw_filled_triangle(
            cx, cy,
            cx + cosf(a0) * r, cy + sinf(a0) * r,
            cx + cosf(a1) * r, cy + sinf(a1) * r,
            col
        );
    }
}

static void draw_circle_ring(float cx, float cy, float r, float thickness, unsigned int col) {
    if ((col & 0xFF) == 0 || r <= 0.1f) return;
    const int segs = 28;
    float r_in = r - thickness;
    if (r_in < 0.0f) r_in = 0.0f;
    for (int i = 0; i < segs; i++) {
        float a0 = (2.0f * (float)M_PI * i) / segs;
        float a1 = (2.0f * (float)M_PI * (i + 1)) / segs;
        float x0o = cx + cosf(a0) * r,  y0o = cy + sinf(a0) * r;
        float x1o = cx + cosf(a1) * r,  y1o = cy + sinf(a1) * r;
        float x0i = cx + cosf(a0) * r_in, y0i = cy + sinf(a0) * r_in;
        float x1i = cx + cosf(a1) * r_in, y1i = cy + sinf(a1) * r_in;
        draw_filled_triangle(x0o, y0o, x1o, y1o, x1i, y1i, col);
        draw_filled_triangle(x0o, y0o, x1i, y1i, x0i, y0i, col);
    }
}

static void draw_ellipse_ring(float cx, float cy, float rx, float ry, float thickness, unsigned int col) {
    if ((col & 0xFF) == 0) return;
    const int segs = 64;
    float rxi = rx - thickness;
    float ryi = ry - thickness;
    if (rxi < 1.0f) rxi = 1.0f;
    if (ryi < 1.0f) ryi = 1.0f;

    for (int i = 0; i < segs; i++) {
        float a0 = (2.0f * (float)M_PI * i) / segs;
        float a1 = (2.0f * (float)M_PI * (i + 1)) / segs;
        float x0o = cx + cosf(a0) * rx,  y0o = cy + sinf(a0) * ry;
        float x1o = cx + cosf(a1) * rx,  y1o = cy + sinf(a1) * ry;
        float x0i = cx + cosf(a0) * rxi, y0i = cy + sinf(a0) * ryi;
        float x1i = cx + cosf(a1) * rxi, y1i = cy + sinf(a1) * ryi;
        draw_filled_triangle(x0o, y0o, x1o, y1o, x1i, y1i, col);
        draw_filled_triangle(x0o, y0o, x1i, y1i, x0i, y0i, col);
    }
}

/* Saubere abgerundete Box mit echten Viertelkreisen (keine herausragenden Kreise!) */
static void draw_round_box(float x, float y, float w, float h, float r, unsigned int fill, unsigned int border) {
    float rad = r;
    if (rad * 2.0f > w) rad = w * 0.5f;
    if (rad * 2.0f > h) rad = h * 0.5f;
    if (rad < 1.0f) rad = 1.0f;

    if ((fill & 0xFF) != 0) {
        vita2d_draw_rectangle(x + rad, y, w - 2.0f * rad, h, fill);
        vita2d_draw_rectangle(x, y + rad, rad, h - 2.0f * rad, fill);
        vita2d_draw_rectangle(x + w - rad, y + rad, rad, h - 2.0f * rad, fill);
        draw_corner_fill(x + rad,     y + rad,     rad, -1, -1, fill);
        draw_corner_fill(x + w - rad, y + rad,     rad, +1, -1, fill);
        draw_corner_fill(x + rad,     y + h - rad, rad, -1, +1, fill);
        draw_corner_fill(x + w - rad, y + h - rad, rad, +1, +1, fill);
    }

    if ((border & 0xFF) != 0) {
        float t = 1.2f;
        vita2d_draw_rectangle(x + rad, y, w - 2.0f * rad, t, border);
        vita2d_draw_rectangle(x + rad, y + h - t, w - 2.0f * rad, t, border);
        vita2d_draw_rectangle(x, y + rad, t, h - 2.0f * rad, border);
        vita2d_draw_rectangle(x + w - t, y + rad, t, h - 2.0f * rad, border);
        draw_corner_arc(x + rad,     y + rad,     rad, t, -1, -1, border);
        draw_corner_arc(x + w - rad, y + rad,     rad, t, +1, -1, border);
        draw_corner_arc(x + rad,     y + h - rad, rad, t, -1, +1, border);
        draw_corner_arc(x + w - rad, y + h - rad, rad, t, +1, +1, border);
    }
}

static void draw_pgf_centered(float cx, float y, float scale, unsigned int col, const char *text) {
    if (!g_pgf || !text) return;
    int w = vita2d_pgf_text_width(g_pgf, scale, text);
    vita2d_pgf_draw_text(g_pgf, (int)(cx - w * 0.5f), (int)y, col, scale, text);
}

static void draw_heart_icon(float cx, float cy, float size, bool filled, unsigned int col) {
    float s = size * 0.32f;
    if (filled) {
        draw_filled_circle(cx - s * 0.85f, cy - s * 0.35f, s * 0.95f, col);
        draw_filled_circle(cx + s * 0.85f, cy - s * 0.35f, s * 0.95f, col);
        draw_filled_triangle(cx - s * 1.75f, cy - s * 0.1f, cx + s * 1.75f, cy - s * 0.1f, cx, cy + s * 1.85f, col);
    } else {
        draw_circle_ring(cx - s * 0.85f, cy - s * 0.35f, s * 0.95f, 1.5f, col);
        draw_circle_ring(cx + s * 0.85f, cy - s * 0.35f, s * 0.95f, 1.5f, col);
        vita2d_draw_line(cx - s * 1.75f, cy - s * 0.1f, cx, cy + s * 1.85f, col);
        vita2d_draw_line(cx + s * 1.75f, cy - s * 0.1f, cx, cy + s * 1.85f, col);
    }
}

static void draw_play_triangle(float cx, float cy, float r, unsigned int col) {
    float dx = r * 0.16f;
    draw_filled_triangle(
        cx - r * 0.42f + dx, cy - r * 0.52f,
        cx - r * 0.42f + dx, cy + r * 0.52f,
        cx + r * 0.58f + dx, cy,
        col
    );
}

static void draw_filter_glyph(int filter_id, float cx, float cy, unsigned int col) {
    switch (filter_id) {
        case FILTER_ALL: {
            float s = 3.8f, gap = 1.8f;
            float x0 = cx - s - gap * 0.5f, y0 = cy - s - gap * 0.5f;
            vita2d_draw_rectangle(x0, y0, s, s, col);
            vita2d_draw_rectangle(x0 + s + gap, y0, s, s, col);
            vita2d_draw_rectangle(x0, y0 + s + gap, s, s, col);
            vita2d_draw_rectangle(x0 + s + gap, y0 + s + gap, s, s, col);
            break;
        }
        case FILTER_FAVORITES:
            draw_heart_icon(cx, cy + 0.5f, 11.0f, false, col);
            break;
        case FILTER_SHOOTER:
            draw_circle_ring(cx, cy, 6.5f, 1.3f, col);
            vita2d_draw_line(cx - 9.0f, cy, cx - 4.0f, cy, col);
            vita2d_draw_line(cx + 4.0f, cy, cx + 9.0f, cy, col);
            vita2d_draw_line(cx, cy - 9.0f, cx, cy - 4.0f, col);
            vita2d_draw_line(cx, cy + 4.0f, cx, cy + 9.0f, col);
            break;
        case FILTER_COZY:
            vita2d_draw_line(cx - 5.5f, cy + 5.5f, cx + 5.5f, cy - 5.5f, col);
            draw_circle_ring(cx, cy, 6.5f, 1.2f, col);
            break;
        case FILTER_RACING:
            vita2d_draw_line(cx - 4.5f, cy - 6.0f, cx - 4.5f, cy + 6.5f, col);
            vita2d_draw_rectangle(cx - 4.5f, cy - 6.0f, 9.0f, 5.5f, col);
            break;
        case FILTER_ACTION:
            draw_filled_triangle(cx + 1.5f, cy - 7.5f, cx - 5.0f, cy + 0.5f, cx + 0.5f, cy + 0.5f, col);
            draw_filled_triangle(cx - 1.5f, cy + 7.5f, cx + 5.0f, cy - 0.5f, cx - 0.5f, cy - 0.5f, col);
            break;
        case FILTER_ADVENTURE:
        default:
            draw_circle_ring(cx, cy, 6.5f, 1.2f, col);
            draw_filled_triangle(cx + 3.0f, cy - 3.0f, cx - 1.5f, cy - 1.0f, cx + 1.0f, cy + 1.5f, col);
            break;
    }
}

static void draw_game_emblem(EmblemType emb, float cx, float cy, float scale) {
    unsigned int col = RGBA8(0xE8, 0xE6, 0xE0, 0xE8);
    float r = 14.0f * scale;
    if (r < 6.0f) r = 6.0f;

    switch (emb) {
        case EMBLEM_FLOWER: {
            float pr = r * 0.42f;
            float dist = r * 0.62f;
            for (int i = 0; i < 6; i++) {
                float a = (2.0f * (float)M_PI * i) / 6.0f;
                draw_filled_circle(cx + cosf(a) * dist, cy + sinf(a) * dist, pr, col);
            }
            draw_filled_circle(cx, cy, r * 0.28f, RGBA8(0x2D, 0x4B, 0x3A, 0xFF));
            break;
        }
        case EMBLEM_ARROW_UP_RIGHT: {
            float d = r * 0.75f;
            vita2d_draw_line(cx - d, cy + d, cx + d, cy - d, col);
            vita2d_draw_line(cx - d + 1.0f, cy + d, cx + d + 1.0f, cy - d, col);
            vita2d_draw_line(cx, cy - d, cx + d, cy - d, col);
            vita2d_draw_line(cx + d, cy - d, cx + d, cy, col);
            break;
        }
        case EMBLEM_DIAMOND: {
            float d = r * 0.9f;
            vita2d_draw_line(cx, cy - d, cx + d, cy, col);
            vita2d_draw_line(cx + d, cy, cx, cy + d, col);
            vita2d_draw_line(cx, cy + d, cx - d, cy, col);
            vita2d_draw_line(cx - d, cy, cx, cy - d, col);
            draw_circle_ring(cx, cy, d * 0.42f, 1.4f, col);
            break;
        }
        case EMBLEM_STARBURST: {
            for (int i = 0; i < 8; i++) {
                float a = (2.0f * (float)M_PI * i) / 8.0f;
                draw_filled_triangle(
                    cx + cosf(a - 0.18f) * r * 0.25f, cy + sinf(a - 0.18f) * r * 0.25f,
                    cx + cosf(a + 0.18f) * r * 0.25f, cy + sinf(a + 0.18f) * r * 0.25f,
                    cx + cosf(a) * r, cy + sinf(a) * r,
                    col
                );
            }
            break;
        }
        case EMBLEM_CHEVRONS: {
            float d = r * 0.65f;
            vita2d_draw_line(cx - d, cy - d, cx - d * 0.1f, cy, col);
            vita2d_draw_line(cx - d * 0.1f, cy, cx - d, cy + d, col);
            vita2d_draw_line(cx + d * 0.1f, cy - d, cx + d, cy, col);
            vita2d_draw_line(cx + d, cy, cx + d * 0.1f, cy + d, col);
            break;
        }
        case EMBLEM_SUNBURST: {
            for (int i = 0; i < 12; i++) {
                float a = (2.0f * (float)M_PI * i) / 12.0f;
                draw_filled_triangle(
                    cx + cosf(a - 0.14f) * r * 0.25f, cy + sinf(a - 0.14f) * r * 0.25f,
                    cx + cosf(a + 0.14f) * r * 0.25f, cy + sinf(a + 0.14f) * r * 0.25f,
                    cx + cosf(a) * r, cy + sinf(a) * r,
                    col
                );
            }
            break;
        }
        case EMBLEM_RINGS:
            draw_circle_ring(cx, cy, r * 0.92f, 1.5f, col);
            draw_circle_ring(cx, cy, r * 0.50f, 1.5f, col);
            break;
        case EMBLEM_NONE:
        default:
            break;
    }
}

/* Weicher Verlauf an den Raendern einer Karte Richtung Schwarz */
static void draw_edge_vignette_fade(float x, float y, float w, float h, float angle_rad) {
    float cx = x + w * 0.5f;
    float cy = y + h * 0.5f;
    float ca = cosf(angle_rad);
    float sa = sinf(angle_rad);

    const int bands = 14;
    float fade_h = h * 0.48f;
    float start_y = y + h - fade_h;
    float band_h = fade_h / bands;

    for (int b = 0; b < bands; b++) {
        float t = (float)(b + 1) / bands;
        unsigned int alpha = (unsigned int)(t * t * 235.0f);
        if (alpha > 245) alpha = 245;
        unsigned int col = RGBA8(0x05, 0x05, 0x07, alpha);
        float by = start_y + b * band_h;

        float lx0 = x - cx, ly0 = by - cy;
        float lx1 = (x + w) - cx, ly1 = by - cy;
        float lx2 = (x + w) - cx, ly2 = (by + band_h + 0.6f) - cy;
        float lx3 = x - cx, ly3 = (by + band_h + 0.6f) - cy;

        float p0x = cx + lx0 * ca - ly0 * sa, p0y = cy + lx0 * sa + ly0 * ca;
        float p1x = cx + lx1 * ca - ly1 * sa, p1y = cy + lx1 * sa + ly1 * ca;
        float p2x = cx + lx2 * ca - ly2 * sa, p2y = cy + lx2 * sa + ly2 * ca;
        float p3x = cx + lx3 * ca - ly3 * sa, p3y = cy + lx3 * sa + ly3 * ca;

        draw_filled_triangle(p0x, p0y, p1x, p1y, p2x, p2y, col);
        draw_filled_triangle(p0x, p0y, p2x, p2y, p3x, p3y, col);
    }

    /* Sanftes Ausfaden an den Seitenraendern */
    float side_w = w * 0.14f;
    for (int s = 0; s < 5; s++) {
        float k = 1.0f - (float)s / 5.0f;
        unsigned int scol = RGBA8(0x05, 0x05, 0x07, (unsigned int)(k * k * 90.0f));
        float strip = side_w / 5.0f;

        float l0x = x + s * strip - cx, l1x = x + (s + 1) * strip - cx;
        float ty0 = y - cy, ty1 = (y + h) - cy;
        draw_filled_triangle(
            cx + l0x * ca - ty0 * sa, cy + l0x * sa + ty0 * ca,
            cx + l1x * ca - ty0 * sa, cy + l1x * sa + ty0 * ca,
            cx + l1x * ca - ty1 * sa, cy + l1x * sa + ty1 * ca,
            scol
        );
        draw_filled_triangle(
            cx + l0x * ca - ty0 * sa, cy + l0x * sa + ty0 * ca,
            cx + l1x * ca - ty1 * sa, cy + l1x * sa + ty1 * ca,
            cx + l0x * ca - ty1 * sa, cy + l0x * sa + ty1 * ca,
            scol
        );

        float r0x = (x + w) - (s + 1) * strip - cx, r1x = (x + w) - s * strip - cx;
        draw_filled_triangle(
            cx + r0x * ca - ty0 * sa, cy + r0x * sa + ty0 * ca,
            cx + r1x * ca - ty0 * sa, cy + r1x * sa + ty0 * ca,
            cx + r1x * ca - ty1 * sa, cy + r1x * sa + ty1 * ca,
            scol
        );
        draw_filled_triangle(
            cx + r0x * ca - ty0 * sa, cy + r0x * sa + ty0 * ca,
            cx + r1x * ca - ty1 * sa, cy + r1x * sa + ty1 * ca,
            cx + r0x * ca - ty1 * sa, cy + r0x * sa + ty1 * ca,
            scol
        );
    }
}

static void draw_rotated_box_outline(float x, float y, float w, float h, float angle_rad, float t, unsigned int col) {
    if ((col & 0xFF) == 0) return;
    float cx = x + w * 0.5f;
    float cy = y + h * 0.5f;
    float ca = cosf(angle_rad);
    float sa = sinf(angle_rad);

    float corners_x[4] = { x - cx, (x + w) - cx, (x + w) - cx, x - cx };
    float corners_y[4] = { y - cy, y - cy, (y + h) - cy, (y + h) - cy };
    float rx[4], ry[4];

    for (int i = 0; i < 4; i++) {
        rx[i] = cx + corners_x[i] * ca - corners_y[i] * sa;
        ry[i] = cy + corners_x[i] * sa + corners_y[i] * ca;
    }

    for (int i = 0; i < 4; i++) {
        int j = (i + 1) % 4;
        for (float k = -t * 0.5f; k <= t * 0.5f; k += 0.7f) {
            float nx = -sa * k;
            float ny = ca * k;
            vita2d_draw_line(rx[i] + nx, ry[i] + ny, rx[j] + nx, ry[j] + ny, col);
        }
    }
}

/* Zeichnet Artwork sauber in die Kartenbox (ohne Ueberquellen in den Hintergrund) */
static void draw_game_artwork_rotated(const GameItem *g, float x, float y, float w, float h,
                                     float angle_rad, unsigned int dim_overlay, float emblem_scale) {
    int cx0 = clamp_i((int)floorf(x - 12.0f), 0, (int)SCREEN_W);
    int cy0 = clamp_i((int)floorf(y - 12.0f), 0, (int)SCREEN_H);
    int cx1 = clamp_i((int)ceilf(x + w + 12.0f), 0, (int)SCREEN_W);
    int cy1 = clamp_i((int)ceilf(y + h + 12.0f), 0, (int)SCREEN_H);
    if (cx1 <= cx0 || cy1 <= cy0) return;

    vita2d_set_clip_rectangle(cx0, cy0, cx1, cy1);

    float cx = x + w * 0.5f;
    float cy = y + h * 0.5f;
    float ca = cosf(angle_rad);
    float sa = sinf(angle_rad);

    float lx0 = x - cx, ly0 = y - cy;
    float lx1 = (x + w) - cx, ly1 = y - cy;
    float lx2 = (x + w) - cx, ly2 = (y + h) - cy;
    float lx3 = x - cx, ly3 = (y + h) - cy;

    float p0x = cx + lx0 * ca - ly0 * sa, p0y = cy + lx0 * sa + ly0 * ca;
    float p1x = cx + lx1 * ca - ly1 * sa, p1y = cy + lx1 * sa + ly1 * ca;
    float p2x = cx + lx2 * ca - ly2 * sa, p2y = cy + lx2 * sa + ly2 * ca;
    float p3x = cx + lx3 * ca - ly3 * sa, p3y = cy + lx3 * sa + ly3 * ca;

    draw_filled_triangle(p0x, p0y, p1x, p1y, p2x, p2y, g->card_grad_col);
    draw_filled_triangle(p0x, p0y, p2x, p2y, p3x, p3y, g->card_grad_col);

    if (g->tex) {
        int tw = vita2d_texture_get_width(g->tex);
        int th = vita2d_texture_get_height(g->tex);
        if (tw > 0 && th > 0) {
            /* Cover-Skalierung exakt auf die Kartenbox (w x h) */
            float sx = w / (float)tw;
            float sy = h / (float)th;
            float sc = (sx > sy) ? sx : sy;
            vita2d_draw_texture_scale_rotate(g->tex, cx, cy, sc, sc, angle_rad);
        }
    } else if (g->emblem != EMBLEM_NONE) {
        float ex = cx - sa * (-h * 0.06f);
        float ey = cy + ca * (-h * 0.06f);
        draw_game_emblem(g->emblem, ex, ey, emblem_scale);
    }

    draw_edge_vignette_fade(x, y, w, h, angle_rad);

    if ((dim_overlay & 0xFF) != 0) {
        draw_filled_triangle(p0x, p0y, p1x, p1y, p2x, p2y, dim_overlay);
        draw_filled_triangle(p0x, p0y, p2x, p2y, p3x, p3y, dim_overlay);
    }

    reset_clip_fullscreen();
}

static void draw_game_artwork(const GameItem *g, float x, float y, float w, float h, unsigned int tint, float emblem_scale) {
    draw_game_artwork_rotated(g, x, y, w, h, 0.0f, tint, emblem_scale);
}

static void draw_avatar_circle(float cx, float cy, float r, bool custom, unsigned int border_col) {
    if (custom && g_avatar_tex) {
        int tw = vita2d_texture_get_width(g_avatar_tex);
        int th = vita2d_texture_get_height(g_avatar_tex);
        float d = r * 2.0f;
        float sx = (tw > 0) ? (d / tw) : 1.0f;
        float sy = (th > 0) ? (d / th) : 1.0f;
        vita2d_set_clip_rectangle(clamp_i((int)(cx - r), 0, (int)SCREEN_W),
                                  clamp_i((int)(cy - r), 0, (int)SCREEN_H),
                                  clamp_i((int)(cx + r), 0, (int)SCREEN_W),
                                  clamp_i((int)(cy + r), 0, (int)SCREEN_H));
        vita2d_draw_texture_scale(g_avatar_tex, cx - r, cy - r, sx, sy);
        reset_clip_fullscreen();
    } else if (custom) {
        draw_filled_circle(cx, cy, r, RGBA8(0x3A, 0x35, 0x2F, 0xFF));
        vita2d_draw_rectangle(cx - r * 0.6f, cy - r * 0.1f, r * 1.2f, r * 0.7f, RGBA8(0x21, 0x1E, 0x1A, 0xFF));
        draw_circle_ring(cx, cy + r * 0.1f, r * 0.45f, 1.5f, RGBA8(0x8C, 0x80, 0x70, 0xFF));
    } else {
        draw_filled_circle(cx, cy, r, RGBA8(0x18, 0x18, 0x1D, 0xFF));
        draw_circle_ring(cx, cy - r * 0.18f, r * 0.24f, 1.4f, COL_TEXT_WHITE);
        vita2d_draw_line(cx - r * 0.42f, cy + r * 0.48f, cx - r * 0.22f, cy + r * 0.18f, COL_TEXT_WHITE);
        vita2d_draw_line(cx + r * 0.42f, cy + r * 0.48f, cx + r * 0.22f, cy + r * 0.18f, COL_TEXT_WHITE);
        vita2d_draw_line(cx - r * 0.22f, cy + r * 0.18f, cx + r * 0.22f, cy + r * 0.18f, COL_TEXT_WHITE);
    }

    if (border_col != 0) {
        draw_circle_ring(cx, cy, r, 1.4f, border_col);
    }
}

/* Boot-Screen */
static void draw_boot_screen(void) {
    float cx = SCREEN_W * 0.5f;
    float cy = SCREEN_H * 0.5f;

    vita2d_draw_rectangle(0, 0, SCREEN_W, SCREEN_H, COL_BG_BLACK);

    draw_ellipse_ring(cx, cy, 130.0f, 38.0f, 24.0f, RGBA8(0xFF, 0x9A, 0x8E, 0x12));
    draw_ellipse_ring(cx, cy, 102.0f, 26.0f, 18.0f, RGBA8(0xFF, 0x9A, 0x8E, 0x18));
    draw_ellipse_ring(cx, cy, 206.0f, 52.0f, 1.3f, RGBA8(0xFF, 0x9A, 0x8E, 0x88));
    draw_ellipse_ring(cx, cy, 198.0f, 48.0f, 1.0f, RGBA8(0xFF, 0x9A, 0x8E, 0x26));

    float r = 36.0f;
    draw_circle_ring(cx - 28.0f, cy, r, 6.5f, COL_TEXT_WHITE);
    draw_filled_triangle(
        cx - 13.0f, cy + r - 6.0f,
        cx + 7.0f,  cy + r + 2.0f,
        cx - 25.0f, cy + r + 2.0f,
        COL_TEXT_WHITE
    );

    float sx = cx - 28.0f;
    float sy = cy;
    float d = 16.0f;
    float w = 5.2f;
    draw_filled_triangle(sx, sy - d, sx - w, sy, sx + w, sy, COL_TEXT_WHITE);
    draw_filled_triangle(sx, sy + d, sx - w, sy, sx + w, sy, COL_TEXT_WHITE);
    draw_filled_triangle(sx - d, sy, sx, sy - w, sx, sy + w, COL_TEXT_WHITE);
    draw_filled_triangle(sx + d, sy, sx, sy - w, sx, sy + w, COL_TEXT_WHITE);

    if (g_pgf) {
        vita2d_pgf_draw_text(g_pgf, (int)(cx + 18.0f), (int)(cy - 2.0f), COL_TEXT_WHITE, 1.45f, "UiK");
        vita2d_pgf_draw_text(g_pgf, (int)(cx + 18.0f), (int)(cy + 30.0f), COL_TEXT_WHITE, 1.65f, "OS");
    }

    float progress = (float)g_boot_frames / (float)BOOT_DURATION_FRAMES;
    if (progress < 0.0f) progress = 0.0f;
    if (progress > 1.0f) progress = 1.0f;

    float bar_track_w = 76.0f;
    float bar_h = 3.0f;
    float bar_x = cx - bar_track_w * 0.5f;
    float bar_y = cy + 48.0f;
    vita2d_draw_rectangle(bar_x, bar_y, bar_track_w, bar_h, RGBA8(0xFF, 0x9A, 0x8E, 0x26));
    vita2d_draw_rectangle(bar_x, bar_y, bar_track_w * progress, bar_h, COL_ACCENT_CORAL);

    if (g_pgf) {
        const char *skip_lbl = "Ueberspringen >";
        int tw = vita2d_pgf_text_width(g_pgf, 0.75f, skip_lbl);
        vita2d_pgf_draw_text(g_pgf, (int)(SCREEN_W - 28.0f - tw), (int)(SCREEN_H - 22.0f),
                            COL_TEXT_MUTED, 0.75f, skip_lbl);
    }
}

/* Kopfzeile */
static void draw_top_bar(void) {
    float px = 26.0f, py = 14.0f, pr = 15.0f;
    draw_avatar_circle(px + pr, py + pr, pr, g_profiles[g_active_profile].has_custom_avatar, COL_BORDER_LIGHT);
    if (g_pgf) {
        vita2d_pgf_draw_text(g_pgf, (int)(px + pr * 2.0f + 8.0f), (int)(py + pr + 5.0f), COL_TEXT_MUTED, 0.76f, "v");
    }

    SceDateTime now;
    sceRtcGetCurrentClockLocalTime(&now);
    char time_buf[16];
    char date_buf[24];
    snprintf(time_buf, sizeof(time_buf), "%02d:%02d", now.hour, now.minute);
    snprintf(date_buf, sizeof(date_buf), "%02d.%02d.%04d", now.day, now.month, now.year);

    draw_pgf_centered(SCREEN_W * 0.5f, 25.0f, 1.08f, COL_TEXT_WHITE, time_buf);
    draw_pgf_centered(SCREEN_W * 0.5f, 40.0f, 0.66f, COL_TEXT_MUTED, date_buf);

    int batt = scePowerGetBatteryLifePercent();
    if (batt < 0) batt = 100;
    float bx = SCREEN_W - 116.0f, by = 22.0f;
    draw_rect_outline(bx, by, 17.0f, 9.5f, 1.2f, COL_TEXT_MUTED);
    vita2d_draw_rectangle(bx + 17.0f, by + 2.8f, 2.2f, 3.8f, COL_TEXT_MUTED);
    float fill_w = (13.0f * batt) / 100.0f;
    if (fill_w < 1.0f) fill_w = 1.0f;
    vita2d_draw_rectangle(bx + 2.0f, by + 2.0f, fill_w, 5.5f, COL_TEXT_MUTED);

    float wx = SCREEN_W - 82.0f, wy = 31.0f;
    draw_circle_ring(wx, wy, 7.5f, 1.2f, COL_TEXT_MUTED);
    draw_circle_ring(wx, wy, 4.5f, 1.2f, COL_TEXT_MUTED);
    draw_filled_circle(wx, wy, 1.6f, COL_TEXT_MUTED);
    vita2d_draw_rectangle(wx - 9.0f, wy, 18.0f, 9.0f, COL_BG_BLACK);

    float ax = SCREEN_W - 56.0f, ay = 14.0f, ar = 15.0f;
    unsigned int aborder = g_apps_drawer_open ? COL_ACCENT_CORAL : COL_BORDER_LIGHT;
    draw_filled_circle(ax + ar, ay + ar, ar, COL_SURFACE_CHIP);
    draw_circle_ring(ax + ar, ay + ar, ar, 1.4f, aborder);
    draw_pgf_centered(ax + ar, ay + ar + 5.0f, 0.94f,
                      g_apps_drawer_open ? COL_ACCENT_CORAL : COL_TEXT_WHITE,
                      g_apps_drawer_open ? "x" : "+");
}

/* Fusszeile: Welle ueber dem Library-Button und QUiK-OS-Marke unten */
static void draw_bottom_bar(void) {
    float cx = SCREEN_W * 0.5f;

    const int steps = 72;
    float wave_half_w = 235.0f;
    float wave_peak_y = SCREEN_H - 96.0f;
    float wave_base_y = SCREEN_H - 64.0f;

    for (int i = 0; i < steps; i++) {
        float t0 = (float)i / steps;
        float t1 = (float)(i + 1) / steps;
        float x0 = (cx - wave_half_w) + t0 * (wave_half_w * 2.0f);
        float x1 = (cx - wave_half_w) + t1 * (wave_half_w * 2.0f);
        float k0 = 0.5f - 0.5f * cosf(t0 * 2.0f * (float)M_PI);
        float k1 = 0.5f - 0.5f * cosf(t1 * 2.0f * (float)M_PI);
        float y0 = wave_base_y - (wave_base_y - wave_peak_y) * k0;
        float y1 = wave_base_y - (wave_base_y - wave_peak_y) * k1;

        unsigned int line_col = RGBA8(0x64, 0x66, 0x72, (unsigned int)(45.0f + 145.0f * k0));
        vita2d_draw_line(x0, y0, x1, y1, line_col);
    }

    if (g_screen == SCREEN_HOME) {
        float bw = 104.0f, bh = 28.0f;
        float bx = cx - bw * 0.5f;
        float by = SCREEN_H - 54.0f;
        draw_round_box(bx, by, bw, bh, 14.0f, COL_SURFACE_CARD, COL_BORDER_LIGHT);
        draw_filter_glyph(FILTER_ALL, bx + 18.0f, by + bh * 0.5f, COL_ACCENT_CORAL);
        if (g_pgf) {
            vita2d_pgf_draw_text(g_pgf, (int)(bx + 32.0f), (int)(by + 19.0f), COL_TEXT_WHITE, 0.80f, "Library");
        }
    }

    float ly = SCREEN_H - 11.0f;
    if (g_logo_tex) {
        int lw = vita2d_texture_get_width(g_logo_tex);
        int lh = vita2d_texture_get_height(g_logo_tex);
        float target_h = 15.0f;
        float sc = (lh > 0) ? (target_h / (float)lh) : 0.14f;
        vita2d_draw_texture_scale(g_logo_tex, cx - 28.0f - (lw * sc), ly - target_h * 0.5f, sc, sc);
    } else {
        draw_circle_ring(cx - 18.0f, ly, 6.0f, 1.4f, COL_TEXT_WHITE);
    }
    if (g_pgf) {
        vita2d_pgf_draw_text(g_pgf, (int)(cx - 4.0f), (int)(ly + 4.0f), COL_TEXT_WHITE, 0.64f, "QUiK OS");
    }

    float qx = SCREEN_W - 22.0f, qy = SCREEN_H - 14.0f, qr = 8.5f;
    draw_circle_ring(qx, qy, qr, 1.1f, COL_BORDER_SUBTLE);
    draw_pgf_centered(qx, qy + 3.0f, 0.58f, COL_TEXT_MUTED, "?");
}

/* Gepunktete Orbit-Linie & '+' Markierungen links/rechts */
static void draw_home_orbit_guides(float mid_cx, float mid_cy) {
    unsigned int dot_col = RGBA8(0x9C, 0x9E, 0xA8, 0x58);
    float rx = 240.0f;
    float ry = 120.0f;

    for (int i = -14; i <= 14; i++) {
        if (abs(i) < 5) continue;
        float a = (float)i * 0.048f;
        float lx = mid_cx - cosf(a) * rx;
        float ly = mid_cy + sinf(a) * ry * 0.45f;
        draw_filled_circle(lx, ly, 1.1f, dot_col);

        float r_px = mid_cx + cosf(a) * rx;
        float r_py = mid_cy + sinf(a) * ry * 0.45f;
        draw_filled_circle(r_px, r_py, 1.1f, dot_col);
    }

    float plus_l_x = 132.0f, plus_y = 320.0f;
    float plus_r_x = SCREEN_W - 132.0f;
    unsigned int pcol = RGBA8(0x9C, 0x9E, 0xA8, 0x70);
    vita2d_draw_line(plus_l_x - 4.0f, plus_y, plus_l_x + 4.0f, plus_y, pcol);
    vita2d_draw_line(plus_l_x, plus_y - 4.0f, plus_l_x, plus_y + 4.0f, pcol);

    vita2d_draw_line(plus_r_x - 4.0f, plus_y, plus_r_x + 4.0f, plus_y, pcol);
    vita2d_draw_line(plus_r_x, plus_y - 4.0f, plus_r_x, plus_y + 4.0f, pcol);
}

/* Startbildschirm: ueberwiegend tiefschwarz, kompakte Karten mit weichem Rand-Fade */
static void draw_home_screen(void) {
    const GameItem *active = &g_games[g_carousel_idx];

    vita2d_draw_rectangle(0, 0, SCREEN_W, SCREEN_H, COL_BG_BLACK);

    /* Sehr dezenter, stark abgedunkelter Glow im Hintergrund */
    if (active->tex) {
        int tw = vita2d_texture_get_width(active->tex);
        int th = vita2d_texture_get_height(active->tex);
        if (tw > 0 && th > 0) {
            float sc = (SCREEN_W / tw > SCREEN_H / th) ? (SCREEN_W / tw) : (SCREEN_H / th);
            vita2d_draw_texture_scale(
                active->tex,
                (SCREEN_W - tw * sc) * 0.5f,
                (SCREEN_H - th * sc) * 0.40f,
                sc, sc
            );
        }
    }
    vita2d_draw_rectangle(0, 0, SCREEN_W, SCREEN_H, RGBA8(0x05, 0x05, 0x07, 0xEC));

    /* Badge "ZUJLETZT GESPIELT" oben ueber der aktiven Karte */
    float badge_w = 136.0f, badge_h = 20.0f;
    float badge_x = SCREEN_W * 0.5f - badge_w * 0.5f;
    float badge_y = 60.0f;
    draw_round_box(badge_x, badge_y, badge_w, badge_h, 10.0f, RGBA8(0x0E, 0x0E, 0x12, 0xF0), COL_BORDER_SUBTLE);
    draw_circle_ring(badge_x + 12.0f, badge_y + 10.0f, 4.2f, 1.1f, COL_ACCENT_CORAL);
    if (g_pgf) {
        vita2d_pgf_draw_text(g_pgf, (int)(badge_x + 21.0f), (int)(badge_y + 14.0f),
                            COL_TEXT_MUTED, 0.56f, "ZUJLETZT GESPIELT");
    }

    int prev_idx = (g_carousel_idx + 2) % 3;
    int next_idx = (g_carousel_idx + 1) % 3;

    /* Kompaktere Hauptkarte wie im Entwurf */
    float mid_w = 216.0f, mid_h = 224.0f;
    float mid_x = SCREEN_W * 0.5f - mid_w * 0.5f;
    float mid_y = 96.0f;

    draw_home_orbit_guides(SCREEN_W * 0.5f, mid_y + mid_h * 0.5f);

    /* Kompaktere Seitenkarten, leicht geneigt und stark abgedunkelt */
    float side_w = 166.0f, side_h = 166.0f, side_y = 138.0f;
    float left_x = 198.0f;
    float right_x = SCREEN_W - 198.0f - side_w;
    float tilt = g_reduce_motion ? 0.0f : 0.09f;

    draw_game_artwork_rotated(&g_games[prev_idx], left_x, side_y, side_w, side_h,
                              -tilt, RGBA8(0x05, 0x05, 0x07, 0x98), 0.85f);
    draw_rotated_box_outline(left_x, side_y, side_w, side_h, -tilt, 1.0f, RGBA8(0x58, 0x5A, 0x66, 0x70));

    draw_game_artwork_rotated(&g_games[next_idx], right_x, side_y, side_w, side_h,
                              tilt, RGBA8(0x05, 0x05, 0x07, 0x98), 0.85f);
    draw_rotated_box_outline(right_x, side_y, side_w, side_h, tilt, 1.0f, RGBA8(0x58, 0x5A, 0x66, 0x70));

    /* Aktive Hauptkarte in der Mitte */
    draw_game_artwork(active, mid_x, mid_y, mid_w, mid_h, 0, 1.05f);
    draw_rect_outline(mid_x, mid_y, mid_w, mid_h, 1.2f, RGBA8(0xE8, 0xE8, 0xEE, 0xB8));

    if (g_pgf) {
        vita2d_pgf_draw_text(g_pgf, (int)(mid_x + 12.0f), (int)(mid_y + mid_h - 14.0f),
                            COL_TEXT_WHITE, 0.96f, active->title);
    }

    float play_r = 12.5f;
    float play_cx = mid_x + mid_w - 23.0f;
    float play_cy = mid_y + mid_h - 19.0f;
    draw_filled_circle(play_cx, play_cy, play_r, COL_TEXT_WHITE);
    draw_play_triangle(play_cx, play_cy, play_r, COL_BG_BLACK);

    /* Indikatorpunkte mit '<' und '>' */
    float dot_y = SCREEN_H - 124.0f;
    if (g_pgf) {
        vita2d_pgf_draw_text(g_pgf, (int)(SCREEN_W * 0.5f - 96.0f), (int)(dot_y + 4.0f),
                            COL_TEXT_MUTED, 0.72f, "<");
        vita2d_pgf_draw_text(g_pgf, (int)(SCREEN_W * 0.5f + 88.0f), (int)(dot_y + 4.0f),
                            COL_TEXT_MUTED, 0.72f, ">");
    }
    for (int i = 0; i < 3; i++) {
        float dx = SCREEN_W * 0.5f + (i - 1) * 26.0f;
        if (i == g_carousel_idx) {
            draw_round_box(dx - 6.5f, dot_y - 2.0f, 13.0f, 3.8f, 1.9f, COL_ACCENT_CORAL, 0);
        } else {
            draw_filled_circle(dx, dot_y, 2.5f, COL_TEXT_DIM);
        }
    }
}

/* Library-Ansicht */
static void draw_library_screen(void) {
    vita2d_draw_rectangle(0, 0, SCREEN_W, SCREEN_H, COL_BG_BLACK);

    float back_x = 28.0f, back_y = 58.0f, back_r = 12.0f;
    draw_filled_circle(back_x + back_r, back_y + back_r, back_r, COL_SURFACE_CHIP);
    draw_circle_ring(back_x + back_r, back_y + back_r, back_r, 1.2f, COL_BORDER_SUBTLE);
    if (g_pgf) {
        vita2d_pgf_draw_text(g_pgf, (int)(back_x + back_r - 3.5f), (int)(back_y + back_r + 4.0f), COL_TEXT_WHITE, 0.74f, "<");
    }

    if (g_pgf) {
        vita2d_pgf_draw_text(g_pgf, 28, 114, COL_TEXT_WHITE, 1.55f, "Library");
    }

    float sel_w = 88.0f, sel_h = 28.0f;
    float sel_x = SCREEN_W - 28.0f - sel_w;
    float sel_y = 90.0f;
    unsigned int sel_border = (g_lib_zone == 2) ? COL_ACCENT_CORAL : COL_BORDER_SUBTLE;
    draw_round_box(sel_x, sel_y, sel_w, sel_h, 14.0f, COL_SURFACE_CARD, sel_border);
    draw_filter_glyph(FILTER_ALL, sel_x + 15.0f, sel_y + sel_h * 0.5f, COL_TEXT_MUTED);
    if (g_pgf) {
        vita2d_pgf_draw_text(g_pgf, (int)(sel_x + 28.0f), (int)(sel_y + 18.0f), COL_TEXT_WHITE, 0.76f, grid_label(g_grid_mode));
    }

    vita2d_draw_rectangle(28.0f, 126.0f, SCREEN_W - 56.0f, 1.0f, COL_BORDER_SUBTLE);

    float fy = 148.0f;
    float fr = 11.5f;
    for (int f = 0; f < FILTER_COUNT; f++) {
        float fx = 28.0f + fr + f * 30.0f;
        bool active = (g_filter == (GameFilter)f);
        bool focused = (g_lib_zone == 0 && (int)g_filter == f);
        unsigned int col_b = active ? COL_ACCENT_CORAL : (focused ? COL_TEXT_WHITE : COL_BORDER_SUBTLE);
        unsigned int col_i = active ? COL_ACCENT_CORAL : COL_TEXT_MUTED;
        draw_filled_circle(fx, fy, fr, COL_SURFACE_CHIP);
        draw_circle_ring(fx, fy, fr, active ? 1.5f : 1.1f, col_b);
        draw_filter_glyph(f, fx, fy, col_i);
    }

    int indices[MAX_GAMES];
    int count = collect_filtered_indices(indices, MAX_GAMES);
    char count_buf[48];
    snprintf(count_buf, sizeof(count_buf), "%s  /  %d", filter_label(g_filter), count);
    if (g_pgf) {
        vita2d_pgf_draw_text(g_pgf, (int)(28.0f + FILTER_COUNT * 30.0f + 10.0f), (int)(fy + 4.0f),
                            COL_TEXT_MUTED, 0.72f, count_buf);
    }

    int cols = grid_cols(g_grid_mode);
    float pad_x = 28.0f;
    float gap = grid_gap(g_grid_mode);
    float grid_top = 172.0f;
    float grid_bottom = SCREEN_H - 52.0f;
    float avail_w = SCREEN_W - 2.0f * pad_x - (cols - 1) * gap;
    float card_w = avail_w / cols;
    float card_h = grid_card_height(g_grid_mode);

    vita2d_set_clip_rectangle((int)pad_x, (int)grid_top, (int)(SCREEN_W - pad_x), (int)grid_bottom);

    for (int i = 0; i < count; i++) {
        int r = i / cols;
        int c = i % cols;
        float cx = pad_x + c * (card_w + gap);
        float cy = grid_top + r * (card_h + gap) - g_lib_scroll_y;

        if (cy + card_h < grid_top || cy > grid_bottom) continue;

        const GameItem *g = &g_games[indices[i]];
        bool focused = (g_lib_zone == 1 && g_lib_focus_idx == i);

        float emb_sc = (cols == 5) ? 1.0f : (cols == 3 ? 1.35f : 1.65f);
        draw_game_artwork(g, cx, cy, card_w, card_h, 0, emb_sc);

        unsigned int border = focused ? COL_ACCENT_CORAL : (g->favorite ? RGBA8(0xFF, 0x9A, 0x8E, 0x70) : COL_BORDER_SUBTLE);
        draw_rect_outline(cx, cy, card_w, card_h, focused ? 2.0f : 1.0f, border);

        float hr = (cols == 5) ? 10.0f : 12.0f;
        float hcx = cx + card_w - hr - 8.0f;
        float hcy = cy + hr + 8.0f;
        draw_filled_circle(hcx, hcy, hr, RGBA8(0x0A, 0x0A, 0x0D, 0xE0));
        draw_heart_icon(hcx, hcy, hr * 1.15f, g->favorite, g->favorite ? COL_TEXT_WHITE : COL_TEXT_MUTED);

        if (g_pgf) {
            float tscale = (cols == 5) ? 0.76f : (cols == 3 ? 0.94f : 1.08f);
            vita2d_pgf_draw_text(g_pgf, (int)(cx + 10.0f), (int)(cy + card_h - 10.0f), COL_TEXT_WHITE, tscale, g->title);
        }
    }

    reset_clip_fullscreen();
}

/* Profil-Dropdown */
static void draw_profile_menu(void) {
    float mx = 28.0f, my = 54.0f, mw = 164.0f, mh = 132.0f;
    draw_round_box(mx, my, mw, mh, 10.0f, COL_SURFACE_DARK, COL_BORDER_SUBTLE);

    for (int i = 0; i < MAX_PROFILES; i++) {
        float ry = my + 8.0f + i * 28.0f;
        if (i == g_active_profile) {
            draw_round_box(mx + 6.0f, ry, mw - 12.0f, 24.0f, 6.0f, RGBA8(0x23, 0x23, 0x2A, 0xFF), 0);
        }
        draw_avatar_circle(mx + 18.0f, ry + 12.0f, 7.5f, g_profiles[i].has_custom_avatar, 0);
        if (g_pgf) {
            vita2d_pgf_draw_text(g_pgf, (int)(mx + 32.0f), (int)(ry + 16.0f), COL_TEXT_WHITE, 0.74f, g_profiles[i].name);
            if (i == g_active_profile) {
                vita2d_pgf_draw_text(g_pgf, (int)(mx + mw - 20.0f), (int)(ry + 16.0f), COL_ACCENT_CORAL, 0.74f, "v");
            }
        }
    }

    vita2d_draw_rectangle(mx + 8.0f, my + 96.0f, mw - 16.0f, 1.0f, COL_BORDER_SUBTLE);
    if (g_pgf) {
        vita2d_pgf_draw_text(g_pgf, (int)(mx + 14.0f), (int)(my + 116.0f), COL_ACCENT_CORAL, 0.72f, "* Profil bearbeiten");
    }
}

/* Konsolen-Apps-Leiste */
static void draw_apps_drawer(void) {
    float dw = 38.0f, dh = 224.0f;
    float dx = SCREEN_W - 28.0f - dw;
    float dy = 54.0f;
    draw_round_box(dx, dy, dw, dh, 18.0f, COL_SURFACE_DARK, COL_BORDER_SUBTLE);

    for (int i = 0; i < MAX_APPS; i++) {
        float cy = dy + 17.0f + i * 30.0f;
        float cx = dx + dw * 0.5f;
        bool sel = (g_apps_focus_idx == i);
        unsigned int col = sel ? COL_ACCENT_CORAL : COL_TEXT_MUTED;
        if (sel) {
            draw_circle_ring(cx, cy, 12.0f, 1.3f, COL_ACCENT_CORAL);
        }
        draw_filter_glyph(i % FILTER_COUNT, cx, cy, col);
    }
}

/* Spiel-Detail-Dialog */
static void draw_game_detail_modal(void) {
    const GameItem *g = &g_games[g_detail_game_idx];
    vita2d_draw_rectangle(0, 0, SCREEN_W, SCREEN_H, RGBA8(0x00, 0x00, 0x00, 0xC4));

    float dw = 380.0f, dh = 292.0f;
    float dx = (SCREEN_W - dw) * 0.5f;
    float dy = (SCREEN_H - dh) * 0.5f;

    draw_round_box(dx, dy, dw, dh, 14.0f, COL_SURFACE_DARK, COL_BORDER_SUBTLE);

    draw_round_box(dx + 20.0f, dy + 18.0f, 26.0f, 26.0f, 6.0f, COL_SURFACE_CHIP, COL_BORDER_SUBTLE);
    draw_filter_glyph(FILTER_SHOOTER, dx + 33.0f, dy + 31.0f, COL_ACCENT_CORAL);

    draw_circle_ring(dx + dw - 30.0f, dy + 30.0f, 11.0f, 1.2f, COL_BORDER_SUBTLE);
    if (g_pgf) {
        vita2d_pgf_draw_text(g_pgf, (int)(dx + dw - 34.0f), (int)(dy + 34.0f), COL_TEXT_MUTED, 0.76f, "x");
        vita2d_pgf_draw_text(g_pgf, (int)(dx + 20.0f), (int)(dy + 70.0f), COL_TEXT_WHITE, 1.25f, g->title);
    }

    float bx = dx + 20.0f, by = dy + 84.0f, bw = dw - 40.0f, bh = 104.0f;
    draw_game_artwork(g, bx, by, bw, bh, 0, 1.35f);
    draw_rect_outline(bx, by, bw, bh, 1.2f, COL_BORDER_SUBTLE);

    if (g_pgf) {
        vita2d_pgf_draw_text(g_pgf, (int)(dx + 20.0f), (int)(dy + 208.0f),
                            COL_TEXT_MUTED, 0.68f,
                            "Demo: Markiert den Titel als gespielt.");
    }

    float p_cx = dx + 36.0f, p_cy = dy + 252.0f, r = 14.0f;
    draw_filled_circle(p_cx, p_cy, r, COL_TEXT_WHITE);
    draw_play_triangle(p_cx, p_cy, r, COL_BG_BLACK);
    if (g_detail_focus == 0) {
        draw_circle_ring(p_cx, p_cy, r + 3.5f, 1.5f, COL_ACCENT_CORAL);
    }

    float h_cx = dx + 76.0f, h_cy = dy + 252.0f;
    draw_filled_circle(h_cx, h_cy, r, COL_SURFACE_CHIP);
    draw_circle_ring(h_cx, h_cy, r, g_detail_focus == 1 ? 1.6f : 1.2f,
                     g_detail_focus == 1 ? COL_ACCENT_CORAL : COL_BORDER_SUBTLE);
    draw_heart_icon(h_cx, h_cy + 1.0f, 13.5f, g->favorite, g->favorite ? COL_ACCENT_CORAL : COL_TEXT_WHITE);
}

/* Profil bearbeiten Dialog */
static void draw_profile_edit_modal(void) {
    vita2d_draw_rectangle(0, 0, SCREEN_W, SCREEN_H, RGBA8(0x00, 0x00, 0x00, 0xC4));

    float dw = 380.0f, dh = 336.0f;
    float dx = (SCREEN_W - dw) * 0.5f;
    float dy = (SCREEN_H - dh) * 0.5f;

    draw_round_box(dx, dy, dw, dh, 14.0f, COL_SURFACE_DARK, COL_BORDER_SUBTLE);

    draw_round_box(dx + 20.0f, dy + 18.0f, 26.0f, 26.0f, 6.0f, COL_SURFACE_CHIP, COL_BORDER_SUBTLE);
    draw_avatar_circle(dx + 33.0f, dy + 31.0f, 8.5f, false, 0);

    draw_circle_ring(dx + dw - 30.0f, dy + 30.0f, 11.0f, 1.2f, COL_BORDER_SUBTLE);
    if (g_pgf) {
        vita2d_pgf_draw_text(g_pgf, (int)(dx + dw - 34.0f), (int)(dy + 34.0f), COL_TEXT_MUTED, 0.76f, "x");
        vita2d_pgf_draw_text(g_pgf, (int)(dx + 20.0f), (int)(dy + 70.0f), COL_TEXT_WHITE, 1.25f, "Profil bearbeiten");
    }

    float vx = dx + 20.0f, vy = dy + 86.0f, vw = dw - 40.0f, vh = 58.0f;
    draw_round_box(vx, vy, vw, vh, 10.0f, COL_SURFACE_CHIP, COL_BORDER_SUBTLE);
    draw_avatar_circle(vx + 30.0f, vy + vh * 0.5f, 18.0f, g_edit_custom_avatar, COL_BORDER_SUBTLE);
    if (g_pgf) {
        vita2d_pgf_draw_text(g_pgf, (int)(vx + 58.0f), (int)(vy + 25.0f), COL_TEXT_WHITE, 0.88f, g_edit_name);
        vita2d_pgf_draw_text(g_pgf, (int)(vx + 58.0f), (int)(vy + 43.0f), COL_TEXT_MUTED, 0.68f,
                            g_edit_custom_avatar ? "Eigenes Bild" : "Standardbild");
    }

    float btn_y = dy + 154.0f, btn_h = 28.0f;
    const char *pick_lbl = g_edit_custom_avatar ? "Bild ersetzen" : "Bild auswaehlen";
    float pick_w = g_edit_custom_avatar ? 114.0f : 122.0f;
    unsigned int pick_b = (g_edit_focus == 0) ? COL_ACCENT_CORAL : (g_edit_custom_avatar ? COL_ACCENT_CORAL : COL_BORDER_SUBTLE);
    draw_round_box(dx + 20.0f, btn_y, pick_w, btn_h, 14.0f, COL_SURFACE_CHIP, pick_b);
    if (g_pgf) {
        vita2d_pgf_draw_text(g_pgf, (int)(dx + 32.0f), (int)(btn_y + 18.0f), COL_TEXT_WHITE, 0.70f, pick_lbl);
    }

    if (g_edit_custom_avatar) {
        float rem_x = dx + 20.0f + pick_w + 8.0f;
        float rem_w = 88.0f;
        unsigned int rem_b = (g_edit_focus == 1) ? COL_ACCENT_CORAL : COL_BORDER_SUBTLE;
        draw_round_box(rem_x, btn_y, rem_w, btn_h, 14.0f, COL_SURFACE_CHIP, rem_b);
        if (g_pgf) {
            vita2d_pgf_draw_text(g_pgf, (int)(rem_x + 14.0f), (int)(btn_y + 18.0f), COL_TEXT_WHITE, 0.70f, "x Entfernen");
        }
    }

    if (g_pgf) {
        vita2d_pgf_draw_text(g_pgf, (int)(dx + 20.0f), (int)(dy + 202.0f), COL_TEXT_WHITE, 0.72f, "Profilname ([X] wechselt)");
    }
    float inp_y = dy + 210.0f, inp_h = 30.0f;
    draw_round_box(dx + 20.0f, inp_y, dw - 40.0f, inp_h, 6.0f,
                   COL_BG_BLACK, (g_edit_focus == 2) ? COL_ACCENT_CORAL : COL_BORDER_SUBTLE);
    if (g_pgf) {
        vita2d_pgf_draw_text(g_pgf, (int)(dx + 30.0f), (int)(inp_y + 19.0f), COL_TEXT_WHITE, 0.80f, g_edit_name);
        vita2d_pgf_draw_text(g_pgf, (int)(dx + 20.0f), (int)(dy + 254.0f),
                            COL_TEXT_DIM, 0.64f, "Lokal auf diesem Geraet gespeichert.");
    }

    vita2d_draw_rectangle(dx + 20.0f, dy + 268.0f, dw - 40.0f, 1.0f, COL_BORDER_SUBTLE);

    float act_y = dy + 284.0f;
    if (g_pgf) {
        unsigned int c_col = (g_edit_focus == 3) ? COL_ACCENT_CORAL : COL_TEXT_WHITE;
        vita2d_pgf_draw_text(g_pgf, (int)(dx + dw - 166.0f), (int)(act_y + 18.0f), c_col, 0.74f, "Abbrechen");
    }
    draw_round_box(dx + dw - 96.0f, act_y, 76.0f, 28.0f, 14.0f,
                   COL_ACCENT_CORAL, (g_edit_focus == 4) ? COL_TEXT_WHITE : COL_ACCENT_CORAL);
    if (g_pgf) {
        vita2d_pgf_draw_text(g_pgf, (int)(dx + dw - 84.0f), (int)(act_y + 18.0f), COL_BG_BLACK, 0.74f, "Speichern");
    }
}

/* Einstellungen-Dialog */
static void draw_settings_modal(void) {
    vita2d_draw_rectangle(0, 0, SCREEN_W, SCREEN_H, RGBA8(0x00, 0x00, 0x00, 0xC4));

    float dw = 360.0f, dh = 194.0f;
    float dx = (SCREEN_W - dw) * 0.5f;
    float dy = (SCREEN_H - dh) * 0.5f;

    draw_round_box(dx, dy, dw, dh, 14.0f, COL_SURFACE_DARK, COL_BORDER_SUBTLE);

    draw_round_box(dx + 20.0f, dy + 18.0f, 26.0f, 26.0f, 6.0f, COL_SURFACE_CHIP, COL_BORDER_SUBTLE);
    draw_circle_ring(dx + 33.0f, dy + 31.0f, 6.5f, 1.3f, COL_ACCENT_CORAL);

    draw_circle_ring(dx + dw - 30.0f, dy + 30.0f, 11.0f, 1.2f, COL_BORDER_SUBTLE);
    if (g_pgf) {
        vita2d_pgf_draw_text(g_pgf, (int)(dx + dw - 34.0f), (int)(dy + 34.0f), COL_TEXT_MUTED, 0.76f, "x");
        vita2d_pgf_draw_text(g_pgf, (int)(dx + 20.0f), (int)(dy + 70.0f), COL_TEXT_WHITE, 1.25f, "Einstellungen");
    }

    float r1_y = dy + 86.0f, r_h = 36.0f;
    draw_round_box(dx + 20.0f, r1_y, dw - 40.0f, r_h, 8.0f,
                   COL_SURFACE_CHIP, (g_settings_focus == 0) ? COL_ACCENT_CORAL : COL_BORDER_SUBTLE);
    if (g_pgf) {
        vita2d_pgf_draw_text(g_pgf, (int)(dx + 32.0f), (int)(r1_y + 23.0f), COL_TEXT_WHITE, 0.78f, "Bedientoene");
    }
    float cb1_x = dx + dw - 52.0f, cb1_y = r1_y + 11.0f;
    if (g_sound_effects) {
        draw_round_box(cb1_x, cb1_y, 14.0f, 14.0f, 3.0f, COL_ACCENT_CORAL, COL_ACCENT_CORAL);
        if (g_pgf) vita2d_pgf_draw_text(g_pgf, (int)(cb1_x + 3.0f), (int)(cb1_y + 11.0f), COL_BG_BLACK, 0.70f, "v");
    } else {
        draw_round_box(cb1_x, cb1_y, 14.0f, 14.0f, 3.0f, COL_TEXT_WHITE, COL_TEXT_WHITE);
    }

    float r2_y = dy + 130.0f;
    draw_round_box(dx + 20.0f, r2_y, dw - 40.0f, r_h, 8.0f,
                   COL_SURFACE_CHIP, (g_settings_focus == 1) ? COL_ACCENT_CORAL : COL_BORDER_SUBTLE);
    if (g_pgf) {
        vita2d_pgf_draw_text(g_pgf, (int)(dx + 32.0f), (int)(r2_y + 23.0f), COL_TEXT_WHITE, 0.78f, "Bewegung reduzieren");
    }
    float cb2_x = dx + dw - 52.0f, cb2_y = r2_y + 11.0f;
    if (g_reduce_motion) {
        draw_round_box(cb2_x, cb2_y, 14.0f, 14.0f, 3.0f, COL_ACCENT_CORAL, COL_ACCENT_CORAL);
        if (g_pgf) vita2d_pgf_draw_text(g_pgf, (int)(cb2_x + 3.0f), (int)(cb2_y + 11.0f), COL_BG_BLACK, 0.70f, "v");
    } else {
        draw_round_box(cb2_x, cb2_y, 14.0f, 14.0f, 3.0f, COL_TEXT_WHITE, COL_TEXT_WHITE);
    }
}

/* Info-Karte fuer Konsolen-Apps */
static void draw_app_info_modal(void) {
    const ConsoleAppItem *app = &g_apps[g_apps_focus_idx];
    vita2d_draw_rectangle(0, 0, SCREEN_W, SCREEN_H, RGBA8(0x00, 0x00, 0x00, 0xC4));

    float dw = 340.0f, dh = 142.0f;
    float dx = (SCREEN_W - dw) * 0.5f;
    float dy = (SCREEN_H - dh) * 0.5f;

    draw_round_box(dx, dy, dw, dh, 14.0f, COL_SURFACE_DARK, COL_BORDER_SUBTLE);
    draw_circle_ring(dx + dw - 26.0f, dy + 26.0f, 10.0f, 1.2f, COL_BORDER_SUBTLE);
    if (g_pgf) {
        vita2d_pgf_draw_text(g_pgf, (int)(dx + dw - 30.0f), (int)(dy + 30.0f), COL_TEXT_MUTED, 0.72f, "x");
        vita2d_pgf_draw_text(g_pgf, (int)(dx + 20.0f), (int)(dy + 36.0f), COL_TEXT_WHITE, 1.15f, app->label);
        vita2d_pgf_draw_text(g_pgf, (int)(dx + 20.0f), (int)(dy + 68.0f), COL_TEXT_MUTED, 0.76f, app->subtitle);
        vita2d_pgf_draw_text(g_pgf, (int)(dx + 20.0f), (int)(dy + 112.0f), COL_ACCENT_CORAL, 0.70f, "[X / O] Schliessen");
    }
}

/* Toast unten rechts */
static void draw_toast(void) {
    if (g_toast_frames <= 0 || g_toast_text[0] == '\0') return;
    g_toast_frames--;

    float tw = 196.0f, th = 30.0f;
    float tx = SCREEN_W - 18.0f - tw;
    float ty = SCREEN_H - 18.0f - th;

    draw_round_box(tx, ty, tw, th, 8.0f, COL_SURFACE_CARD, COL_BORDER_LIGHT);
    if (g_pgf) {
        vita2d_pgf_draw_text(g_pgf, (int)(tx + 12.0f), (int)(ty + 19.0f), COL_ACCENT_CORAL, 0.72f, "v");
        vita2d_pgf_draw_text(g_pgf, (int)(tx + 25.0f), (int)(ty + 19.0f), COL_TEXT_WHITE, 0.70f, g_toast_text);
    }
}

/* Eingabeverarbeitung: Steuerkreuz, linker/rechter Stick, Tasten und Front-Touch */
static void handle_input(void) {
    SceCtrlData pad;
    sceCtrlPeekBufferPositive(0, &pad, 1);

    if (!g_pad_init) {
        g_pad_prev = pad;
        g_pad_init = true;
    }

    if (g_stick_cooldown_x > 0) g_stick_cooldown_x--;
    if (g_stick_cooldown_y > 0) g_stick_cooldown_y--;
    if (g_tap_cooldown > 0) g_tap_cooldown--;

    int dx_left  = (int)pad.lx - STICK_CENTER;
    int dy_left  = (int)pad.ly - STICK_CENTER;
    int dx_right = (int)pad.rx - STICK_CENTER;
    int dy_right = (int)pad.ry - STICK_CENTER;

    int stick_x = (abs(dx_left) >= abs(dx_right)) ? dx_left : dx_right;
    int stick_y = (abs(dy_left) >= abs(dy_right)) ? dy_left : dy_right;

    unsigned int dir_mask = 0;
    if (g_stick_cooldown_x == 0) {
        if (stick_x < -STICK_DEADZONE) {
            dir_mask |= SCE_CTRL_LEFT;
            g_stick_cooldown_x = STICK_REPEAT_DELAY;
        } else if (stick_x > STICK_DEADZONE) {
            dir_mask |= SCE_CTRL_RIGHT;
            g_stick_cooldown_x = STICK_REPEAT_DELAY;
        }
    }
    if (g_stick_cooldown_y == 0) {
        if (stick_y < -STICK_DEADZONE) {
            dir_mask |= SCE_CTRL_UP;
            g_stick_cooldown_y = STICK_REPEAT_DELAY;
        } else if (stick_y > STICK_DEADZONE) {
            dir_mask |= SCE_CTRL_DOWN;
            g_stick_cooldown_y = STICK_REPEAT_DELAY;
        }
    }

    unsigned int raw_pressed = pad.buttons & ~g_pad_prev.buttons;
    unsigned int pressed = raw_pressed | dir_mask;
    g_pad_prev = pad;

    SceTouchData touch;
    sceTouchPeek(SCE_TOUCH_PORT_FRONT, &touch, 1);
    bool touch_now = (touch.reportNum > 0);
    float tx = touch_now ? (touch.report[0].x * 0.5f) : 0.0f;
    float ty = touch_now ? (touch.report[0].y * 0.5f) : 0.0f;

    bool tapped = false;
    bool swipe_left = false;
    bool swipe_right = false;

    if (touch_now && !g_touch_down_prev) {
        g_touch_start_x = tx;
        g_touch_start_y = ty;
        g_touch_last_y = ty;
        g_touch_dragged = false;
    } else if (touch_now && g_touch_down_prev) {
        float move_x = tx - g_touch_start_x;
        float move_y = ty - g_touch_start_y;
        if (fabsf(move_x) > 18.0f || fabsf(move_y) > 18.0f) {
            g_touch_dragged = true;
        }
        if (g_screen == SCREEN_LIBRARY && g_modal == MODAL_NONE && !g_profile_menu_open && !g_apps_drawer_open) {
            float delta_y = g_touch_last_y - ty;
            g_lib_scroll_y += delta_y;
            int idx_tmp[MAX_GAMES];
            int cnt_tmp = collect_filtered_indices(idx_tmp, MAX_GAMES);
            clamp_library_scroll(cnt_tmp);
        }
        g_touch_last_y = ty;
    } else if (!touch_now && g_touch_down_prev) {
        float total_dx = tx - g_touch_start_x;
        if (g_touch_dragged) {
            if (total_dx < -45.0f) swipe_left = true;
            else if (total_dx > 45.0f) swipe_right = true;
        } else if (g_tap_cooldown == 0) {
            tapped = true;
            g_tap_cooldown = 8;
        }
    }
    g_touch_down_prev = touch_now;

    if (g_screen == SCREEN_BOOT) {
        g_boot_frames++;
        if (g_boot_frames >= BOOT_DURATION_FRAMES ||
            (raw_pressed & (SCE_CTRL_CROSS | SCE_CTRL_CIRCLE | SCE_CTRL_START)) ||
            tapped) {
            g_screen = SCREEN_HOME;
            play_ui_cue();
        }
        return;
    }

    if (tapped && g_modal == MODAL_NONE) {
        if (point_in_rect(tx, ty, 18.0f, 10.0f, 64.0f, 44.0f)) {
            g_apps_drawer_open = false;
            g_profile_menu_open = !g_profile_menu_open;
            play_ui_cue();
            return;
        }
        if (point_in_rect(tx, ty, SCREEN_W - 68.0f, 10.0f, 48.0f, 44.0f)) {
            g_profile_menu_open = false;
            g_apps_drawer_open = !g_apps_drawer_open;
            play_ui_cue();
            return;
        }
    }

    if (g_profile_menu_open) {
        if (tapped) {
            float mx = 28.0f, my = 54.0f, mw = 164.0f;
            for (int i = 0; i < MAX_PROFILES; i++) {
                float ry = my + 8.0f + i * 28.0f;
                if (point_in_rect(tx, ty, mx + 6.0f, ry, mw - 12.0f, 24.0f)) {
                    g_active_profile = i;
                    g_profile_menu_open = false;
                    play_ui_cue();
                    show_toast("Profil: %s", g_profiles[g_active_profile].name);
                    return;
                }
            }
            if (point_in_rect(tx, ty, mx, my + 98.0f, mw, 32.0f)) {
                open_profile_edit();
                return;
            }
            g_profile_menu_open = false;
            return;
        }

        if (pressed & SCE_CTRL_CIRCLE) {
            g_profile_menu_open = false;
            return;
        }
        if (pressed & SCE_CTRL_UP) {
            g_active_profile = (g_active_profile + MAX_PROFILES - 1) % MAX_PROFILES;
            play_ui_cue();
        } else if (pressed & SCE_CTRL_DOWN) {
            g_active_profile = (g_active_profile + 1) % MAX_PROFILES;
            play_ui_cue();
        } else if (pressed & SCE_CTRL_CROSS) {
            g_profile_menu_open = false;
            play_ui_cue();
            show_toast("Profil: %s", g_profiles[g_active_profile].name);
        } else if (pressed & SCE_CTRL_TRIANGLE) {
            open_profile_edit();
        }
        return;
    }

    if (g_apps_drawer_open) {
        if (tapped) {
            float dw = 38.0f, dx = SCREEN_W - 28.0f - dw, dy = 54.0f;
            for (int i = 0; i < MAX_APPS; i++) {
                float cy = dy + 17.0f + i * 30.0f;
                if (point_in_rect(tx, ty, dx, cy - 14.0f, dw, 28.0f)) {
                    g_apps_focus_idx = i;
                    g_apps_drawer_open = false;
                    play_ui_cue();
                    if (i == 0) {
                        g_settings_focus = 0;
                        g_modal = MODAL_SETTINGS;
                    } else {
                        g_modal = MODAL_APP_INFO;
                    }
                    return;
                }
            }
            g_apps_drawer_open = false;
            return;
        }

        if (pressed & SCE_CTRL_CIRCLE) {
            g_apps_drawer_open = false;
            return;
        }
        if (pressed & SCE_CTRL_UP) {
            g_apps_focus_idx = (g_apps_focus_idx + MAX_APPS - 1) % MAX_APPS;
        } else if (pressed & SCE_CTRL_DOWN) {
            g_apps_focus_idx = (g_apps_focus_idx + 1) % MAX_APPS;
        } else if (pressed & SCE_CTRL_CROSS) {
            g_apps_drawer_open = false;
            play_ui_cue();
            if (g_apps_focus_idx == 0) {
                g_settings_focus = 0;
                g_modal = MODAL_SETTINGS;
            } else {
                g_modal = MODAL_APP_INFO;
            }
        }
        return;
    }

    if (g_modal != MODAL_NONE) {
        if (g_modal == MODAL_GAME_DETAIL) {
            float dw = 380.0f, dh = 292.0f;
            float dx = (SCREEN_W - dw) * 0.5f;
            float dy = (SCREEN_H - dh) * 0.5f;

            if (tapped) {
                if (point_in_rect(tx, ty, dx + dw - 44.0f, dy + 14.0f, 28.0f, 28.0f)) {
                    g_modal = MODAL_NONE;
                    return;
                }
                if (point_in_rect(tx, ty, dx + 20.0f, dy + 236.0f, 32.0f, 32.0f)) {
                    g_games[g_detail_game_idx].played = true;
                    g_modal = MODAL_NONE;
                    play_ui_cue();
                    show_toast("Als gespielt markiert.");
                    return;
                }
                if (point_in_rect(tx, ty, dx + 60.0f, dy + 236.0f, 32.0f, 32.0f)) {
                    g_games[g_detail_game_idx].favorite = !g_games[g_detail_game_idx].favorite;
                    play_ui_cue();
                    show_toast(g_games[g_detail_game_idx].favorite ? "Zu Favoriten hinzugefuegt." : "Aus Favoriten entfernt.");
                    return;
                }
            }

            if (pressed & SCE_CTRL_CIRCLE) {
                g_modal = MODAL_NONE;
            } else if ((pressed & SCE_CTRL_LEFT) || (pressed & SCE_CTRL_RIGHT)) {
                g_detail_focus = 1 - g_detail_focus;
            } else if (pressed & SCE_CTRL_CROSS) {
                if (g_detail_focus == 0) {
                    g_games[g_detail_game_idx].played = true;
                    g_modal = MODAL_NONE;
                    play_ui_cue();
                    show_toast("Als gespielt markiert.");
                } else {
                    g_games[g_detail_game_idx].favorite = !g_games[g_detail_game_idx].favorite;
                    play_ui_cue();
                    show_toast(g_games[g_detail_game_idx].favorite ? "Zu Favoriten hinzugefuegt." : "Aus Favoriten entfernt.");
                }
            } else if (pressed & SCE_CTRL_SQUARE) {
                g_games[g_detail_game_idx].favorite = !g_games[g_detail_game_idx].favorite;
                play_ui_cue();
            }
        } else if (g_modal == MODAL_PROFILE_EDIT) {
            float dw = 380.0f, dh = 336.0f;
            float dx = (SCREEN_W - dw) * 0.5f;
            float dy = (SCREEN_H - dh) * 0.5f;
            int max_f = g_edit_custom_avatar ? 4 : 3;

            if (tapped) {
                if (point_in_rect(tx, ty, dx + dw - 44.0f, dy + 14.0f, 28.0f, 28.0f)) {
                    g_modal = MODAL_NONE;
                    return;
                }
                if (point_in_rect(tx, ty, dx + 20.0f, dy + 154.0f, 122.0f, 28.0f)) {
                    g_edit_custom_avatar = true;
                    g_edit_focus = 2;
                    play_ui_cue();
                    return;
                }
                if (g_edit_custom_avatar && point_in_rect(tx, ty, dx + 150.0f, dy + 154.0f, 88.0f, 28.0f)) {
                    g_edit_custom_avatar = false;
                    g_edit_focus = 0;
                    play_ui_cue();
                    return;
                }
                if (point_in_rect(tx, ty, dx + 20.0f, dy + 210.0f, dw - 40.0f, 30.0f)) {
                    int n_presets = (int)(sizeof(g_preset_names) / sizeof(g_preset_names[0]));
                    int cur = 0;
                    for (int i = 0; i < n_presets; i++) {
                        if (strcmp(g_edit_name, g_preset_names[i]) == 0) {
                            cur = (i + 1) % n_presets;
                            break;
                        }
                    }
                    snprintf(g_edit_name, sizeof(g_edit_name), "%s", g_preset_names[cur]);
                    g_edit_focus = 2;
                    play_ui_cue();
                    return;
                }
                if (point_in_rect(tx, ty, dx + dw - 170.0f, dy + 284.0f, 70.0f, 28.0f)) {
                    g_modal = MODAL_NONE;
                    return;
                }
                if (point_in_rect(tx, ty, dx + dw - 96.0f, dy + 284.0f, 76.0f, 28.0f)) {
                    save_profile_edit();
                    return;
                }
            }

            if (pressed & SCE_CTRL_CIRCLE) {
                g_modal = MODAL_NONE;
            } else if (pressed & SCE_CTRL_RIGHT) {
                g_edit_focus = (g_edit_focus + 1) % (max_f + 1);
            } else if (pressed & SCE_CTRL_LEFT) {
                g_edit_focus = (g_edit_focus + max_f) % (max_f + 1);
            } else if (pressed & SCE_CTRL_DOWN) {
                if (g_edit_focus < 2) g_edit_focus = 2;
                else g_edit_focus = 4;
            } else if (pressed & SCE_CTRL_UP) {
                if (g_edit_focus >= 3) g_edit_focus = 2;
                else g_edit_focus = 0;
            } else if (pressed & SCE_CTRL_CROSS) {
                if (g_edit_focus == 0) {
                    g_edit_custom_avatar = true;
                    g_edit_focus = 2;
                    play_ui_cue();
                } else if (g_edit_focus == 1 && g_edit_custom_avatar) {
                    g_edit_custom_avatar = false;
                    g_edit_focus = 0;
                    play_ui_cue();
                } else if (g_edit_focus == 2) {
                    int n_presets = (int)(sizeof(g_preset_names) / sizeof(g_preset_names[0]));
                    int cur = 0;
                    for (int i = 0; i < n_presets; i++) {
                        if (strcmp(g_edit_name, g_preset_names[i]) == 0) {
                            cur = (i + 1) % n_presets;
                            break;
                        }
                    }
                    snprintf(g_edit_name, sizeof(g_edit_name), "%s", g_preset_names[cur]);
                    play_ui_cue();
                } else if (g_edit_focus == 3) {
                    g_modal = MODAL_NONE;
                } else if (g_edit_focus == 4) {
                    save_profile_edit();
                }
            } else if (pressed & SCE_CTRL_START) {
                save_profile_edit();
            }
        } else if (g_modal == MODAL_SETTINGS) {
            float dw = 360.0f, dh = 194.0f;
            float dx = (SCREEN_W - dw) * 0.5f;
            float dy = (SCREEN_H - dh) * 0.5f;

            if (tapped) {
                if (point_in_rect(tx, ty, dx + dw - 44.0f, dy + 14.0f, 28.0f, 28.0f)) {
                    g_modal = MODAL_NONE;
                    return;
                }
                if (point_in_rect(tx, ty, dx + 20.0f, dy + 86.0f, dw - 40.0f, 36.0f)) {
                    g_settings_focus = 0;
                    g_sound_effects = !g_sound_effects;
                    play_ui_cue();
                    return;
                }
                if (point_in_rect(tx, ty, dx + 20.0f, dy + 130.0f, dw - 40.0f, 36.0f)) {
                    g_settings_focus = 1;
                    g_reduce_motion = !g_reduce_motion;
                    play_ui_cue();
                    return;
                }
            }

            if (pressed & SCE_CTRL_CIRCLE) {
                g_modal = MODAL_NONE;
            } else if ((pressed & SCE_CTRL_UP) || (pressed & SCE_CTRL_DOWN)) {
                g_settings_focus = 1 - g_settings_focus;
            } else if (pressed & SCE_CTRL_CROSS) {
                if (g_settings_focus == 0) g_sound_effects = !g_sound_effects;
                else g_reduce_motion = !g_reduce_motion;
                play_ui_cue();
            }
        } else if (g_modal == MODAL_APP_INFO) {
            if (tapped || (pressed & (SCE_CTRL_CROSS | SCE_CTRL_CIRCLE))) {
                g_modal = MODAL_NONE;
            }
        }
        return;
    }

    if (g_screen == SCREEN_HOME) {
        if (swipe_left) {
            g_carousel_idx = (g_carousel_idx + 1) % 3;
            play_ui_cue();
            return;
        }
        if (swipe_right) {
            g_carousel_idx = (g_carousel_idx + 2) % 3;
            play_ui_cue();
            return;
        }
        if (tapped) {
            float mid_w = 216.0f, mid_h = 224.0f;
            float mid_x = SCREEN_W * 0.5f - mid_w * 0.5f;
            float mid_y = 96.0f;

            if (point_in_rect(tx, ty, mid_x, mid_y, mid_w, mid_h)) {
                g_detail_game_idx = g_carousel_idx;
                g_detail_focus = 0;
                g_modal = MODAL_GAME_DETAIL;
                play_ui_cue();
                return;
            }
            if (point_in_rect(tx, ty, 150.0f, mid_y, 220.0f, mid_h)) {
                g_carousel_idx = (g_carousel_idx + 2) % 3;
                play_ui_cue();
                return;
            }
            if (point_in_rect(tx, ty, SCREEN_W - 370.0f, mid_y, 220.0f, mid_h)) {
                g_carousel_idx = (g_carousel_idx + 1) % 3;
                play_ui_cue();
                return;
            }
            if (point_in_rect(tx, ty, SCREEN_W * 0.5f - 60.0f, SCREEN_H - 60.0f, 120.0f, 36.0f)) {
                g_screen = SCREEN_LIBRARY;
                g_lib_zone = 1;
                g_lib_focus_idx = 0;
                g_lib_scroll_y = 0.0f;
                play_ui_cue();
                return;
            }
        }

        if ((pressed & SCE_CTRL_LEFT) || (pressed & SCE_CTRL_LTRIGGER)) {
            g_carousel_idx = (g_carousel_idx + 2) % 3;
            play_ui_cue();
        } else if ((pressed & SCE_CTRL_RIGHT) || (pressed & SCE_CTRL_RTRIGGER)) {
            g_carousel_idx = (g_carousel_idx + 1) % 3;
            play_ui_cue();
        } else if (pressed & SCE_CTRL_CROSS) {
            g_detail_game_idx = g_carousel_idx;
            g_detail_focus = 0;
            g_modal = MODAL_GAME_DETAIL;
            play_ui_cue();
        } else if (pressed & SCE_CTRL_DOWN) {
            g_screen = SCREEN_LIBRARY;
            g_lib_zone = 1;
            g_lib_focus_idx = 0;
            g_lib_scroll_y = 0.0f;
            play_ui_cue();
        } else if (pressed & SCE_CTRL_TRIANGLE) {
            g_profile_menu_open = true;
            play_ui_cue();
        } else if (pressed & SCE_CTRL_SELECT) {
            g_apps_drawer_open = true;
            play_ui_cue();
        } else if (pressed & SCE_CTRL_START) {
            g_settings_focus = 0;
            g_modal = MODAL_SETTINGS;
            play_ui_cue();
        }
    } else if (g_screen == SCREEN_LIBRARY) {
        int indices[MAX_GAMES];
        int count = collect_filtered_indices(indices, MAX_GAMES);
        int cols = grid_cols(g_grid_mode);

        if (tapped) {
            if (point_in_rect(tx, ty, 24.0f, 54.0f, 34.0f, 34.0f)) {
                g_screen = SCREEN_HOME;
                play_ui_cue();
                return;
            }
            if (point_in_rect(tx, ty, SCREEN_W - 122.0f, 86.0f, 98.0f, 36.0f)) {
                g_grid_mode = (GridMode)((g_grid_mode + 1) % GRID_COUNT);
                g_lib_focus_idx = 0;
                g_lib_scroll_y = 0.0f;
                play_ui_cue();
                return;
            }
            for (int f = 0; f < FILTER_COUNT; f++) {
                float fx = 28.0f + 11.5f + f * 30.0f;
                if (point_in_rect(tx, ty, fx - 14.0f, 136.0f, 28.0f, 28.0f)) {
                    g_filter = (GameFilter)f;
                    g_lib_zone = 1;
                    g_lib_focus_idx = 0;
                    g_lib_scroll_y = 0.0f;
                    play_ui_cue();
                    return;
                }
            }
            float pad_x = 28.0f;
            float gap = grid_gap(g_grid_mode);
            float grid_top = 172.0f;
            float grid_bottom = SCREEN_H - 52.0f;
            float avail_w = SCREEN_W - 2.0f * pad_x - (cols - 1) * gap;
            float card_w = avail_w / cols;
            float card_h = grid_card_height(g_grid_mode);

            if (ty >= grid_top && ty <= grid_bottom) {
                for (int i = 0; i < count; i++) {
                    int r = i / cols;
                    int c = i % cols;
                    float cx = pad_x + c * (card_w + gap);
                    float cy = grid_top + r * (card_h + gap) - g_lib_scroll_y;
                    if (point_in_rect(tx, ty, cx, cy, card_w, card_h)) {
                        g_lib_zone = 1;
                        g_lib_focus_idx = i;
                        g_detail_game_idx = indices[i];
                        g_detail_focus = 0;
                        g_modal = MODAL_GAME_DETAIL;
                        play_ui_cue();
                        return;
                    }
                }
            }
        }

        if (pressed & SCE_CTRL_CIRCLE) {
            g_screen = SCREEN_HOME;
            play_ui_cue();
            return;
        }
        if (pressed & SCE_CTRL_LTRIGGER) {
            g_filter = (GameFilter)((g_filter + FILTER_COUNT - 1) % FILTER_COUNT);
            g_lib_focus_idx = 0;
            g_lib_scroll_y = 0.0f;
            play_ui_cue();
            return;
        }
        if (pressed & SCE_CTRL_RTRIGGER) {
            g_filter = (GameFilter)((g_filter + 1) % FILTER_COUNT);
            g_lib_focus_idx = 0;
            g_lib_scroll_y = 0.0f;
            play_ui_cue();
            return;
        }
        if (pressed & SCE_CTRL_SELECT) {
            g_grid_mode = (GridMode)((g_grid_mode + 1) % GRID_COUNT);
            g_lib_focus_idx = 0;
            g_lib_scroll_y = 0.0f;
            play_ui_cue();
            return;
        }

        if (g_lib_zone == 0) {
            if (pressed & SCE_CTRL_LEFT) {
                g_filter = (GameFilter)((g_filter + FILTER_COUNT - 1) % FILTER_COUNT);
                g_lib_focus_idx = 0;
                g_lib_scroll_y = 0.0f;
                play_ui_cue();
            } else if (pressed & SCE_CTRL_RIGHT) {
                g_filter = (GameFilter)((g_filter + 1) % FILTER_COUNT);
                g_lib_focus_idx = 0;
                g_lib_scroll_y = 0.0f;
                play_ui_cue();
            } else if (pressed & SCE_CTRL_DOWN) {
                g_lib_zone = 1;
                g_lib_focus_idx = 0;
            } else if (pressed & SCE_CTRL_UP) {
                g_lib_zone = 2;
            } else if (pressed & SCE_CTRL_CROSS) {
                g_lib_zone = 1;
                g_lib_focus_idx = 0;
            }
        } else if (g_lib_zone == 2) {
            if ((pressed & SCE_CTRL_CROSS) || (pressed & SCE_CTRL_RIGHT)) {
                g_grid_mode = (GridMode)((g_grid_mode + 1) % GRID_COUNT);
                g_lib_focus_idx = 0;
                g_lib_scroll_y = 0.0f;
                play_ui_cue();
            } else if (pressed & SCE_CTRL_DOWN) {
                g_lib_zone = 0;
            }
        } else {
            if (count > 0) {
                if (g_lib_focus_idx >= count) g_lib_focus_idx = count - 1;
                float card_h = grid_card_height(g_grid_mode);
                float gap = grid_gap(g_grid_mode);

                if (pressed & SCE_CTRL_LEFT) {
                    g_lib_focus_idx = (g_lib_focus_idx + count - 1) % count;
                    g_lib_scroll_y = (g_lib_focus_idx / cols) * (card_h + gap) - 24.0f;
                    clamp_library_scroll(count);
                } else if (pressed & SCE_CTRL_RIGHT) {
                    g_lib_focus_idx = (g_lib_focus_idx + 1) % count;
                    g_lib_scroll_y = (g_lib_focus_idx / cols) * (card_h + gap) - 24.0f;
                    clamp_library_scroll(count);
                } else if (pressed & SCE_CTRL_DOWN) {
                    if (g_lib_focus_idx + cols < count) {
                        g_lib_focus_idx += cols;
                        g_lib_scroll_y = (g_lib_focus_idx / cols) * (card_h + gap) - 24.0f;
                        clamp_library_scroll(count);
                    }
                } else if (pressed & SCE_CTRL_UP) {
                    if (g_lib_focus_idx - cols >= 0) {
                        g_lib_focus_idx -= cols;
                        g_lib_scroll_y = (g_lib_focus_idx / cols) * (card_h + gap) - 24.0f;
                        clamp_library_scroll(count);
                    } else {
                        g_lib_zone = 0;
                    }
                } else if (pressed & SCE_CTRL_SQUARE) {
                    int gi = indices[g_lib_focus_idx];
                    g_games[gi].favorite = !g_games[gi].favorite;
                    play_ui_cue();
                    show_toast(g_games[gi].favorite ? "Zu Favoriten hinzugefuegt." : "Aus Favoriten entfernt.");
                } else if (pressed & SCE_CTRL_CROSS) {
                    g_detail_game_idx = indices[g_lib_focus_idx];
                    g_detail_focus = 0;
                    g_modal = MODAL_GAME_DETAIL;
                    play_ui_cue();
                }
            } else if (pressed & SCE_CTRL_UP) {
                g_lib_zone = 0;
            }
        }
    }
}

int main(void) {
    sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG_WIDE);
    sceTouchSetSamplingState(SCE_TOUCH_PORT_FRONT, SCE_TOUCH_SAMPLING_STATE_START);

    vita2d_init();
    vita2d_set_clear_color(COL_BG_BLACK);

    g_pgf = vita2d_load_default_pgf();
    g_logo_tex = vita2d_load_PNG_file("app0:assets/quik-os-logo-white.png");
    g_avatar_tex = g_logo_tex;

    for (int i = 0; i < MAX_GAMES; i++) {
        if (g_games[i].asset_path) {
            g_games[i].tex = vita2d_load_PNG_file(g_games[i].asset_path);
        }
    }

    while (true) {
        handle_input();

        vita2d_start_drawing();
        vita2d_clear_screen();

        if (g_screen == SCREEN_BOOT) {
            draw_boot_screen();
        } else {
            if (g_screen == SCREEN_HOME) {
                draw_home_screen();
            } else {
                draw_library_screen();
            }

            draw_top_bar();
            draw_bottom_bar();

            if (g_profile_menu_open) draw_profile_menu();
            if (g_apps_drawer_open) draw_apps_drawer();

            if (g_modal == MODAL_GAME_DETAIL) draw_game_detail_modal();
            else if (g_modal == MODAL_PROFILE_EDIT) draw_profile_edit_modal();
            else if (g_modal == MODAL_SETTINGS) draw_settings_modal();
            else if (g_modal == MODAL_APP_INFO) draw_app_info_modal();

            draw_toast();
        }

        vita2d_end_drawing();
        vita2d_swap_buffers();
    }

    if (g_pgf) vita2d_free_pgf(g_pgf);
    if (g_logo_tex) vita2d_free_texture(g_logo_tex);
    for (int i = 0; i < MAX_GAMES; i++) {
        if (g_games[i].tex) vita2d_free_texture(g_games[i].tex);
    }

    vita2d_fini();
    sceKernelExitProcess(0);
    return 0;
}
