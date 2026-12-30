#ifndef ICONS_H
#define ICONS_H

#include "gfx.h"

#define ICON_W 144
#define ICON_H 80

/* Loads game icons on a background thread, so scrolling never waits. */
void icons_start(void);
void icons_stop(void);

/* Drops every icon, for when the list of games changes. Stop first. */
void icons_forget(void);

/* The order the games are shown in, which must stay valid; NULL is the order of
 * games[]. */
void icons_order(const int *games_in_order, int count);

/* Says which place in that order is selected; its neighbours load first. */
void icons_focus(int position);

/* The icon, or NULL while it is loading. missing is set if it has none. */
const Image *icons_get(int game, int *missing);

#endif
