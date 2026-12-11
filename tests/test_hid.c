/* test_hid.c - report descriptor, reports, and the requests a PC sends.
 *
 * The report descriptor is checked by walking it item by item, the way a
 * host's HID parser does, instead of comparing bytes with themselves.
 */
#include "hid.h"
#include "test_util.h"

/* ---- a small HID report descriptor parser --------------------------- */

typedef struct {
    uint16_t page;
    uint16_t usage;                 /* first usage of the field          */
    uint16_t usage_max;
    uint8_t  size, count;
    uint8_t  flags;                 /* Input item data: 0x02 var, 0x04 rel */
    uint16_t bit;                   /* where it starts in the report      */
} field_t;

typedef struct {
    field_t  f[8];
    int      nf;
    uint16_t bits;
    int      depth, max_depth, collections;
    bool     ok;
} parsed_t;

static uint32_t item_value(const uint8_t *p, int n)
{
    uint32_t v = 0;

    for (int i = 0; i < n; i++) {
        v |= (uint32_t)p[i] << (8 * i);
    }
    return v;
}

static parsed_t parse(const uint8_t *d, size_t len)
{
    parsed_t r = { .ok = true };
    uint16_t page = 0, umin = 0, umax = 0, usages[4];
    uint8_t size = 0, count = 0;
    int nu = 0;

    for (size_t i = 0; i < len && r.ok;) {
        uint8_t pre = d[i];
        int n = (pre & 3) == 3 ? 4 : (pre & 3);
        if (i + 1 + (size_t)n > len) {
            r.ok = false;
            break;
        }
        uint32_t v = item_value(&d[i + 1], n);
        switch (pre & 0xFC) {
        case 0x04: page = (uint16_t)v; break;                       /* Usage Page   */
        case 0x74: size = (uint8_t)v; break;                        /* Report Size  */
        case 0x94: count = (uint8_t)v; break;                       /* Report Count */
        case 0x08: if (nu < 4) { usages[nu++] = (uint16_t)v; } break;  /* Usage  */
        case 0x18: umin = (uint16_t)v; break;
        case 0x28: umax = (uint16_t)v; break;
        case 0xA0: r.depth++; r.collections++;                      /* Collection   */
                   r.max_depth = r.depth > r.max_depth ? r.depth : r.max_depth;
                   nu = 0; break;
        case 0xC0: r.depth--; r.ok = r.depth >= 0; break;           /* End Coll.    */
        case 0x80:                                                  /* Input        */
            for (int k = 0; k < (nu ? nu : 1) && r.nf < 8; k++) {
                field_t *f = &r.f[r.nf++];
                f->page = page;
                f->usage = nu ? usages[k] : umin;
                f->usage_max = nu ? usages[k] : umax;
                f->size = size;
                f->count = nu ? 1 : count;
                f->flags = (uint8_t)v;
                f->bit = r.bits;
                r.bits = (uint16_t)(r.bits + f->size * f->count);
            }
            if (nu && count > nu) {
                r.bits = (uint16_t)(r.bits + size * (count - nu));
            }
            nu = 0; umin = umax = 0;
            break;
        default: break;
        }
        i += 1 + (size_t)n;
    }
    r.ok = r.ok && r.depth == 0;
    return r;
}

static const field_t *find(const parsed_t *p, uint16_t page, uint16_t usage)
{
    for (int i = 0; i < p->nf; i++) {
        if (p->f[i].page == page && p->f[i].usage == usage) {
            return &p->f[i];
        }
    }
    return NULL;
}

static void test_report_descriptor_layout(void)
{
    parsed_t p = parse(HID_REPORT_DESC, HID_REPORT_DESC_SIZE);
    const field_t *f;

    CHECK(p.ok);
    CHECK_INT(p.collections, 2);                    /* application, physical */
    CHECK_INT(p.bits, HID_REPORT_LEN * 8);
    CHECK_INT(HID_REPORT_DESC[0], 0x05);            /* starts: Usage Page  */
    CHECK_INT(HID_REPORT_DESC[1], 0x01);            /*   Generic Desktop   */
    CHECK_INT(HID_REPORT_DESC[3], 0x02);            /*   Usage (Mouse)     */
    f = find(&p, 0x09, 1);                          /* buttons 1..3        */
    CHECK(f && f->bit == 0 && f->size == 1 && f->count == 3 && f->usage_max == 3);
    CHECK(f && (f->flags & 0x01) == 0 && (f->flags & 0x02));
    f = find(&p, 0x01, 0x30);                       /* X: byte 1, relative */
    CHECK(f && f->bit == 8 && f->size == 8 && (f->flags & 0x06) == 0x06);
    f = find(&p, 0x01, 0x31);                       /* Y: byte 2           */
    CHECK(f && f->bit == 16 && f->size == 8 && (f->flags & 0x06) == 0x06);
    f = find(&p, 0x01, 0x38);                       /* wheel: byte 3       */
    CHECK(f && f->bit == 24 && (f->flags & 0x06) == 0x06);
    f = find(&p, 0x0C, 0x238);                      /* AC Pan: byte 4      */
    CHECK(f && f->bit == 32 && (f->flags & 0x06) == 0x06);
}

