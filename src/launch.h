#ifndef LAUNCH_H
#define LAUNCH_H

#include "games.h"

/* Hands over to a game through ARK. Returns only if it failed. */
int game_launch(const Game *g);

#endif
