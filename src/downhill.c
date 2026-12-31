#include <math.h>
#include <pspctrl.h>
#include <pspkernel.h>

#include "downhill.h"
#include "engine.h"
#include "music.h"
#include "route.h"
#include "sound.h"

#define LENGTH 5000000.0f   /* microseconds */
#define DEGREES (3.14159265f / 180)

/* The car in the close-up: 340 pixels wide, from a 1280 wide drawing. */
#define CAR_X 24
#define CAR_Y 135
#define SCALE (340 / 1280.0f)

static Image night, bigcar, popup, beam, mountain, lights, tacho;
static const Image *wheel;
static volatile int loaded;
static SceUID thread = -1;

typedef struct { float at, value; } Key;

/* The value at time t, moving evenly from key to key. */
static float follow(const Key *k, int count, float t) {
    if (t <= k[0].at) return k[0].value;
    for (int i = 1; i < count; i++)
        if (t < k[i].at)
            return k[i - 1].value + (k[i].value - k[i - 1].value) *
                                    (t - k[i - 1].at) / (k[i].at - k[i - 1].at);
    return k[count - 1].value;
}
#define FOLLOW(keys, t) follow(keys, sizeof(keys) / sizeof(keys[0]), t)

/* Times are fractions of the whole animation. */
static const Key popup_angle[] = { { .04f, 15 }, { .09f, 0 } };
static const Key beam_alpha[] = { { .11f, 0 }, { .12f, 1 }, { .13f, .2f }, { .15f, 1 } };
static const Key wind_up[] = { { .21f, 0 }, { .25f, 1 } };
static const Key dart[] = { { .25f, 0 }, { .34f, 1 } };
static const Key road_alpha[] = { { .33f, 0 }, { .37f, 1 } };
static const Key distance[] = { { .35f, 0 }, { .50f, .24f }, { .66f, .49f }, { .78f, .69f }, { .93f, 1 } };
static const Key size[] = { { .35f, .45f }, { .50f, .55f }, { .66f, .75f }, { .78f, 1 }, { .93f, 1.5f } };
static const Key black[] = { { .93f, 0 }, { .99f, 1 } };

static int loader(SceSize args, void *argp) {
    (void)args; (void)argp;
    loaded = image_load(&night, "assets/night.png") == 0 &&
             image_load(&bigcar, "assets/bigcar.png") == 0 &&
             image_load(&popup, "assets/popup.png") == 0 &&
             image_load(&beam, "assets/beam.png") == 0 &&
             image_load(&mountain, "assets/mountain.png") == 0 &&
             image_load(&lights, "assets/lights.png") == 0 &&
             image_load(&tacho, "assets/tacho.png") == 0;
    return 0;
}

void downhill_load(const Image *wheel_image) {
    static int started;

    if (started) return;
    started = 1;
    wheel = wheel_image;
    /* Lower priority than the icons, which are needed first. */
    thread = sceKernelCreateThread("downhill", loader, 41, 64 * 1024, THREAD_ATTR_USER, NULL);
    if (thread >= 0) sceKernelStartThread(thread, 0, NULL);
}

static void draw_start(float t) {
    float go = FOLLOW(dart, t);
    float back = FOLLOW(wind_up, t);
    float x = CAR_X - 8 * back + 583 * go * go * go;
    float turn = (200 * back + 1500 * go * go) * DEGREES;
    float wheel_size = 124 * SCALE;

    draw_image(&night, 0, 0);
    draw_image(&bigcar, (int)floorf(x + .5f), CAR_Y);
    x = floorf(x + .5f);
    draw_sprite(wheel, x + 275 * SCALE, CAR_Y + 332 * SCALE, wheel_size, wheel_size, turn, 1);
    draw_sprite(wheel, x + 1025 * SCALE, CAR_Y + 332 * SCALE, wheel_size, wheel_size, turn, 1);
    if (t > .045f)
        draw_sprite(&popup, x + 1104 * SCALE, CAR_Y + 170 * SCALE, popup.w, popup.h,
                    FOLLOW(popup_angle, t) * DEGREES, 1);
    float bright = FOLLOW(beam_alpha, t);
    if (bright > 0) draw_faded(&beam, 345 + (int)x - CAR_X, 159, bright);
}

