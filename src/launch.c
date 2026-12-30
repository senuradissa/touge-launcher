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

/* Picks the program to run from a disc image. */
static const char *disc_program(const char *path) {
    const char *program = "disc0:/PSP_GAME/SYSDIR/EBOOT.BIN";
    Disc d;
    u32 at, size, magic = 0;

    if (disc_open(&d, path) < 0) return program;
    if (disc_find(&d, "PSP_GAME/SYSDIR/EBOOT.OLD", &at, &size) == 0)
        program = "disc0:/PSP_GAME/SYSDIR/EBOOT.OLD";
    else if (disc_find(&d, "PSP_GAME/SYSDIR/BOOT.BIN", &at, &size) == 0 && size >= 4 &&
             disc_read(&d, &magic, at, 4) == 0 && magic != 0)
        program = "disc0:/PSP_GAME/SYSDIR/BOOT.BIN";
    disc_close(&d);
    return program;
}

int game_launch(const Game *g) {
    static struct SceKernelLoadExecVSHParam param;
    static char path[256], arg[256];
    int api;

    memset(&param, 0, sizeof(param));
    param.size = sizeof(param);
    snprintf(path, sizeof(path), "%s", g->path);

    if (g->kind == GAME_DISC) {
        api = API_DISC;
        /* An installed game update runs in place of the program on the disc.
         * The disc's id may be written ULUS-10041 or ULUS10041. */
        char id[16];
        int n = 0;
        for (const char *c = g->id; *c; c++)
            if (*c != '-') id[n++] = *c;
        id[n] = 0;
        snprintf(arg, sizeof(arg), "ms0:/PSP/GAME/%s/PBOOT.PBP", id);
        if (n && file_exists(arg)) api = API_DISC_UPDATED;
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
