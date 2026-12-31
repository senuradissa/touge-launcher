#ifndef GAMES_H
#define GAMES_H

#include <psptypes.h>

#define MAX_GAMES 512

typedef enum { GAME_DISC, GAME_STORE, GAME_PS1, GAME_HOMEBREW } GameKind;

typedef struct {
    GameKind kind;
    char path[256];
    char title[128];    /* UTF-8 */
    char id[16];        /* such as ULUS10041, or empty */
    char code[10];      /* the same from the disc itself, as ARK reads it, or empty */
    int mhz;            /* processor speed, or 0 when the game chooses; see speed.h */
    unsigned started;           /* how many times; see history.h */
    unsigned long long last;    /* when, or 0 */
    unsigned seconds;           /* played in all; see playtime.h */
    int favourite;
} Game;

extern Game games[MAX_GAMES];
extern int game_count;

/* Fills the list from the Memory Stick. self is this app's own path. */
void games_scan(const char *self);

enum { PICTURE_ICON, PICTURE_BACKDROP, PICTURE_CLIP, PICTURE_SOUND };
/* Reads one of the files a game shows itself with: a PNG, or the PMF video and AT3
 * sound. The caller frees it. Returns 0 if found. */
int game_read_picture(const Game *g, int which, void **data, u32 *size);

const char *game_kind_name(GameKind kind);

#endif
