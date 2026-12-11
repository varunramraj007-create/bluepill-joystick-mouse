/*
 * usb_mouse.c - USB HID mouse with libopencm3 (see usb_mouse.h).
 *
 *   EP0       control: enumeration, plus the HID requests below
 *   EP1 IN    0x81: mouse reports, interrupt, polled every 1 ms
 */
#include "usb_mouse.h"

#include <string.h>

#include <libopencm3/stm32/desig.h>
#include <libopencm3/usb/hid.h>
#include <libopencm3/usb/usbd.h>

#include "board.h"
#include "clock.h"

#define EP_REPORT_IN     0x81
#define EP_PACKET        8
#define EP_INTERVAL_MS   1
#define REENUM_LOW_MS    20

static const struct usb_device_descriptor device_descriptor = {
    .bLength = USB_DT_DEVICE_SIZE,
    .bDescriptorType = USB_DT_DEVICE,
    .bcdUSB = 0x0200,
    .bDeviceClass = 0,              /* the class is per interface (HID) */
    .bDeviceSubClass = 0,
    .bDeviceProtocol = 0,
    .bMaxPacketSize0 = 64,
    /* pid.codes test VID/PID: fine for a personal project, not a product */
    .idVendor = 0x1209,
    .idProduct = 0x0001,
    .bcdDevice = 0x0100,
    .iManufacturer = 1,
    .iProduct = 2,
    .iSerialNumber = 3,
    .bNumConfigurations = 1,
};

static const struct usb_endpoint_descriptor report_endpoint[] = { {
    .bLength = USB_DT_ENDPOINT_SIZE,
    .bDescriptorType = USB_DT_ENDPOINT,
    .bEndpointAddress = EP_REPORT_IN,
    .bmAttributes = USB_ENDPOINT_ATTR_INTERRUPT,
    .wMaxPacketSize = EP_PACKET,
    .bInterval = EP_INTERVAL_MS,
} };

static const struct usb_interface_descriptor mouse_interface[] = { {
    .bLength = USB_DT_INTERFACE_SIZE,
    .bDescriptorType = USB_DT_INTERFACE,
    .bInterfaceNumber = HID_INTERFACE,
    .bAlternateSetting = 0,
    .bNumEndpoints = 1,
    .bInterfaceClass = USB_CLASS_HID,
    .bInterfaceSubClass = 1,        /* boot interface: works in a BIOS */
    .bInterfaceProtocol = 2,        /* mouse                           */
    .iInterface = 0,
    .endpoint = report_endpoint,
    .extra = HID_CLASS_DESC,        /* the HID descriptor follows us   */
    .extralen = HID_CLASS_DESC_SIZE,
} };

static const struct usb_interface interfaces[] = { {
    .num_altsetting = 1,
    .altsetting = mouse_interface,
} };

static const struct usb_config_descriptor config_descriptor = {
    .bLength = USB_DT_CONFIGURATION_SIZE,
    .bDescriptorType = USB_DT_CONFIGURATION,
    .wTotalLength = 0,              /* libopencm3 fills this in */
    .bNumInterfaces = 1,
    .bConfigurationValue = 1,
    .iConfiguration = 0,
    .bmAttributes = 0x80,           /* bus powered, no remote wake-up */
    .bMaxPower = 50,                /* 2 mA units: 100 mA             */
    .interface = interfaces,
};

static char serial_number[25];      /* 24 hex digits of the unique ID */

static const char *usb_strings[] = {
    "Embedded Lab",
    "Blue Pill Joystick Mouse",
    serial_number,
};

static usbd_device *usb_device;
static uint8_t control_buffer[128];
static hid_state_t hid;
static volatile bool configured, suspended, busy, resumed;

static enum usbd_request_return_codes to_usbd(hid_req_t r, bool others_may_answer)
{
    if (r == HID_REQ_HANDLED) {
        return USBD_REQ_HANDLED;
    }
    /* Standard requests we do not know (GET_STATUS, SET_INTERFACE...)
     * must reach libopencm3's own handler instead of stalling. */
    return others_may_answer ? USBD_REQ_NEXT_CALLBACK : USBD_REQ_NOTSUPP;
}

static enum usbd_request_return_codes standard_request(usbd_device *dev,
    struct usb_setup_data *req, uint8_t **buf, uint16_t *len,
    usbd_control_complete_callback *complete)
{
    uint8_t setup[8];
    const uint8_t *data = NULL;

    (void)dev;
    (void)complete;
    memcpy(setup, req, sizeof(setup));
    hid_req_t r = hid_get_descriptor(setup, &data, len);
    /* Only when we answer: on NEXT_CALLBACK libopencm3's own handlers
     * (GET_STATUS, GET_INTERFACE) write their answer into *buf. */
    if (r == HID_REQ_HANDLED && data != NULL) {
        *buf = (uint8_t *)(uintptr_t)data;   /* libopencm3 only reads it */
    }
    return to_usbd(r, true);
}

