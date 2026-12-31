/* The Shelf style: a row of games over the selected game's own artwork, and a
 * library with everything in lists. */
#include <math.h>
#include <pspctrl.h>
#include <pspiofilemgr.h>
#include <psppower.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "backdrop.h"
#include "history.h"
#include "icons.h"
#include "music.h"
#include "music_tab.h"
#include "playtime.h"
#include "sound.h"
#include "ui.h"

#define LEFT 20
#define SHELF_BOTTOM 226
#define SMALL_W 96
#define SMALL_H 53
#define GAP 8
#define EDGE 3

#define SIDE_W 110
#define LIST_X SIDE_W
#define LIST_W 200
#define LIST_Y 13
#define ROW_H 41
#define ROWS 6
#define ABOUT_X 324

/* PS1 games have no list of their own, and are under Recent and All. */
enum { RECENT, ALL, FAVOURITES, PSP_GAMES, APPS, MUSIC };
static const char *group_names[] = { "Recent", "All", "Favourites", "PSP", "Apps", "Music" };
static const int tabs[] = { RECENT, PSP_GAMES, APPS, MUSIC };
static const int categories[] = { ALL, FAVOURITES, PSP_GAMES, APPS };
#define TABS 4
#define CATEGORIES 4

static int in_library, tab, category;
static int counts[CATEGORIES];
static int list[MAX_GAMES];     /* places in games[], in the order shown */
static int count, selected;
static float at;                /* where the shelf has scrolled to */

static int belongs(const Game *g, int group) {
    switch (group) {
    case FAVOURITES: return g->favourite;
    case PSP_GAMES: return g->kind == GAME_DISC || g->kind == GAME_STORE;
    case APPS: return g->kind == GAME_HOMEBREW;
    case MUSIC: return 0;
    default: return 1;
    }
}

static int by_title(const void *a, const void *b) {
    int x = *(const int *)a, y = *(const int *)b;
    int order = strcasecmp(games[x].title, games[y].title);
    return order ? order : x - y;
}

static int by_last_played(const void *a, const void *b) {
    const Game *x = &games[*(const int *)a], *y = &games[*(const int *)b];
    if (x->last != y->last) return x->last < y->last ? 1 : -1;
    return x < y ? -1 : x > y;      /* games before apps, by title */
}

/* Fills the list for the current tab or category. Keeps the game selected if it
 * is in there, else goes to place. */
static void fill(int game, int place) {
    int group = in_library ? categories[category] : tabs[tab];

    icons_order(list, 0);
    count = 0;
    for (int i = 0; i < game_count; i++)
        if (belongs(&games[i], group)) list[count++] = i;
    qsort(list, count, sizeof(int), group == RECENT ? by_last_played : by_title);

    for (int c = 0; c < CATEGORIES; c++) {
        counts[c] = 0;
        for (int i = 0; i < game_count; i++) counts[c] += belongs(&games[i], categories[c]);
    }

    selected = place < count ? place : count ? count - 1 : 0;
    for (int i = 0; i < count; i++)
        if (list[i] == game) selected = i;
    at = selected;
    icons_order(list, count);
    icons_focus(selected);
    backdrop_want(count ? list[selected] : -1);
}

static int in_music(void) {
    return !in_library && tabs[tab] == MUSIC;
}

static int current(void) {
    return count ? list[selected] : -1;
}

static void load(void) {
}

static void open(void) {
    in_library = tab = category = 0;
    fill(-1, 0);
}

static Game *selected_game(void) {
    return count ? &games[list[selected]] : NULL;
}

static int update(unsigned pressed, unsigned move) {
    int turn = !!(pressed & PSP_CTRL_RTRIGGER) - !!(pressed & PSP_CTRL_LTRIGGER);
    unsigned back = in_library ? PSP_CTRL_UP : PSP_CTRL_LEFT;
    unsigned on = in_library ? PSP_CTRL_DOWN : PSP_CTRL_RIGHT;

    if (turn) {
        if (in_library) category = (category + turn + CATEGORIES) % CATEGORIES;
        else tab = (tab + turn + TABS) % TABS;
        fill(-1, 0);
        sound_play(SOUND_MOVE);
    }
    int old = selected;
    if (!in_library && (pressed & PSP_CTRL_TRIANGLE)) {
        in_library = 1;
        category = 0;
        fill(current(), 0);
        sound_play(SOUND_CHOOSE);
        return DO_NOTHING;
    } else if (in_library && (pressed & PSP_CTRL_CIRCLE)) {
        in_library = 0;
        tab = 0;
        fill(current(), 0);
        old = selected;
        sound_play(SOUND_BACK);
    } else if (in_library && (pressed & PSP_CTRL_SQUARE) && count) {
        Game *g = selected_game();
        g->favourite = !g->favourite;
        history_save();
        fill(current(), selected);
        old = selected;
        sound_play(SOUND_CHOOSE);
    } else if (in_music()) {
        if (!turn) music_tab_update(pressed, move);
        return DO_NOTHING;
    }

    if ((move & back) && selected > 0) selected--;
    if ((move & on) && selected < count - 1) selected++;
    if (selected != old) sound_play(SOUND_MOVE);
    icons_focus(selected);
    backdrop_want(current());
    at += (selected - at) * .2f;
    if (fabsf(selected - at) < .002f) at = selected;
    if (!count) return DO_NOTHING;
    if (pressed & PSP_CTRL_CROSS) return DO_PLAY;
    return !in_library && (pressed & PSP_CTRL_SQUARE) ? DO_SPEED : DO_NOTHING;
}