static void draw_mountain(float t) {
    float at = FOLLOW(distance, t) * (ROUTE_POINTS - 1);
    int i = at < ROUTE_POINTS - 2 ? (int)at : ROUTE_POINTS - 2;
    float part = at - i, alpha = FOLLOW(road_alpha, t), s = FOLLOW(size, t) / 2;
    float now[3];

    for (int k = 0; k < 3; k++) now[k] = route[i][k] + (route[i + 1][k] - route[i][k]) * part;
    draw_faded(&mountain, 0, 0, alpha);
    draw_sprite(&lights, now[0], now[1], lights.w * s, lights.h * s, now[2], alpha);
}

/* The rev counter follows the same curve the engine sound was made from. */
static void draw_tacho(float t) {
    float at = t * (ENGINE_POINTS - 1);
    int i = at < ENGINE_POINTS - 2 ? (int)at : ENGINE_POINTS - 2;
    float rpm = engine_rpm[i] + (engine_rpm[i + 1] - engine_rpm[i]) * (at - i);
    float turn = (135 + 270 * rpm / 8000) * DEGREES, c = cosf(turn), s = sinf(turn);
    const float x = 426, y = 54;
    float needle[8] = { x - 7 * c - 1.6f * s, y - 7 * s + 1.6f * c, x + 33 * c - .5f * s, y + 33 * s + .5f * c,
                        x + 33 * c + .5f * s, y + 33 * s - .5f * c, x - 7 * c + 1.6f * s, y - 7 * s - 1.6f * c };

    draw_image(&tacho, (int)x - 42, (int)y - 42);
    draw_quad(needle, RGB(0xFF4A3D));
}

void downhill_wait(void) {
    if (thread < 0) return;
    sceKernelWaitThreadEnd(thread, NULL);
    sceKernelDeleteThread(thread);
    thread = -1;
}

int downhill_play(const char *title, volatile int *running) {
    unsigned before = ~0u;

    int fading = 0;

    downhill_wait();

    /* Goes by the clock, so it lasts as long even if a frame is slow. */
    sound_play(SOUND_LAUNCH);
    SceInt64 start = sceKernelGetSystemTimeWide();
    for (float t = 0; loaded && t < 1; t = (sceKernelGetSystemTimeWide() - start) / LENGTH) {
        SceCtrlData pad;
        sceCtrlPeekBufferPositive(&pad, 1);
        unsigned pressed = pad.Buttons & ~before;
        before = pad.Buttons;
        if (!*running || (pressed & PSP_CTRL_CIRCLE)) {
            sound_stop(SOUND_LAUNCH);
            sound_play(SOUND_BACK);
            music_fade(0, .5f);
            return 0;
        }
        if (pressed & PSP_CTRL_CROSS) {
            sound_stop(SOUND_LAUNCH);
            break;
        }
        if (t > .8f && !fading) {
            music_fade(1, .9f);
            fading = 1;
        }

        gfx_begin(RGB(0x0B1016));
        if (t < .37f) draw_start(t);
        if (t > .33f) draw_mountain(t);
        draw_tacho(t);
        draw_rect(0, 0, SCREEN_W, SCREEN_H, (u32)(FOLLOW(black, t) * 255) << 24);
        draw_text_sliding(32, 34, 336, 1.1f, RGB(0xFFFFFF), title);
        draw_text(32, 54, .7f, RGB(0xC3C7CC), ALIGN_LEFT, "X  Skip      O  Back");
        gfx_end();
    }

    /* Stay black while ARK loads the game. */
    if (!fading) music_fade(1, .3f);
    for (int i = 0; i < (fading ? 2 : 20); i++) {
        gfx_begin(RGB(0x000000));
        gfx_end();
    }
    return *running;
}
