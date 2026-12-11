/* usb_mouse.h - the Blue Pill as a USB HID mouse (libopencm3 glue).
 *
 * The decisions (descriptors, class requests, protocol, idle rate) live in
 * core/hid.c and are tested on the PC; this file only moves bytes between
 * them and libopencm3's USB stack. Call usb_mouse_poll() very often.
 */
#ifndef USB_MOUSE_H
#define USB_MOUSE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "hid.h"

void usb_mouse_init(void);
void usb_mouse_poll(void);

/* Configured by the PC and not suspended. */
bool usb_mouse_ready(void);

/* The interrupt endpoint is free: the last report was collected. */
bool usb_mouse_can_send(void);

/* Send report bytes (only when usb_mouse_can_send()). */
void usb_mouse_send(const uint8_t *report, size_t len);

/* The class state: protocol, idle rate, last report. */
hid_state_t *usb_mouse_hid(void);

/* true once after the PC wakes from sleep. */
bool usb_mouse_take_resumed(void);

#endif
