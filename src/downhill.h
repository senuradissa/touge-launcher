#ifndef DOWNHILL_H
#define DOWNHILL_H

#include "gfx.h"

/* Loads the launch animation's pictures on a background thread. */
void downhill_load(const Image *wheel);

/* Waits until the pictures are loaded and their files are closed. */
void downhill_wait(void);

/* Plays the launch animation: lights up, off the line, down the mountain.
 * X skips it. Returns 0 if the player backed out with O, or *running went 0. */
int downhill_play(const char *title, volatile int *running);

#endif
