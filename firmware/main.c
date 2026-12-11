/*
 * main.c - Blue Pill joystick mouse.
 *
 * Every 1 ms: read the stick and buttons, run the pointing pipeline
 * (core/mouse.c), and send a report if there is something to say and the
 * USB endpoint is free. In between, keep serving USB.
 */
#include <stdbool.h>
#include <stdint.h>

#include "board.h"
#include "clock.h"
#include "inputs.h"
#include "led.h"
#include "mouse.h"
#include "tuning.h"
#include "usb_mouse.h"

#define SPEED_BLINKS(s)   ((uint8_t)((s) + 1))      /* slow 1, normal 2, fast 3 */
#define RECENTER_BLINKS   2u

static void show_events(led_t *led, uint8_t events, speed_t speed)
{
    if (events & MOUSE_EV_RECENTERED) {
        led_blink(led, RECENTER_BLINKS, true);
    } else if (events & MOUSE_EV_SPEED) {
        led_blink(led, SPEED_BLINKS(speed), false);
    }
}

/* Reports go out only when the PC is listening; otherwise they are
 * dropped, so nothing stale bursts out on connect or wake-up. */
static void send_reports(mouse_t *m)
{
    hid_state_t *hid = usb_mouse_hid();
    bool boot = hid_boot(hid);
    mouse_report_t r;
    uint8_t bytes[HID_REPORT_LEN];

    if (boot != m->boot) {
        mouse_set_boot(m, boot);
    }
    if (usb_mouse_take_resumed()) {
        mouse_resync(m);                 /* a button held across sleep */
    }
    bool idle_due = hid_idle_due(hid, TICK_MS);
    if (!usb_mouse_ready()) {
        (void)mouse_report(m, &r);
        return;
    }
    if (!usb_mouse_can_send()) {
        return;                          /* counts keep collecting */
    }
    if (mouse_report(m, &r)) {
        usb_mouse_send(bytes, hid_encode(&r, boot, bytes));
    } else if (idle_due) {
        usb_mouse_send(hid->last, boot ? HID_BOOT_REPORT_LEN : HID_REPORT_LEN);
    }
}

static void tick(mouse_t *m, led_t *led)
{
    mouse_input_t in;

    inputs_read_stick(&in.raw_x, &in.raw_y);
    in.pressed = inputs_read_buttons();
    mouse_tick(m, &in);
    show_events(led, mouse_take_events(m), mouse_speed(m));
    send_reports(m);

    led_inputs_t li = { usb_mouse_ready(), mouse_axis_missing(m) };
    led_set(led_update(led, &li, TICK_MS));
}

int main(void)
{
    static const stick_cfg_t mounting = STICK_MOUNTING;
    static mouse_t mouse;
    static led_t led;
    uint32_t last = 0;

    clock_setup();
    inputs_init();
    mouse_init(&mouse, &mounting);
    led_init(&led);
    usb_mouse_init();
    last = millis();

    for (;;) {
        usb_mouse_poll();
        /* catch up if USB work ever took longer than a tick */
        while ((uint32_t)(millis() - last) >= TICK_MS) {
            last += TICK_MS;
            tick(&mouse, &led);
        }
    }
}
