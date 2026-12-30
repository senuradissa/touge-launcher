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

/* Says which game is selected; its neighbours load first. */
void icons_focus(int game);

/* The icon, or NULL while it is loading. missing is set if it has none. */
const Image *icons_get(int game, int *missing);

#endif
