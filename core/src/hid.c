/* hid.c - HID descriptors, reports and class requests (see hid.h).
 *
 * References: USB HID 1.11 (sections 6.2, 7.2) and HID Usage Tables.
 */
#include "hid.h"

#include <string.h>

/* bmRequestType values (direction | type | recipient) */
#define RT_CLASS_IN          0xA1u      /* device-to-host, class, interface */
#define RT_CLASS_OUT         0x21u
#define RT_STD_IN_IFACE      0x81u      /* standard, interface              */

#define REQ_GET_DESCRIPTOR   0x06u
#define REQ_GET_REPORT       0x01u
#define REQ_GET_IDLE         0x02u
#define REQ_GET_PROTOCOL     0x03u
#define REQ_SET_IDLE         0x0Au
#define REQ_SET_PROTOCOL     0x0Bu

#define DT_HID               0x21u
#define DT_REPORT            0x22u
#define REPORT_TYPE_INPUT    0x01u

/* Buttons 1-3, X, Y, wheel, then AC Pan from the Consumer page. The first
 * 3 bytes are the boot mouse report, so boot protocol is a prefix. Size
 * mismatches with HID_REPORT_DESC_SIZE are a compile error (hid.h). */
const uint8_t HID_REPORT_DESC[] = {
    0x05, 0x01,             /* Usage Page (Generic Desktop)      */
    0x09, 0x02,             /* Usage (Mouse)                     */
    0xA1, 0x01,             /* Collection (Application)          */
    0x09, 0x01,             /*   Usage (Pointer)                 */
    0xA1, 0x00,             /*   Collection (Physical)           */
    0x05, 0x09,             /*     Usage Page (Button)           */
    0x19, 0x01,             /*     Usage Minimum (1)             */
    0x29, 0x03,             /*     Usage Maximum (3)             */
    0x15, 0x00,             /*     Logical Minimum (0)           */
    0x25, 0x01,             /*     Logical Maximum (1)           */
    0x95, 0x03,             /*     Report Count (3)              */
    0x75, 0x01,             /*     Report Size (1)               */
    0x81, 0x02,             /*     Input (Data, Variable, Abs)   */
    0x95, 0x01,             /*     Report Count (1)              */
    0x75, 0x05,             /*     Report Size (5)               */
    0x81, 0x03,             /*     Input (Constant): padding     */
    0x05, 0x01,             /*     Usage Page (Generic Desktop)  */
    0x09, 0x30,             /*     Usage (X)                     */
    0x09, 0x31,             /*     Usage (Y)                     */
    0x09, 0x38,             /*     Usage (Wheel)                 */
    0x15, 0x81,             /*     Logical Minimum (-127)        */
    0x25, 0x7F,             /*     Logical Maximum (127)         */
    0x75, 0x08,             /*     Report Size (8)               */
    0x95, 0x03,             /*     Report Count (3)              */
    0x81, 0x06,             /*     Input (Data, Variable, Rel)   */
    0x05, 0x0C,             /*     Usage Page (Consumer)         */
    0x0A, 0x38, 0x02,       /*     Usage (AC Pan)                */
    0x95, 0x01,             /*     Report Count (1)              */
    0x81, 0x06,             /*     Input (Data, Variable, Rel)   */
    0xC0,                   /*   End Collection                  */
    0xC0,                   /* End Collection                    */
};

const uint8_t HID_CLASS_DESC[HID_CLASS_DESC_SIZE] = {
    HID_CLASS_DESC_SIZE, DT_HID,
    0x11, 0x01,             /* bcdHID 1.11                       */
    0x00,                   /* no country code                   */
    0x01,                   /* one class descriptor follows:     */
    DT_REPORT,
    (uint8_t)(HID_REPORT_DESC_SIZE & 0xFFu), (uint8_t)(HID_REPORT_DESC_SIZE >> 8),
};

size_t hid_encode(const mouse_report_t *r, bool boot, uint8_t out[HID_REPORT_LEN])
{
    out[0] = r->buttons & 0x07u;
    out[1] = (uint8_t)r->x;
    out[2] = (uint8_t)r->y;
    if (boot) {
        return HID_BOOT_REPORT_LEN;
    }
    out[3] = (uint8_t)r->wheel;
    out[4] = (uint8_t)r->pan;
    return HID_REPORT_LEN;
}

