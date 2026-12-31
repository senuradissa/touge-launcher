#ifndef UI_H
#define UI_H

#include "games.h"
#include "gfx.h"

/* The colours in use, made from the settings. */
typedef struct {
    u32 paper, ink, grey, tile, line, red, water;
    u32 highlight, on_highlight;
} Theme;
extern const Theme *theme;

enum { STYLE_TOUGE, STYLE_SHELF, STYLES };
enum { NIGHT, DAY, BACKGROUNDS };
enum { CLIPS_OFF, CLIPS_SILENT, CLIPS_SOUND, CLIPS };
#define HIGHLIGHTS 8
#define TEXTS 6

typedef struct {
    int style, background, highlight, text;
    int sounds;         /* menu and launch sounds */
    int autoplay;       /* music starts with the launcher */
    int shuffle;
    int clips;          /* videos in the icons */
} Settings;
extern Settings settings;

void settings_load(void);
void settings_save(void);
void settings_apply(void);      /* updates theme after a change */
const char *background_name(void);
const char *highlight_name(int i);
const char *text_name(int i);
u32 highlight_colour(int i);
u32 text_colour(int i);
u32 background_paper(int background);

enum { DO_NOTHING, DO_PLAY, DO_SPEED };

/* One look of the launcher. */
typedef struct {
    void (*load)(void);                         /* pictures; may be called again */
    void (*open)(void);                         /* the list of games is new */
    int (*update)(unsigned pressed, unsigned move); /* returns one of these */
    void (*draw)(int error);                    /* between gfx_begin and gfx_end */
    void (*draw_loading)(void);
    Game *(*game)(void);                        /* the selected one, or NULL */
    int (*launch)(const Game *g);               /* plays the way in; 0 if cancelled */
    void (*preview)(int x, int y, int w, int h);
} Style;
extern const Style touge_style, shelf_style;

extern volatile int running;

float clamp(float v, float low, float high);
void clock_text(char out[8]);
/* Such as "PSP", or "PSP, 333 MHz" when a speed was chosen. */
void about_text(const Game *g, char *out, int size);
void draw_game(int game, int x, int y, int w, int h);
unsigned new_buttons(unsigned *before);
/* Moves through a menu with Up and Down. */
void menu_move(unsigned pressed, int *at, int count);

#endif
