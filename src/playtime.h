#ifndef PLAYTIME_H
#define PLAYTIME_H

#include "games.h"

/* How long games are played. The launcher is not running meanwhile, so it notes
 * when a game starts, and looks at the clock when it opens again. */
void playtime_finish(void);             /* once, when the launcher opens */
void playtime_load(void);               /* after every games_scan */
void playtime_begin(const Game *g);     /* right before a game starts */
void playtime_cancel(void);             /* it did not start */

/* Such as "2 h 05 min", or empty when nothing is known. */
void playtime_text(const Game *g, char *out, int size);

#endif
