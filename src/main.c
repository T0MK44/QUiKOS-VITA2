#include <stdio.h>
#include <string.h>
#include <psp2/ctrl.h>
#include <psp2/power.h>
#include <psp2/kernel/processmgr.h>
#include <vita2d.h>

#define SCREEN_W 960
#define SCREEN_H 544
#define C_BG       RGBA8(0, 0, 0, 255)
#define C_PANEL    RGBA8(11, 11, 13, 255)
#define C_RAISED   RGBA8(25, 25, 30, 255)
#define C_LINE     RGBA8(44, 44, 50, 255)
#define C_WHITE    RGBA8(246, 243, 245, 255)
#define C_MUTED    RGBA8(186, 181, 194, 255)
#define C_ACCENT   RGBA8(255, 154, 142, 255)

static const char *games[] = {
    "Red Horizon", "Moonveil", "Sandfall", "Little Acres", "Afterburn",
    "Black Signal", "Velvet Valley", "Apex Drift", "Iron Bloom", "Far Meridian"
};
static const char *genres[] = {
    "SHOOTER", "ADVENTURE", "ACTION", "COZY", "RACING",
    "SHOOTER", "COZY", "RACING", "ACTION", "ADVENTURE"
};
static const char *tabs[] = { "HOME", "LIBRARY", "APPS", "SETTINGS" };

typedef enum { PAGE_HOME = 0, PAGE_LIBRARY, PAGE_APPS, PAGE_SETTINGS, PAGE_GAME } Page;

