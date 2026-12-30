#ifndef HISTORY_H
#define HISTORY_H

#include "games.h"

/* Favourites, and how often and when each game was started. */
void history_load(void);        /* after every games_scan */
void history_save(void);
void history_started(Game *g);  /* counts a start, without saving */

/* Such as "Last played yesterday". */
void history_text(const Game *g, char *out, int size);

#endif
