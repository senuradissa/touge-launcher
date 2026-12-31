#include <math.h>
#include <pspctrl.h>
#include <pspiofilemgr.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "sound.h"
#include "speed.h"
#include "ui.h"

#define ARK "ms0:/PSP/SAVEDATA/ARK_01234/"
#define FILE_NOW ARK "SETTINGS.TXT"
#define FILE_NEW ARK "SETTINGS.NEW"
#define FILE_OLD ARK "SETTINGS.OLD"
#define MAX_FILE (256 * 1024)
#define CLOCK "cpuclock:"

/* What ARK knows a game by: the code on its disc, or else its path. */
static const char *name_for_ark(const Game *g) {
    return g->kind != GAME_HOMEBREW && g->code[0] ? g->code : g->path;
}

int speed_can_change(const Game *g) {
    /* A comma would end the name in ARK's file. */
    return g->kind != GAME_PS1 && !strchr(name_for_ark(g), ',');
}

/* The whole file with a zero after it, or NULL. The caller frees it. */
static char *read_file(const char *path, int *size) {
    SceUID fd = sceIoOpen(path, PSP_O_RDONLY, 0777);
    char *text = NULL;

    if (fd < 0) return NULL;
    *size = sceIoLseek32(fd, 0, PSP_SEEK_END);
    sceIoLseek32(fd, 0, PSP_SEEK_SET);
    if (*size >= 0 && *size <= MAX_FILE) text = malloc(*size + 1);
    if (text && sceIoRead(fd, text, *size) != *size) {
        free(text);
        text = NULL;
    }
    if (text) text[*size] = 0;
    sceIoClose(fd);
    return text;
}

/* Copies one part of a line, without the spaces around it. */
static const char *part(const char *from, const char *end, char *out, int size) {
    const char *stop = from;
    while (stop < end && *stop != ',') stop++;
    const char *a = from, *b = stop;
    while (a < b && *a == ' ') a++;
    while (b > a && (b[-1] == ' ' || b[-1] == '\r' || b[-1] == '\t')) b--;
    snprintf(out, size, "%.*s", (int)(b - a), a);
    return stop < end ? stop + 1 : NULL;
}

/* Reads "who, cpuclock:333, on". Returns 0 for any other line. */
static int clock_line(const char *line, int length, char who[256], int *mhz) {
    const char *end = line + length;
    char what[32], state[16];

    if (!length || *line == '#' || *line == ';' || !strncmp(line, "//", 2)) return 0;
    if (!(line = part(line, end, who, 256))) return 0;
    if (!(line = part(line, end, what, sizeof(what)))) return 0;
    part(line, end, state, sizeof(state));
    if (strncasecmp(what, CLOCK, strlen(CLOCK)) != 0) return 0;
    int on = !strcasecmp(state, "on") || !strcmp(state, "1") || !strcasecmp(state, "true") ||
             !strcasecmp(state, "enabled");
    *mhz = on ? atoi(what + strlen(CLOCK)) : 0;
    return 1;
}

void speeds_load(void) {
    char who[256];
    int size, mhz;
    char *text = read_file(FILE_NOW, &size);

    for (int i = 0; i < game_count; i++) games[i].mhz = 0;
    if (!text) return;
    for (const char *line = text; *line;) {
        int length = strcspn(line, "\n");
        if (clock_line(line, length, who, &mhz))
            for (int i = 0; i < game_count; i++)
                if (speed_can_change(&games[i]) && !strcasecmp(name_for_ark(&games[i]), who))
                    games[i].mhz = mhz;
        line += length + (line[length] == '\n');
    }
    free(text);
}

