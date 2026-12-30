#ifndef BACKDROP_H
#define BACKDROP_H

/* The selected game's own background picture, loaded on a background thread and
 * faded in. Games without one get a plain background. */
void backdrop_start(void);
void backdrop_stop(void);
void backdrop_forget(void);     /* the list of games is new; stop first */
void backdrop_want(int game);

/* Draws the top h rows of it, toned down so text can go on top. */
void backdrop_draw(int h);

#endif
