#include <kubridge.h>
#include <pspkernel.h>
#include <pspusb.h>
#include <pspusbstor.h>

#include "usb.h"

#define PRODUCT 0x1C8   /* a PSP in USB storage mode */

int usb_start(void) {
    static const char *drivers[] = {
        "flash0:/kd/semawm.prx", "flash0:/kd/usbstor.prx", "flash0:/kd/usbstormgr.prx",
        "flash0:/kd/usbstorms.prx", "flash0:/kd/usbstorboot.prx",
    };
    static int loaded;
    int error;

    if (!loaded) {
        for (int i = 0; i < 5; i++) {
            SceUID module = kuKernelLoadModule(drivers[i], 0, NULL);
            /* One that is loaded already is fine; a real problem shows up below. */
            if (module >= 0) sceKernelStartModule(module, 0, NULL, NULL, NULL);
        }
        loaded = 1;
    }
    if ((error = sceUsbStart(PSP_USBBUS_DRIVERNAME, 0, 0)) < 0) return error;
    if ((error = sceUsbStart(PSP_USBSTOR_DRIVERNAME, 0, 0)) < 0) {
        sceUsbStop(PSP_USBBUS_DRIVERNAME, 0, 0);
        return error;
    }
    if ((error = sceUsbActivate(PRODUCT)) < 0) {
        sceUsbStop(PSP_USBSTOR_DRIVERNAME, 0, 0);
        sceUsbStop(PSP_USBBUS_DRIVERNAME, 0, 0);
        return error;
    }
    return 0;
}

void usb_stop(void) {
    sceUsbDeactivate(PRODUCT);
    sceUsbStop(PSP_USBSTOR_DRIVERNAME, 0, 0);
    sceUsbStop(PSP_USBBUS_DRIVERNAME, 0, 0);
}

int usb_cable_connected(void) {
    return sceUsbGetState() & PSP_USB_CABLE_CONNECTED;
}

int usb_in_use(void) {
    return sceUsbGetState() & PSP_USB_CONNECTION_ESTABLISHED;
}
