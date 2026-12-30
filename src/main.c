#include <pspctrl.h>
#include <pspdebug.h>
#include <pspdisplay.h>
#include <pspkernel.h>
#include <psppower.h>
#include <string.h>

#include "games.h"
#include "launch.h"

PSP_MODULE_INFO("TougeLauncher", 0, 0, 2);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);
PSP_HEAP_SIZE_KB(-1024);

#define ROWS 24
#define WHITE 0xFFFFFFFF
#define GREY 0xFF999999
#define YELLOW 0xFF33CCFF
#define RED 0xFF5555FF

static volatile int running = 1;

static int on_exit(int a, int b, void *c) {
    (void)a; (void)b; (void)c;
    running = 0;
    return 0;
}

static int callback_thread(SceSize args, void *argp) {
    (void)args; (void)argp;
    sceKernelRegisterExitCallback(sceKernelCreateCallback("exit", on_exit, NULL));
    sceKernelSleepThreadCB();
    return 0;
}

/* The debug font only has ASCII, so other characters show as '?'. */
static void ascii(char *out, int size, const char *in) {
    int n = 0;
    for (; *in && n < size - 1; in++) {
        unsigned char c = *in;
        if ((c & 0xC0) == 0x80) continue;
        out[n++] = c >= 32 && c < 127 ? c : (c < 32 ? ' ' : '?');
    }
    out[n] = 0;
}

static void draw(int selected, int error) {
    char title[48];
    int top = selected - ROWS / 2;

    if (top > game_count - ROWS) top = game_count - ROWS;
    if (top < 0) top = 0;

    pspDebugScreenSetXY(0, 1);
    pspDebugScreenSetTextColor(WHITE);
    pspDebugScreenPrintf("  Touge Launcher    %d found    Battery %d%%   \n\n", game_count,
                         scePowerGetBatteryLifePercent());
    for (int i = top; i < top + ROWS; i++) {
        if (i < game_count) {
            ascii(title, sizeof(title), games[i].title);
            pspDebugScreenSetTextColor(i == selected ? YELLOW : GREY);
            pspDebugScreenPrintf(" %c %-5s %-47s\n", i == selected ? '>' : ' ',
                                 game_kind_name(games[i].kind), title);
        } else {
            pspDebugScreenPrintf("%-60s\n", i == 0 ? "  No games in ms0:/ISO or ms0:/PSP/GAME" : "");
        }
    }
    pspDebugScreenSetTextColor(WHITE);
    pspDebugScreenPrintf("\n  X Start   SQUARE Details   L/R Page   START Exit\n");
    if (error) {
        pspDebugScreenSetTextColor(RED);
        pspDebugScreenPrintf("  Could not start it. Error %08X\n", error);
    }
}

static void draw_details(const Game *g, int error) {
    static char text[1024], line[1024];

    game_describe(g, text, sizeof(text));
    pspDebugScreenClear();
    pspDebugScreenSetTextColor(YELLOW);
    ascii(line, sizeof(line), g->title);
    pspDebugScreenPrintf("\n  %s\n\n", line);
    pspDebugScreenSetTextColor(WHITE);
    for (char *row = strtok(text, "\n"); row; row = strtok(NULL, "\n")) {
        ascii(line, sizeof(line), row);
        pspDebugScreenPrintf("  %s\n", line);
    }
    pspDebugScreenPrintf("\n\n  X Start   TRIANGLE Start with EBOOT.BIN   O Back\n");
    if (error) {
        pspDebugScreenSetTextColor(RED);
        pspDebugScreenPrintf("\n  Could not start it. Error %08X\n", error);
    }
}

int main(int argc, char *argv[]) {
    int selected = 0, error = 0, redraw = 1, held = 0, details = 0;
    unsigned before = PSP_CTRL_CROSS;   /* ignore the press that opened the app */

    SceUID t = sceKernelCreateThread("callbacks", callback_thread, 0x11, 0xFA0, 0, 0);
    if (t >= 0) sceKernelStartThread(t, 0, 0);

    pspDebugScreenInit();
    pspDebugScreenPrintf("\n  Looking for games...\n");
    games_scan(argc > 0 ? argv[0] : NULL);
    pspDebugScreenClear();

    while (running) {
        SceCtrlData pad;
        sceCtrlReadBufferPositive(&pad, 1);
        unsigned now = pad.Buttons;
        unsigned pressed = now & ~before;
        held = now && now == before ? held + 1 : 0;
        if (held > 20 && held % 4 == 0) pressed |= now & (PSP_CTRL_UP | PSP_CTRL_DOWN);
        before = now;

        if (details) {
            int back = pressed & PSP_CTRL_CIRCLE;
            if (pressed & (PSP_CTRL_CROSS | PSP_CTRL_TRIANGLE)) {
                error = game_launch(&games[selected], pressed & PSP_CTRL_TRIANGLE);
                draw_details(&games[selected], error);
            }
            if (back) {
                details = error = 0;
                redraw = 1;
                pspDebugScreenClear();
                draw(selected, error);
            }
            sceDisplayWaitVblankStart();
            continue;
        }
        if ((pressed & PSP_CTRL_SQUARE) && game_count) {
            details = 1;
            error = 0;
            draw_details(&games[selected], error);
            continue;
        }

        int next = selected;
        if (pressed & PSP_CTRL_UP) next--;
        if (pressed & PSP_CTRL_DOWN) next++;
        if (pressed & PSP_CTRL_LTRIGGER) next -= ROWS;
        if (pressed & PSP_CTRL_RTRIGGER) next += ROWS;
        if (next >= game_count) next = game_count - 1;
        if (next < 0) next = 0;
        if (next != selected) {
            selected = next;
            redraw = 1;
        }
        if ((pressed & PSP_CTRL_CROSS) && game_count) {
            error = game_launch(&games[selected], 0);
            redraw = 1;
        }
        if (pressed & PSP_CTRL_START) break;

        if (redraw) draw(selected, error);
        redraw = 0;
        sceDisplayWaitVblankStart();
    }
    sceKernelExitGame();
    return 0;
}