static enum usbd_request_return_codes class_request(usbd_device *dev,
    struct usb_setup_data *req, uint8_t **buf, uint16_t *len,
    usbd_control_complete_callback *complete)
{
    uint8_t setup[8];
    const uint8_t *data = NULL;
    uint16_t n = 0;

    (void)dev;
    (void)complete;
    memcpy(setup, req, sizeof(setup));
    hid_req_t r = hid_class_request(&hid, setup, &data, &n);
    if (r == HID_REQ_HANDLED && data != NULL) {
        *buf = (uint8_t *)(uintptr_t)data;
        *len = n;
    }
    return to_usbd(r, false);
}

static void report_collected(usbd_device *dev, uint8_t ep)
{
    (void)dev;
    (void)ep;
    busy = false;
}

static void set_config(usbd_device *dev, uint16_t value)
{
    (void)value;
    usbd_ep_setup(dev, EP_REPORT_IN, USB_ENDPOINT_ATTR_INTERRUPT, EP_PACKET, report_collected);
    usbd_register_control_callback(dev, USB_REQ_TYPE_STANDARD | USB_REQ_TYPE_INTERFACE,
                                   USB_REQ_TYPE_TYPE | USB_REQ_TYPE_RECIPIENT,
                                   standard_request);
    usbd_register_control_callback(dev, USB_REQ_TYPE_CLASS | USB_REQ_TYPE_INTERFACE,
                                   USB_REQ_TYPE_TYPE | USB_REQ_TYPE_RECIPIENT,
                                   class_request);
    busy = false;
    configured = true;
    resumed = true;                     /* a new host: re-send held buttons */
}

/* A bus reset forgets everything, protocol and idle rate included. */
static void bus_reset(void)
{
    configured = false;
    suspended = false;
    busy = false;
    hid_reset(&hid);
}

static void bus_suspend(void)
{
    suspended = true;
}

static void bus_resume(void)
{
    suspended = false;
    resumed = true;
}

/* libopencm3 never puts the USB block into suspend mode (FSUSP), so the
 * wake-up flag may not come after the host resumes the bus. A start-of-
 * frame, sent every 1 ms on an awake bus, is proof enough. */
static void bus_frame(void)
{
    if (suspended) {
        bus_resume();
    }
}

/* The Blue Pill has a fixed pull-up on D+, so after a reset the PC only
 * notices us if D+ is held low for a moment (as in project 3). */
static void force_reenumeration(void)
{
    rcc_periph_clock_enable(RCC_GPIOA);
    gpio_set_mode(USB_DP_PORT, GPIO_MODE_OUTPUT_2_MHZ, GPIO_CNF_OUTPUT_PUSHPULL, USB_DP_PIN);
    gpio_clear(USB_DP_PORT, USB_DP_PIN);
    delay_ms(REENUM_LOW_MS);
    gpio_set_mode(USB_DP_PORT, GPIO_MODE_INPUT, GPIO_CNF_INPUT_FLOAT, USB_DP_PIN);
}

void usb_mouse_init(void)
{
    hid_reset(&hid);
    desig_get_unique_id_as_string(serial_number, sizeof(serial_number));
    force_reenumeration();
    usb_device = usbd_init(&st_usbfs_v1_usb_driver, &device_descriptor, &config_descriptor,
                           usb_strings, 3, control_buffer, sizeof(control_buffer));
    usbd_register_set_config_callback(usb_device, set_config);
    usbd_register_reset_callback(usb_device, bus_reset);
    usbd_register_suspend_callback(usb_device, bus_suspend);
    usbd_register_resume_callback(usb_device, bus_resume);
    usbd_register_sof_callback(usb_device, bus_frame);
}

void usb_mouse_poll(void)
{
    usbd_poll(usb_device);
}

bool usb_mouse_ready(void)
{
    return configured && !suspended;
}

bool usb_mouse_can_send(void)
{
    return usb_mouse_ready() && !busy;
}

void usb_mouse_send(const uint8_t *report, size_t len)
{
    if (usbd_ep_write_packet(usb_device, EP_REPORT_IN, report, (uint16_t)len) == len) {
        busy = true;
        hid_sent(&hid, report, len);
    }
}

hid_state_t *usb_mouse_hid(void)
{
    return &hid;
}

bool usb_mouse_take_resumed(void)
{
    bool r = resumed;

    resumed = false;
    return r;
}
