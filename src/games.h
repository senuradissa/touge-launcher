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
} Game;

extern Game games[MAX_GAMES];
extern int game_count;

/* Fills the list from the Memory Stick. self is this app's own path. */
void games_scan(const char *self);
/* Reads a game's icon as PNG data, which the caller frees. Returns 0 if found. */
int game_read_icon(const Game *g, void **png, u32 *size);

const char *game_kind_name(GameKind kind);

#endif
