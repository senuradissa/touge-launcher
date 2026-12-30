#include <malloc.h>
#include <pspkernel.h>
#include <stdlib.h>

#include "backdrop.h"
#include "ui.h"

#define FADE_STEP .07f
#define SETTLE 220000   /* microseconds on one game before its picture loads */

static Image pictures[2];
static int has[2];
static int front;               /* the picture on screen; the other is spare */
static volatile float fade = 1;
static volatile int want = -1, shown = -1;
static volatile int done, done_game, done_ok;
static volatile int stopping;
static SceUID thread = -1;

static int loader(SceSize args, void *argp) {
    (void)args; (void)argp;
    while (!stopping) {
        int game = want;
        /* The spare is still in view until the fade ends. */
        if (game < 0 || game == shown || done || fade < 1) {
            sceKernelDelayThread(16000);
            continue;
        }
        sceKernelDelayThread(SETTLE);
        if (stopping || game != want) continue;

        void *png = NULL;
        u32 size = 0;
        done_ok = game_read_picture(&games[game], PICTURE_BACKDROP, &png, &size) == 0 &&
                  image_decode(pictures[!front].pixels, SCREEN_W, SCREEN_H, png, size) == 0;
        free(png);
        done_game = game;
        done = 1;
    }
    return 0;
}

void backdrop_start(void) {
    if (thread >= 0) return;
    for (int i = 0; i < 2; i++) {
        if (pictures[i].pixels) continue;
        u32 *pixels = memalign(64, SCREEN_W * SCREEN_H * 4);
        if (!pixels) return;
        image_wrap(&pictures[i], pixels, SCREEN_W, SCREEN_H);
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
    want = shown = -1;
    done = has[0] = has[1] = 0;
    fade = 1;
}

void backdrop_want(int game) {
    want = game;
}

void backdrop_draw(float veil) {
    if (done && fade >= 1) {
        if (done_game == want) {
            front = !front;
            has[front] = done_ok;
            shown = done_game;
            fade = 0;
        }
        done = 0;
    }

    int old = !front;
    if (fade < 1 && has[old]) draw_faded(&pictures[old], 0, 0, has[front] ? 1 : 1 - fade);
    if (has[front]) draw_faded(&pictures[front], 0, 0, fade);
    if (has[front] || (fade < 1 && has[old]))
        draw_rect(0, 0, SCREEN_W, SCREEN_H,
                  (theme->paper & 0xFFFFFF) | (u32)(veil * 255) << 24);
    fade = fade + FADE_STEP < 1 ? fade + FADE_STEP : 1;
}
