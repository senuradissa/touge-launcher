#include <psprtc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "history.h"

#define HISTORY "history.txt"
#define MAX_OTHERS 128

/* Lines about games that are not on the Memory Stick now. They are kept, in
 * case the games come back. */
static char *others[MAX_OTHERS];
static int other_count;

void history_load(void) {
    char line[320];
    FILE *f = fopen(HISTORY, "r");

    for (int i = 0; i < other_count; i++) free(others[i]);
    other_count = 0;
    if (!f) return;
    while (fgets(line, sizeof(line), f)) {
        unsigned started, favourite;
        unsigned long long last;
        int at = 0, i;

        line[strcspn(line, "\r\n")] = 0;
        if (sscanf(line, "%u %llu %u %n", &started, &last, &favourite, &at) < 3 || !at) continue;
        for (i = 0; i < game_count; i++)
            if (!strcasecmp(games[i].path, line + at)) break;  /* as the Memory Stick does */
        if (i < game_count) {
            games[i].started = started;
            games[i].last = last;
            games[i].favourite = favourite != 0;
        } else if (other_count < MAX_OTHERS && (others[other_count] = strdup(line))) {
            other_count++;
        }
    }
    fclose(f);
}

void history_save(void) {
    FILE *f = fopen(HISTORY, "w");

    if (!f) return;
    for (int i = 0; i < game_count; i++)
        if (games[i].started || games[i].favourite)
            fprintf(f, "%u %llu %u %s\n", games[i].started, games[i].last,
                    (unsigned)games[i].favourite, games[i].path);
    for (int i = 0; i < other_count; i++) fprintf(f, "%s\n", others[i]);
    fclose(f);
}

void history_started(Game *g) {
    ScePspDateTime t;
    sceRtcGetCurrentClockLocalTime(&t);
    g->started++;
    /* 30 December 2026, 18:05 is 202612301805, so later is always larger. */
    g->last = ((t.year * 100ULL + t.month) * 100 + t.day) * 10000 + t.hour * 100 + t.minute;
}

/* Days since a fixed date, to compare two dates. */
static long day_number(long y, long m, long d) {
    if (m < 3) y--, m += 12;
    return 365 * y + y / 4 - y / 100 + y / 400 + (153 * (m - 3) + 2) / 5 + d;
}

void history_text(const Game *g, char *out, int size) {
    static const char *months[] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep",
        "Oct", "Nov", "Dec" };
    const char *verb = g->kind == GAME_HOMEBREW ? "used" : "played";
    int date = (int)(g->last / 10000), y = date / 10000, m = date / 100 % 100, d = date % 100;
    ScePspDateTime t;

    if (!g->last || m < 1 || m > 12) {
        snprintf(out, size, "Not %s yet", verb);
        return;
    }
    sceRtcGetCurrentClockLocalTime(&t);
    long ago = day_number(t.year, t.month, t.day) - day_number(y, m, d);
    if (ago == 0) snprintf(out, size, "Last %s today", verb);
    else if (ago == 1) snprintf(out, size, "Last %s yesterday", verb);
    else if (y == t.year) snprintf(out, size, "Last %s %d %s", verb, d, months[m - 1]);
    else snprintf(out, size, "Last %s %d %s %d", verb, d, months[m - 1], y);
}
