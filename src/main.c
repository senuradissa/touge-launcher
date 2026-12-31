#include <pspctrl.h>
#include <pspkernel.h>
#include <psppower.h>
#include <stdio.h>
#include <string.h>
#include <systemctrl.h>
#include <unistd.h>

#include "backdrop.h"
#include "downhill.h"
#include "history.h"
#include "icons.h"
#include "launch.h"
#include "music.h"
#include "playtime.h"
#include "sound.h"
#include "speed.h"
#include "ui.h"
#include "usb.h"
#include "video.h"

PSP_MODULE_INFO("TougeLauncher", 0, 0, 4);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);
PSP_HEAP_SIZE_KB(-1);                   /* everything but the next line */
PSP_HEAP_THRESHOLD_SIZE_KB(2048);       /* threads and decoders */

#define HOME "ms0:/PSP/GAME/TougeLauncher"
#define VERSION "1.2"      /* goes up with every build that is handed out */
#define LEFT 32
#define SHOULDERS (PSP_CTRL_LTRIGGER | PSP_CTRL_RTRIGGER)

static const Style *const styles[STYLES] = { &touge_style, &shelf_style };

static const Style *style(void) {
    return styles[settings.style];
}

static int on_exit(int a, int b, void *c) {
    (void)a; (void)b; (void)c;
    running = 0;
    return 0;
}

static int on_power(int count, int info, void *c) {
    (void)count; (void)c;
    if (info & (PSP_POWER_CB_SUSPENDING | PSP_POWER_CB_STANDBY)) {
        music_sleep(1);
        video_sleep(1);
    }
    if (info & PSP_POWER_CB_RESUME_COMPLETE) {
        music_sleep(0);
        video_sleep(0);
    }
    return 0;
}

static int callback_thread(SceSize args, void *argp) {
    (void)args; (void)argp;
    sceKernelRegisterExitCallback(sceKernelCreateCallback("exit", on_exit, NULL));
    scePowerRegisterCallback(-1, sceKernelCreateCallback("power", on_power, NULL));
    sceKernelSleepThreadCB();
    return 0;
}

static void start_loading(void) {
    icons_start();
    backdrop_start();
    video_start();
}

static void stop_loading(void) {
    video_stop();
    icons_stop();
    backdrop_stop();
}

/* Loading must be stopped and music held. */
static void find_games(const char *self) {
    games_scan(self);
    history_load();
    speeds_load();
    playtime_load();
    music_scan();
    icons_forget();
    backdrop_forget();
    style()->open();
}

static void next_background(void) {
    settings.background = (settings.background + 1) % BACKGROUNDS;
    settings_apply();
    settings_save();
}

static void draw_details(const Game *g, const char *text, int error) {
    char line[256];
    float y = 62;

    gfx_begin(theme->paper);
    draw_text_sliding(LEFT, 32, 416, 1.0f, theme->ink, g->title);
    while (*text) {
        int n = strcspn(text, "\n");
        snprintf(line, sizeof(line), "%.*s", n, text);
        draw_text(LEFT, y, .65f, theme->grey, ALIGN_LEFT, line);
        text += n + (text[n] == '\n');
        y += 18;
    }
    if (error) {
        snprintf(line, sizeof(line), "Could not start. Error %08X", error);
        draw_text(LEFT, 232, .7f, theme->red, ALIGN_LEFT, line);
    }
    draw_text(LEFT, 256, .7f, theme->ink, ALIGN_LEFT,
              "X  Start      Triangle  Start with EBOOT.BIN      O  Back");
    gfx_end();
}

static void draw_message(const char *title, const char *line1, const char *line2, const char *keys) {
    gfx_begin(theme->paper);
    draw_text(LEFT, 100, 1.1f, theme->ink, ALIGN_LEFT, title);
    draw_text(LEFT, 128, .75f, theme->grey, ALIGN_LEFT, line1);
    draw_text(LEFT, 148, .75f, theme->grey, ALIGN_LEFT, line2);
    draw_text(LEFT, 256, .7f, theme->ink, ALIGN_LEFT, keys);
    gfx_end();
}