static void draw_status(void) {
    char clock[8];
    int charge = scePowerGetBatteryLifePercent();

    clock_text(clock);
    draw_text(432, 23, .8f, theme->ink, ALIGN_RIGHT, clock);
    draw_rect(440, 12, 18, 11, theme->ink);
    draw_rect(441, 13, 16, 9, theme->paper);
    draw_rect(458, 15, 2, 5, theme->ink);
    draw_rect(442, 14, (int)(14 * clamp(charge / 100.0f, 0, 1) + .5f), 7,
              charge >= 0 && charge <= 15 ? theme->red : theme->ink);
}

static void draw_error(float x, float y, int error) {
    char text[48];
    snprintf(text, sizeof(text), "Could not start. Error %08X", error);
    draw_text(x, y, .7f, theme->red, ALIGN_LEFT, text);
}

static void draw_home(int error) {
    float x = LEFT;

    if (!in_music()) backdrop_draw(SCREEN_H);
    for (int i = 0; i < TABS; i++) {
        float end = draw_text(x, 23, .8f, theme->ink, ALIGN_LEFT, group_names[tabs[i]]);
        if (i == tab) draw_rect((int)x, 28, (int)(end - x), 2, theme->highlight);
        x = end + 16;
    }
    draw_status();

    if (in_music()) {
        music_tab_draw(LEFT, 42, 440, 9, 440);
        draw_text(LEFT, 258, .7f, theme->ink, ALIGN_LEFT, settings.shuffle
                  ? "×  Open / Play / Pause      ← →  Skip      □  Shuffle is on"
                  : "×  Open / Play / Pause      ← →  Skip      □  Shuffle is off");
        return;
    }
    if (count) {
        const Game *g = selected_game();
        char last[64], about[40], played[24], text[136];
        draw_text_sliding(LEFT, 84, 440, 1.5f, theme->ink, g->title);
        history_text(g, last, sizeof(last));
        about_text(g, about, sizeof(about));
        playtime_text(g, played, sizeof(played));
        snprintf(text, sizeof(text), "%s. %s%s%s", about, last, played[0] ? ". " : "", played);
        if (error) draw_error(LEFT, 106, error);
        else draw_text(LEFT, 106, .75f, theme->ink, ALIGN_LEFT, text);
    } else {
        draw_text(LEFT, 84, .9f, theme->ink, ALIGN_LEFT, "Nothing here yet");
    }

    for (int i = 0; i < count; i++) {
        float d = i - at, big = clamp(1 - fabsf(d), 0, 1);
        float left = d < 0 ? LEFT + d * (SMALL_W + GAP)
                           : LEFT + clamp(d, 0, 1) * (ICON_W + GAP) +
                             clamp(d - 1, 0, MAX_GAMES) * (SMALL_W + GAP);
        int w = (int)(SMALL_W + (ICON_W - SMALL_W) * big + .5f);
        int h = (int)(SMALL_H + (ICON_H - SMALL_H) * big + .5f);
        int gx = (int)floorf(left + .5f);
        if (gx + w <= 0) continue;
        if (gx >= SCREEN_W) break;
        if (i == selected)
            draw_rect(gx - EDGE, SHELF_BOTTOM - h - EDGE, w + 2 * EDGE, h + 2 * EDGE, theme->highlight);
        draw_game(list[i], gx, SHELF_BOTTOM - h, w, h);
    }
    draw_text(LEFT, 258, .7f, theme->ink, ALIGN_LEFT, "×  Play      △  Library      □  CPU speed      START  Menu");
}

static void draw_size(float x, float y, const Game *g) {
    static const Game *last;
    static char text[24];

    if (g != last) {
        SceIoStat stat;
        last = g;
        text[0] = 0;
        if (sceIoGetstat(g->path, &stat) >= 0) {
            float mb = stat.st_size / (1024.0f * 1024.0f);
            if (mb >= 1000) snprintf(text, sizeof(text), "%.1f GB", mb / 1024);
            else snprintf(text, sizeof(text), mb < 10 ? "%.1f MB" : "%.0f MB", mb);
        }
    }
    draw_text(x, y, .65f, theme->grey, ALIGN_LEFT, text);
}

