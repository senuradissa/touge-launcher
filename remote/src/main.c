/* A test of the PSP-1000's infrared port as a TV remote: power and volume for
 * Toshiba TVs, in the three kinds of burst they use.
 *
 * The port is made for IrDA: it sends bytes, with a short flash for every 0 bit.
 * A TV wants bursts of 36 to 38 thousand flashes a second. The byte 0x55 has a 0
 * in every second bit, so at twice that many bits a second it makes just that.
 *
 * Result: signal 1 works on a real Toshiba TV, but only from right next to it, and
 * no strength reaches further. The port is too weak, so this stayed a test.
 *
 * The codes come from IRDB (github.com/probonopd/irdb) and Flipper-IRDB. How to
 * tune the port was learned from BeamPSP (github.com/NarcisUntaru/BeamPSP). */
#include <kubridge.h>
#include <pspctrl.h>
#include <pspdebug.h>
#include <pspkernel.h>
#include <psputility.h>
#include <stdio.h>
#include <string.h>

PSP_MODULE_INFO("ToshibaRemoteTest", 0, 1, 1);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER);

#define print pspDebugScreenPrintf
#define FLASHES 0x55
#define DARK 0xFF       /* one flash per byte, which a TV ignores */

/* Requests to the irda0: driver. */
#define SET_BAUD 0x05010001
#define STOP_SENDING 0x05000007

enum { POWER, VOLUME_UP, VOLUME_DOWN, MUTE, KEYS };
enum { NEC, RC5 };
static const char *key_names[KEYS] = { "Power", "Volume up", "Volume down", "Mute" };
static const struct {
    const char *name;
    int kind, carrier, address, keys[KEYS];
} sets[] = {
    { "1: most Toshiba TVs", NEC, 38000, 0xBF40, { 0x12, 0x1A, 0x1E, 0x10 } },
    { "2: newer Fire TV models", NEC, 38000, 0x7D02, { 0x46, 0x0C, 0x19, 0x4C } },
    { "3: some European models", RC5, 36000, 1, { 12, 16, 17, 13 } },
};
#define SETS 3

/* Ways to reach further. A longer flash is more light, up to half of the time.
 * TVs differ in the flashes a second they hear best. flash is in eighths of a
 * microsecond, and shift is added to the carrier. */
static const struct { const char *name; int flash, times, shift; } strengths[] = {
    { "1: as before", 64, 1, 0 },
    { "2: sent 3 times", 64, 3, 0 },
    { "3: 3 times, longer flashes", 80, 3, 0 },
    { "4: 3 times, longest flashes", 104, 3, 0 },
    { "5: like 4, a little slower", 104, 3, -1000 },
    { "6: like 4, a little faster", 104, 3, 1000 },
};
#define STRENGTHS 6
#define PERIOD 110000   /* microseconds from one signal to the next */

static volatile int running = 1;
static int port = -1;

/* A signal being made: light and dark for so many microseconds. */
static u8 burst[1024];
static int length, carrier;
static u64 time_us;

static void begin(int hz) {
    length = 0;
    time_us = 0;
    carrier = hz;
}

/* Rounds the total and not each part, so errors do not add up. A byte is ten
 * bits, which is five flashes. */
static void add(int light, int us) {
    time_us += us;
    int end = (int)((time_us * carrier + 2500000) / 5000000);
    while (length < end && length < (int)sizeof(burst)) burst[length++] = light ? FLASHES : DARK;
}

static void make_nec(int hz, int address, int key) {
    u32 bits = address | key << 16 | (u32)(~key & 0xFF) << 24;
    begin(hz);
    add(1, 9000);
    add(0, 4500);
    for (int i = 0; i < 32; i++) {
        add(1, 563);
        add(0, bits >> i & 1 ? 1688 : 563);
    }
    add(1, 563);
}

/* What NEC remotes send while a key is held. */
static void make_nec_repeat(int hz) {
    begin(hz);
    add(1, 9000);
    add(0, 2250);
    add(1, 563);
}

