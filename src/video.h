#ifndef VIDEO_H
#define VIDEO_H

#include "gfx.h"

/* Plays the short video in a game's icon, and its sound when no music plays. */

/* The selected game, or -1. Its clip starts after a moment. */
void video_want(int game);

/* The picture to show instead of the game's icon, or NULL. */
const Image *video_frame(int game);

/* Stopping closes every file; starting allows clips again. */
void video_start(void);
void video_stop(void);

/* For the PSP going to sleep (1) and waking up (0). */
void video_sleep(int asleep);

#endif
