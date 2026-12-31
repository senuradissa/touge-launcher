#include <ctype.h>
#include <malloc.h>
#include <pspiofilemgr.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "disc.h"
#include "games.h"

#define PBP_MAGIC 0x50425000
#define SFO_MAGIC 0x46535000
#define MAX_SFO (32 * 1024)
#define MAX_PICTURE (1024 * 1024)

Game games[MAX_GAMES];
int game_count;

/* Copies a text value out of a PARAM.SFO. Leaves out empty when it is missing. */
static void sfo_text(const u8 *sfo, u32 size, const char *key, char *out, u32 out_size) {
    u32 head[5];

    out[0] = 0;
    if (size < 20) return;
    memcpy(head, sfo, sizeof(head));
    if (head[0] != SFO_MAGIC) return;

    for (u32 i = 0; i < head[4]; i++) {
        u32 at = 20 + i * 16;
        if (at + 16 > size) return;
        u16 key_at;
        u32 len, data_at;
        memcpy(&key_at, sfo + at, 2);
        memcpy(&len, sfo + at + 4, 4);
        memcpy(&data_at, sfo + at + 12, 4);

        u32 k = head[2] + key_at, v = head[3] + data_at;
        u32 key_len = strlen(key) + 1;
        if (k > size || key_len > size - k || memcmp(sfo + k, key, key_len) != 0) continue;
        if (v > size || len > size - v) return;
        if (len >= out_size) len = out_size - 1;
        memcpy(out, sfo + v, len);
        out[len] = 0;
        return;
    }
}

static int has_ext(const char *name, const char *ext) {
    const char *dot = strrchr(name, '.');
    return dot && strcasecmp(dot, ext) == 0;
}

static void title_from_name(char *out, u32 size, const char *name) {
    snprintf(out, size, "%.*s", (int)size - 1, name);
    char *dot = strrchr(out, '.');
    if (dot) *dot = 0;
}

/* Keeps a code such as ULUS-10041 as ULUS10041, if it looks like one. */
static void set_code(Game *g, const char *id) {
    char code[10];
    int n = 0;

    for (; *id && n < 9; id++)
        if (*id != '-') code[n++] = *id;
    code[n] = 0;
    for (int i = 0; i < n; i++)
        if (i < 4 ? !isalpha((u8)code[i]) : !isdigit((u8)code[i])) return;
    if (n == 9) memcpy(g->code, code, sizeof(code));
}

static void add_disc(const char *path, const char *name) {
    if (game_count >= MAX_GAMES) return;
    Game *g = &games[game_count++];
    memset(g, 0, sizeof(*g));
    g->kind = GAME_DISC;
    snprintf(g->path, sizeof(g->path), "%s", path);

    Disc d;
    u32 at, size;
    if (disc_open(&d, path) == 0) {
        char code[11] = "";
        if (disc_read(&d, code, 16 * 2048 + 883, 10) == 0) set_code(g, code);
        if (disc_find(&d, "PSP_GAME/PARAM.SFO", &at, &size) == 0 && size <= MAX_SFO) {
            u8 *sfo = malloc(size);
            if (sfo && disc_read(&d, sfo, at, size) == 0) {
                sfo_text(sfo, size, "TITLE", g->title, sizeof(g->title));
                sfo_text(sfo, size, "DISC_ID", g->id, sizeof(g->id));
            }
            free(sfo);
        }
        disc_close(&d);
    }
    if (!g->title[0]) title_from_name(g->title, sizeof(g->title), name);
}

static void add_eboot(const char *path, const char *folder) {
    u32 head[10];
    char category[8] = "", title[128] = "", id[16] = "";

    SceUID fd = sceIoOpen(path, PSP_O_RDONLY, 0777);
    if (fd < 0) return;
    if (sceIoRead(fd, head, sizeof(head)) != sizeof(head) || head[0] != PBP_MAGIC) {
        sceIoClose(fd);
        return;
    }
    u32 size = head[3] - head[2];
    if (head[3] > head[2] && size <= MAX_SFO) {
        u8 *sfo = malloc(size);
        sceIoLseek(fd, head[2], PSP_SEEK_SET);
        if (sfo && sceIoRead(fd, sfo, size) == (int)size) {
            sfo_text(sfo, size, "CATEGORY", category, sizeof(category));
            sfo_text(sfo, size, "TITLE", title, sizeof(title));
            sfo_text(sfo, size, "DISC_ID", id, sizeof(id));
        }
        free(sfo);
    }
    sceIoClose(fd);

    GameKind kind;
    if (strcmp(category, "MG") == 0) kind = GAME_HOMEBREW;
    else if (strcmp(category, "EG") == 0) kind = GAME_STORE;
    else if (strcmp(category, "ME") == 0) kind = GAME_PS1;
    else return;    /* game data, updates and so on */

    if (game_count >= MAX_GAMES) return;
    Game *g = &games[game_count++];
    memset(g, 0, sizeof(*g));
    g->kind = kind;
    snprintf(g->path, sizeof(g->path), "%s", path);
    snprintf(g->title, sizeof(g->title), "%.127s", title[0] ? title : folder);
    snprintf(g->id, sizeof(g->id), "%s", id);
    set_code(g, id);
}

