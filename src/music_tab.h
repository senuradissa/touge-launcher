#ifndef MUSIC_TAB_H
#define MUSIC_TAB_H

/* The list of music, which both styles show in a tab of their own. */
void music_tab_update(unsigned pressed, unsigned move);
/* rows of 22 pixels from y down, then two lines about what is playing. */
void music_tab_draw(int x, int y, int w, int rows, int playing_w);
float music_tab_at(void);       /* how far down the list, 0 to 1 */

#endif
