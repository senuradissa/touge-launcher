#include <math.h>
#include <pspctrl.h>
#include <pspkernel.h>
#include <psppower.h>
#include <psprtc.h>
#include <stdio.h>
#include <systemctrl.h>
#include <unistd.h>
#include <string.h>

#include "downhill.h"
#include "games.h"
#include "gfx.h"
#include "icons.h"
#include "launch.h"
#include "usb.h"

PSP_MODULE_INFO("TougeLauncher", 0, 0, 3);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);
PSP_HEAP_SIZE_KB(-1024);

#define HOME "ms0:/PSP/GAME/TougeLauncher"
#define SETTINGS "settings.txt"

typedef struct {
    const char *name, *label;
    u32 paper, ink, grey, faint, tile, line, red, water;
} Theme;

static const Theme themes[] = {
    { "night", "Night", RGB(0x101418), RGB(0xE6E7E3), RGB(0x9BA1A8), RGB(0x646B73), RGB(0x262D34),
      RGB(0x59626B), RGB(0xFF6A60), RGB(0x69B7E0) },
    { "panda", "Panda", RGB(0xF4F4F0), RGB(0x111111), RGB(0x62656A), RGB(0x8A8D92), RGB(0xD5D8D8),
      RGB(0x111111), RGB(0xD3201F), RGB(0x69B7E0) },
};
#define THEMES (int)(sizeof(themes) / sizeof(themes[0]))
static const Theme *theme = &themes[0];

/* The shelf: the selected game is full size, the rest are smaller. */
#define SHELF_X 32
#define SHELF_Y 41
#define SMALL_W 86
#define SMALL_H 48
#define GAP 12

#define ROAD_Y 165
#define CAR_Y 208
#define CAR_START 14
#define CAR_TRAVEL 284
#define WHEEL_R 9.9f

static volatile int running = 1;
static Image car, wheel, road, sign, cup;

typedef struct {
    const char *name;
    int first, count;
    int selected;       /* within the section */
    float at;           /* where the shelf has scrolled to */
} Section;

static Section sections[2] = { { .name = "Games" }, { .name = "Apps" } };
static int current;

static int on_exit(int a, int b, void *c) {
    (void)a; (void)b; (void)c;
    running = 0;
    return 0;
}

static int callback_thread(SceSize args, void *argp) {
    (void)args; (void)argp;
    sceKernelRegisterExitCallback(sceKernelCreateCallback("exit", on_exit, NULL));
    sceKernelSleepThreadCB();
    return 0;
}

static void load_settings(void) {
    char name[16];
    FILE *f = fopen(SETTINGS, "r");

    if (!f) return;
    if (fscanf(f, "theme=%15s", name) == 1)
        for (int i = 0; i < THEMES; i++)
            if (!strcmp(name, themes[i].name)) theme = &themes[i];
    fclose(f);
}

static void next_theme(void) {
    theme = &themes[(theme - themes + 1) % THEMES];
    FILE *f = fopen(SETTINGS, "w");
    if (!f) return;     /* the theme still changes, but is not remembered */
    fprintf(f, "theme=%s\n", theme->name);
    fclose(f);
}

static float clamp(float v, float low, float high) {
    return v < low ? low : v > high ? high : v;
}

static void draw_status(void) {
    ScePspDateTime now;
    char clock[16];

    sceRtcGetCurrentClockLocalTime(&now);
    snprintf(clock, sizeof(clock), "%02d:%02d", now.hour, now.minute);
    draw_text(434, 25, .8f, theme->ink, ALIGN_RIGHT, clock);

    /* The battery is a cup of water. */
    int charge = scePowerGetBatteryLifePercent();
    float full = clamp(charge / 100.0f, 0, 1);
    float top = 28 - 16.5f * full, lean = 1.9f * full;
    float water[8] = { 446.2f - lean, top, 454.8f + lean, top, 454.8f, 28, 446.2f, 28 };
    draw_quad(water, charge >= 0 && charge <= 15 ? theme->red : theme->water);
    draw_tinted(&cup, 442, 9, theme->ink);
}

static void draw_game(int game, int x, int y, int w, int h) {
    int missing;
    const Image *icon = icons_get(game, &missing);

    if (icon) {
        draw_scaled(icon, x, y, w, h);
        return;
    }
    draw_rect(x, y, w, h, theme->tile);
    if (missing) draw_text_in(x + 5, y + h / 2 + 4, w - 10, .6f, theme->grey, games[game].title);
}

