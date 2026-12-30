#include <malloc.h>
#include <pspkernel.h>
#include <stdlib.h>

#include "games.h"
#include "icons.h"

#define SLOTS 24
#define AHEAD 9
#define BEHIND 5

typedef enum { EMPTY, LOADING, READY, MISSING } State;

typedef struct {
    volatile int game;
    volatile State state;
    Image image;
} Slot;

static Slot slots[SLOTS];
static const int *volatile order;
static volatile int order_count;
static volatile int focus;
static volatile int stopping;
static SceUID thread = -1;

static Slot *find(int game) {
    for (int i = 0; i < SLOTS; i++)
        if (slots[i].state != EMPTY && slots[i].game == game) return &slots[i];
    return NULL;
}

static int game_at(int position) {
    return order ? order[position] : position;
}

/* The nearest game to the selected one that still needs its icon. */
static int next_wanted(void) {
    int at = focus, count = order_count;
    for (int d = 0; d <= AHEAD; d++) {
        if (at + d < count && !find(game_at(at + d))) return game_at(at + d);
        if (d <= BEHIND && at - d >= 0 && at - d < count && !find(game_at(at - d)))
            return game_at(at - d);
    }
    return -1;
}

static int is_near(int game) {
    for (int i = focus - BEHIND; i <= focus + AHEAD; i++)
        if (i >= 0 && i < order_count && game_at(i) == game) return 1;
    return 0;
}

/* An empty slot, or one whose game is not near the selected one. */
static Slot *free_slot(void) {
    static int next;
    for (int i = 0; i < SLOTS; i++)
        if (slots[i].state == EMPTY) return &slots[i];
    for (int i = 0; i < SLOTS; i++) {
        next = (next + 1) % SLOTS;
        if (!is_near(slots[next].game)) break;
    }
    return &slots[next];
}

static int loader(SceSize args, void *argp) {
    (void)args; (void)argp;
    while (!stopping) {
        int game = next_wanted();
        if (game < 0) {
            sceKernelDelayThread(16000);
            continue;
        }
        Slot *s = free_slot();
        s->state = EMPTY;
        s->game = game;
        s->state = LOADING;
        /* Let the frame that may still be drawing this slot finish. */
        sceKernelDelayThread(34000);

        void *png = NULL;
        u32 size = 0;
        int ok = game_read_picture(&games[game], PICTURE_ICON, &png, &size) == 0 &&
                 image_decode(s->image.pixels, ICON_W, ICON_H, png, size) == 0;
        if (ok) image_swizzle(s->image.pixels, ICON_W * 4, ICON_H);
        free(png);
        s->state = ok ? READY : MISSING;
    }
    return 0;
}

void icons_start(void) {
    stopping = 0;
    for (int i = 0; i < SLOTS; i++) {
        if (!slots[i].image.pixels) {
            u32 *pixels = memalign(64, ICON_W * ICON_H * 4);
            if (!pixels) return;
            image_wrap(&slots[i].image, pixels, ICON_W, ICON_H);
            slots[i].image.is_swizzled = 1;
        }
    }
    /* A higher number means a lower priority than the main thread (32). */
    thread = sceKernelCreateThread("icons", loader, 40, 64 * 1024, THREAD_ATTR_USER, NULL);
    if (thread >= 0) sceKernelStartThread(thread, 0, NULL);
}

void icons_stop(void) {
    if (thread < 0) return;
    stopping = 1;
    sceKernelWaitThreadEnd(thread, NULL);
    sceKernelDeleteThread(thread);
    thread = -1;
}

void icons_forget(void) {
    for (int i = 0; i < SLOTS; i++) slots[i].state = EMPTY;
}

void icons_order(const int *games_in_order, int count) {
    order_count = 0;
    order = games_in_order;
    order_count = count;
}

void icons_focus(int position) {
    focus = position;
}

const Image *icons_get(int game, int *missing) {
    Slot *s = find(game);
    *missing = s && s->state == MISSING;
    return s && s->state == READY ? &s->image : NULL;
}
