#include <pspctrl.h>
#include <psprtc.h>
#include <stdio.h>

#include "icons.h"
#include "sound.h"
#include "ui.h"
#include "video.h"

#define SETTINGS "settings.txt"

static const Theme backgrounds[BACKGROUNDS] = {
    { .paper = RGB(0x101418), .grey = RGB(0x9BA1A8), .tile = RGB(0x262D34),
      .line = RGB(0x59626B), .red = RGB(0xFF6A60), .water = RGB(0x69B7E0) },
    { .paper = RGB(0xF4F4F0), .grey = RGB(0x5C5F64), .tile = RGB(0xD5D8D8),
      .line = RGB(0x111111), .red = RGB(0xC41C1B), .water = RGB(0x69B7E0) },
};

/* Each is light enough for dark text on top of it. */
static const struct { const char *name; u32 colour; } highlights[HIGHLIGHTS] = {
    { "Yellow", RGB(0xFFD21F) }, { "Orange", RGB(0xFF9142) }, { "Red", RGB(0xFF6A60) },
    { "Pink", RGB(0xFF85BE) }, { "Purple", RGB(0xB99FFF) }, { "Blue", RGB(0x63B6FF) },
    { "Teal", RGB(0x41D1BF) }, { "Green", RGB(0x93D84E) },
};

/* Every text colour has a light and a dark version, to suit the background. */
static const struct { const char *name; u32 colour[BACKGROUNDS]; } texts[TEXTS] = {
    { "Plain", { RGB(0xE6E7E3), RGB(0x111111) } }, { "Cream", { RGB(0xFFE6BD), RGB(0x4A2E12) } },
    { "Ice", { RGB(0xC4E3FF), RGB(0x14305C) } }, { "Mint", { RGB(0xC4F2D3), RGB(0x123F2A) } },
    { "Rose", { RGB(0xFFD0DC), RGB(0x5A1638) } }, { "Amber", { RGB(0xFFC46B), RGB(0x703600) } },
};

Settings settings = { .sounds = 1, .clips = CLIPS_SOUND };
static Theme now;
const Theme *theme = &now;
volatile int running = 1;

void settings_apply(void) {
    now = backgrounds[settings.background];
    now.ink = text_colour(settings.text);
    now.highlight = highlight_colour(settings.highlight);
    now.on_highlight = RGB(0x15171A);
}

static int within(int v, int count) {
    return v >= 0 && v < count ? v : 0;
}

void settings_load(void) {
    char line[48];
    FILE *f = fopen(SETTINGS, "r");

    while (f && fgets(line, sizeof(line), f)) {
        int n;
        if (sscanf(line, "style=%d", &n) == 1) settings.style = within(n, STYLES);
        else if (sscanf(line, "background=%d", &n) == 1) settings.background = within(n, BACKGROUNDS);
        else if (sscanf(line, "highlight=%d", &n) == 1) settings.highlight = within(n, HIGHLIGHTS);
        else if (sscanf(line, "text=%d", &n) == 1) settings.text = within(n, TEXTS);
        else if (sscanf(line, "sounds=%d", &n) == 1) settings.sounds = !!n;
        else if (sscanf(line, "autoplay=%d", &n) == 1) settings.autoplay = !!n;
        else if (sscanf(line, "clips=%d", &n) == 1) settings.clips = within(n, CLIPS);
        else if (sscanf(line, "shuffle=%d", &n) == 1) settings.shuffle = !!n;
    }
    if (f) fclose(f);
    settings_apply();
}

/* If this fails the choices still apply, but are not remembered. */
void settings_save(void) {
    FILE *f = fopen(SETTINGS, "w");
    if (!f) return;
    fprintf(f, "style=%d\nbackground=%d\nhighlight=%d\ntext=%d\n", settings.style,
            settings.background, settings.highlight, settings.text);
    fprintf(f, "sounds=%d\nautoplay=%d\nshuffle=%d\nclips=%d\n", settings.sounds, settings.autoplay,
            settings.shuffle, settings.clips);
    fclose(f);
}

const char *background_name(void) {
    if (settings.background == NIGHT) return "Night";
    return settings.style == STYLE_TOUGE ? "Panda" : "Day";
}

const char *highlight_name(int i) { return highlights[i].name; }
const char *text_name(int i) { return texts[i].name; }
u32 highlight_colour(int i) { return highlights[i].colour; }
u32 text_colour(int i) { return texts[i].colour[settings.background]; }

u32 background_paper(int background) { return backgrounds[background].paper; }

float clamp(float v, float low, float high) {
    return v < low ? low : v > high ? high : v;
}

void clock_text(char out[8]) {
    ScePspDateTime t;
    sceRtcGetCurrentClockLocalTime(&t);
    snprintf(out, 8, "%02u:%02u", t.hour % 24u, t.minute % 60u);
}

void about_text(const Game *g, char *out, int size) {
    if (g->mhz) snprintf(out, size, "%s, %d MHz", game_kind_name(g->kind), g->mhz);
    else snprintf(out, size, "%s", game_kind_name(g->kind));
}

void draw_game(int game, int x, int y, int w, int h) {
    int missing;
    const Image *clip = video_frame(game), *icon = clip ? clip : icons_get(game, &missing);

    if (icon) {
        draw_scaled(icon, x, y, w, h);
        return;
    }
    draw_rect(x, y, w, h, theme->tile);
    if (missing && w > 70 && x >= 0)
        draw_text_in(x + 5, y + h / 2 + 4, w - 10, .6f, theme->grey, games[game].title);
}

/* Buttons newly pressed since the last call. */
unsigned new_buttons(unsigned *before) {
    SceCtrlData pad;
    sceCtrlPeekBufferPositive(&pad, 1);
    unsigned pressed = pad.Buttons & ~*before;
    *before = pad.Buttons;
    return pressed;
}

void menu_move(unsigned pressed, int *at, int count) {
    int step = !!(pressed & PSP_CTRL_DOWN) - !!(pressed & PSP_CTRL_UP);
    if (!step) return;
    *at = (*at + step + count) % count;
    sound_play(SOUND_MOVE);
}
