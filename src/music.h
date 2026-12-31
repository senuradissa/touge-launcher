#ifndef MUSIC_H
#define MUSIC_H

/* Plays the MP3 files in the Memory Stick's MUSIC folder. */
#define MAX_TRACKS 300

typedef struct {
    char path[256];
    char name[96];      /* the file's name without .mp3 */
    int unplayable;     /* tried, and it did not work */
} Track;

extern Track tracks[MAX_TRACKS];
extern int track_count;

/* Looks for tracks. Music must be held or not started yet. */
void music_scan(void);

void music_play(int track);
void music_pause(void);             /* or carries on */
void music_skip(int step);          /* to the next or previous track */

int music_track(void);              /* the one playing or paused, or -1 */
int music_paused(void);
int music_seconds(void);
float music_progress(void);         /* 0 to 1 */

/* Turns the volume down to nothing, or back up. */
void music_fade(int down, float seconds);

/* Closes the file, so the Memory Stick can be handed over, and goes on from the
 * same place afterwards. */
void music_hold(void);
void music_release(void);

#endif
