#include <pspctrl.h>
#include <stdio.h>

#include "music.h"
#include "music_tab.h"
#include "sound.h"
#include "ui.h"

#define ROW_H 22

static int selected;

void music_tab_update(unsigned pressed, unsigned move) {
    int old = selected;

    if ((move & PSP_CTRL_UP) && selected > 0) selected--;
    if ((move & PSP_CTRL_DOWN)) selected++;
    if (selected >= track_count) selected = track_count ? track_count - 1 : 0;
    if (selected != old) sound_play(SOUND_MOVE);

    if (pressed & PSP_CTRL_SQUARE) {
        settings.shuffle = !settings.shuffle;
        settings_save();
        sound_play(SOUND_CHOOSE);
    }
    if (!track_count) return;
    if (pressed & PSP_CTRL_CROSS) {
        if (selected == music_track()) music_pause();
        else music_play(selected);
    }
    int skip = !!(pressed & PSP_CTRL_RIGHT) - !!(pressed & PSP_CTRL_LEFT);
    if (skip && music_track() >= 0) {
        music_skip(skip);
        selected = music_track() >= 0 ? music_track() : selected;
    }
}

void music_tab_draw(int x, int y, int w, int rows, int playing_w) {
    int playing = music_track();

    if (!track_count) {
        draw_text(x, y + 18, .8f, theme->ink, ALIGN_LEFT, "No music yet");
        draw_text(x, y + 40, .7f, theme->grey, ALIGN_LEFT,
                  "Copy MP3 files to the MUSIC folder on the Memory Stick.");
        return;
    }

    int first = selected - rows / 2;
    if (first > track_count - rows) first = track_count - rows;
    if (first < 0) first = 0;
    for (int i = first; i < track_count && i < first + rows; i++) {
        int top = y + (i - first) * ROW_H;
        u32 ink = i == selected ? theme->on_highlight : tracks[i].unplayable ? theme->grey : theme->ink;
        if (i == selected) draw_rect(x - 6, top, w + 12, ROW_H, theme->highlight);
        draw_text_in(x, top + 16, w - 90, .75f, ink, tracks[i].name);
        const char *note = tracks[i].unplayable ? "Can't play" : i != playing ? NULL
                           : music_paused() ? "Paused" : "Playing";
        if (note) draw_text(x + w, top + 16, .65f, ink, ALIGN_RIGHT, note);
    }

    int below = y + rows * ROW_H;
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
    return track_count > 1 ? (float)selected / (track_count - 1) : 0;
}
