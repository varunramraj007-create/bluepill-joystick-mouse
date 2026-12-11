/* test_mouse.c - the whole mouse, tick by tick. */
#include "mouse.h"
#include "test_util.h"
#include "tuning.h"

#define REST_X 2000
#define REST_Y 2100

static const stick_cfg_t PLAIN = { false, false, false };

typedef struct {
    int x, y, wheel, pan, reports;
    uint8_t buttons;
} total_t;

/* Run n ms with the given readings, collecting every report. */
static total_t run(mouse_t *m, uint16_t rx, uint16_t ry, uint8_t pressed, int n)
{
    total_t t = { 0 };
    mouse_input_t in = { rx, ry, pressed };
    mouse_report_t r;

    for (int i = 0; i < n; i++) {
        mouse_tick(m, &in);
        if (mouse_report(m, &r)) {
            t.x += r.x;
            t.y += r.y;
            t.wheel += r.wheel;
            t.pan += r.pan;
            t.buttons = r.buttons;
            t.reports++;
        }
    }
    return t;
}

static total_t rest(mouse_t *m, uint8_t pressed, int n)
{
    return run(m, REST_X, REST_Y, pressed, n);
}

static void ready(mouse_t *m)
{
    mouse_init(m, &PLAIN);
    rest(m, 0, STICK_CAL_SAMPLES);
    /* teach it the full travel, then let go */
    run(m, 4095, 4095, 0, 1);
    run(m, 0, 0, 0, 1);
    rest(m, 0, 10);
    mouse_take_events(m);
}

static void test_calibrates_then_rests_silently(void)
{
    mouse_t m;
    total_t t;

    mouse_init(&m, &PLAIN);
    CHECK_INT(mouse_state(&m), MOUSE_CALIBRATING);
    t = rest(&m, 0, STICK_CAL_SAMPLES);
    CHECK_INT(t.reports, 0);
    CHECK_INT(mouse_state(&m), MOUSE_POINTING);
    CHECK_INT(mouse_speed(&m), SPEED_NORMAL);
    /* small wobble around the rest point stays inside the dead zone */
    for (int i = 0; i < 5000; i++) {
        t = run(&m, (uint16_t)(REST_X + (i % 7) - 3), (uint16_t)(REST_Y + (i % 5) - 2), 0, 1);
        CHECK_INT(t.reports, 0);
    }
}

static void test_full_push_moves_at_top_speed(void)
{
    mouse_t m;
    total_t t;

    ready(&m);
    t = run(&m, 4095, REST_Y, 0, 300);          /* before the rim boost */
    CHECK_NEAR(t.x, 0.3 * (double)SPEED_NORMAL_CPS, 3);
    CHECK_INT(t.y, 0);
    CHECK(t.reports >= 200);                    /* smooth: nearly every ms */
    t = run(&m, REST_X, 4095, 0, 300);
    CHECK_INT(t.x, 0);
    CHECK(t.y > 150);                           /* higher Y reading: down */
}

static void test_small_push_crawls(void)
{
    mouse_t m;
    total_t t;
    /* 30 % deflection: (0.3 - 0.1) / 0.9 = 0.222 -> 6.4 % of top speed */
    const uint16_t raw = (uint16_t)(REST_X + 0.3f * (ADC_MAX - REST_X));

    ready(&m);
    t = run(&m, raw, REST_Y, 0, 2000);
    CHECK_NEAR(t.x, 2.0 * (double)(SPEED_NORMAL_CPS * motion_curve(0.2f / 0.9f)), 2);
    CHECK(t.reports >= 80);                     /* a steady crawl, not jumps */
}

static void test_rim_boost_in_full_pipeline(void)
{
    mouse_t m;

    ready(&m);
    total_t first = run(&m, 4095, REST_Y, 0, 1000);
    total_t second = run(&m, 4095, REST_Y, 0, 1000);
    CHECK(second.x > first.x * 3 / 2);
    CHECK_NEAR(second.x, (double)(RIM_BOOST_MAX * SPEED_NORMAL_CPS), 3);
}

static void test_click_holds_pointer_still(void)
{
    mouse_t m;
    total_t t;

    ready(&m);
    /* the thumb pushes the stick to 25 % while pressing */
    const uint16_t wobble = (uint16_t)(REST_Y + 0.25f * (ADC_MAX - REST_Y));
    t = run(&m, REST_X, wobble, BTN_LEFT, CLICK_QUIET_MS);
    CHECK_INT(t.y, 0);
    CHECK_INT(t.reports, 1);
    CHECK_INT(t.buttons, BTN_LEFT);
    t = run(&m, REST_X, REST_Y, BTN_LEFT, 500);
    CHECK_INT(t.reports, 0);
    t = run(&m, REST_X, wobble, 0, CLICK_QUIET_MS);
    CHECK_INT(t.y, 0);
    CHECK_INT(t.reports, 1);
    CHECK_INT(t.buttons, 0);
    /* a real push after the quiet time does move */
    t = run(&m, REST_X, wobble, 0, 200);
    CHECK(t.y > 0);
}

