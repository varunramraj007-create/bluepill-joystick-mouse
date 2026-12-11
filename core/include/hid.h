/* hid.h - the USB HID side of the mouse: descriptors, reports and the
 * class requests a PC (or a BIOS) sends.
 *
 * Everything here works on raw bytes (the 8-byte setup packet, report
 * bytes) so it can be tested on the PC without a USB stack; the firmware
 * glue only passes bytes in and out.
 */
#ifndef HID_H
#define HID_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint8_t buttons;            /* BTN_LEFT | BTN_RIGHT | BTN_MIDDLE */
    int8_t  x, y;               /* +x right, +y down                 */
    int8_t  wheel;              /* + = scroll up                     */
    int8_t  pan;                /* + = scroll right                  */
} mouse_report_t;

#define HID_REPORT_LEN       5u     /* report protocol            */
#define HID_BOOT_REPORT_LEN  3u     /* boot protocol (BIOS)       */
#define HID_REPORT_DESC_SIZE 61u
#define HID_CLASS_DESC_SIZE  9u
#define HID_INTERFACE        0u

extern const uint8_t HID_REPORT_DESC[HID_REPORT_DESC_SIZE];
extern const uint8_t HID_CLASS_DESC[HID_CLASS_DESC_SIZE];

/* Report bytes; in boot protocol only buttons, X and Y. Returns length. */
size_t hid_encode(const mouse_report_t *r, bool boot, uint8_t out[HID_REPORT_LEN]);

#define HID_PROTOCOL_BOOT    0u
#define HID_PROTOCOL_REPORT  1u

typedef struct {
    uint8_t  protocol;
    uint8_t  idle;              /* 4 ms units; 0 = only on change */
    uint32_t since_sent_ms;
    uint8_t  last[HID_REPORT_LEN];  /* buttons last sent, no motion: GET_REPORT / repeats */
    uint8_t  scratch;           /* answer to GET_IDLE / GET_PROTOCOL */
} hid_state_t;

/* Power-up and every bus reset: report protocol, idle 0 (HID 1.11 7.2.6). */
void hid_reset(hid_state_t *h);

bool hid_boot(const hid_state_t *h);

typedef enum {
    HID_REQ_NOTSUPP,            /* stall: not ours, or not valid */
    HID_REQ_HANDLED,
} hid_req_t;

/* Class requests (GET/SET_IDLE, GET/SET_PROTOCOL, GET_REPORT). For a GET,
 * *data and *len are set to the answer, already cut to wLength. */
hid_req_t hid_class_request(hid_state_t *h, const uint8_t setup[8], const uint8_t **data,
                            uint16_t *len);

/* Standard GET_DESCRIPTOR for the HID (0x21) and report (0x22) descriptors. */
hid_req_t hid_get_descriptor(const uint8_t setup[8], const uint8_t **data, uint16_t *len);

/* Call after a report went out (report may be h->last, for an idle repeat). */
void hid_sent(hid_state_t *h, const uint8_t *report, size_t len);

/* Every 1 ms: true when the idle rate says the last report is due again. */
bool hid_idle_due(hid_state_t *h, uint32_t dt_ms);

#endif
