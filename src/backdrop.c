#include <malloc.h>
#include <pspkernel.h>
#include <stdlib.h>

#include "backdrop.h"
#include "ui.h"

#define FADE_STEP .07f
#define SETTLE 220000   /* microseconds on one game before its picture loads */

/* What a picture shows: a game on one of the backgrounds, or nothing. */
#define NOTHING -1
#define KEY(game, background) ((game) * BACKGROUNDS + (background))

static Image pictures[2];       /* in video memory */
static u32 *unpacked;           /* room to unpack one */
static int has[2];
static int front;               /* the picture on screen; the other is spare */
static volatile float fade = 1;
static volatile int want = NOTHING, shown = NOTHING;
static volatile int done, done_key, done_ok;
static volatile int stopping;
static SceUID thread = -1;

/* Mixes the picture with the background colour once, so that drawing it costs
 * nothing extra, and packs it into 16 bits with a dither to hide the steps. */
static void tone_down(const u32 *in, Image *out, int background) {
    static const u8 dither[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };
    u16 *pixels = (u16 *)((u32)out->pixels | 0x40000000);   /* past the cache */
    u32 paper = background_paper(background);
    int keep = background == NIGHT ? 97 : 51;   /* of 256 */
    int pr = (paper & 0xFF) * (256 - keep), pg = (paper >> 8 & 0xFF) * (256 - keep),
        pb = (paper >> 16 & 0xFF) * (256 - keep);

    for (int y = 0; y < SCREEN_H; y++) {
        for (int x = 0; x < SCREEN_W; x++) {
            u32 p = *in++;
            int d = dither[y & 3][x & 3];
            int r = ((int)(p & 0xFF) * keep + pr) / 256 + d / 2;
            int g = ((int)(p >> 8 & 0xFF) * keep + pg) / 256 + d / 4;
            int b = ((int)(p >> 16 & 0xFF) * keep + pb) / 256 + d / 2;
            if (r > 255) r = 255;
            if (g > 255) g = 255;
            if (b > 255) b = 255;
            /* Blocks of 8 pixels by 8 rows; see image_swizzle. */
            pixels[(y & ~7) * SCREEN_W + (x & ~7) * 8 + (y & 7) * 8 + (x & 7)] =
                (b >> 3) << 11 | (g >> 2) << 5 | r >> 3;
        }
    }
}

static int loader(SceSize args, void *argp) {
    (void)args; (void)argp;
    while (!stopping) {
        int key = want;
        /* The spare is still in view until the fade ends. */
        if (key == NOTHING || key == shown || done || fade < 1) {
            sceKernelDelayThread(16000);
            continue;
        }
        sceKernelDelayThread(SETTLE);
        if (stopping || key != want) continue;

        void *png = NULL;
        u32 size = 0;
        done_ok = game_read_picture(&games[key / BACKGROUNDS], PICTURE_BACKDROP, &png, &size) == 0 &&
                  image_decode(unpacked, SCREEN_W, SCREEN_H, png, size) == 0;
        free(png);
        if (done_ok) tone_down(unpacked, &pictures[!front], key % BACKGROUNDS);
        done_key = key;
        done = 1;
    }
    return 0;
}

void backdrop_start(void) {
    if (thread >= 0) return;
    if (!unpacked) {
        if (image_in_vram(&pictures[0], SCREEN_W, SCREEN_H) < 0 ||
            image_in_vram(&pictures[1], SCREEN_W, SCREEN_H) < 0) return;
        unpacked = memalign(64, SCREEN_W * SCREEN_H * 4);
        if (!unpacked) return;
    }
    stopping = 0;
    thread = sceKernelCreateThread("backdrop", loader, 41, 64 * 1024, THREAD_ATTR_USER, NULL);
    if (thread >= 0) sceKernelStartThread(thread, 0, NULL);
}

void backdrop_stop(void) {
    if (thread < 0) return;
    stopping = 1;
    sceKernelWaitThreadEnd(thread, NULL);
    sceKernelDeleteThread(thread);
    thread = -1;
}

void backdrop_forget(void) {
    want = shown = NOTHING;
    done = has[0] = has[1] = 0;
    fade = 1;
}

void backdrop_want(int game) {
    want = game < 0 ? NOTHING : KEY(game, settings.background);
}

void backdrop_draw(int h) {
    /* A picture toned for the other background would hide the text. */
    if (shown != NOTHING && shown % BACKGROUNDS != settings.background) {
        has[0] = has[1] = 0;
        shown = NOTHING;
        fade = 1;
    }
    if (done && fade >= 1) {
        if (done_key == want) {
            front = !front;
            has[front] = done_ok;
            shown = done_key;
            fade = 0;
        }
        done = 0;
    }

    int old = !front;
    if (fade >= 1) {
        if (has[front]) draw_opaque(&pictures[front], 0, 0, h);
        return;
    }
    if (has[old] && has[front]) draw_opaque(&pictures[old], 0, 0, h);
    else if (has[old]) draw_faded(&pictures[old], 0, 0, 1 - fade);
    if (has[front]) draw_faded(&pictures[front], 0, 0, fade);
    fade = fade + FADE_STEP < 1 ? fade + FADE_STEP : 1;
}
