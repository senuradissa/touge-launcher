#include <kubridge.h>
#include <pspiofilemgr.h>
#include <psprtc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <systemctrl.h>

#include "playtime.h"

#define NOW "playing.txt"           /* the game being played: tick, code or -, path */
#define SESSIONS "sessions.txt"     /* one line for each: start, seconds, path */
#define TOO_LONG (6 * 60 * 60)

/* Kept in sessions.txt in place of the seconds, when they are not known. */
enum { SWITCHED_OFF = -1, CANNOT_TELL = -2, LEFT_ASLEEP = -3, CLOCK_CHANGED = -4 };

static int contains(const char *data, int size, const char *text) {
    int n = strlen(text);
    for (int i = 0; n && i + n <= size; i++)
        if (!strncasecmp(data + i, text, n)) return 1;
    return 0;
}

/* ARK remembers the last game in memory that survives going from one program to
 * the next, but not switching off. So if the game is in there, we came straight
 * from it. Returns 1 if so, 0 if not, and less if ARK does not say. */
static int came_from(const char *code, const char *path) {
    static char memory[1024];
    KernelCallArg call;

    /* sctrlHENGetRebootexConfig, which only kernel programs can link to. */
    u32 get = sctrlHENFindFunction("SystemControl", "SystemCtrlForKernel", 0x18B687A6);
    if (!get) return -1;
    memset(&call, 0, sizeof(call));
    if (kuKernelCall((void *)get, &call) < 0) return -1;
    /* It has to point into the kernel's own memory. */
    u32 at = call.ret1 & 0x1FFFFFFF;
    if (at < 0x08000000 || at > 0x08400000 - sizeof(memory)) return -1;
    kuKernelMemcpy(memory, (void *)call.ret1, sizeof(memory));
    return contains(memory, sizeof(memory), code) || contains(memory, sizeof(memory), path);
}

static u64 tick_now(void) {
    u64 tick = 0;
    sceRtcGetCurrentTick(&tick);
    return tick;
}

void playtime_finish(void) {
    unsigned long long start, when;
    char code[16], path[256];
    FILE *f = fopen(NOW, "r");

    if (!f) return;
    int found = fscanf(f, "%llu %llu %15s %255[^\r\n]", &start, &when, code, path);
    fclose(f);
    sceIoRemove(NOW);
    if (found != 4) return;

    long long seconds = ((long long)tick_now() - (long long)start) / (long long)sceRtcGetTickResolution();
    int from = came_from(code[0] == '-' ? "" : code, path);
    if (from < 0) seconds = CANNOT_TELL;
    else if (!from) seconds = SWITCHED_OFF;
    else if (seconds < 0) seconds = CLOCK_CHANGED;
    else if (seconds > TOO_LONG) seconds = LEFT_ASLEEP;

    if (!(f = fopen(SESSIONS, "a"))) return;
    fprintf(f, "%llu %d %s\n", when, (int)seconds, path);
    fclose(f);
}

void playtime_load(void) {
    char line[320];
    FILE *f = fopen(SESSIONS, "r");

    for (int i = 0; i < game_count; i++) games[i].seconds = 0;
    while (f && fgets(line, sizeof(line), f)) {
        unsigned long long when;
        int seconds, at = 0;
        line[strcspn(line, "\r\n")] = 0;
        if (sscanf(line, "%llu %d %n", &when, &seconds, &at) < 2 || !at || seconds <= 0) continue;
        for (int i = 0; i < game_count; i++)
            if (!strcasecmp(games[i].path, line + at)) games[i].seconds += seconds;
    }
    if (f) fclose(f);
}

void playtime_begin(const Game *g) {
    FILE *f = fopen(NOW, "w");
    if (!f) return;
    fprintf(f, "%llu %llu %s %s\n", (unsigned long long)tick_now(), g->last,
            g->kind != GAME_HOMEBREW && g->code[0] ? g->code : "-", g->path);
    fclose(f);
}

void playtime_cancel(void) {
    sceIoRemove(NOW);
}

void playtime_text(const Game *g, char *out, int size) {
    unsigned minutes = g->seconds / 60;
    if (!g->seconds) out[0] = 0;
    else if (minutes < 60) snprintf(out, size, "%u min", minutes ? minutes : 1);
    else snprintf(out, size, "%u h %02u min", minutes / 60, minutes % 60);
}
