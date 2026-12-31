#ifndef SPEED_H
#define SPEED_H

#include "games.h"

/* The processor speed of each game. The choices are kept as lines in ARK's own
 * settings file, and ARK sets the speed whenever the game starts. */
void speeds_load(void);         /* after every games_scan */

/* PS1 games always run at the PSP's normal speed. */
int speed_can_change(const Game *g);

enum { SPEED_SAVED, SPEED_NO_FILE, SPEED_FAILED };
/* mhz is 0 to let the game choose. */
int speed_save(Game *g, int mhz);

/* The rev counter, where a speed is chosen. */
void speed_screen(Game *g);

#endif