/* Size and time of a file, to notice when it is replaced. */
static void file_stamp(const char *path, SceIoStat *out) {
    memset(out, 0, sizeof(*out));
    sceIoGetstat(path, out);
}

/* program is the file this launcher was started from. */
static void usb_screen(const char *self, const char *program) {
    unsigned before = ~0u;
    SceIoStat old, new;

    /* The computer owns the Memory Stick now, so nothing here may use it. */
    stop_loading();
    downhill_wait();
    music_hold();
    file_stamp(program, &old);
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
        file_stamp(program, &new);
        if (running && new.st_size && (new.st_size != old.st_size ||
                                       memcmp(&new.sce_st_mtime, &old.sce_st_mtime, sizeof(new.sce_st_mtime)))) {
            /* The launcher was updated: start the new one. */
            static Game launcher = { .kind = GAME_HOMEBREW };
            draw_message("Updated", "Starting the new version", "", "");
            snprintf(launcher.path, sizeof(launcher.path), "%s", program);
            game_launch(&launcher, 0);
        }
        find_games(self);
    }
    music_release();
    start_loading();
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
    stop_loading();
    music_hold();
    sctrlKernelExitVSH(NULL);
}

/* The current home screen with room for a panel on the right. */
static void draw_with_panel(void) {
    gfx_begin(theme->paper);
    style()->draw(0);
    draw_rect(256, 0, 224, SCREEN_H, theme->paper);
    draw_rect(255, 0, 1, SCREEN_H, theme->line);
}

enum { MENU_USB, MENU_SETTINGS, MENU_CPU, MENU_DETAILS, MENU_SPEED, MENU_PSP, MENU_ITEMS };

/* Returns the chosen item or -1. */
static int menu(void) {
    static const char *names[MENU_ITEMS] = { "Connect USB", "Settings", "CPU speed", "Game details",
                                               "Show frame rate", "PSP menu" };
    unsigned before = ~0u;
    int at = 0;

    while (running) {
        unsigned pressed = new_buttons(&before);
        if (pressed & (PSP_CTRL_CIRCLE | PSP_CTRL_START)) {
            sound_play(SOUND_BACK);
            return -1;
        }
        menu_move(pressed, &at, MENU_ITEMS);
        if (pressed & PSP_CTRL_CROSS) {
            sound_play(SOUND_CHOOSE);
            return at;
        }

        draw_with_panel();
        for (int i = 0; i < MENU_ITEMS; i++) {
            if (i == at) draw_rect(256, 36 + i * 33, 224, 33, theme->highlight);
            draw_text(276, 58 + i * 33, .85f, i == at ? theme->on_highlight : theme->ink, ALIGN_LEFT,
                      names[i]);
        }
        draw_text(276, 256, .7f, theme->ink, ALIGN_LEFT, "X  Choose      O  Close");
        draw_text(460, 25, .65f, theme->grey, ALIGN_RIGHT, "Version " VERSION);
        gfx_end();
    }
    return -1;
}

static void draw_frame(int x, int y, int w, int h, int thick, u32 colour) {
    draw_rect(x - thick, y - thick, w + 2 * thick, thick, colour);
    draw_rect(x - thick, y + h, w + 2 * thick, thick, colour);
    draw_rect(x - thick, y, thick, h, colour);
    draw_rect(x + w, y, thick, h, colour);
}

/* The looks fill one page, and the sounds are on a second one. */
enum { SET_STYLE, SET_BACKGROUND, SET_HIGHLIGHT, SET_TEXT, SET_SOUNDS, SET_AUTOPLAY, SET_CLIPS, SET_ROWS };
#define FIRST_PAGE SET_SOUNDS