static void scan_discs(const char *dir, int depth) {
    SceIoDirent e;
    char path[256];

    SceUID fd = sceIoDopen(dir);
    if (fd < 0) return;
    memset(&e, 0, sizeof(e));
    while (sceIoDread(fd, &e) > 0) {
        if (e.d_name[0] != '.' &&
            snprintf(path, sizeof(path), "%s/%s", dir, e.d_name) < (int)sizeof(path)) {
            if (FIO_S_ISDIR(e.d_stat.st_mode)) {
                /* ISO/VIDEO holds film discs, which start differently */
                if (depth == 0 && strcasecmp(e.d_name, "VIDEO") != 0) scan_discs(path, 1);
            } else if (has_ext(e.d_name, ".iso") || has_ext(e.d_name, ".cso") ||
                       has_ext(e.d_name, ".zso") || has_ext(e.d_name, ".jso") ||
                       has_ext(e.d_name, ".dax")) {
                add_disc(path, e.d_name);
            }
        }
        memset(&e, 0, sizeof(e));
    }
    sceIoDclose(fd);
}

static void scan_eboots(const char *dir, const char *self) {
    SceIoDirent e;
    char path[256];

    SceUID fd = sceIoDopen(dir);
    if (fd < 0) return;
    memset(&e, 0, sizeof(e));
    while (sceIoDread(fd, &e) > 0) {
        if (e.d_name[0] != '.' && FIO_S_ISDIR(e.d_stat.st_mode) &&
            strcasecmp(e.d_name, "UPDATE") != 0 &&
            snprintf(path, sizeof(path), "%s/%s/EBOOT.PBP", dir, e.d_name) < (int)sizeof(path) &&
            (!self || strcasecmp(path, self) != 0)) {
            add_eboot(path, e.d_name);
        }
        memset(&e, 0, sizeof(e));
    }
    sceIoDclose(fd);
}

static int by_kind_then_title(const void *a, const void *b) {
    const Game *x = a, *y = b;
    int hx = x->kind == GAME_HOMEBREW, hy = y->kind == GAME_HOMEBREW;
    return hx != hy ? hx - hy : strcasecmp(x->title, y->title);
}

void games_scan(const char *self) {
    game_count = 0;
    scan_discs("ms0:/ISO", 0);
    scan_eboots("ms0:/PSP/GAME", self);
    qsort(games, game_count, sizeof(Game), by_kind_then_title);
}

int game_read_picture(const Game *g, int which, void **data, u32 *size) {
    static const char *names[] = { "PSP_GAME/ICON0.PNG", "PSP_GAME/PIC1.PNG", "PSP_GAME/ICON1.PMF",
                                   "PSP_GAME/SND0.AT3" };
    static const int places[] = { 3, 6, 4, 7 };     /* in the EBOOT.PBP header */
    int at_head = places[which];
    int ok = 0;

    *data = NULL;
    if (g->kind == GAME_DISC) {
        Disc d;
        u32 at;
        if (disc_open(&d, g->path) < 0) return -1;
        if (disc_find(&d, names[which], &at, size) == 0 && *size && *size <= MAX_PICTURE) {
            *data = memalign(64, *size);
            ok = *data && disc_read(&d, *data, at, *size) == 0;
        }
        disc_close(&d);
    } else {
        u32 head[10];
        SceUID fd = sceIoOpen(g->path, PSP_O_RDONLY, 0777);
        if (fd < 0) return -1;
        if (sceIoRead(fd, head, sizeof(head)) == sizeof(head) && head[at_head + 1] > head[at_head] &&
            head[at_head + 1] - head[at_head] <= MAX_PICTURE) {
            *size = head[at_head + 1] - head[at_head];
            *data = memalign(64, *size);
            sceIoLseek(fd, head[at_head], PSP_SEEK_SET);
            ok = *data && sceIoRead(fd, *data, *size) == (int)*size;
        }
        sceIoClose(fd);
    }
    return ok ? 0 : -1;
}

const char *game_kind_name(GameKind kind) {
    static const char *names[] = { "PSP", "PlayStation Store", "PS1", "App" };
    return names[kind];
}