static void test_class_descriptor(void)
{
    CHECK_INT(HID_CLASS_DESC[0], HID_CLASS_DESC_SIZE);
    CHECK_INT(HID_CLASS_DESC[1], 0x21);
    CHECK_INT(HID_CLASS_DESC[2] | HID_CLASS_DESC[3] << 8, 0x0111);
    CHECK_INT(HID_CLASS_DESC[5], 1);                /* one class descriptor */
    CHECK_INT(HID_CLASS_DESC[6], 0x22);             /* ... the report one   */
    CHECK_INT(HID_CLASS_DESC[7] | HID_CLASS_DESC[8] << 8, HID_REPORT_DESC_SIZE);
}

static void test_encode(void)
{
    uint8_t b[HID_REPORT_LEN];
    mouse_report_t r = { 0x05, -3, 127, -1, 2 };

    CHECK_INT(hid_encode(&r, false, b), 5);
    CHECK(b[0] == 0x05 && b[1] == 0xFD && b[2] == 0x7F && b[3] == 0xFF && b[4] == 0x02);
    memset(b, 0xAA, sizeof(b));
    CHECK_INT(hid_encode(&r, true, b), 3);
    CHECK(b[0] == 0x05 && b[1] == 0xFD && b[2] == 0x7F);
    r.buttons = 0xFF;
    hid_encode(&r, false, b);
    CHECK_INT(b[0], 0x07);                          /* padding bits stay 0 */
}

/* ---- requests ---------------------------------------------------------- */

static hid_req_t req(hid_state_t *h, const uint8_t s[8], const uint8_t **d, uint16_t *len)
{
    *d = NULL;
    *len = 0;
    return hid_class_request(h, s, d, len);
}

static void test_linux_and_windows_enumeration(void)
{
    hid_state_t h;
    const uint8_t *d;
    uint16_t len;
    const uint8_t set_idle0[8] = { 0x21, 0x0A, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 };
    const uint8_t get_hid[8] = { 0x81, 0x06, 0x00, 0x21, 0x00, 0x00, 0x09, 0x00 };
    const uint8_t get_rep[8] = { 0x81, 0x06, 0x00, 0x22, 0x00, 0x00, 0x83, 0x00 };
    const uint8_t get_rep_short[8] = { 0x81, 0x06, 0x00, 0x22, 0x00, 0x00, 0x10, 0x00 };

    hid_reset(&h);
    CHECK_INT(req(&h, set_idle0, &d, &len), HID_REQ_HANDLED);
    CHECK_INT(h.idle, 0);
    CHECK_INT(hid_get_descriptor(get_hid, &d, &len), HID_REQ_HANDLED);
    CHECK(d == HID_CLASS_DESC && len == HID_CLASS_DESC_SIZE);
    /* Windows asks for 0x40 more than it needs: the answer is the size */
    CHECK_INT(hid_get_descriptor(get_rep, &d, &len), HID_REQ_HANDLED);
    CHECK(d == HID_REPORT_DESC && len == HID_REPORT_DESC_SIZE);
    CHECK_INT(hid_get_descriptor(get_rep_short, &d, &len), HID_REQ_HANDLED);
    CHECK_INT(len, 0x10);
}

static void test_bios_uses_boot_protocol(void)
{
    hid_state_t h;
    const uint8_t *d;
    uint16_t len;
    const uint8_t set_boot[8] = { 0x21, 0x0B, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 };
    const uint8_t get_proto[8] = { 0xA1, 0x03, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00 };
    const uint8_t set_report_proto[8] = { 0x21, 0x0B, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00 };
    const uint8_t set_bad_proto[8] = { 0x21, 0x0B, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00 };

    hid_reset(&h);
    CHECK(!hid_boot(&h));
    CHECK_INT(req(&h, get_proto, &d, &len), HID_REQ_HANDLED);
    CHECK(len == 1 && d[0] == HID_PROTOCOL_REPORT);
    CHECK_INT(req(&h, set_boot, &d, &len), HID_REQ_HANDLED);
    CHECK(hid_boot(&h));
    CHECK_INT(req(&h, get_proto, &d, &len), HID_REQ_HANDLED);
    CHECK(len == 1 && d[0] == HID_PROTOCOL_BOOT);
    CHECK_INT(req(&h, set_bad_proto, &d, &len), HID_REQ_NOTSUPP);
    CHECK(hid_boot(&h));
    CHECK_INT(req(&h, set_report_proto, &d, &len), HID_REQ_HANDLED);
    CHECK(!hid_boot(&h));
    /* a bus reset goes back to report protocol */
    req(&h, set_boot, &d, &len);
    hid_reset(&h);
    CHECK(!hid_boot(&h));
}

/* GET_REPORT and idle repeats describe the current state: the buttons
 * still held, and no motion (a repeated delta would move the cursor twice). */