/* Draws the home screen but leaves the frame open, for a panel on top. */
static void begin_home(int error) {
    Section *s = &sections[current];

    gfx_begin(theme->paper);

    float tab_x = SHELF_X;
    for (int i = 0; i < 2; i++)
        tab_x = draw_text(tab_x, 25, .85f, i == current ? theme->ink : theme->faint, ALIGN_LEFT,
                          sections[i].name) + 16;
    draw_status();

    for (int i = 0; i < s->count; i++) {
        float d = i - s->at;
        float big = clamp(1 - fabsf(d), 0, 1);
        float x = d < 0 ? SHELF_X + d * (SMALL_W + GAP)
                        : SHELF_X + clamp(d, 0, 1) * (ICON_W + GAP) +
                          clamp(d - 1, 0, MAX_GAMES) * (SMALL_W + GAP);
        int w = (int)(SMALL_W + (ICON_W - SMALL_W) * big + .5f);
        int h = (int)(SMALL_H + (ICON_H - SMALL_H) * big + .5f);
        if (x + w <= 0) continue;
        if (x >= SCREEN_W) break;
        draw_game(s->first + i, (int)floorf(x + .5f), SHELF_Y + (ICON_H - h) / 2, w, h);
    }

    if (s->count) {
        const Game *g = &games[s->first + s->selected];
        draw_text_sliding(SHELF_X, 142, 312, 1.1f, theme->ink, g->title);
        if (error) {
            char text[48];
            snprintf(text, sizeof(text), "Could not start. Error %08X", error);
            draw_text(SHELF_X, 158, .65f, theme->red, ALIGN_LEFT, text);
        } else {
            draw_text(SHELF_X, 158, .65f, theme->grey, ALIGN_LEFT, game_kind_name(g->kind));
        }
    } else {
        draw_text(SHELF_X, 90, .8f, theme->grey, ALIGN_LEFT,
                  current ? "No apps in PSP/GAME" : "No games in the ISO or PSP/GAME folders");
    }
    draw_tinted(&sign, 358, 126, theme->ink);

    /* The car drives along as the list scrolls. */
    float along = s->count > 1 ? clamp(s->at / (s->count - 1), 0, 1) * CAR_TRAVEL : 0;
    int x = CAR_START + (int)(along + .5f);
    draw_image(&road, 0, ROAD_Y);
    draw_rect(0, ROAD_Y - 1, SCREEN_W, 1, theme->line);
    draw_image(&car, x, CAR_Y);
    draw_sprite(&wheel, x + 275 * 165 / 1280.0f, CAR_Y + 332 * 165 / 1280.0f, 16, 16, along / WHEEL_R, 1);
    draw_sprite(&wheel, x + 1025 * 165 / 1280.0f, CAR_Y + 332 * 165 / 1280.0f, 16, 16, along / WHEEL_R, 1);
}

static void draw_home(int error) {
    begin_home(error);
    gfx_end();
}

static void draw_details(const Game *g, const char *text, int error) {
    char line[256];
    float y = 62;

    gfx_begin(theme->paper);
    draw_text_sliding(SHELF_X, 32, 416, 1.0f, theme->ink, g->title);
    while (*text) {
        int n = strcspn(text, "\n");
        snprintf(line, sizeof(line), "%.*s", n, text);
        draw_text(SHELF_X, y, .65f, theme->grey, ALIGN_LEFT, line);
        text += n + (text[n] == '\n');
        y += 18;
    }
    if (error) {
        snprintf(line, sizeof(line), "Could not start. Error %08X", error);
        draw_text(SHELF_X, 232, .7f, theme->red, ALIGN_LEFT, line);
    }
    draw_text(SHELF_X, 256, .7f, theme->ink, ALIGN_LEFT,
              "X  Start      Triangle  Start with EBOOT.BIN      O  Back");
    gfx_end();
}