static void draw_sound_settings(int row) {
    static const char *names[] = { "Menu and launch sounds", "Play music at start", "Videos in the icons" };
    static const char *clip_names[CLIPS] = { "Off", "Silent", "With sound" };
    const char *values[] = { settings.sounds ? "On" : "Off", settings.autoplay ? "On" : "Off",
                             clip_names[settings.clips] };

    gfx_begin(theme->paper);
    draw_text(LEFT, 26, 1.0f, theme->ink, ALIGN_LEFT, "Settings");
    draw_text(448, 26, .7f, theme->grey, ALIGN_RIGHT, "2 of 2");
    for (int i = 0; i < SET_ROWS - FIRST_PAGE; i++) {
        int y = 46 + i * 32, here = i == row - FIRST_PAGE;
        if (here) draw_rect(0, y, SCREEN_W, 32, theme->tile);
        draw_text(LEFT, y + 21, .8f, here ? theme->ink : theme->grey, ALIGN_LEFT, names[i]);
        draw_text(448, y + 21, .8f, theme->ink, ALIGN_RIGHT, values[i]);
    }
    draw_text(LEFT, 262, .7f, theme->ink, ALIGN_LEFT, "Left / Right  Change      O  Done");
    gfx_end();
}

static void draw_settings(int row) {
    static const char *names[FIRST_PAGE] = { "Launcher", "Colours", "Highlight", "Text" };
    static const char *style_names[STYLES] = { "Touge", "Shelf" };

    if (row >= FIRST_PAGE) {
        draw_sound_settings(row);
        return;
    }
    gfx_begin(theme->paper);
    draw_text(LEFT, 26, 1.0f, theme->ink, ALIGN_LEFT, "Settings");
    draw_text(448, 26, .7f, theme->grey, ALIGN_RIGHT, "1 of 2, sound and video are below");

    for (int i = 0; i < FIRST_PAGE; i++) {
        int y = i ? 146 + (i - 1) * 32 : 40, h = i ? 32 : 104;
        if (i == row) draw_rect(0, y, SCREEN_W, h, theme->tile);
        draw_text(LEFT, i ? y + 21 : y + 20, .8f, i == row ? theme->ink : theme->grey, ALIGN_LEFT,
                  names[i]);
    }

    for (int i = 0; i < STYLES; i++) {
        int x = 136 + i * 162;
        styles[i]->preview(x, 48, 146, 88);
        draw_frame(x, 48, 146, 88, i == settings.style ? 3 : 1,
                   i == settings.style ? theme->highlight : theme->line);
        draw_text(x + 10, 65, .7f, theme->ink, ALIGN_LEFT, style_names[i]);
    }
    draw_text(136, 167, .8f, theme->ink, ALIGN_LEFT, background_name());
    for (int i = 0; i < HIGHLIGHTS; i++) {
        draw_rect(136 + i * 28, 186, 20, 16, highlight_colour(i));
        if (i == settings.highlight) draw_frame(136 + i * 28, 186, 20, 16, 2, theme->ink);
    }
    for (int i = 0; i < TEXTS; i++) {
        draw_rect(136 + i * 28, 218, 20, 16, text_colour(i));
        if (i == settings.text) draw_frame(136 + i * 28 - 2, 216, 24, 20, 2, theme->highlight);
    }
    draw_text(448, 199, .8f, theme->ink, ALIGN_RIGHT, highlight_name(settings.highlight));
    draw_text(448, 231, .8f, theme->ink, ALIGN_RIGHT, text_name(settings.text));
    draw_text(LEFT, 262, .7f, theme->ink, ALIGN_LEFT, "Left / Right  Change      O  Done");
    gfx_end();
}

static void settings_screen(void) {
    int *values[SET_ROWS] = { &settings.style, &settings.background, &settings.highlight, &settings.text,
                              &settings.sounds, &settings.autoplay, &settings.clips };
    static const int counts[SET_ROWS] = { STYLES, BACKGROUNDS, HIGHLIGHTS, TEXTS, 2, 2, CLIPS };
    unsigned before = ~0u;
    int row = 0, old_style = settings.style;

    for (int i = 0; i < STYLES; i++) styles[i]->load();
    while (running) {
        unsigned pressed = new_buttons(&before);
        if (pressed & (PSP_CTRL_CIRCLE | PSP_CTRL_START)) break;
        menu_move(pressed, &row, SET_ROWS);
        int step = !!(pressed & (PSP_CTRL_RIGHT | PSP_CTRL_CROSS)) - !!(pressed & PSP_CTRL_LEFT);
        *values[row] = (*values[row] + step + counts[row]) % counts[row];
        settings_apply();
        if (step) sound_play(SOUND_MOVE);
        draw_settings(row);
    }
    sound_play(SOUND_BACK);
    settings_save();
    if (settings.style != old_style) {
        stop_loading();
        style()->open();
        start_loading();
    }
}

