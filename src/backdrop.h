#ifndef BACKDROP_H
#define BACKDROP_H

/* The selected game's own background picture, loaded on a background thread and
 * faded in. Games without one get a plain background. */
void backdrop_start(void);
void backdrop_stop(void);
void backdrop_forget(void);     /* the list of games is new; stop first */
void backdrop_want(int game);

/* Fills the screen. veil is how much the picture is toned down, 0 to 1. */
void backdrop_draw(float veil);

#endif