/* Fills the list and splits it into games and apps. */
static void find_games(const char *self) {
    games_scan(self);
    sections[0].count = 0;
    while (sections[0].count < game_count && games[sections[0].count].kind != GAME_HOMEBREW)
        sections[0].count++;
    sections[1].first = sections[0].count;
    sections[1].count = game_count - sections[0].count;
    for (int i = 0; i < 2; i++) sections[i].selected = sections[i].at = 0;
    current = !sections[0].count && sections[1].count;
    icons_focus(sections[current].first);
}

static void draw_message(const char *title, const char *line1, const char *line2, const char *keys) {
    gfx_begin(theme->paper);
    draw_status();
    draw_text(SHELF_X, 100, 1.1f, theme->ink, ALIGN_LEFT, title);
    draw_text(SHELF_X, 128, .75f, theme->grey, ALIGN_LEFT, line1);
    draw_text(SHELF_X, 148, .75f, theme->grey, ALIGN_LEFT, line2);
    draw_text(SHELF_X, 256, .7f, theme->ink, ALIGN_LEFT, keys);
    gfx_end();
}

/* Buttons newly pressed since the last call. */
static unsigned new_buttons(unsigned *before) {
    SceCtrlData pad;
    sceCtrlPeekBufferPositive(&pad, 1);
    unsigned pressed = pad.Buttons & ~*before;
    *before = pad.Buttons;
    return pressed;
}

static void usb_screen(const char *self) {
    unsigned before = ~0u;

    /* The computer owns the Memory Stick now, so nothing here may use it. */
    icons_stop();
    downhill_wait();
    int error = usb_start();
    if (error < 0) {
        char text[48];
        snprintf(text, sizeof(text), "Error %08X", error);
        while (running && !(new_buttons(&before) & PSP_CTRL_CIRCLE))
            draw_message("USB did not start", text, "", "O  Back");
    } else {
        while (running && !(new_buttons(&before) & PSP_CTRL_CIRCLE))
            draw_message("USB", usb_in_use() ? "Connected to the computer."
                                : usb_cable_connected() ? "Cable found. Waiting for the computer."
                                : "Connect the USB cable.",
                         "Eject the PSP on the computer before you go back.", "O  Back");
        usb_stop();
        if (running) draw_message("USB", "Looking for games", "", "");
        sceKernelDelayThread(500000);   /* let the Memory Stick settle */
        icons_forget();
        find_games(self);
    }
    icons_start();
}

/* With ARK set to start this launcher by itself, leaving would only bring it
 * back. ARK skips that setting while Select is held, so ask for it. */
static void psp_menu_screen(int starts_itself) {
    unsigned before = ~0u;
    int held = 0;

    while (running && held < 45) {
        if (new_buttons(&before) & PSP_CTRL_CIRCLE) return;
        held = !starts_itself ? 45 : before & PSP_CTRL_SELECT ? held + 1 : 0;
        draw_message("PSP menu", "Hold SELECT now, and keep holding it",
                     "until the PSP menu appears.", "O  Back");
    }
    icons_stop();
    sctrlKernelExitVSH(NULL);
}

enum { MENU_USB, MENU_COLOURS, MENU_PSP, MENU_ITEMS };

/* The panel on the right, over the home screen. Returns the chosen item or -1. */
static int menu(void) {
    unsigned before = ~0u;
    int at = 0;

    while (running) {
        unsigned pressed = new_buttons(&before);
        if (pressed & (PSP_CTRL_CIRCLE | PSP_CTRL_START)) return -1;
        if (pressed & PSP_CTRL_UP) at = (at + MENU_ITEMS - 1) % MENU_ITEMS;
        if (pressed & PSP_CTRL_DOWN) at = (at + 1) % MENU_ITEMS;
        if (pressed & PSP_CTRL_CROSS) {
            if (at != MENU_COLOURS) return at;
            next_theme();
        }

        const char *names[MENU_ITEMS] = { "Connect USB", "Colours", "PSP menu" };
        begin_home(0);
        draw_rect(256, 0, 224, SCREEN_H, theme->paper);
        draw_rect(255, 0, 1, SCREEN_H, theme->line);
        for (int i = 0; i < MENU_ITEMS; i++) {
            if (i == at) draw_rect(256, 40 + i * 36, 224, 36, theme->tile);
            draw_text(276, 64 + i * 36, .85f, theme->ink, ALIGN_LEFT, names[i]);
        }
        draw_text(460, 64 + MENU_COLOURS * 36, .85f, theme->grey, ALIGN_RIGHT, theme->label);
        draw_text(276, 256, .7f, theme->ink, ALIGN_LEFT, "X  Choose      O  Close");
        gfx_end();
    }
    return -1;
}

