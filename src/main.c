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

#define SCREEN_W 960.0f
#define SCREEN_H 544.0f
#define MAX_GAMES 10
#define MAX_PROFILES 3
#define MAX_APPS 7
#define BOOT_DURATION_FRAMES 150 /* ca. 2,5 Sekunden bei 60 FPS */

/* Farben im QUiK-OS-Stil (RGBA8888) */
#define COL_BG_BLACK      RGBA8(0x06, 0x06, 0x08, 0xFF)
#define COL_SURFACE_DARK  RGBA8(0x11, 0x11, 0x14, 0xF8)
#define COL_SURFACE_CARD  RGBA8(0x16, 0x16, 0x1A, 0xFC)
#define COL_SURFACE_CHIP  RGBA8(0x18, 0x18, 0x1D, 0xEB)
#define COL_BORDER_SUBTLE RGBA8(0x2D, 0x2D, 0x36, 0xFF)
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
        .card_grad_col = RGBA8(0x28, 0x09, 0x08, 0xFF),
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
        .card_grad_col = RGBA8(0x17, 0x0F, 0x2E, 0xFF),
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
        .card_grad_col = RGBA8(0x26, 0x18, 0x09, 0xFF),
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
        .card_grad_col = RGBA8(0x2D, 0x4B, 0x3A, 0xFF),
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
        .card_grad_col = RGBA8(0x23, 0x3F, 0x57, 0xFF),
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
        .card_grad_col = RGBA8(0x47, 0x3D, 0x57, 0xFF),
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
        .card_grad_col = RGBA8(0x5C, 0x3E, 0x48, 0xFF),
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
        .card_grad_col = RGBA8(0x25, 0x47, 0x42, 0xFF),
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
        .card_grad_col = RGBA8(0x5E, 0x32, 0x22, 0xFF),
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
        .card_grad_col = RGBA8(0x35, 0x46, 0x57, 0xFF),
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

/* Eingabe-Hilfsdaten */
static SceCtrlData g_pad_prev;
static bool g_pad_init = false;
static bool g_touch_down_prev = false;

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

