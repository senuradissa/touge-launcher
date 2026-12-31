#ifndef SOUND_H
#define SOUND_H

enum { SOUND_MOVE, SOUND_CHOOSE, SOUND_BACK, SOUND_LAUNCH, SOUNDS };

/* Loads the sounds in the background and gets ready to play them. */
void sound_start(void);

/* Both return at once. Nothing plays while sounds are off in the settings. */
void sound_play(int sound);
void sound_stop(int sound);     /* fades it out quickly */

#endif