static int start_game(Game *g, int use_eboot) {
    video_want(-1);
    if (!style()->launch(g)) return 0;
    stop_loading();
    music_hold();

    unsigned started = g->started;
    unsigned long long last = g->last;
    history_started(g);
    history_save();
    playtime_begin(g);
    int error = game_launch(g, use_eboot);

    /* Still here, so it did not start. */
    playtime_cancel();
    g->started = started;
    g->last = last;
    history_save();
    music_release();
    start_loading();
    return error;
}

static void details_screen(Game *g) {
    static char text[1024];
    unsigned before = ~0u;
    int error = 0;

    game_describe(g, text, sizeof(text));
    while (running) {
        unsigned pressed = new_buttons(&before);
        if (pressed & PSP_CTRL_CIRCLE) {
            sound_play(SOUND_BACK);
            return;
        }
        if (pressed & (PSP_CTRL_CROSS | PSP_CTRL_TRIANGLE)) {
            error = start_game(g, pressed & PSP_CTRL_TRIANGLE);
            before = ~0u;
        }
        draw_details(g, text, error);
    }
}

int main(int argc, char *argv[]) {
    int error = 0, held = 0;
    unsigned before = ~0u;      /* ignore the press that opened the app */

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
    settings_load();
    sound_start();
    style()->load();
    for (int i = 0; i < 2; i++) {
        gfx_begin(theme->paper);
        style()->draw_loading();
        gfx_end();
    }
    playtime_finish();
    find_games(self);
    start_loading();
    if (settings.autoplay && track_count)
        music_play(settings.shuffle ? sceKernelGetSystemTimeLow() / 7 % track_count : 0, 0);

    while (running) {
        unsigned last = before, pressed = new_buttons(&before), move = pressed;

        /* Holding a direction repeats, and speeds up after a while. */
        held = before && before == last ? held + 1 : 0;
        if (held > 18 && held % (held > 90 ? 3 : 7) == 0) move |= before;

        if (pressed) error = 0;
        if ((before & SHOULDERS) == SHOULDERS && (last & SHOULDERS) != SHOULDERS) gfx_toggle_speed();
        if (pressed & PSP_CTRL_SELECT) next_background();
        if (pressed & PSP_CTRL_START) {
            sound_play(SOUND_CHOOSE);
            video_want(-1);
            Game *g = style()->game();
            int item = menu();
            if (item == MENU_USB) usb_screen(self, argc > 0 ? argv[0] : self);
            if (item == MENU_SPEED) gfx_toggle_speed();
            if (item == MENU_SETTINGS) settings_screen();
            if (item == MENU_CPU && g) speed_screen(g);
            if (item == MENU_DETAILS && g) details_screen(g);
            if (item == MENU_PSP) psp_menu_screen(starts_itself);
            before = ~0u;
            continue;
        }
        int chosen = style()->update(pressed, move);
        if (chosen == DO_PLAY) error = start_game(style()->game(), 0);
        if (chosen == DO_SPEED) {
            sound_play(SOUND_CHOOSE);
            video_want(-1);
            speed_screen(style()->game());
        }
        if (chosen) {
            before = ~0u;   /* ignore buttons still held from there */
        }

        const Game *g = style()->game();
        video_want(g ? g - games : -1);
        gfx_begin(theme->paper);
        style()->draw(error);
        gfx_end();
    }

    stop_loading();
    music_hold();
    gfx_shutdown();
    sceKernelExitGame();
    return 0;
}