static void draw_library(int error) {
    draw_rect(0, 0, SIDE_W, SCREEN_H, theme->tile);
    draw_text(12, 27, .95f, theme->ink, ALIGN_LEFT, "Library");
    for (int i = 0; i < CATEGORIES; i++) {
        int y = 42 + i * 28;
        char number[8];
        if (i == category) draw_rect(0, y, SIDE_W, 28, theme->paper);
        snprintf(number, sizeof(number), "%d", counts[i]);
        draw_text(12, y + 19, .7f, i == category ? theme->ink : theme->grey, ALIGN_LEFT,
                  group_names[categories[i]]);
        draw_text(SIDE_W - 8, y + 19, .7f, i == category ? theme->ink : theme->grey, ALIGN_RIGHT, number);
    }
    draw_text(12, 258, .6f, theme->grey, ALIGN_LEFT, "L / R  Switch");

    int first = selected - 2 < count - ROWS ? selected - 2 : count - ROWS;
    if (first < 0) first = 0;
    for (int i = first; i < count && i < first + ROWS; i++) {
        const Game *g = &games[list[i]];
        int y = LIST_Y + (i - first) * ROW_H;
        u32 ink = i == selected ? theme->on_highlight : theme->ink;
        if (i == selected) draw_rect(LIST_X, y, LIST_W, ROW_H, theme->highlight);
        draw_game(list[i], LIST_X + 8, y + 4, 58, 32);
        draw_text_in(LIST_X + 74, y + 25, g->favourite ? 100 : 120, .75f, ink, g->title);
        if (g->favourite) draw_text(LIST_X + LIST_W - 6, y + 25, .7f, ink, ALIGN_RIGHT, "★");
    }

    const Game *g = selected_game();
    if (!g) {
        draw_text(LIST_X + 14, 38, .75f, theme->grey, ALIGN_LEFT, "Nothing here yet");
        draw_text(ABOUT_X, 258, .7f, theme->ink, ALIGN_LEFT, "○  Back");
        return;
    }
    char text[64], played[24];
    draw_game(current(), ABOUT_X, LIST_Y, ICON_W, ICON_H);
    draw_text_sliding(ABOUT_X, 115, ICON_W, .95f, theme->ink, g->title);
    about_text(g, text, sizeof(text));
    draw_text(ABOUT_X, 134, .65f, theme->grey, ALIGN_LEFT, text);
    if (g->kind == GAME_DISC) draw_size(ABOUT_X, 150, g);
    snprintf(text, sizeof(text), g->started == 1 ? "Started once" : g->started ? "Started %u times"
             : "Never started", g->started);
    draw_text(ABOUT_X, 166, .65f, theme->grey, ALIGN_LEFT, text);
    playtime_text(g, played, sizeof(played));
    if (played[0]) {
        snprintf(text, sizeof(text), "Played for %s", played);
        draw_text(ABOUT_X, 198, .65f, theme->grey, ALIGN_LEFT, text);
    }
    history_text(g, text, sizeof(text));
    draw_text(ABOUT_X, 182, .65f, theme->grey, ALIGN_LEFT, text);
    if (error) draw_error(ABOUT_X, 216, error);
    draw_text(ABOUT_X, 238, .7f, theme->ink, ALIGN_LEFT, "×  Play      ○  Back");
    draw_text(ABOUT_X, 258, .7f, theme->ink, ALIGN_LEFT,
              g->favourite ? "□  Remove favourite" : "□  Favourite");
}

static void draw(int error) {
    if (in_library) draw_library(error);
    else draw_home(error);
}

static void draw_loading(void) {
    draw_text(LEFT, 84, .9f, theme->grey, ALIGN_LEFT, "Looking for games");
}

/* A short pause on the game's artwork, long enough to change your mind. */
static int launch(const Game *g) {
    unsigned before = ~0u;

    sound_play(SOUND_CHOOSE);
    music_fade(1, .7f);
    for (int i = 0; i < 50; i++) {
        if (!running || (new_buttons(&before) & PSP_CTRL_CIRCLE)) {
            sound_play(SOUND_BACK);
            music_fade(0, .5f);
            return 0;
        }
        gfx_begin(theme->paper);
        backdrop_draw(SCREEN_H);
        draw_text_sliding(LEFT, 124, 440, 1.5f, theme->ink, g->title);
        draw_text(LEFT, 146, .75f, theme->ink, ALIGN_LEFT, "Starting");
        draw_text(LEFT, 258, .7f, theme->ink, ALIGN_LEFT, "○  Back");
        gfx_end();
    }
    for (int i = 0; i < 2; i++) {
        gfx_begin(RGB(0x000000));
        gfx_end();
    }
    return running;
}

static void preview(int x, int y, int w, int h) {
    draw_rect(x, y, w, h, theme->paper);
    draw_rect(x + 10, y + 26, 74, 7, theme->ink);
    draw_rect(x + 8, y + h - 40, 50, 30, theme->highlight);
    draw_rect(x + 10, y + h - 38, 46, 26, theme->tile);
    for (int i = 0; i < 2; i++) draw_rect(x + 64 + i * 39, y + h - 29, 34, 19, theme->tile);
}

const Style shelf_style = { load, open, update, draw, draw_loading, selected_game, launch, preview };
