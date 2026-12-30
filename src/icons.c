#include <malloc.h>
#include <png.h>
#include <pspkernel.h>
#include <stdlib.h>
#include <string.h>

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
static volatile int focus;
static volatile int stopping;
static SceUID thread = -1;

static int decode(const void *data, u32 size, u32 *out) {
    png_image png;

    memset(&png, 0, sizeof(png));
    png.version = PNG_IMAGE_VERSION;
    if (!png_image_begin_read_from_memory(&png, data, size)) return -1;
    png.format = PNG_FORMAT_RGBA;

    int ok = 0;
    if (png.width == ICON_W && png.height == ICON_H) {
        ok = png_image_finish_read(&png, NULL, out, ICON_W * 4, NULL);
    } else if (png.width <= 480 && png.height <= 272) {
        /* An unusual size: stretch it to fit. */
        int w = png.width, h = png.height;
        u32 *full = malloc(w * h * 4);
        if (full && png_image_finish_read(&png, NULL, full, w * 4, NULL)) {
            for (int y = 0; y < ICON_H; y++)
                for (int x = 0; x < ICON_W; x++)
                    out[y * ICON_W + x] = full[y * h / ICON_H * w + x * w / ICON_W];
            ok = 1;
        }
        free(full);
    }
    png_image_free(&png);
    if (ok) sceKernelDcacheWritebackRange(out, ICON_W * ICON_H * 4);
    return ok ? 0 : -1;
}

static Slot *find(int game) {
    for (int i = 0; i < SLOTS; i++)
        if (slots[i].state != EMPTY && slots[i].game == game) return &slots[i];
    return NULL;
}

/* The nearest game to the selected one that still needs its icon. */
static int next_wanted(void) {
    int at = focus;
    for (int d = 0; d <= AHEAD; d++) {
        if (at + d < game_count && !find(at + d)) return at + d;
        if (d <= BEHIND && at - d >= 0 && !find(at - d)) return at - d;
    }
    return -1;
}

/* An empty slot, or the one furthest from the selected game. */
static Slot *free_slot(void) {
    Slot *best = &slots[0];
    int far = -1;
    for (int i = 0; i < SLOTS; i++) {
        if (slots[i].state == EMPTY) return &slots[i];
        int d = abs(slots[i].game - focus);
        if (d > far) {
            far = d;
            best = &slots[i];
        }
    }
    return best;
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
        int ok = game_read_icon(&games[game], &png, &size) == 0 &&
                 decode(png, size, s->image.pixels) == 0;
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

void icons_focus(int game) {
    focus = game;
}

const Image *icons_get(int game, int *missing) {
    Slot *s = find(game);
    *missing = s && s->state == MISSING;
    return s && s->state == READY ? &s->image : NULL;
}