void hid_reset(hid_state_t *h)
{
    memset(h, 0, sizeof(*h));
    h->protocol = HID_PROTOCOL_REPORT;
}

bool hid_boot(const hid_state_t *h)
{
    return h->protocol == HID_PROTOCOL_BOOT;
}

static uint16_t le16(const uint8_t *p)
{
    return (uint16_t)(p[0] | (p[1] << 8));
}

static hid_req_t answer(const uint8_t *src, uint16_t n, uint16_t wlen, const uint8_t **data,
                        uint16_t *len)
{
    *data = src;
    *len = n < wlen ? n : wlen;
    return HID_REQ_HANDLED;
}

static hid_req_t class_get(hid_state_t *h, uint8_t req, uint16_t value, uint16_t wlen,
                           const uint8_t **data, uint16_t *len)
{
    switch (req) {
    case REQ_GET_REPORT:
        if (value != (REPORT_TYPE_INPUT << 8)) {     /* input, report ID 0 */
            return HID_REQ_NOTSUPP;
        }
        return answer(h->last, hid_boot(h) ? HID_BOOT_REPORT_LEN : HID_REPORT_LEN, wlen,
                      data, len);
    case REQ_GET_IDLE:
        h->scratch = h->idle;
        return (value & 0xFFu) ? HID_REQ_NOTSUPP : answer(&h->scratch, 1, wlen, data, len);
    case REQ_GET_PROTOCOL:
        h->scratch = h->protocol;
        return answer(&h->scratch, 1, wlen, data, len);
    default:
        return HID_REQ_NOTSUPP;
    }
}

static hid_req_t class_set(hid_state_t *h, uint8_t req, uint16_t value)
{
    switch (req) {
    case REQ_SET_IDLE:
        if (value & 0xFFu) {            /* a report ID: we have none */
            return HID_REQ_NOTSUPP;
        }
        h->idle = (uint8_t)(value >> 8);
        return HID_REQ_HANDLED;
    case REQ_SET_PROTOCOL:
        if (value > HID_PROTOCOL_REPORT) {
            return HID_REQ_NOTSUPP;
        }
        h->protocol = (uint8_t)value;
        return HID_REQ_HANDLED;
    default:
        return HID_REQ_NOTSUPP;     /* SET_REPORT: a mouse has no outputs */
    }
}

hid_req_t hid_class_request(hid_state_t *h, const uint8_t setup[8], const uint8_t **data,
                            uint16_t *len)
{
    uint16_t value = le16(&setup[2]);

    if (le16(&setup[4]) != HID_INTERFACE) {
        return HID_REQ_NOTSUPP;
    }
    if (setup[0] == RT_CLASS_IN) {
        return class_get(h, setup[1], value, le16(&setup[6]), data, len);
    }
    if (setup[0] == RT_CLASS_OUT) {
        return class_set(h, setup[1], value);
    }
    return HID_REQ_NOTSUPP;
}

hid_req_t hid_get_descriptor(const uint8_t setup[8], const uint8_t **data, uint16_t *len)
{
    uint16_t value = le16(&setup[2]);
    uint16_t wlen = le16(&setup[6]);

    if (setup[0] != RT_STD_IN_IFACE || setup[1] != REQ_GET_DESCRIPTOR ||
        le16(&setup[4]) != HID_INTERFACE || (value & 0xFFu) != 0) {
        return HID_REQ_NOTSUPP;
    }
    switch (value >> 8) {
    case DT_HID:
        return answer(HID_CLASS_DESC, HID_CLASS_DESC_SIZE, wlen, data, len);
    case DT_REPORT:
        return answer(HID_REPORT_DESC, HID_REPORT_DESC_SIZE, wlen, data, len);
    default:
        return HID_REQ_NOTSUPP;
    }
}

void hid_sent(hid_state_t *h, const uint8_t *report, size_t len)
{
    /* Keep the buttons only: GET_REPORT and idle repeats must not move the
     * cursor again. Read before clearing, as report may be h->last itself. */
    uint8_t buttons = len > 0 ? report[0] : 0;

    memset(h->last, 0, sizeof(h->last));
    h->last[0] = buttons;
    h->since_sent_ms = 0;
}

bool hid_idle_due(hid_state_t *h, uint32_t dt_ms)
{
    if (h->idle == 0) {
        return false;
    }
    h->since_sent_ms += dt_ms;
    return h->since_sent_ms >= (uint32_t)h->idle * 4u;
}
