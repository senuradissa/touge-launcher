#include <pspkernel.h>
#include <pspdebug.h>
#include <pspdisplay.h>
#include <pspctrl.h>
#include <psppower.h>

PSP_MODULE_INFO("TougeTest", 0, 1, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);
PSP_HEAP_SIZE_KB(-1024);

static volatile int running = 1;
static int on_exit(int a, int b, void *c) { (void)a; (void)b; (void)c; running = 0; return 0; }
static int cb_thread(SceSize args, void *argp) {
    (void)args; (void)argp;
    sceKernelRegisterExitCallback(sceKernelCreateCallback("exit", on_exit, NULL));
    sceKernelSleepThreadCB();
    return 0;
}

int main(void) {
    int t = sceKernelCreateThread("cb", cb_thread, 0x11, 0xFA0, 0, 0);
    if (t >= 0) sceKernelStartThread(t, 0, 0);
    pspDebugScreenInit();
    sceCtrlSetSamplingCycle(0);
    sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);
    while (running) {
        SceCtrlData pad;
        sceCtrlReadBufferPositive(&pad, 1);
        pspDebugScreenSetXY(0, 2);
        pspDebugScreenPrintf("  Touge launcher: toolchain test\n\n");
        pspDebugScreenPrintf("  CPU %d MHz   Battery %d%%   \n", scePowerGetCpuClockFrequency(), scePowerGetBatteryLifePercent());
        pspDebugScreenPrintf("  Free memory %d KB   \n", (int)(sceKernelTotalFreeMemSize() / 1024));
        pspDebugScreenPrintf("  Buttons %08X   \n\n  Press START to exit\n", pad.Buttons);
        if (pad.Buttons & PSP_CTRL_START) break;
        sceDisplayWaitVblankStart();
    }
    sceKernelExitGame();
    return 0;
}