static void make_rc5(int hz, int address, int key, int toggle) {
    int bits = 3 << 12 | toggle << 11 | address << 6 | key;
    begin(hz);
    for (int i = 13; i >= 0; i--) {
        int one = bits >> i & 1;
        add(!one, 889);
        add(one, 889);
    }
}

/* Runs in the kernel, which alone may touch the port's registers. The driver
 * only knows the usual speeds, so this sets the divisors itself. They are lost
 * when the port is opened again or the PSP switched off. */
#define REGISTER(at) (*(volatile u32 *)(0xBE540000 + (at)))
static int tune(u32 whole, u32 part, u32 flash) {
    for (int i = 0; REGISTER(0x18) & 8; i++)
        if (i > 1000000) return -1;     /* still busy */
    u32 control = REGISTER(0x30);
    REGISTER(0x30) = control & ~1;
    REGISTER(0x24) = whole;
    REGISTER(0x28) = part;
    REGISTER(0x20) = flash;             /* length of a flash, in eighths of a microsecond */
    REGISTER(0x2C) = REGISTER(0x2C);    /* makes the speed count */
    REGISTER(0x30) = control | 4;       /* use that length */
    return 0;
}

static int set_carrier(int hz, int flash) {
    int usual = 115200;
    KernelCallArg call;
    /* The clock is 24 MHz; the divisor counts in 64ths of 16 bits. */
    u32 divisor = (24000000u * 4 + hz) / (2 * hz);

    int error = sceIoIoctl(port, SET_BAUD, &usual, sizeof(usual), NULL, 0);
    if (error < 0) return error;
    memset(&call, 0, sizeof(call));
    call.arg1 = divisor >> 6;
    call.arg2 = divisor & 63;
    call.arg3 = flash;
    error = kuKernelCall((void *)tune, &call);
    return error < 0 ? error : (int)call.ret1;
}

static int send(void) {
    int done = 0;
    for (int tries = 0; done < length && tries < 1000; tries++) {
        int n = sceIoWrite(port, burst + done, length - done);
        if (n < 0) return n;
        done += n;
        if (!n) sceKernelDelayThread(500);
    }
    return done == length ? 0 : -1;
}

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

static void draw(int set, int strength, const char *status) {
    pspDebugScreenSetXY(0, 2);
    print("   Toshiba remote test\n\n");
    print("   Signal    %-30s\n\n", sets[set].name);
    print("   Strength  %-30s\n\n\n", strengths[strength].name);
    print("   L / R          Choose the strength\n\n");
    print("   Left / Right   Choose the signal\n\n");
    print("   Up / Down      Volume\n\n");
    print("   Square         Mute\n\n");
    print("   Triangle       Power\n\n");
    print("   HOME           Quit\n\n\n");
    print("   Point the top edge of the PSP at the TV,\n");
    print("   and see how far away the volume still works.\n\n\n");
    print("   %-50s", status);
}

