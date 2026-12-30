#ifndef USB_H
#define USB_H

/* Shares the Memory Stick with a computer. Close every file first, and do not
 * open any until usb_stop. usb_start returns 0 or an error code. */
int usb_start(void);
void usb_stop(void);
int usb_cable_connected(void);
int usb_in_use(void);

#endif
