/* The Touge style: a mountain road, with the car driving along as you choose. */
#include <math.h>
#include <pspctrl.h>
#include <psppower.h>
#include <stdio.h>

#include "backdrop.h"
#include "downhill.h"
#include "icons.h"
#include "music_tab.h"
#include "sound.h"
#include "ui.h"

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

static Image car, wheel, road, sign, cup;

typedef struct {
    const char *name;
    int first, count;
    int selected;       /* within the section */
    float at;           /* where the shelf has scrolled to */
} Section;

/* Music has no games in it, and is drawn by music_tab. */
enum { GAMES, APPS, MUSIC, SECTIONS };
static Section sections[SECTIONS] = { { .name = "Games" }, { .name = "Apps" }, { .name = "Music" } };
static int current;

static void load(void) {
    if (!car.pixels) image_load(&car, "assets/car.png");
    if (!wheel.pixels) image_load(&wheel, "assets/wheel.png");
    if (!road.pixels) image_load(&road, "assets/road.png");
    if (!sign.pixels) image_load(&sign, "assets/sign.png");
    if (!cup.pixels) image_load(&cup, "assets/cup.png");
}

/* Splits the list into games and apps. */
static void open(void) {
    sections[0].count = 0;
    while (sections[0].count < game_count && games[sections[0].count].kind != GAME_HOMEBREW)
        sections[0].count++;
    sections[1].first = sections[0].count;
    sections[1].count = game_count - sections[0].count;
    for (int i = 0; i < 2; i++) sections[i].selected = sections[i].at = 0;
    current = !sections[0].count && sections[1].count;
    icons_order(NULL, game_count);
    icons_focus(sections[current].first);
    backdrop_want(game_count ? sections[current].first : -1);
    downhill_load(&wheel);
}

static Game *selected_game(void) {
    Section *s = &sections[current];
    return s->count ? &games[s->first + s->selected] : NULL;
}

static int update(unsigned pressed, unsigned move) {
    int turn = !!(pressed & PSP_CTRL_RTRIGGER) - !!(pressed & PSP_CTRL_LTRIGGER);
    if (turn) {
        current = (current + turn + SECTIONS) % SECTIONS;
        sound_play(SOUND_MOVE);
    }

    Section *s = &sections[current];
    if (current == MUSIC) {
        if (!turn) music_tab_update(pressed, move);
        s->at += (music_tab_at() - s->at) * .18f;
        return DO_NOTHING;
    }
    int old = s->selected;
    if ((move & PSP_CTRL_LEFT) && s->selected > 0) s->selected--;
    if ((move & PSP_CTRL_RIGHT) && s->selected < s->count - 1) s->selected++;
    if (s->selected != old) sound_play(SOUND_MOVE);
    icons_focus(s->first + s->selected);
    backdrop_want(s->count ? s->first + s->selected : -1);
    s->at += (s->selected - s->at) * .18f;
    if (fabsf(s->selected - s->at) < .002f) s->at = s->selected;
    if (!s->count) return DO_NOTHING;
    return pressed & PSP_CTRL_CROSS ? DO_PLAY : pressed & PSP_CTRL_SQUARE ? DO_SPEED : DO_NOTHING;
}

static void draw_status(void) {
    char clock[8];

    clock_text(clock);
    draw_text(434, 25, .8f, theme->ink, ALIGN_RIGHT, clock);

    /* The battery is a cup of water. */
    int charge = scePowerGetBatteryLifePercent();
    float full = clamp(charge / 100.0f, 0, 1);
    float top = 28 - 16.5f * full, lean = 1.9f * full;
    float water[8] = { 446.2f - lean, top, 454.8f + lean, top, 454.8f, 28, 446.2f, 28 };
    draw_quad(water, charge >= 0 && charge <= 15 ? theme->red : theme->water);
    draw_tinted(&cup, 442, 9, theme->ink);
}

static void draw(int error) {
    Section *s = &sections[current];

    if (current != MUSIC) backdrop_draw(ROAD_Y);

    float tab_x = SHELF_X;
    for (int i = 0; i < SECTIONS; i++)
        tab_x = draw_text(tab_x, 25, .85f, i == current ? theme->ink : theme->grey, ALIGN_LEFT,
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

    if (current == MUSIC) {
        music_tab_draw(SHELF_X, 36, 416, 5, 312);
    } else if (s->count) {
        const Game *g = &games[s->first + s->selected];
        draw_text_sliding(SHELF_X, 142, 312, 1.1f, theme->ink, g->title);
        if (error) {
            char text[48];
            snprintf(text, sizeof(text), "Could not start. Error %08X", error);
            draw_text(SHELF_X, 158, .65f, theme->red, ALIGN_LEFT, text);
        } else {
            char about[40];
            about_text(g, about, sizeof(about));
            draw_text(SHELF_X, 158, .65f, theme->ink, ALIGN_LEFT, about);
        }
    } else {
        draw_text(SHELF_X, 90, .8f, theme->grey, ALIGN_LEFT,
                  current == APPS ? "No apps in PSP/GAME" : "No games in the ISO or PSP/GAME folders");
    }
    draw_tinted(&sign, 358, 126, theme->ink);

    /* The car drives along as the list scrolls. */
    float along = CAR_TRAVEL * (current == MUSIC ? s->at
                                : s->count > 1 ? clamp(s->at / (s->count - 1), 0, 1) : 0);
    int x = CAR_START + (int)(along + .5f);
    draw_opaque(&road, 0, ROAD_Y, road.h);
    draw_rect(0, ROAD_Y - 1, SCREEN_W, 1, theme->line);
    draw_image(&car, x, CAR_Y);
    draw_sprite(&wheel, x + 275 * 165 / 1280.0f, CAR_Y + 332 * 165 / 1280.0f, 16, 16, along / WHEEL_R, 1);
    draw_sprite(&wheel, x + 1025 * 165 / 1280.0f, CAR_Y + 332 * 165 / 1280.0f, 16, 16, along / WHEEL_R, 1);
}

static void draw_loading(void) {
    draw_opaque(&road, 0, ROAD_Y, road.h);
    draw_tinted(&sign, 358, 126, theme->ink);
    draw_text(SHELF_X, 90, .8f, theme->grey, ALIGN_LEFT, "Looking for games");
}

static int launch(const Game *g) {
    return downhill_play(g->title, &running);
}

static void preview(int x, int y, int w, int h) {
    int road_h = h * 2 / 5;
    draw_rect(x, y, w, h, theme->paper);
    for (int i = 0; i < 3; i++)
        draw_rect(x + 12 + (i ? 52 + (i - 1) * 36 : 0), y + (i ? 30 : 26), i ? 30 : 46, i ? 17 : 25,
                  theme->tile);
    draw_scaled(&road, x, y + h - road_h, w, road_h);
    draw_scaled(&car, x + 14, y + h - 28, 72, 24);
    draw_sprite(&wheel, x + 14 + 15.3f, y + h - 28 + 18.6f, 7, 7, 0, 1);
    draw_sprite(&wheel, x + 14 + 57.2f, y + h - 28 + 18.6f, 7, 7, 0, 1);
}

const Style touge_style = { load, open, update, draw, draw_loading, selected_game, launch, preview };
