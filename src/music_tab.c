#include <pspctrl.h>
#include <stdio.h>

#include "music.h"
#include "music_tab.h"
#include "sound.h"
#include "ui.h"

#define ROW_H 18

static int inside = -1;     /* the open folder, or -1 for the list of folders */
static int selected;        /* a place in the open list */

/* Without folders there is only one list to show. The first folder is all songs. */
static int has_folders(void) {
    return folder_count > 2;
}

static int rows_in_list(void) {
    return inside < 0 ? folder_count : folders[inside].count;
}

static void check_lists(void) {
    static int scans = -1;

    if (scans == music_scans) return;
    scans = music_scans;
    inside = has_folders() ? -1 : 0;
    selected = 0;
}

/* Selects the playing track if this folder is where it plays from. */
static void find_playing(void) {
    if (inside >= 0 && music_track() >= 0 && music_folder() == inside)
        selected = music_track() - folders[inside].first;
}

void music_tab_update(unsigned pressed, unsigned move) {
    check_lists();
    int old = selected;

    if ((move & PSP_CTRL_UP) && selected > 0) selected--;
    if ((move & PSP_CTRL_DOWN) && selected < rows_in_list() - 1) selected++;
    if (selected != old) sound_play(SOUND_MOVE);

    if (pressed & PSP_CTRL_SQUARE) {
        settings.shuffle = !settings.shuffle;
        settings_save();
        sound_play(SOUND_CHOOSE);
    }
    if (!track_count) return;
    if ((pressed & PSP_CTRL_CIRCLE) && inside >= 0 && has_folders()) {
        selected = inside;
        inside = -1;
        sound_play(SOUND_BACK);
    } else if ((pressed & PSP_CTRL_CROSS) && inside < 0) {
        inside = selected;
        selected = 0;
        find_playing();
        sound_play(SOUND_CHOOSE);
    } else if (pressed & PSP_CTRL_CROSS) {
        int track = folders[inside].first + selected;
        if (track == music_track() && inside == music_folder()) music_pause();
        else music_play(track, inside);
    }
    int skip = !!(pressed & PSP_CTRL_RIGHT) - !!(pressed & PSP_CTRL_LEFT);
    if (skip && music_track() >= 0) {
        music_skip(skip);
        find_playing();
    }
}

static void draw_row(int x, int top, int w, int here, int faint, const char *name, const char *note) {
    u32 ink = here ? theme->on_highlight : faint ? theme->grey : theme->ink;

    if (here) draw_rect(x - 6, top, w + 12, ROW_H, theme->highlight);
    draw_text_in(x, top + 14, w - 80, .7f, ink, name);
    if (note) draw_text(x + w, top + 14, .6f, ink, ALIGN_RIGHT, note);
}

void music_tab_draw(int x, int y, int w, int rows, int playing_w) {
    int playing = music_track(), below = y + rows * ROW_H;
    const char *state = music_paused() ? "Paused" : "Playing";

    check_lists();
    if (!track_count) {
        draw_text(x, y + 18, .8f, theme->ink, ALIGN_LEFT, "No music yet");
        draw_text(x, y + 40, .7f, theme->grey, ALIGN_LEFT,
                  "Copy MP3 files to the MUSIC folder on the Memory Stick.");
        return;
    }

    if (inside >= 0 && has_folders()) {
        draw_text_in(x, y + 13, w - 80, .65f, theme->grey, folders[inside].name);
        draw_text(x + w, y + 13, .65f, theme->grey, ALIGN_RIGHT, "○  Folders");
        y += ROW_H;
        rows--;
    }
    int count = rows_in_list(), first = selected - rows / 2;
    if (first > count - rows) first = count - rows;
    if (first < 0) first = 0;
    for (int i = first; i < count && i < first + rows; i++) {
        int top = y + (i - first) * ROW_H;
        if (inside < 0) {
            char songs[16];
            snprintf(songs, sizeof(songs), folders[i].count == 1 ? "%d song" : "%d songs", folders[i].count);
            draw_row(x, top, w, i == selected, 0, folders[i].name,
                     playing >= 0 && music_folder() == i ? state : songs);
        } else {
            const Track *t = &tracks[folders[inside].first + i];
            draw_row(x, top, w, i == selected, t->unplayable, t->name,
                     t->unplayable ? "Can't play" : t == &tracks[playing] && playing >= 0 ? state : NULL);
        }
    }

    if (playing < 0) return;
    int seconds = music_seconds();
    char text[24];
    snprintf(text, sizeof(text), "%d:%02d", seconds / 60, seconds % 60);
    draw_rect(x, below + 5, playing_w, 2, theme->tile);
    draw_rect(x, below + 5, (int)(playing_w * music_progress()), 2, theme->highlight);
    draw_text_sliding(x, below + 23, playing_w - 44, .8f, theme->ink, tracks[playing].name);
    draw_text(x + playing_w, below + 23, .7f, theme->grey, ALIGN_RIGHT, text);
}

float music_tab_at(void) {
    return rows_in_list() > 1 ? (float)selected / (rows_in_list() - 1) : 0;
}