static void test_get_report_returns_held_buttons_only(void)
{
    hid_state_t h;
    const uint8_t *d;
    uint16_t len;
    const uint8_t get_input[8] = { 0xA1, 0x01, 0x00, 0x01, 0x00, 0x00, 0x08, 0x00 };
    const uint8_t get_feature[8] = { 0xA1, 0x01, 0x00, 0x03, 0x00, 0x00, 0x08, 0x00 };
    const uint8_t set_boot[8] = { 0x21, 0x0B, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 };
    const uint8_t sent[5] = { 1, 2, 3, 4, 5 };
    const uint8_t held[5] = { 1, 0, 0, 0, 0 };

    hid_reset(&h);
    CHECK_INT(req(&h, get_input, &d, &len), HID_REQ_HANDLED);
    CHECK(len == 5 && d[0] == 0 && d[4] == 0);
    hid_sent(&h, sent, 5);
    CHECK_INT(req(&h, get_input, &d, &len), HID_REQ_HANDLED);
    CHECK(len == 5 && memcmp(d, held, 5) == 0);
    hid_sent(&h, h.last, 5);                        /* an idle repeat of itself */
    CHECK(memcmp(h.last, held, 5) == 0);
    req(&h, set_boot, &d, &len);
    CHECK_INT(req(&h, get_input, &d, &len), HID_REQ_HANDLED);
    CHECK_INT(len, 3);
    CHECK_INT(req(&h, get_feature, &d, &len), HID_REQ_NOTSUPP);
}

static void test_idle_rate(void)
{
    hid_state_t h;
    const uint8_t *d;
    uint16_t len;
    const uint8_t set_idle_500[8] = { 0x21, 0x0A, 0x00, 0x7D, 0x00, 0x00, 0x00, 0x00 };
    const uint8_t set_idle_8[8] = { 0x21, 0x0A, 0x00, 0x02, 0x00, 0x00, 0x00, 0x00 };
    const uint8_t set_idle_id1[8] = { 0x21, 0x0A, 0x01, 0x02, 0x00, 0x00, 0x00, 0x00 };
    const uint8_t get_idle[8] = { 0xA1, 0x02, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00 };
    const uint8_t r[5] = { 0 };

    hid_reset(&h);
    for (int i = 0; i < 10000; i++) {
        CHECK(!hid_idle_due(&h, 1));                /* idle 0: never repeats */
    }
    CHECK_INT(req(&h, set_idle_500, &d, &len), HID_REQ_HANDLED);
    CHECK_INT(req(&h, get_idle, &d, &len), HID_REQ_HANDLED);
    CHECK(len == 1 && d[0] == 0x7D);
    CHECK_INT(req(&h, set_idle_id1, &d, &len), HID_REQ_NOTSUPP);   /* no report IDs */
    CHECK_INT(req(&h, set_idle_8, &d, &len), HID_REQ_HANDLED);
    hid_sent(&h, r, 5);
    for (int i = 0; i < 7; i++) {
        CHECK(!hid_idle_due(&h, 1));
    }
    CHECK(hid_idle_due(&h, 1));                     /* 8 ms after the last */
    hid_sent(&h, r, 5);
    CHECK(!hid_idle_due(&h, 1));
    hid_reset(&h);
    CHECK_INT(h.idle, 0);
}

static void test_rejects_what_is_not_ours(void)
{
    hid_state_t h;
    const uint8_t *d;
    uint16_t len;
    const uint8_t other_iface[8] = { 0x21, 0x0A, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00 };
    const uint8_t set_report[8] = { 0x21, 0x09, 0x00, 0x02, 0x00, 0x00, 0x01, 0x00 };
    const uint8_t wrong_dir[8] = { 0xA1, 0x0A, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 };
    const uint8_t vendor[8] = { 0xC1, 0x01, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00 };
    const uint8_t phys_desc[8] = { 0x81, 0x06, 0x00, 0x23, 0x00, 0x00, 0x40, 0x00 };
    const uint8_t desc_other_iface[8] = { 0x81, 0x06, 0x00, 0x22, 0x01, 0x00, 0x40, 0x00 };
    const uint8_t desc_set[8] = { 0x01, 0x07, 0x00, 0x22, 0x00, 0x00, 0x40, 0x00 };

    hid_reset(&h);
    CHECK_INT(req(&h, other_iface, &d, &len), HID_REQ_NOTSUPP);
    CHECK_INT(req(&h, set_report, &d, &len), HID_REQ_NOTSUPP);
    CHECK_INT(req(&h, wrong_dir, &d, &len), HID_REQ_NOTSUPP);
    CHECK_INT(req(&h, vendor, &d, &len), HID_REQ_NOTSUPP);
    CHECK_INT(hid_get_descriptor(phys_desc, &d, &len), HID_REQ_NOTSUPP);
    CHECK_INT(hid_get_descriptor(desc_other_iface, &d, &len), HID_REQ_NOTSUPP);
    CHECK_INT(hid_get_descriptor(desc_set, &d, &len), HID_REQ_NOTSUPP);
}

int main(void)
{
    test_report_descriptor_layout();
    test_class_descriptor();
    test_encode();
    test_linux_and_windows_enumeration();
    test_bios_uses_boot_protocol();
    test_get_report_returns_held_buttons_only();
    test_idle_rate();
    test_rejects_what_is_not_ours();
    return TEST_REPORT("test_hid");
}