static int collect_filtered_indices(int *out_indices, int max_out) {
    int count = 0;
    for (int i = 0; i < MAX_GAMES && count < max_out; i++) {
        if (matches_filter(&g_games[i], g_filter)) {
            out_indices[count++] = i;
        }
    }
    return count;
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

static void draw_rect_outline(float x, float y, float w, float h, float t, unsigned int col) {
    vita2d_draw_rectangle(x, y, w, t, col);
    vita2d_draw_rectangle(x, y + h - t, w, t, col);
    vita2d_draw_rectangle(x, y + t, t, h - 2.0f * t, col);
    vita2d_draw_rectangle(x + w - t, y + t, t, h - 2.0f * t, col);
}

static void draw_filled_circle(float cx, float cy, float r, unsigned int col) {
    const int segs = 28;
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
    const int segs = 32;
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
    const int segs = 72;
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

static void draw_round_box(float x, float y, float w, float h, float r, unsigned int fill, unsigned int border) {
    float rad = r;
    if (rad * 2.0f > w) rad = w * 0.5f;
    if (rad * 2.0f > h) rad = h * 0.5f;
    if (rad < 1.0f) rad = 1.0f;

    if (border != 0) {
        vita2d_draw_rectangle(x + rad, y, w - 2.0f * rad, h, border);
        vita2d_draw_rectangle(x, y + rad, w, h - 2.0f * rad, border);
        draw_filled_circle(x + rad, y + rad, rad, border);
        draw_filled_circle(x + w - rad, y + rad, rad, border);
        draw_filled_circle(x + rad, y + h - rad, rad, border);
        draw_filled_circle(x + w - rad, y + h - rad, rad, border);
    }

    float t = (border != 0) ? 1.5f : 0.0f;
    float ix = x + t, iy = y + t, iw = w - 2.0f * t, ih = h - 2.0f * t;
    float ir = (rad > t) ? (rad - t) : 1.0f;

    vita2d_draw_rectangle(ix + ir, iy, iw - 2.0f * ir, ih, fill);
    vita2d_draw_rectangle(ix, iy + ir, iw, ih - 2.0f * ir, fill);
    draw_filled_circle(ix + ir, iy + ir, ir, fill);
    draw_filled_circle(ix + iw - ir, iy + ir, ir, fill);
    draw_filled_circle(ix + ir, iy + ih - ir, ir, fill);
    draw_filled_circle(ix + iw - ir, iy + ih - ir, ir, fill);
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
            float s = 4.0f, gap = 2.0f;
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
    if (r < 5.0f) r = 5.0f;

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

static void draw_game_artwork(const GameItem *g, float x, float y, float w, float h, unsigned int tint, float emblem_scale) {
    (void)tint;
    draw_round_box(x, y, w, h, 10.0f, g->card_grad_col, 0);

    if (g->tex) {
        int tw = vita2d_texture_get_width(g->tex);
        int th = vita2d_texture_get_height(g->tex);
        if (tw > 0 && th > 0) {
            float sx = w / (float)tw;
            float sy = h / (float)th;
            float sc = (sx > sy) ? sx : sy;
            float draw_w = tw * sc;
            float draw_h = th * sc;
            float ox = x + (w - draw_w) * 0.5f;
            float oy = y + (h - draw_h) * 0.36f;

            vita2d_set_clip_rectangle((int)x, (int)y, (int)(x + w), (int)(y + h));
            vita2d_draw_texture_scale(g->tex, ox, oy, sc, sc);
            reset_clip_fullscreen();
        }
    } else if (g->emblem != EMBLEM_NONE) {
        draw_game_emblem(g->emblem, x + w * 0.5f, y + h * 0.46f, emblem_scale);
    }

    vita2d_draw_rectangle(x, y + h * 0.58f, w, h * 0.42f, RGBA8(0x06, 0x06, 0x08, 0xA8));
    vita2d_draw_rectangle(x, y + h * 0.76f, w, h * 0.24f, RGBA8(0x06, 0x06, 0x08, 0xDF));
}

static void draw_avatar_circle(float cx, float cy, float r, bool custom, unsigned int border_col) {
    if (custom && g_avatar_tex) {
        int tw = vita2d_texture_get_width(g_avatar_tex);
        int th = vita2d_texture_get_height(g_avatar_tex);
        float d = r * 2.0f;
        float sx = (tw > 0) ? (d / tw) : 1.0f;
        float sy = (th > 0) ? (d / th) : 1.0f;
        vita2d_set_clip_rectangle((int)(cx - r), (int)(cy - r), (int)(cx + r), (int)(cy + r));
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

    draw_ellipse_ring(cx, cy, 118.0f, 34.0f, 24.0f, RGBA8(0xFF, 0x9A, 0x8E, 0x10));
    draw_ellipse_ring(cx, cy, 94.0f,  24.0f, 18.0f, RGBA8(0xFF, 0x9A, 0x8E, 0x16));

    draw_ellipse_ring(cx, cy, 188.0f, 47.0f, 1.2f, RGBA8(0xFF, 0x9A, 0x8E, 0x88));
    draw_ellipse_ring(cx, cy, 182.0f, 43.0f, 0.9f, RGBA8(0xFF, 0x9A, 0x8E, 0x24));

    float r = 34.0f;
    draw_circle_ring(cx - 24.0f, cy, r, 6.2f, COL_TEXT_WHITE);
    draw_filled_triangle(
        cx - 10.0f, cy + r - 6.0f,
        cx + 8.0f,  cy + r + 2.0f,
        cx - 22.0f, cy + r + 2.0f,
        COL_TEXT_WHITE
    );

    float sx = cx - 24.0f;
    float sy = cy;
    float d = 15.0f;
    float w = 5.0f;
    draw_filled_triangle(sx, sy - d, sx - w, sy, sx + w, sy, COL_TEXT_WHITE);
    draw_filled_triangle(sx, sy + d, sx - w, sy, sx + w, sy, COL_TEXT_WHITE);
    draw_filled_triangle(sx - d, sy, sx, sy - w, sx, sy + w, COL_TEXT_WHITE);
    draw_filled_triangle(sx + d, sy, sx, sy - w, sx, sy + w, COL_TEXT_WHITE);

    if (g_pgf) {
        vita2d_pgf_draw_text(g_pgf, (int)(cx + 16.0f), (int)(cy - 2.0f), COL_TEXT_WHITE, 1.38f, "UiK");
        vita2d_pgf_draw_text(g_pgf, (int)(cx + 16.0f), (int)(cy + 28.0f), COL_TEXT_WHITE, 1.55f, "OS");
    }

    float progress = (float)g_boot_frames / (float)BOOT_DURATION_FRAMES;
    if (progress < 0.0f) progress = 0.0f;
    if (progress > 1.0f) progress = 1.0f;

    float bar_track_w = 64.0f;
    float bar_h = 2.5f;
    float bar_x = cx - bar_track_w * 0.5f;
    float bar_y = cy + 45.5f;
    vita2d_draw_rectangle(bar_x, bar_y, bar_track_w, bar_h, RGBA8(0xFF, 0x9A, 0x8E, 0x26));
    vita2d_draw_rectangle(bar_x, bar_y, bar_track_w * progress, bar_h, COL_ACCENT_CORAL);

    if (g_pgf) {
        const char *skip_lbl = "Ueberspringen >";
        int tw = vita2d_pgf_text_width(g_pgf, 0.68f, skip_lbl);
        vita2d_pgf_draw_text(g_pgf, (int)(SCREEN_W - 24.0f - tw), (int)(SCREEN_H - 18.0f),
                            COL_TEXT_MUTED, 0.68f, skip_lbl);
    }
}

/* Kopfzeile */
static void draw_top_bar(void) {
    float px = 22.0f, py = 14.0f, pr = 16.0f;
    draw_avatar_circle(px + pr, py + pr, pr, g_profiles[g_active_profile].has_custom_avatar, COL_BORDER_LIGHT);
    if (g_pgf) {
        vita2d_pgf_draw_text(g_pgf, (int)(px + pr * 2.0f + 7.0f), (int)(py + pr + 5.0f), COL_TEXT_MUTED, 0.72f, "v");
    }

    SceDateTime now;
    sceRtcGetCurrentClockLocalTime(&now);
    char time_buf[16];
    char date_buf[24];
    snprintf(time_buf, sizeof(time_buf), "%02d:%02d", now.hour, now.minute);
    snprintf(date_buf, sizeof(date_buf), "%02d.%02d.%04d", now.day, now.month, now.year);

    draw_pgf_centered(SCREEN_W * 0.5f, 25.0f, 1.05f, COL_TEXT_WHITE, time_buf);
    draw_pgf_centered(SCREEN_W * 0.5f, 41.0f, 0.68f, COL_TEXT_MUTED, date_buf);

    int batt = scePowerGetBatteryLifePercent();
    if (batt < 0) batt = 100;
    float bx = SCREEN_W - 108.0f, by = 22.0f;
    draw_rect_outline(bx, by, 16.0f, 9.0f, 1.2f, COL_TEXT_MUTED);
    vita2d_draw_rectangle(bx + 16.0f, by + 2.5f, 2.0f, 4.0f, COL_TEXT_MUTED);
    float fill_w = (12.0f * batt) / 100.0f;
    if (fill_w < 1.0f) fill_w = 1.0f;
    vita2d_draw_rectangle(bx + 2.0f, by + 2.0f, fill_w, 5.0f, COL_TEXT_MUTED);

    float wx = SCREEN_W - 76.0f, wy = 31.0f;
    draw_circle_ring(wx, wy, 7.5f, 1.2f, COL_TEXT_MUTED);
    draw_circle_ring(wx, wy, 4.5f, 1.2f, COL_TEXT_MUTED);
    draw_filled_circle(wx, wy, 1.6f, COL_TEXT_MUTED);
    vita2d_draw_rectangle(wx - 9.0f, wy, 18.0f, 9.0f, COL_BG_BLACK);

    float ax = SCREEN_W - 44.0f, ay = 14.0f, ar = 16.0f;
    unsigned int aborder = g_apps_drawer_open ? COL_ACCENT_CORAL : COL_BORDER_LIGHT;
    draw_filled_circle(ax + ar, ay + ar, ar, COL_SURFACE_CHIP);
    draw_circle_ring(ax + ar, ay + ar, ar, 1.4f, aborder);
    draw_pgf_centered(ax + ar, ay + ar + 5.0f, 0.92f,
                      g_apps_drawer_open ? COL_ACCENT_CORAL : COL_TEXT_WHITE,
                      g_apps_drawer_open ? "x" : "+");
}

/* Fußzeile */
static void draw_bottom_bar(void) {
    float cx = SCREEN_W * 0.5f;
    float base_y = SCREEN_H - 22.0f;

    const int steps = 48;
    float arch_w = 240.0f;
    float arch_h = 42.0f;
    for (int i = 0; i < steps; i++) {
        float t0 = (float)i / steps;
        float t1 = (float)(i + 1) / steps;
        float x0 = (cx - arch_w) + t0 * (arch_w * 2.0f);
        float x1 = (cx - arch_w) + t1 * (arch_w * 2.0f);
        float k0 = 0.5f - 0.5f * cosf(t0 * 2.0f * (float)M_PI);
        float k1 = 0.5f - 0.5f * cosf(t1 * 2.0f * (float)M_PI);
        float y0 = base_y - arch_h * k0;
        float y1 = base_y - arch_h * k1;
        draw_filled_triangle(x0, y0, x1, y1, x1, SCREEN_H - 18.0f, RGBA8(0x0D, 0x0D, 0x10, 0xF5));
        draw_filled_triangle(x0, y0, x1, SCREEN_H - 18.0f, x0, SCREEN_H - 18.0f, RGBA8(0x0D, 0x0D, 0x10, 0xF5));
        vita2d_draw_line(x0, y0, x1, y1, COL_BORDER_SUBTLE);
    }

    if (g_screen == SCREEN_HOME) {
        float bw = 96.0f, bh = 28.0f;
        float bx = cx - bw * 0.5f;
        float by = base_y - arch_h + 6.0f;
        draw_round_box(bx, by, bw, bh, 14.0f, COL_SURFACE_CARD, COL_BORDER_LIGHT);
        draw_filter_glyph(FILTER_ALL, bx + 18.0f, by + bh * 0.5f, COL_ACCENT_CORAL);
        if (g_pgf) {
            vita2d_pgf_draw_text(g_pgf, (int)(bx + 30.0f), (int)(by + 19.0f), COL_TEXT_WHITE, 0.80f, "Library");
        }
    }

    float ly = SCREEN_H - 10.0f;
    if (g_logo_tex) {
        vita2d_draw_texture_scale(g_logo_tex, cx - 18.0f, ly - 8.0f, 0.14f, 0.14f);
    } else {
        draw_circle_ring(cx - 12.0f, ly, 6.0f, 1.3f, COL_TEXT_WHITE);
    }
    if (g_pgf) {
        vita2d_pgf_draw_text(g_pgf, (int)(cx - 3.0f), (int)(ly + 2.0f), COL_TEXT_WHITE, 0.56f, "QUiK");
        vita2d_pgf_draw_text(g_pgf, (int)(cx - 3.0f), (int)(ly + 8.0f), COL_TEXT_WHITE, 0.56f, "OS");
    }
}

/* Startbildschirm */
static void draw_home_screen(void) {
    const GameItem *active = &g_games[g_carousel_idx];

    vita2d_draw_rectangle(0, 0, SCREEN_W, SCREEN_H, COL_BG_BLACK);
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
    vita2d_draw_rectangle(0, 0, SCREEN_W, SCREEN_H, RGBA8(0x06, 0x06, 0x08, 0x92));

    float badge_w = 138.0f, badge_h = 20.0f;
    float badge_x = SCREEN_W * 0.5f - badge_w * 0.5f;
    float badge_y = 66.0f;
    draw_round_box(badge_x, badge_y, badge_w, badge_h, 10.0f, RGBA8(0x0B, 0x0B, 0x0E, 0xE6), COL_BORDER_SUBTLE);
    draw_circle_ring(badge_x + 13.0f, badge_y + 10.0f, 4.5f, 1.1f, COL_ACCENT_CORAL);
    if (g_pgf) {
        vita2d_pgf_draw_text(g_pgf, (int)(badge_x + 23.0f), (int)(badge_y + 14.0f), COL_TEXT_WHITE, 0.58f, "ZUFiTZT GESPIELT");
    }

    int prev_idx = (g_carousel_idx + 2) % 3;
    int next_idx = (g_carousel_idx + 1) % 3;

    float side_w = 220.0f, side_h = 250.0f, side_y = 112.0f;
    float left_x = 148.0f;
    float right_x = SCREEN_W - 148.0f - side_w;

    draw_game_artwork(&g_games[prev_idx], left_x, side_y, side_w, side_h, RGBA8(0xB0, 0xB0, 0xB8, 0x95), 1.0f);
    draw_game_artwork(&g_games[next_idx], right_x, side_y, side_w, side_h, RGBA8(0xB0, 0xB0, 0xB8, 0x95), 1.0f);

    float mid_w = 248.0f, mid_h = 282.0f;
    float mid_x = SCREEN_W * 0.5f - mid_w * 0.5f;
    float mid_y = 96.0f;

    draw_game_artwork(active, mid_x, mid_y, mid_w, mid_h, RGBA8(0xFF, 0xFF, 0xFF, 0xFF), 1.0f);
    draw_round_box(mid_x, mid_y, mid_w, mid_h, 12.0f, RGBA8(0x00, 0x00, 0x00, 0x00), COL_BORDER_LIGHT);

    if (g_pgf) {
        vita2d_pgf_draw_text(g_pgf, (int)(mid_x + 14.0f), (int)(mid_y + mid_h - 18.0f), COL_TEXT_WHITE, 1.05f, active->title);
    }

    float play_r = 14.0f;
    float play_cx = mid_x + mid_w - 26.0f;
    float play_cy = mid_y + mid_h - 24.0f;
    draw_filled_circle(play_cx, play_cy, play_r, COL_TEXT_WHITE);
    draw_play_triangle(play_cx, play_cy, play_r, COL_BG_BLACK);

    float dot_y = SCREEN_H - 90.0f;
    if (g_pgf) {
        vita2d_pgf_draw_text(g_pgf, (int)(SCREEN_W * 0.5f - 95.0f), (int)(dot_y + 4.0f), COL_TEXT_MUTED, 0.72f, "<");
        vita2d_pgf_draw_text(g_pgf, (int)(SCREEN_W * 0.5f + 88.0f), (int)(dot_y + 4.0f), COL_TEXT_MUTED, 0.72f, ">");
    }
    for (int i = 0; i < 3; i++) {
        float dx = SCREEN_W * 0.5f + (i - 1) * 26.0f;
        if (i == g_carousel_idx) {
            draw_round_box(dx - 6.0f, dot_y - 2.0f, 12.0f, 4.0f, 2.0f, COL_ACCENT_CORAL, 0);
        } else {
            draw_filled_circle(dx, dot_y, 2.5f, COL_TEXT_DIM);
        }
    }
}

/* Library-Ansicht */
static void draw_library_screen(void) {
    vita2d_draw_rectangle(0, 0, SCREEN_W, SCREEN_H, COL_BG_BLACK);

    float back_x = 24.0f, back_y = 66.0f, back_r = 12.0f;
    draw_filled_circle(back_x + back_r, back_y + back_r, back_r, COL_SURFACE_CHIP);
    draw_circle_ring(back_x + back_r, back_y + back_r, back_r, 1.2f, COL_BORDER_SUBTLE);
    if (g_pgf) {
        vita2d_pgf_draw_text(g_pgf, (int)(back_x + back_r - 3.0f), (int)(back_y + back_r + 4.0f), COL_TEXT_WHITE, 0.72f, "<");
    }

    if (g_pgf) {
        vita2d_pgf_draw_text(g_pgf, 24, 122, COL_TEXT_WHITE, 1.65f, "Library");
    }

    float sel_w = 78.0f, sel_h = 26.0f;
    float sel_x = SCREEN_W - 24.0f - sel_w;
    float sel_y = 98.0f;
    unsigned int sel_border = (g_lib_zone == 2) ? COL_ACCENT_CORAL : COL_BORDER_SUBTLE;
    draw_round_box(sel_x, sel_y, sel_w, sel_h, 13.0f, COL_SURFACE_CARD, sel_border);
    draw_filter_glyph(FILTER_ALL, sel_x + 14.0f, sel_y + sel_h * 0.5f, COL_TEXT_MUTED);
    if (g_pgf) {
        vita2d_pgf_draw_text(g_pgf, (int)(sel_x + 25.0f), (int)(sel_y + 17.0f), COL_TEXT_WHITE, 0.72f, grid_label(g_grid_mode));
    }

    vita2d_draw_rectangle(24.0f, 134.0f, SCREEN_W - 48.0f, 1.0f, COL_BORDER_SUBTLE);

    float fy = 158.0f;
    float fr = 11.0f;
    for (int f = 0; f < FILTER_COUNT; f++) {
        float fx = 24.0f + fr + f * 28.0f;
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
        vita2d_pgf_draw_text(g_pgf, (int)(24.0f + FILTER_COUNT * 28.0f + 8.0f), (int)(fy + 4.0f),
                            COL_TEXT_MUTED, 0.68f, count_buf);
    }

    int cols = grid_cols(g_grid_mode);
    float pad_x = 24.0f;
    float gap = (cols == 5) ? 12.0f : 16.0f;
    float grid_top = 182.0f;
    float grid_bottom = SCREEN_H - 36.0f;
    float avail_w = SCREEN_W - 2.0f * pad_x - (cols - 1) * gap;
    float card_w = avail_w / cols;
    float card_h = (cols == 5) ? 148.0f : (cols == 3 ? 196.0f : 220.0f);

    vita2d_set_clip_rectangle((int)pad_x, (int)grid_top, (int)(SCREEN_W - pad_x), (int)grid_bottom);

    for (int i = 0; i < count; i++) {
        int r = i / cols;
        int c = i % cols;
        float cx = pad_x + c * (card_w + gap);
        float cy = grid_top + r * (card_h + gap) - g_lib_scroll_y;

        if (cy + card_h < grid_top || cy > grid_bottom) continue;

        const GameItem *g = &g_games[indices[i]];
        bool focused = (g_lib_zone == 1 && g_lib_focus_idx == i);

        float emb_sc = (cols == 5) ? 1.0f : (cols == 3 ? 1.4f : 1.7f);
        draw_game_artwork(g, cx, cy, card_w, card_h, RGBA8(0xFF, 0xFF, 0xFF, 0xFF), emb_sc);

        unsigned int border = focused ? COL_ACCENT_CORAL : (g->favorite ? RGBA8(0xFF, 0x9A, 0x8E, 0x70) : 0);
        draw_round_box(cx, cy, card_w, card_h, 10.0f, RGBA8(0x00, 0x00, 0x00, 0x00), border);

        float hr = (cols == 5) ? 10.0f : 12.0f;
        float hcx = cx + card_w - hr - 8.0f;
        float hcy = cy + hr + 8.0f;
        draw_filled_circle(hcx, hcy, hr, RGBA8(0x0A, 0x0A, 0x0D, 0xD8));
        draw_heart_icon(hcx, hcy, hr * 1.15f, g->favorite, g->favorite ? COL_TEXT_WHITE : COL_TEXT_MUTED);

        if (g_pgf) {
            float tscale = (cols == 5) ? 0.76f : (cols == 3 ? 0.96f : 1.10f);
            vita2d_pgf_draw_text(g_pgf, (int)(cx + 10.0f), (int)(cy + card_h - 10.0f), COL_TEXT_WHITE, tscale, g->title);
        }
    }

    reset_clip_fullscreen();
}

/* Profil-Dropdown */
static void draw_profile_menu(void) {
    float mx = 22.0f, my = 54.0f, mw = 148.0f, mh = 128.0f;
    draw_round_box(mx, my, mw, mh, 10.0f, COL_SURFACE_DARK, COL_BORDER_SUBTLE);

    for (int i = 0; i < MAX_PROFILES; i++) {
        float ry = my + 8.0f + i * 28.0f;
        if (i == g_active_profile) {
            draw_round_box(mx + 6.0f, ry, mw - 12.0f, 24.0f, 6.0f, RGBA8(0x23, 0x23, 0x2A, 0xFF), 0);
        }
        draw_avatar_circle(mx + 18.0f, ry + 12.0f, 7.5f, g_profiles[i].has_custom_avatar, 0);
        if (g_pgf) {
            vita2d_pgf_draw_text(g_pgf, (int)(mx + 32.0f), (int)(ry + 16.0f), COL_TEXT_WHITE, 0.72f, g_profiles[i].name);
            if (i == g_active_profile) {
                vita2d_pgf_draw_text(g_pgf, (int)(mx + mw - 20.0f), (int)(ry + 16.0f), COL_ACCENT_CORAL, 0.72f, "v");
            }
        }
    }

    vita2d_draw_rectangle(mx + 8.0f, my + 95.0f, mw - 16.0f, 1.0f, COL_BORDER_SUBTLE);
    if (g_pgf) {
        vita2d_pgf_draw_text(g_pgf, (int)(mx + 14.0f), (int)(my + 114.0f), COL_ACCENT_CORAL, 0.70f, "* Profil bearbeiten");
    }
}

/* Konsolen-Apps-Leiste */
static void draw_apps_drawer(void) {
    float dw = 34.0f, dh = 216.0f;
    float dx = SCREEN_W - 24.0f - dw;
    float dy = 52.0f;
    draw_round_box(dx, dy, dw, dh, 16.0f, COL_SURFACE_DARK, COL_BORDER_SUBTLE);

    for (int i = 0; i < MAX_APPS; i++) {
        float cy = dy + 16.0f + i * 29.0f;
        float cx = dx + dw * 0.5f;
        bool sel = (g_apps_focus_idx == i);
        unsigned int col = sel ? COL_ACCENT_CORAL : COL_TEXT_MUTED;
        if (sel) {
            draw_circle_ring(cx, cy, 11.5f, 1.2f, COL_ACCENT_CORAL);
        }
        draw_filter_glyph(i % FILTER_COUNT, cx, cy, col);
    }
}

/* Spiel-Detail-Dialog */
static void draw_game_detail_modal(void) {
    const GameItem *g = &g_games[g_detail_game_idx];
    vita2d_draw_rectangle(0, 0, SCREEN_W, SCREEN_H, RGBA8(0x00, 0x00, 0x00, 0xA8));

    float dw = 330.0f, dh = 276.0f;
    float dx = (SCREEN_W - dw) * 0.5f;
    float dy = (SCREEN_H - dh) * 0.5f;

    draw_round_box(dx, dy, dw, dh, 14.0f, COL_SURFACE_DARK, COL_BORDER_SUBTLE);

    draw_round_box(dx + 18.0f, dy + 18.0f, 24.0f, 24.0f, 6.0f, COL_SURFACE_CHIP, COL_BORDER_SUBTLE);
    draw_filter_glyph(FILTER_SHOOTER, dx + 30.0f, dy + 30.0f, COL_ACCENT_CORAL);

    draw_circle_ring(dx + dw - 28.0f, dy + 28.0f, 10.5f, 1.2f, COL_BORDER_SUBTLE);
    if (g_pgf) {
        vita2d_pgf_draw_text(g_pgf, (int)(dx + dw - 32.0f), (int)(dy + 32.0f), COL_TEXT_MUTED, 0.72f, "x");
        vita2d_pgf_draw_text(g_pgf, (int)(dx + 18.0f), (int)(dy + 66.0f), COL_TEXT_WHITE, 1.25f, g->title);
    }

    float bx = dx + 18.0f, by = dy + 82.0f, bw = dw - 36.0f, bh = 104.0f;
    draw_game_artwork(g, bx, by, bw, bh, RGBA8(0xFF, 0xFF, 0xFF, 0xFF), 1.4f);
    draw_round_box(bx, by, bw, bh, 8.0f, RGBA8(0x00, 0x00, 0x00, 0x00), COL_BORDER_SUBTLE);

    if (g_pgf) {
        vita2d_pgf_draw_text(g_pgf, (int)(dx + 18.0f), (int)(dy + 206.0f),
                            COL_TEXT_MUTED, 0.66f,
                            "Demo: Markiert das Spiel als gespielt, ohne es zu starten.");
    }

    float p_cx = dx + 32.0f, p_cy = dy + 240.0f, r = 13.0f;
    draw_filled_circle(p_cx, p_cy, r, COL_TEXT_WHITE);
    draw_play_triangle(p_cx, p_cy, r, COL_BG_BLACK);
    if (g_detail_focus == 0) {
        draw_circle_ring(p_cx, p_cy, r + 3.0f, 1.4f, COL_ACCENT_CORAL);
    }

    float h_cx = dx + 68.0f, h_cy = dy + 240.0f;
    draw_filled_circle(h_cx, h_cy, r, COL_SURFACE_CHIP);
    draw_circle_ring(h_cx, h_cy, r, g_detail_focus == 1 ? 1.6f : 1.2f,
                     g_detail_focus == 1 ? COL_ACCENT_CORAL : COL_BORDER_SUBTLE);
    draw_heart_icon(h_cx, h_cy + 1.0f, 13.0f, g->favorite, g->favorite ? COL_ACCENT_CORAL : COL_TEXT_WHITE);
}

/* Profil bearbeiten Dialog */
static void draw_profile_edit_modal(void) {
    vita2d_draw_rectangle(0, 0, SCREEN_W, SCREEN_H, RGBA8(0x00, 0x00, 0x00, 0xA8));

    float dw = 336.0f, dh = 328.0f;
    float dx = (SCREEN_W - dw) * 0.5f;
    float dy = (SCREEN_H - dh) * 0.5f;

    draw_round_box(dx, dy, dw, dh, 14.0f, COL_SURFACE_DARK, COL_BORDER_SUBTLE);

    draw_round_box(dx + 18.0f, dy + 18.0f, 24.0f, 24.0f, 6.0f, COL_SURFACE_CHIP, COL_BORDER_SUBTLE);
    draw_avatar_circle(dx + 30.0f, dy + 30.0f, 8.0f, false, 0);

    draw_circle_ring(dx + dw - 28.0f, dy + 28.0f, 10.5f, 1.2f, COL_BORDER_SUBTLE);
    if (g_pgf) {
        vita2d_pgf_draw_text(g_pgf, (int)(dx + dw - 32.0f), (int)(dy + 32.0f), COL_TEXT_MUTED, 0.72f, "x");
        vita2d_pgf_draw_text(g_pgf, (int)(dx + 18.0f), (int)(dy + 68.0f), COL_TEXT_WHITE, 1.25f, "Profil bearbeiten");
    }

    float vx = dx + 18.0f, vy = dy + 84.0f, vw = dw - 36.0f, vh = 56.0f;
    draw_round_box(vx, vy, vw, vh, 10.0f, COL_SURFACE_CHIP, COL_BORDER_SUBTLE);
    draw_avatar_circle(vx + 28.0f, vy + vh * 0.5f, 17.0f, g_edit_custom_avatar, COL_BORDER_SUBTLE);
    if (g_pgf) {
        vita2d_pgf_draw_text(g_pgf, (int)(vx + 56.0f), (int)(vy + 24.0f), COL_TEXT_WHITE, 0.85f, g_edit_name);
        vita2d_pgf_draw_text(g_pgf, (int)(vx + 56.0f), (int)(vy + 41.0f), COL_TEXT_MUTED, 0.66f,
                            g_edit_custom_avatar ? "Eigenes Bild" : "Standardbild");
    }

    float btn_y = dy + 150.0f, btn_h = 26.0f;
    const char *pick_lbl = g_edit_custom_avatar ? "Bild ersetzen" : "Bild auswaehlen";
    float pick_w = g_edit_custom_avatar ? 104.0f : 112.0f;
    unsigned int pick_b = (g_edit_focus == 0) ? COL_ACCENT_CORAL : (g_edit_custom_avatar ? COL_ACCENT_CORAL : COL_BORDER_SUBTLE);
    draw_round_box(dx + 18.0f, btn_y, pick_w, btn_h, 13.0f, COL_SURFACE_CHIP, pick_b);
    if (g_pgf) {
        vita2d_pgf_draw_text(g_pgf, (int)(dx + 30.0f), (int)(btn_y + 17.0f), COL_TEXT_WHITE, 0.68f, pick_lbl);
    }

    if (g_edit_custom_avatar) {
        float rem_x = dx + 18.0f + pick_w + 8.0f;
        float rem_w = 82.0f;
        unsigned int rem_b = (g_edit_focus == 1) ? COL_ACCENT_CORAL : COL_BORDER_SUBTLE;
        draw_round_box(rem_x, btn_y, rem_w, btn_h, 13.0f, COL_SURFACE_CHIP, rem_b);
        if (g_pgf) {
            vita2d_pgf_draw_text(g_pgf, (int)(rem_x + 14.0f), (int)(btn_y + 17.0f), COL_TEXT_WHITE, 0.68f, "x Entfernen");
        }
    }

    if (g_pgf) {
        vita2d_pgf_draw_text(g_pgf, (int)(dx + 18.0f), (int)(dy + 196.0f), COL_TEXT_WHITE, 0.70f, "Profilname");
    }
    float inp_y = dy + 204.0f, inp_h = 28.0f;
    draw_round_box(dx + 18.0f, inp_y, dw - 36.0f, inp_h, 6.0f,
                   COL_BG_BLACK, (g_edit_focus == 2) ? COL_ACCENT_CORAL : COL_BORDER_SUBTLE);
    if (g_pgf) {
        vita2d_pgf_draw_text(g_pgf, (int)(dx + 28.0f), (int)(inp_y + 18.0f), COL_TEXT_WHITE, 0.78f, g_edit_name);
        vita2d_pgf_draw_text(g_pgf, (int)(dx + 18.0f), (int)(dy + 248.0f),
                            COL_TEXT_DIM, 0.62f, "Nur auf diesem Geraet und bis zum Neuladen sichtbar.");
    }

    vita2d_draw_rectangle(dx + 18.0f, dy + 262.0f, dw - 36.0f, 1.0f, COL_BORDER_SUBTLE);

    float act_y = dy + 278.0f;
    if (g_pgf) {
        unsigned int c_col = (g_edit_focus == 3) ? COL_ACCENT_CORAL : COL_TEXT_WHITE;
        vita2d_pgf_draw_text(g_pgf, (int)(dx + dw - 148.0f), (int)(act_y + 17.0f), c_col, 0.72f, "Abbrechen");
    }
    draw_round_box(dx + dw - 86.0f, act_y, 68.0f, 26.0f, 13.0f,
                   COL_ACCENT_CORAL, (g_edit_focus == 4) ? COL_TEXT_WHITE : COL_ACCENT_CORAL);
    if (g_pgf) {
        vita2d_pgf_draw_text(g_pgf, (int)(dx + dw - 76.0f), (int)(act_y + 17.0f), COL_BG_BLACK, 0.72f, "Speichern");
    }
}

/* Einstellungen-Dialog */
static void draw_settings_modal(void) {
    vita2d_draw_rectangle(0, 0, SCREEN_W, SCREEN_H, RGBA8(0x00, 0x00, 0x00, 0xA8));

    float dw = 336.0f, dh = 186.0f;
    float dx = (SCREEN_W - dw) * 0.5f;
    float dy = (SCREEN_H - dh) * 0.5f;

    draw_round_box(dx, dy, dw, dh, 14.0f, COL_SURFACE_DARK, COL_BORDER_SUBTLE);

    draw_round_box(dx + 18.0f, dy + 18.0f, 24.0f, 24.0f, 6.0f, COL_SURFACE_CHIP, COL_BORDER_SUBTLE);
    draw_circle_ring(dx + 30.0f, dy + 30.0f, 6.0f, 1.3f, COL_ACCENT_CORAL);

    draw_circle_ring(dx + dw - 28.0f, dy + 28.0f, 10.5f, 1.2f, COL_BORDER_SUBTLE);
    if (g_pgf) {
        vita2d_pgf_draw_text(g_pgf, (int)(dx + dw - 32.0f), (int)(dy + 32.0f), COL_TEXT_MUTED, 0.72f, "x");
        vita2d_pgf_draw_text(g_pgf, (int)(dx + 18.0f), (int)(dy + 68.0f), COL_TEXT_WHITE, 1.20f, "Einstellungen");
    }

    float r1_y = dy + 84.0f, r_h = 34.0f;
    draw_round_box(dx + 18.0f, r1_y, dw - 36.0f, r_h, 8.0f,
                   COL_SURFACE_CHIP, (g_settings_focus == 0) ? COL_ACCENT_CORAL : COL_BORDER_SUBTLE);
    if (g_pgf) {
        vita2d_pgf_draw_text(g_pgf, (int)(dx + 30.0f), (int)(r1_y + 22.0f), COL_TEXT_WHITE, 0.76f, "Bedientoene");
    }
    float cb1_x = dx + dw - 48.0f, cb1_y = r1_y + 10.0f;
    if (g_sound_effects) {
        draw_round_box(cb1_x, cb1_y, 14.0f, 14.0f, 3.0f, COL_ACCENT_CORAL, COL_ACCENT_CORAL);
        if (g_pgf) vita2d_pgf_draw_text(g_pgf, (int)(cb1_x + 3.0f), (int)(cb1_y + 11.0f), COL_BG_BLACK, 0.68f, "v");
    } else {
        draw_round_box(cb1_x, cb1_y, 14.0f, 14.0f, 3.0f, COL_TEXT_WHITE, COL_TEXT_WHITE);
    }

    float r2_y = dy + 126.0f;
    draw_round_box(dx + 18.0f, r2_y, dw - 36.0f, r_h, 8.0f,
                   COL_SURFACE_CHIP, (g_settings_focus == 1) ? COL_ACCENT_CORAL : COL_BORDER_SUBTLE);
    if (g_pgf) {
        vita2d_pgf_draw_text(g_pgf, (int)(dx + 30.0f), (int)(r2_y + 22.0f), COL_TEXT_WHITE, 0.76f, "Bewegung reduzieren");
    }
    float cb2_x = dx + dw - 48.0f, cb2_y = r2_y + 10.0f;
    if (g_reduce_motion) {
        draw_round_box(cb2_x, cb2_y, 14.0f, 14.0f, 3.0f, COL_ACCENT_CORAL, COL_ACCENT_CORAL);
        if (g_pgf) vita2d_pgf_draw_text(g_pgf, (int)(cb2_x + 3.0f), (int)(cb2_y + 11.0f), COL_BG_BLACK, 0.68f, "v");
    } else {
        draw_round_box(cb2_x, cb2_y, 14.0f, 14.0f, 3.0f, COL_TEXT_WHITE, COL_TEXT_WHITE);
    }
}

/* Info-Karte für Konsolen-Apps */
static void draw_app_info_modal(void) {
    const ConsoleAppItem *app = &g_apps[g_apps_focus_idx];
    vita2d_draw_rectangle(0, 0, SCREEN_W, SCREEN_H, RGBA8(0x00, 0x00, 0x00, 0xA8));

    float dw = 310.0f, dh = 136.0f;
    float dx = (SCREEN_W - dw) * 0.5f;
    float dy = (SCREEN_H - dh) * 0.5f;

    draw_round_box(dx, dy, dw, dh, 14.0f, COL_SURFACE_DARK, COL_BORDER_SUBTLE);
    draw_circle_ring(dx + dw - 24.0f, dy + 24.0f, 9.5f, 1.2f, COL_BORDER_SUBTLE);
    if (g_pgf) {
        vita2d_pgf_draw_text(g_pgf, (int)(dx + dw - 28.0f), (int)(dy + 28.0f), COL_TEXT_MUTED, 0.68f, "x");
        vita2d_pgf_draw_text(g_pgf, (int)(dx + 18.0f), (int)(dy + 34.0f), COL_TEXT_WHITE, 1.10f, app->label);
        vita2d_pgf_draw_text(g_pgf, (int)(dx + 18.0f), (int)(dy + 66.0f), COL_TEXT_MUTED, 0.72f, app->subtitle);
        vita2d_pgf_draw_text(g_pgf, (int)(dx + 18.0f), (int)(dy + 108.0f), COL_ACCENT_CORAL, 0.66f, "[X / O] Schliessen");
    }
}

/* Toast unten rechts */
static void draw_toast(void) {
    if (g_toast_frames <= 0 || g_toast_text[0] == '\0') return;
    g_toast_frames--;

    float tw = 166.0f, th = 28.0f;
    float tx = SCREEN_W - 14.0f - tw;
    float ty = SCREEN_H - 14.0f - th;

    draw_round_box(tx, ty, tw, th, 8.0f, COL_SURFACE_CARD, COL_BORDER_LIGHT);
    if (g_pgf) {
        vita2d_pgf_draw_text(g_pgf, (int)(tx + 12.0f), (int)(ty + 18.0f), COL_ACCENT_CORAL, 0.70f, "v");
        vita2d_pgf_draw_text(g_pgf, (int)(tx + 24.0f), (int)(ty + 18.0f), COL_TEXT_WHITE, 0.68f, g_toast_text);
    }
}

/* Eingabeverarbeitung */
static void handle_input(void) {
    SceCtrlData pad;
    sceCtrlPeekBufferPositive(0, &pad, 1);

    if (!g_pad_init) {
        g_pad_prev = pad;
        g_pad_init = true;
    }

    unsigned int pressed = pad.buttons & ~g_pad_prev.buttons;
    g_pad_prev = pad;

    SceTouchData touch;
    sceTouchPeek(SCE_TOUCH_PORT_FRONT, &touch, 1);
    bool touch_now = (touch.reportNum > 0);
    bool tapped = (touch_now && !g_touch_down_prev);
    float tx = touch_now ? (touch.report[0].x * 0.5f) : 0.0f;
    float ty = touch_now ? (touch.report[0].y * 0.5f) : 0.0f;
    g_touch_down_prev = touch_now;

    if (g_screen == SCREEN_BOOT) {
        g_boot_frames++;
        if (g_boot_frames >= BOOT_DURATION_FRAMES ||
            (pressed & (SCE_CTRL_CROSS | SCE_CTRL_CIRCLE | SCE_CTRL_START)) ||
            tapped) {
            g_screen = SCREEN_HOME;
            play_ui_cue();
        }
        return;
    }

    if (tapped) {
        if (tx >= 16.0f && tx <= 75.0f && ty >= 10.0f && ty <= 50.0f) {
            g_apps_drawer_open = false;
            g_profile_menu_open = !g_profile_menu_open;
            return;
        }
        if (tx >= SCREEN_W - 50.0f && tx <= SCREEN_W - 6.0f && ty >= 10.0f && ty <= 50.0f) {
            g_profile_menu_open = false;
            g_apps_drawer_open = !g_apps_drawer_open;
            return;
        }
    }

    if (g_profile_menu_open) {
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
            int max_f = g_edit_custom_avatar ? 4 : 3;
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
            if (pressed & (SCE_CTRL_CROSS | SCE_CTRL_CIRCLE)) {
                g_modal = MODAL_NONE;
            }
        }
        return;
    }

    if (g_screen == SCREEN_HOME) {
        if (tapped) {
            float mid_w = 248.0f, mid_h = 282.0f;
            float mid_x = SCREEN_W * 0.5f - mid_w * 0.5f;
            float mid_y = 96.0f;
            if (tx >= mid_x && tx <= mid_x + mid_w && ty >= mid_y && ty <= mid_y + mid_h) {
                g_detail_game_idx = g_carousel_idx;
                g_detail_focus = 0;
                g_modal = MODAL_GAME_DETAIL;
                play_ui_cue();
                return;
            }
            if (tx >= SCREEN_W * 0.5f - 54.0f && tx <= SCREEN_W * 0.5f + 54.0f && ty >= SCREEN_H - 64.0f && ty <= SCREEN_H - 22.0f) {
                g_screen = SCREEN_LIBRARY;
                g_lib_zone = 1;
                g_lib_focus_idx = 0;
                g_lib_scroll_y = 0.0f;
                play_ui_cue();
                return;
            }
        }

        if (pressed & SCE_CTRL_LEFT) {
            g_carousel_idx = (g_carousel_idx + 2) % 3;
            play_ui_cue();
        } else if (pressed & SCE_CTRL_RIGHT) {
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
        }
    } else if (g_screen == SCREEN_LIBRARY) {
        int indices[MAX_GAMES];
        int count = collect_filtered_indices(indices, MAX_GAMES);
        int cols = grid_cols(g_grid_mode);

        if (pressed & SCE_CTRL_CIRCLE) {
            g_screen = SCREEN_HOME;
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
            } else if (pressed & SCE_CTRL_UP) {
                g_lib_zone = 2;
            } else if (pressed & SCE_CTRL_CROSS) {
                g_lib_zone = 1;
                g_lib_focus_idx = 0;
            }
        } else if (g_lib_zone == 2) {
            if ((pressed & SCE_CTRL_CROSS) || (pressed & SCE_CTRL_RIGHT)) {
                g_grid_mode = (GridMode)((g_grid_mode + 1) % GRID_COUNT);
                g_lib_scroll_y = 0.0f;
                play_ui_cue();
            } else if (pressed & SCE_CTRL_DOWN) {
                g_lib_zone = 0;
            }
        } else {
            if (count > 0) {
                if (pressed & SCE_CTRL_LEFT) {
                    g_lib_focus_idx = (g_lib_focus_idx + count - 1) % count;
                } else if (pressed & SCE_CTRL_RIGHT) {
                    g_lib_focus_idx = (g_lib_focus_idx + 1) % count;
                } else if (pressed & SCE_CTRL_DOWN) {
                    if (g_lib_focus_idx + cols < count) {
                        g_lib_focus_idx += cols;
                        float card_h = (cols == 5) ? 148.0f : (cols == 3 ? 196.0f : 220.0f);
                        float gap = (cols == 5) ? 12.0f : 16.0f;
                        g_lib_scroll_y = (g_lib_focus_idx / cols) * (card_h + gap);
                        if (g_lib_scroll_y > 180.0f) g_lib_scroll_y = 180.0f;
                    }
                } else if (pressed & SCE_CTRL_UP) {
                    if (g_lib_focus_idx - cols >= 0) {
                        g_lib_focus_idx -= cols;
                        float card_h = (cols == 5) ? 148.0f : (cols == 3 ? 196.0f : 220.0f);
                        float gap = (cols == 5) ? 12.0f : 16.0f;
                        g_lib_scroll_y = (g_lib_focus_idx / cols) * (card_h + gap);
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