static int write_file(const char *path, const char *text, int size) {
    SceUID fd = sceIoOpen(path, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (fd < 0) return -1;
    int ok = sceIoWrite(fd, text, size) == size;
    if (sceIoClose(fd) < 0 || !ok) return -1;

    int got;
    char *check = read_file(path, &got);
    ok = check && got == size && !memcmp(check, text, size);
    free(check);
    return ok ? 0 : -1;
}

/* This file also holds ARK's own settings, such as starting this launcher. So
 * all other lines stay as they are, the new file is checked before it is used,
 * and the one before it is kept as SETTINGS.OLD. */
int speed_save(Game *g, int mhz) {
    char who[256];
    int size, old, n = 0;
    const char *name = name_for_ark(g);
    char *text = read_file(FILE_NOW, &size);

    /* Making a new file would hide settings ARK keeps in the PSP itself. */
    if (!text) return SPEED_NO_FILE;
    char *out = malloc(size + 320);
    if (!out) {
        free(text);
        return SPEED_FAILED;
    }
    for (const char *line = text; line < text + size;) {
        int length = strcspn(line, "\n");
        int whole = length + (line[length] == '\n');
        if (!whole) whole = 1;      /* a stray zero */
        if (!clock_line(line, length, who, &old) || strcasecmp(who, name) != 0) {
            memcpy(out + n, line, whole);
            n += whole;
        }
        line += whole;
    }
    if (mhz) {
        if (n && out[n - 1] != '\n') out[n++] = '\n';
        n += snprintf(out + n, 300, "%s, " CLOCK "%d, on\n", name, mhz);
    }

    int error = write_file(FILE_NEW, out, n);
    free(text);
    free(out);
    if (error < 0) {
        sceIoRemove(FILE_NEW);
        return SPEED_FAILED;
    }
    sceIoRemove(FILE_OLD);
    if (sceIoRename(FILE_NOW, FILE_OLD) < 0) {
        sceIoRemove(FILE_NEW);
        return SPEED_FAILED;
    }
    if (sceIoRename(FILE_NEW, FILE_NOW) < 0) {
        sceIoRename(FILE_OLD, FILE_NOW);
        return SPEED_FAILED;
    }
    /* Two copies of a game share their disc code, and so their speed. */
    for (int i = 0; i < game_count; i++)
        if (speed_can_change(&games[i]) && !strcasecmp(name_for_ark(&games[i]), name)) games[i].mhz = mhz;
    return SPEED_SAVED;
}

#define DIAL_X 122      /* the middle of the rev counter */
#define DIAL_Y 146
#define LIST_X 240

static const struct { int mhz; const char *name, *about; } choices[] = {
    { 0, "Auto", "The game chooses" },
    { 133, "133 MHz", "Saves battery, for light games" },
    { 222, "222 MHz", "The usual speed" },
    { 333, "333 MHz", "Full speed, uses more battery" },
};
#define CHOICES 4

/* The dial goes from 0 to 400 over 270 degrees. */
static void draw_needle(float mhz) {
    float turn = (135 + 270 * mhz / 400) * (3.14159265f / 180), c = cosf(turn), s = sinf(turn);
    const float x = DIAL_X, y = DIAL_Y;
    float needle[8] = { x - 16 * c - 3 * s, y - 16 * s + 3 * c, x + 70 * c - .8f * s, y + 70 * s + .8f * c,
                        x + 70 * c + .8f * s, y + 70 * s - .8f * c, x - 16 * c + 3 * s, y - 16 * s - 3 * c };
    draw_quad(needle, RGB(0xFF4A3D));
}

void speed_screen(Game *g) {
    unsigned before = ~0u;
    int at = 0, result = SPEED_SAVED, can = speed_can_change(g);
    float needle = 0, moving = 0, time = 0;
    Image dial = { 0 };

    image_load(&dial, "assets/dial.png");
    for (int i = 0; i < CHOICES; i++)
        if (choices[i].mhz == g->mhz) at = i;

    while (running) {
        unsigned pressed = new_buttons(&before);
        if (pressed & (PSP_CTRL_CIRCLE | PSP_CTRL_START)) {
            sound_play(SOUND_BACK);
            break;
        }
        if (can) {
            if (pressed & (PSP_CTRL_UP | PSP_CTRL_DOWN)) result = SPEED_SAVED;
            menu_move(pressed, &at, CHOICES);
            if (pressed & PSP_CTRL_CROSS) {
                result = choices[at].mhz == g->mhz ? SPEED_SAVED : speed_save(g, choices[at].mhz);
                if (result == SPEED_SAVED) {
                    sound_play(SOUND_CHOOSE);
                    break;
                }
            }
        }

        /* The needle swings past its mark a little, and sways when the game chooses. */
        time += 1 / 60.0f;
        float target = can && choices[at].mhz ? choices[at].mhz : 277 + 40 * sinf(time * 1.6f);
        moving = (moving + (target - needle) * .03f) * .84f;
        needle = clamp(needle + moving, 0, 400);

        gfx_begin(theme->paper);
        draw_text_sliding(32, 34, 416, 1.0f, theme->ink, g->title);
        if (dial.pixels) draw_image(&dial, DIAL_X - 90, DIAL_Y - 90);
        draw_needle(needle);
        draw_text(DIAL_X, DIAL_Y + 70, .8f, RGB(0xFFFFFF), ALIGN_CENTER,
                  can && at ? choices[at].name : "Auto");
        if (can) {
            for (int i = 0; i < CHOICES; i++) {
                int y = 58 + i * 42;
                if (i == at) draw_rect(LIST_X, y, SCREEN_W - LIST_X, 42, theme->highlight);
                draw_text(LIST_X + 14, y + 18, .85f, i == at ? theme->on_highlight : theme->ink, ALIGN_LEFT,
                          choices[i].name);
                draw_text(LIST_X + 14, y + 34, .65f, i == at ? theme->on_highlight : theme->grey, ALIGN_LEFT,
                          choices[i].about);
                if (choices[i].mhz == g->mhz)
                    draw_text(464, y + 18, .65f, i == at ? theme->on_highlight : theme->grey, ALIGN_RIGHT, "Now");
            }
        } else {
            draw_text(LIST_X + 14, 130, .75f, theme->ink, ALIGN_LEFT, "The speed of this");
            draw_text(LIST_X + 14, 150, .75f, theme->ink, ALIGN_LEFT, "game can't be changed.");
        }
        if (result == SPEED_NO_FILE)
            draw_text(LIST_X, 243, .6f, theme->red, ALIGN_LEFT, "Save any setting in ARK's menu first");
        if (result == SPEED_FAILED)
            draw_text(LIST_X, 243, .6f, theme->red, ALIGN_LEFT, "Could not save. Nothing was changed");
        draw_text(LIST_X, 262, .7f, theme->ink, ALIGN_LEFT, can ? "×  Use this      ○  Back" : "○  Back");
        gfx_end();
    }
    free(dial.pixels);
}