static void test_scroll_mode(void)
{
    mouse_t m;
    total_t t;

    ready(&m);
    rest(&m, BTN_SCROLL, 20);                                   /* hold ...    */
    t = run(&m, REST_X, 0, BTN_SCROLL, 1000);                   /* ... push up */
    CHECK_INT(mouse_state(&m), MOUSE_SCROLLING);
    CHECK_INT(t.x, 0);
    CHECK_INT(t.y, 0);
    CHECK_NEAR(t.wheel, SCROLL_MAX_NPS, 1);
    CHECK_INT(t.buttons, 0);                    /* scroll is not a HID button */
    t = run(&m, 4095, REST_Y, BTN_SCROLL, 500);                 /* right: pan */
    CHECK_NEAR(t.pan, SCROLL_MAX_NPS / 2, 1);
    CHECK_INT(t.wheel, 0);
    t = run(&m, 4095, REST_Y, 0, 100);
    CHECK_INT(mouse_state(&m), MOUSE_POINTING);
    CHECK(t.x > 0);
}

static void test_boot_protocol_skips_scrolling(void)
{
    mouse_t m;
    total_t t;

    ready(&m);
    mouse_set_boot(&m, true);
    rest(&m, BTN_SCROLL, 20);
    t = run(&m, REST_X, 0, BTN_SCROLL, 1000);
    CHECK_INT(t.wheel, 0);
    CHECK_INT(t.y, 0);
    mouse_set_boot(&m, false);
    t = run(&m, REST_X, 0, BTN_SCROLL, 1000);
    CHECK(t.wheel > 0);
}

static void tap(mouse_t *m, int ms)
{
    rest(m, BTN_SPEED, ms);
    rest(m, 0, 20);
}

static void test_speed_button_cycles(void)
{
    mouse_t m;

    ready(&m);
    tap(&m, 100);
    CHECK_INT(mouse_speed(&m), SPEED_FAST);
    CHECK_INT(mouse_take_events(&m), MOUSE_EV_SPEED);
    CHECK_INT(mouse_take_events(&m), 0);
    tap(&m, 100);
    CHECK_INT(mouse_speed(&m), SPEED_SLOW);
    tap(&m, 100);
    CHECK_INT(mouse_speed(&m), SPEED_NORMAL);
    mouse_take_events(&m);
    tap(&m, 1500);                              /* too long for a tap */
    CHECK_INT(mouse_speed(&m), SPEED_NORMAL);
    CHECK_INT(mouse_take_events(&m) & MOUSE_EV_SPEED, 0);
    total_t t = rest(&m, 0, 100);
    CHECK_INT(t.reports, 0);                    /* the speed button is not a click */
}

static void test_hold_recentres(void)
{
    mouse_t m;
    total_t t;
    const uint16_t moved = REST_X + 400;        /* the module's rest point shifted */

    ready(&m);
    t = run(&m, moved, REST_Y, 0, 500);
    CHECK(t.x > 0);                             /* it drifts */
    /* the user lets go (it still reads 19 % off) and holds the speed button */
    t = run(&m, moved, REST_Y, BTN_SPEED, RECENTER_HOLD_MS + DEBOUNCE_MS);
    CHECK_INT(mouse_take_events(&m), MOUSE_EV_RECENTERED);
    CHECK_INT(mouse_state(&m), MOUSE_CALIBRATING);
    run(&m, moved, REST_Y, BTN_SPEED, 1000);
    run(&m, moved, REST_Y, 0, 50);
    CHECK_INT(mouse_speed(&m), SPEED_NORMAL);   /* the release was not a tap */
    CHECK_INT(mouse_take_events(&m), 0);
    t = run(&m, moved, REST_Y, 0, 3000);
    CHECK_INT(t.reports, 0);                    /* drift is gone */
}

static void test_hold_with_stick_pushed_does_nothing(void)
{
    mouse_t m;

    ready(&m);
    run(&m, REST_X, REST_Y, BTN_SPEED, 500);
    run(&m, 4095, REST_Y, BTN_SPEED, 100);      /* pushed during the hold */
    run(&m, REST_X, REST_Y, BTN_SPEED, RECENTER_HOLD_MS);
    CHECK_INT(mouse_take_events(&m), 0);
    CHECK_INT(mouse_state(&m), MOUSE_POINTING);
}

static void test_resync_resends_buttons(void)
{
    mouse_t m;
    total_t t;

    ready(&m);
    rest(&m, BTN_RIGHT, 100);
    t = rest(&m, BTN_RIGHT, 100);
    CHECK_INT(t.reports, 0);
    mouse_resync(&m);
    t = rest(&m, BTN_RIGHT, 100);
    CHECK_INT(t.reports, 1);
    CHECK_INT(t.buttons, BTN_RIGHT);
}

static void test_missing_axis(void)
{
    mouse_t m;
    total_t t;

    mouse_init(&m, &PLAIN);
    run(&m, 200, REST_Y, 0, STICK_CAL_SAMPLES);
    CHECK(mouse_axis_missing(&m));
    t = run(&m, 4095, REST_Y, 0, 1000);
    CHECK_INT(t.x, 0);
    t = run(&m, 200, 4095, 0, 300);
    CHECK(t.y > 0);
}

int main(void)
{
    test_calibrates_then_rests_silently();
    test_full_push_moves_at_top_speed();
    test_small_push_crawls();
    test_rim_boost_in_full_pipeline();
    test_click_holds_pointer_still();
    test_scroll_mode();
    test_boot_protocol_skips_scrolling();
    test_speed_button_cycles();
    test_hold_recentres();
    test_hold_with_stick_pushed_does_nothing();
    test_resync_resends_buttons();
    test_missing_axis();
    return TEST_REPORT("test_mouse");
}
