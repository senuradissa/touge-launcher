#ifndef MUSIC_H
#define MUSIC_H

/* Plays the MP3 files in the Memory Stick's MUSIC folder. */
#define MAX_TRACKS 4000
#define MAX_FOLDERS 100

typedef struct {
    char *path;         /* the three share one piece of memory */
    char *name;         /* the file's name without .mp3 */
    char *folder;       /* inside MUSIC, or empty */
    int unplayable;     /* tried, and it did not work */
} Track;

extern Track tracks[MAX_TRACKS];
extern int track_count;

/* Tracks are sorted by folder, so each folder is a stretch of them. The first one
 * is everything, and songs outside any folder come last. */
typedef struct { const char *name; int first, count; } Folder;
extern Folder folders[MAX_FOLDERS];
extern int folder_count;
extern int music_scans;     /* goes up when the lists change */

/* Looks for tracks. Music must be held or not started yet. */
void music_scan(void);

/* Plays a track, and then the others in the folder. */
void music_play(int track, int folder);
void music_pause(void);             /* or carries on */
void music_skip(int step);          /* to the next or previous track */

int music_track(void);              /* the one playing or paused, or -1 */
int music_folder(void);             /* the one it was started from */
int music_paused(void);
int music_seconds(void);
float music_progress(void);         /* 0 to 1 */

/* Turns the volume down to nothing, or back up. */
void music_fade(int down, float seconds);

/* Closes the file, so the Memory Stick can be handed over, and goes on from the
 * same place afterwards. */
void music_hold(void);
void music_release(void);

/* For the PSP going to sleep (1) and waking up (0). */
void music_sleep(int asleep);

#endif