int main(void) {
    SceCtrlData pad;
    unsigned before = ~0u;
    int set = 0, strength = 0, tuned = 0, toggle = 0, holding = -1, error;
    char status[64] = "Ready";
    u64 next = 0;

    SceUID t = sceKernelCreateThread("callbacks", callback_thread, 0x11, 0xFA0, 0, 0);
    if (t >= 0) sceKernelStartThread(t, 0, 0);
    pspDebugScreenInit();
    sceCtrlSetSamplingMode(PSP_CTRL_MODE_DIGITAL);

#ifdef DUMP     /* for the emulator: writes every signal to a file instead */
    FILE *f = fopen("signals.bin", "wb");
    for (int s = 0; s < SETS; s++)
        for (int k = 0; k < KEYS; k++) {
            if (sets[s].kind == NEC) make_nec(sets[s].carrier, sets[s].address, sets[s].keys[k]);
            else make_rc5(sets[s].carrier, sets[s].address, sets[s].keys[k], k & 1);
            fwrite(&length, 4, 1, f);
            fwrite(burst, 1, length, f);
        }
    make_nec_repeat(38000);
    fwrite(&length, 4, 1, f);
    fwrite(burst, 1, length, f);
    for (int hz = 37000; hz <= 39000; hz += 2000) {
        make_nec(hz, sets[0].address, sets[0].keys[VOLUME_UP]);
        fwrite(&length, 4, 1, f);
        fwrite(burst, 1, length, f);
    }
    fclose(f);
#endif

    int module = sceUtilityLoadModule(PSP_MODULE_IRDA);
    port = sceIoOpen("irda0:", PSP_O_RDWR, 0);
    if (port < 0) snprintf(status, sizeof(status), "No infrared port. Errors %08X %08X", module, port);

    while (running) {
        sceCtrlReadBufferPositive(&pad, 1);
        unsigned pressed = pad.Buttons & ~before;
        before = pad.Buttons;

        int step = !!(pressed & PSP_CTRL_RIGHT) - !!(pressed & PSP_CTRL_LEFT);
        if (step) {
            set = (set + step + SETS) % SETS;
            holding = -1;
            if (port >= 0) snprintf(status, sizeof(status), "Ready");
        }
        step = !!(pressed & PSP_CTRL_RTRIGGER) - !!(pressed & PSP_CTRL_LTRIGGER);
        if (step) {
            strength = (strength + step + STRENGTHS) % STRENGTHS;
            tuned = 0;
        }
        static const struct { unsigned button; int key; } buttons[] = {
            { PSP_CTRL_TRIANGLE, POWER }, { PSP_CTRL_UP, VOLUME_UP }, { PSP_CTRL_DOWN, VOLUME_DOWN },
            { PSP_CTRL_SQUARE, MUTE },
        };
        int key = -1, again = 0;
        for (int i = 0; i < 4; i++) {
            if (pressed & buttons[i].button) {
                key = buttons[i].key;
                holding = i;
            } else if (holding == i) {
                /* Only the volume repeats. */
                if (!(pad.Buttons & buttons[i].button)) holding = -1;
                else if (buttons[i].key != POWER && buttons[i].key != MUTE) key = buttons[i].key, again = 1;
            }
        }
        if (key >= 0 && port >= 0 && (!again || sceKernelGetSystemTimeWide() >= (SceInt64)next)) {
            int hz = sets[set].carrier + strengths[strength].shift;
            /* Sent twice, power would switch the TV on and off again. */
            int times = key == POWER || key == MUTE ? 1 : strengths[strength].times;

            error = 0;
            if (tuned != hz) {
                error = set_carrier(hz, strengths[strength].flash);
                tuned = error < 0 ? 0 : hz;
            }
            if (!again) toggle ^= 1;
            if (sets[set].kind == RC5) make_rc5(hz, sets[set].address, sets[set].keys[key], toggle);
            else if (again && times == 1) make_nec_repeat(hz);
            else make_nec(hz, sets[set].address, sets[set].keys[key]);
            for (int i = 0; i < times && error >= 0; i++) {
                SceInt64 wait = (SceInt64)next - sceKernelGetSystemTimeWide();
                if (wait > 0 && wait <= PERIOD) sceKernelDelayThread((unsigned)wait);
                next = sceKernelGetSystemTimeWide() + PERIOD;
                error = send();
            }
            if (error < 0) snprintf(status, sizeof(status), "Could not send. Error %08X", error);
            else snprintf(status, sizeof(status), "Sent %s", key_names[key]);
        }
        draw(set, strength, status);
    }

    if (port >= 0) {
        int usual = 115200;
        sceIoIoctl(port, STOP_SENDING, NULL, 0, NULL, 0);
        sceIoIoctl(port, SET_BAUD, &usual, sizeof(usual), NULL, 0);
        sceIoClose(port);
    }
    if (module >= 0) sceUtilityUnloadModule(PSP_MODULE_IRDA);
    sceKernelExitGame();
    return 0;
}
