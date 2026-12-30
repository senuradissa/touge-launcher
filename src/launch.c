#include <pspiofilemgr.h>
#include <pspumd.h>
#include <stdio.h>
#include <string.h>
#include <systemctrl.h>
#include <systemctrl_se.h>

#include "disc.h"
#include "launch.h"

/* How the PSP is told what kind of program is starting (Memory Stick values). */
#define API_HOMEBREW 0x141
#define API_DISC 0x123
#define API_DISC_UPDATED 0x124
#define API_PS1 0x144

static int file_exists(const char *path) {
    SceIoStat st;
    return sceIoGetstat(path, &st) >= 0;
}

/* Picks the program to run from a disc image. BOOT.BIN is never used: on some
 * discs it is a leftover that does not match the game, and starting it hangs
 * the PSP. EBOOT.OLD is the original program on discs patched for old firmware. */
static const char *disc_program(const char *path) {
    const char *program = "disc0:/PSP_GAME/SYSDIR/EBOOT.BIN";
    Disc d;
    u32 at, size;

    if (disc_open(&d, path) < 0) return program;
    if (disc_find(&d, "PSP_GAME/SYSDIR/EBOOT.OLD", &at, &size) == 0)
        program = "disc0:/PSP_GAME/SYSDIR/EBOOT.OLD";
    disc_close(&d);
    return program;
}

/* Path of an installed update for a disc. The disc's id may be written
 * ULUS-10041 or ULUS10041. Returns 0 when there is none. */
static int disc_update(const Game *g, char *out, int size) {
    char id[16];
    int n = 0;

    for (const char *c = g->id; *c; c++)
        if (*c != '-') id[n++] = *c;
    id[n] = 0;
    snprintf(out, size, "ms0:/PSP/GAME/%s/PBOOT.PBP", id);
    return n && file_exists(out);
}

void game_describe(const Game *g, char *out, int size) {
    static const char *names[] = { "EBOOT.BIN", "BOOT.BIN", "EBOOT.OLD" };
    char path[256];
    Disc d;
    u32 at, bytes, magic;
    int n = snprintf(out, size, "File: %s\nId: %s\n", g->path, g->id[0] ? g->id : "none");

    if (g->kind != GAME_DISC || n >= size) return;
    if (disc_open(&d, g->path) < 0) {
        snprintf(out + n, size - n, "Disc could not be read\n");
        return;
    }
    n += snprintf(out + n, size - n, "Packed: %s\n", d.compressed ? "CSO" : "no");
    for (int i = 0; i < 3 && n < size; i++) {
        char inside[48];
        snprintf(inside, sizeof(inside), "PSP_GAME/SYSDIR/%s", names[i]);
        magic = 0;
        if (disc_find(&d, inside, &at, &bytes) < 0) {
            n += snprintf(out + n, size - n, "%-9s none\n", names[i]);
        } else {
            disc_read(&d, &magic, at, 4);
            n += snprintf(out + n, size - n, "%-9s %u bytes, starts %08X\n", names[i],
                          (unsigned)bytes, (unsigned)magic);
        }
    }
    disc_close(&d);
    if (n < size)
        n += snprintf(out + n, size - n, "Update: %s\n",
                      disc_update(g, path, sizeof(path)) ? path : "none");
    if (n < size) snprintf(out + n, size - n, "Would run: %s\n", disc_program(g->path));
}

int game_launch(const Game *g, int use_eboot) {
    static struct SceKernelLoadExecVSHParam param;
    static char path[256], arg[256];
    int api;

    memset(&param, 0, sizeof(param));
    param.size = sizeof(param);
    snprintf(path, sizeof(path), "%s", g->path);

    if (g->kind == GAME_DISC) {
        api = API_DISC;
        /* An installed game update runs in place of the program on the disc. */
        if (use_eboot) snprintf(arg, sizeof(arg), "disc0:/PSP_GAME/SYSDIR/EBOOT.BIN");
        else if (disc_update(g, arg, sizeof(arg))) api = API_DISC_UPDATED;
        else snprintf(arg, sizeof(arg), "%s", disc_program(path));
        param.key = "umdemu";
        sctrlSESetDiscType(PSP_UMD_TYPE_GAME);
        sctrlSESetBootConfFileIndex(MODE_NP9660);
        sctrlSESetUmdFile(path);
    } else if (g->kind == GAME_STORE) {
        api = API_DISC;
        snprintf(arg, sizeof(arg), "%s", path);
        char *slash = strrchr(arg, '/');
        if (slash) snprintf(slash, sizeof(arg) - (slash - arg), "/PBOOT.PBP");
        if (file_exists(arg)) api = API_DISC_UPDATED;
        else snprintf(arg, sizeof(arg), "disc0:/PSP_GAME/SYSDIR/EBOOT.BIN");
        param.key = "umdemu";
        sctrlSESetBootConfFileIndex(MODE_UMD);
        sctrlSESetUmdFile("");
    } else {
        api = g->kind == GAME_PS1 ? API_PS1 : API_HOMEBREW;
        param.key = g->kind == GAME_PS1 ? "pops" : "game";
        snprintf(arg, sizeof(arg), "%s", path);
    }

    param.args = strlen(arg) + 1;
    param.argp = arg;
    return sctrlKernelLoadExecVSHWithApitype(api, path, &param);
}
