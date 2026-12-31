#include <pspaudio.h>
#include <pspkernel.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "sound.h"
#include "ui.h"

#define BLOCK 512           /* output samples at 44100 Hz, about 12 ms */
#define WAV_HEADER 44       /* as art/sounds.py writes it: 16-bit mono, 22050 Hz */

typedef struct {
    s16 *samples;
    int count;
    int at;                         /* where it is, or -1 when silent */
    volatile int start, stop;       /* asked for by the program */
} Voice;

static Voice voices[SOUNDS];
static s16 out[2][BLOCK * 2] __attribute__((aligned(64)));
static SceUID thread = -1;

static void load(Voice *v, const char *name) {
    char path[48];
    long size;

    v->at = -1;
    snprintf(path, sizeof(path), "assets/%s.wav", name);
    FILE *f = fopen(path, "rb");
    if (!f) return;
    fseek(f, 0, SEEK_END);
    size = ftell(f) - WAV_HEADER;
    fseek(f, WAV_HEADER, SEEK_SET);
    if (size > 0 && (v->samples = malloc(size))) {
        if (fread(v->samples, 1, size, f) == (size_t)size) v->count = size / 2;
    }
    fclose(f);
}

/* Adds one block of a sound. Each sample is used twice, the second time halfway
 * to the next one. */
static void mix(Voice *v, int *sum) {
    int stopping = v->stop;

    for (int i = 0; i < BLOCK / 2; i++) {
        if (v->at >= v->count) break;
        int a = v->samples[v->at], b = v->at + 1 < v->count ? v->samples[v->at + 1] : 0;
        int gain = stopping ? BLOCK / 2 - i : BLOCK / 2;
        sum[i * 2] += a * gain / (BLOCK / 2);
        sum[i * 2 + 1] += (a + b) / 2 * gain / (BLOCK / 2);
        v->at++;
    }
    if (stopping || v->at >= v->count) v->at = -1;
    if (stopping) v->stop = 0;
}

static int mixer(SceSize args, void *argp) {
    static const char *names[SOUNDS] = { "move", "choose", "back", "launch" };
    static int sum[BLOCK];
    int turn = 0;

    (void)args; (void)argp;
    for (int i = 0; i < SOUNDS; i++) load(&voices[i], names[i]);
    int channel = sceAudioChReserve(PSP_AUDIO_NEXT_CHANNEL, BLOCK, PSP_AUDIO_FORMAT_STEREO);
    if (channel < 0) return 0;

    for (;;) {
        int busy = 0;
        memset(sum, 0, sizeof(sum));
        for (int i = 0; i < SOUNDS; i++) {
            Voice *v = &voices[i];
            if (v->start) {
                v->start = 0;
                v->at = v->count ? 0 : -1;
            }
            if (v->at < 0) {
                v->stop = 0;
                continue;
            }
            mix(v, sum);
            busy = 1;
        }
        if (!busy) {
            sceKernelSleepThread();     /* until sound_play */
            continue;
        }
        for (int i = 0; i < BLOCK; i++) {
            int s = sum[i] > 32767 ? 32767 : sum[i] < -32768 ? -32768 : sum[i];
            out[turn][i * 2] = out[turn][i * 2 + 1] = s;
        }
        sceAudioOutputBlocking(channel, PSP_AUDIO_VOLUME_MAX, out[turn]);
        turn = !turn;
    }
}

void sound_start(void) {
    thread = sceKernelCreateThread("sound", mixer, 17, 16 * 1024, THREAD_ATTR_USER, NULL);
    if (thread >= 0) sceKernelStartThread(thread, 0, NULL);
}

void sound_play(int sound) {
    if (!settings.sounds || thread < 0) return;
    voices[sound].stop = 0;
    voices[sound].start = 1;
    sceKernelWakeupThread(thread);
}

void sound_stop(int sound) {
    voices[sound].start = 0;
    voices[sound].stop = 1;
}
