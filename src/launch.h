#ifndef LAUNCH_H
#define LAUNCH_H

#include "games.h"

/* Hands over to a game through ARK. Returns only if it failed.
 * With use_eboot set, a disc always runs EBOOT.BIN and ignores updates. */
int game_launch(const Game *g, int use_eboot);

/* Describes how a game would start, as a few short lines of text. */
void game_describe(const Game *g, char *out, int size);

#endif