static int start_game(const Game *g, int use_eboot) {
    if (!downhill_play(g->title, &running)) return 0;
    icons_stop();
    int error = game_launch(g, use_eboot);
    icons_start();
    return error;
}

int main(int argc, char *argv[]) {
    static char details[1024];
    int error = 0, held = 0, in_details = 0;
    unsigned before = PSP_CTRL_CROSS;   /* ignore the press that opened the app */

    SceUID t = sceKernelCreateThread("callbacks", callback_thread, 0x11, 0xFA0, 0, 0);
    if (t >= 0) sceKernelStartThread(t, 0, 0);

    /* ARK can start a copy of this program from its own folder. The pictures and
     * settings stay in ours. */
    const char *self = argc > 0 ? argv[0] : "";
    int starts_itself = strstr(self, "VBOOT.PBP") != NULL;
    if (starts_itself) {
        chdir(HOME);
        self = HOME "/EBOOT.PBP";
    }

    gfx_init();
    load_settings();
    image_load(&car, "assets/car.png");
    image_load(&wheel, "assets/wheel.png");
    image_load(&road, "assets/road.png");
    image_load(&sign, "assets/sign.png");
    image_load(&cup, "assets/cup.png");
    for (int i = 0; i < 2; i++) {
        gfx_begin(theme->paper);
        draw_image(&road, 0, ROAD_Y);
        draw_tinted(&sign, 358, 126, theme->ink);
        draw_text(SHELF_X, 90, .8f, theme->grey, ALIGN_LEFT, "Looking for games");
        gfx_end();
    }

    find_games(self);
    icons_start();
    downhill_load(&wheel);

    while (running) {
        SceCtrlData pad;
        sceCtrlPeekBufferPositive(&pad, 1);
        unsigned now = pad.Buttons, pressed = now & ~before;
        held = now && now == before ? held + 1 : 0;
        before = now;

        Section *s = &sections[current];
        Game *g = s->count ? &games[s->first + s->selected] : NULL;

        if (pressed & PSP_CTRL_SELECT) next_theme();
        if ((pressed & PSP_CTRL_START) && !in_details) {
            int item = menu();
            if (item == MENU_USB) usb_screen(self);
            if (item == MENU_PSP) psp_menu_screen(starts_itself);
            before = ~0u;
            error = 0;
            continue;
        }

        if (in_details) {
            if (pressed & (PSP_CTRL_CROSS | PSP_CTRL_TRIANGLE))
                error = start_game(g, pressed & PSP_CTRL_TRIANGLE), before = ~0u;
            if (pressed & PSP_CTRL_CIRCLE) in_details = error = 0;
            draw_details(g, details, error);
            continue;
        }

        /* Holding a direction repeats, and speeds up after a while. */
        unsigned move = pressed;
        if (held > 18 && held % (held > 90 ? 3 : 7) == 0) move |= now;
        int next = s->selected;
        if (move & PSP_CTRL_LEFT) next--;
        if (move & PSP_CTRL_RIGHT) next++;
        if (next >= s->count) next = s->count - 1;
        if (next < 0) next = 0;
        if (next != s->selected) {
            s->selected = next;
            error = 0;
        }
        if (pressed & (PSP_CTRL_LTRIGGER | PSP_CTRL_RTRIGGER)) {
            current = !current;
            error = 0;
            s = &sections[current];
        }
        icons_focus(s->first + s->selected);

        if ((pressed & PSP_CTRL_CROSS) && g && s == &sections[current]) {
            error = start_game(g, 0);
            before = ~0u;   /* ignore buttons still held from the animation */
        }
        if ((pressed & PSP_CTRL_SQUARE) && s->count) {
            game_describe(&games[s->first + s->selected], details, sizeof(details));
            in_details = 1;
            error = 0;
            continue;
        }

        s->at += (s->selected - s->at) * .18f;
        if (fabsf(s->selected - s->at) < .002f) s->at = s->selected;
        draw_home(error);
    }

    icons_stop();
    gfx_shutdown();
    sceKernelExitGame();
    return 0;
}