static int clampi(int v, int lo, int hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static void text(vita2d_pgf *font, int x, int y, unsigned int color, float scale, const char *s) {
    vita2d_pgf_draw_text(font, x, y, color, scale, s);
}

static void draw_header(vita2d_pgf *font, vita2d_texture *logo, int battery, Page page) {
    vita2d_draw_rectangle(0, 0, SCREEN_W, 72, C_BG);
    vita2d_draw_rectangle(0, 70, SCREEN_W, 2, C_LINE);
    if (logo) vita2d_draw_texture_scale(logo, 30, 8, 0.18f, 0.18f);
    else text(font, 36, 43, C_WHITE, 1.15f, "QUiK OS");
    text(font, 408, 43, C_MUTED, 0.78f, tabs[page == PAGE_GAME ? PAGE_HOME : page]);
    vita2d_draw_rectangle(825, 25, 72, 22, C_LINE);
    vita2d_draw_rectangle(828, 28, (battery * 66) / 100, 16, C_ACCENT);
    vita2d_draw_rectangle(899, 31, 5, 10, C_MUTED);
    vita2d_pgf_draw_textf(font, 914, 43, C_MUTED, 0.72f, "%d%%", battery);
}

static void draw_card(vita2d_pgf *font, int x, int y, int w, int h,
                      const char *title, const char *subtitle, unsigned int fill, int selected) {
    vita2d_draw_rectangle(x, y, w, h, selected ? C_ACCENT : C_LINE);
    vita2d_draw_rectangle(x + 2, y + 2, w - 4, h - 4, fill);
    text(font, x + 17, y + h - 28, C_WHITE, 0.88f, title);
    text(font, x + 17, y + h - 10, C_MUTED, 0.58f, subtitle);
}

static void draw_home(vita2d_pgf *font, int selected, vita2d_texture **art) {
    text(font, 42, 122, C_MUTED, 0.72f, "YOUR SPACE. YOUR GAMES.");
    text(font, 42, 169, C_WHITE, 1.65f, "Welcome back.");
    text(font, 42, 202, C_MUTED, 0.78f, "Choose a game and jump back in.");

    int base = selected;
    int left = (base + 9) % 10;
    int right = (base + 1) % 10;
    draw_card(font, 90, 254, 205, 176, games[left], genres[left], RGBA8(45, 37, 57, 255), 0);
    if (art && art[base % 3]) {
        vita2d_draw_rectangle(326, 226, 308, 220, C_ACCENT);
        vita2d_draw_texture_part_scale(art[base % 3], 328, 228, 0, 100, 480, 300, 0.637f, 0.727f);
        vita2d_draw_rectangle(328, 385, 304, 59, RGBA8(0, 0, 0, 210));
        text(font, 345, 414, C_WHITE, 0.94f, games[base]);
        text(font, 345, 435, C_MUTED, 0.58f, genres[base]);
    } else {
        draw_card(font, 326, 226, 308, 220, games[base], genres[base], RGBA8(72, 35, 38, 255), 1);
    }
    draw_card(font, 665, 254, 205, 176, games[right], genres[right], RGBA8(34, 57, 48, 255), 0);

    text(font, 42, 490, C_MUTED, 0.66f, "D-PAD / LEFT STICK  MOVE     X  OPEN     L / R  SWITCH SECTIONS");
    text(font, 42, 520, C_ACCENT, 0.68f, "DEMO BUILD  0.01");
}

static void draw_library(vita2d_pgf *font, int selected) {
    text(font, 42, 128, C_WHITE, 1.55f, "Library");
    text(font, 42, 158, C_MUTED, 0.72f, "YOUR COLLECTION  /  10 DEMO TITLES");
    for (int i = 0; i < 10; ++i) {
        int col = i % 5;
        int row = i / 5;
        int x = 42 + col * 178;
        int y = 190 + row * 142;
        unsigned int fill = (i % 3 == 0) ? RGBA8(65, 34, 39, 255) :
                            (i % 3 == 1) ? RGBA8(40, 47, 70, 255) : RGBA8(37, 61, 51, 255);
        draw_card(font, x, y, 158, 112, games[i], genres[i], fill, i == selected);
    }
    text(font, 42, 510, C_MUTED, 0.66f, "UP / DOWN / LEFT / RIGHT  SELECT A GAME     O  BACK");
}

static void draw_apps(vita2d_pgf *font, int selected) {
    static const char *app_names[] = { "Settings", "Notifications", "News", "Store", "Gallery", "Game Chat", "Customize" };
    text(font, 42, 128, C_WHITE, 1.55f, "Quick apps");
    text(font, 42, 158, C_MUTED, 0.72f, "LOCAL DEMO PANELS");
    for (int i = 0; i < 7; ++i) {
        int col = i % 4;
        int row = i / 4;
        int x = 42 + col * 220;
        int y = 205 + row * 126;
        vita2d_draw_rectangle(x, y, 194, 92, i == selected ? C_ACCENT : C_LINE);
        vita2d_draw_rectangle(x + 2, y + 2, 190, 88, C_PANEL);
        vita2d_draw_fill_circle(x + 31, y + 34, 12, C_ACCENT);
        text(font, x + 55, y + 40, C_WHITE, 0.82f, app_names[i]);
    }
    text(font, 42, 510, C_MUTED, 0.66f, "D-PAD  NAVIGATE     X  OPEN DEMO PANEL     O  BACK");
}

static void draw_settings(vita2d_pgf *font, int selected, int battery) {
    static const char *items[] = { "Appearance", "Interface sounds", "Reduce motion", "System information", "About QUiK OS" };
    text(font, 42, 128, C_WHITE, 1.55f, "Settings");
    text(font, 42, 158, C_MUTED, 0.72f, "PERSONALIZE YOUR EXPERIENCE");
    for (int i = 0; i < 5; ++i) {
        int y = 190 + i * 58;
        vita2d_draw_rectangle(42, y, 600, 46, i == selected ? C_ACCENT : C_LINE);
        vita2d_draw_rectangle(44, y + 2, 596, 42, C_PANEL);
        text(font, 62, y + 29, i == selected ? C_ACCENT : C_WHITE, 0.86f, items[i]);
    }
    vita2d_draw_rectangle(680, 190, 238, 162, C_LINE);
    vita2d_draw_rectangle(682, 192, 234, 158, C_PANEL);
    text(font, 702, 228, C_MUTED, 0.66f, "DEVICE STATUS");
    vita2d_pgf_draw_textf(font, 702, 267, C_WHITE, 0.9f, "Battery: %d%%", battery);
    text(font, 702, 302, C_WHITE, 0.78f, "Resolution: 960x544");
    text(font, 42, 510, C_MUTED, 0.66f, "UP / DOWN  SELECT     X  OPEN     O  BACK");
}

static void draw_game(vita2d_pgf *font, int selected) {
    text(font, 42, 128, C_MUTED, 0.72f, "GAME DETAILS  /  DEMO CONTENT");
    text(font, 42, 205, C_WHITE, 1.8f, games[selected]);
    text(font, 42, 247, C_ACCENT, 0.82f, genres[selected]);
    vita2d_draw_rectangle(42, 285, 420, 116, C_LINE);
    vita2d_draw_rectangle(44, 287, 416, 112, C_PANEL);
    text(font, 66, 332, C_WHITE, 0.88f, "This is a portfolio demonstration.");
    text(font, 66, 363, C_MUTED, 0.74f, "No commercial game will be launched.");
    text(font, 42, 510, C_MUTED, 0.66f, "O  BACK TO LIBRARY");
}

int main(void) {
    SceCtrlData pad;
    unsigned int old_buttons = 0;
    int selected_game = 0;
    int selected_item = 0;
    Page page = PAGE_HOME;
    vita2d_pgf *font;
    vita2d_texture *logo = NULL;
    vita2d_texture *art[3] = { NULL, NULL, NULL };

    sceCtrlSetSamplingMode(SCE_CTRL_MODE_DIGITAL);
    vita2d_init();
    vita2d_set_vblank_wait(1);
    font = vita2d_load_default_pgf();
    logo = vita2d_load_PNG_file("app0:/assets/quik-os-logo-white.png");
    art[0] = vita2d_load_PNG_file("app0:/assets/orbit-0.png");
    art[1] = vita2d_load_PNG_file("app0:/assets/orbit-1.png");
    art[2] = vita2d_load_PNG_file("app0:/assets/orbit-2.png");

    while (1) {
        memset(&pad, 0, sizeof(pad));
        sceCtrlPeekBufferPositive(0, &pad, 1);
        unsigned int pressed = pad.buttons & ~old_buttons;
        old_buttons = pad.buttons;

        if (pressed & SCE_CTRL_START) break;
        if (pressed & SCE_CTRL_LTRIGGER) page = (Page)((page + 3) % 4);
        if (pressed & SCE_CTRL_RTRIGGER) page = (Page)((page + 1) % 4);

        if (page == PAGE_HOME) {
            if (pressed & SCE_CTRL_LEFT) selected_game = (selected_game + 9) % 10;
            if (pressed & SCE_CTRL_RIGHT) selected_game = (selected_game + 1) % 10;
            if (pressed & SCE_CTRL_CROSS) page = PAGE_GAME;
            if (pressed & SCE_CTRL_DOWN) page = PAGE_LIBRARY;
        } else if (page == PAGE_LIBRARY) {
            if (pressed & SCE_CTRL_LEFT) selected_game = (selected_game + 9) % 10;
            if (pressed & SCE_CTRL_RIGHT) selected_game = (selected_game + 1) % 10;
            if (pressed & SCE_CTRL_UP) selected_game = (selected_game + 5) % 10;
            if (pressed & SCE_CTRL_DOWN) selected_game = (selected_game + 5) % 10;
            if (pressed & SCE_CTRL_CROSS) page = PAGE_GAME;
            if (pressed & SCE_CTRL_CIRCLE) page = PAGE_HOME;
        } else if (page == PAGE_APPS) {
            if (pressed & SCE_CTRL_LEFT) selected_item = (selected_item + 6) % 7;
            if (pressed & SCE_CTRL_RIGHT) selected_item = (selected_item + 1) % 7;
            if (pressed & SCE_CTRL_UP) selected_item = (selected_item + 3) % 7;
            if (pressed & SCE_CTRL_DOWN) selected_item = (selected_item + 4) % 7;
            if (pressed & SCE_CTRL_CIRCLE) page = PAGE_HOME;
        } else if (page == PAGE_SETTINGS) {
            if (pressed & SCE_CTRL_UP) selected_item = clampi(selected_item - 1, 0, 4);
            if (pressed & SCE_CTRL_DOWN) selected_item = clampi(selected_item + 1, 0, 4);
            if (pressed & SCE_CTRL_CIRCLE) page = PAGE_HOME;
        } else if (page == PAGE_GAME) {
            if (pressed & SCE_CTRL_CIRCLE) page = PAGE_LIBRARY;
            if (pressed & SCE_CTRL_LEFT) selected_game = (selected_game + 9) % 10;
            if (pressed & SCE_CTRL_RIGHT) selected_game = (selected_game + 1) % 10;
        }

        int battery = scePowerGetBatteryLifePercent();
        if (battery < 0 || battery > 100) battery = 84;

        vita2d_start_drawing();
        vita2d_clear_screen();
        draw_header(font, logo, battery, page);
        switch (page) {
            case PAGE_HOME: draw_home(font, selected_game, art); break;
            case PAGE_LIBRARY: draw_library(font, selected_game); break;
            case PAGE_APPS: draw_apps(font, selected_item); break;
            case PAGE_SETTINGS: draw_settings(font, selected_item, battery); break;
            case PAGE_GAME: draw_game(font, selected_game); break;
        }
        vita2d_end_drawing();
        vita2d_swap_buffers();
    }

    if (font) vita2d_free_pgf(font);
    if (logo) vita2d_free_texture(logo);
    for (int i = 0; i < 3; ++i) if (art[i]) vita2d_free_texture(art[i]);
    vita2d_fini();
    sceKernelExitProcess(0);
    return 0;
}
