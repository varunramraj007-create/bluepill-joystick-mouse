/* test_led.c - LED patterns. */
#include "led.h"
#include "test_util.h"

static const led_inputs_t OFFLINE = { false, false };
static const led_inputs_t ONLINE = { true, false };
static const led_inputs_t MISSING = { true, true };

/* Level after each of n ms, as a string of 0/1 run lengths checked by caller. */
static int lit_ms(led_t *l, const led_inputs_t *in, int n)
{
    int lit = 0;

    for (int i = 0; i < n; i++) {
        lit += led_update(l, in, 1);
    }
    return lit;
}

static void test_steady_states(void)
{
    led_t l;

    led_init(&l);
    CHECK_INT(lit_ms(&l, &OFFLINE, 1000), 0);
    CHECK_INT(lit_ms(&l, &ONLINE, 1000), 1000);
    CHECK_INT(lit_ms(&l, &MISSING, 1000), 500);      /* 5 Hz, half lit */
    /* in whole 100 ms halves, alternating */
    int a = lit_ms(&l, &MISSING, LED_FAST_HALF_MS);
    int b = lit_ms(&l, &MISSING, LED_FAST_HALF_MS);
    CHECK((a == 0 && b == LED_FAST_HALF_MS) || (a == LED_FAST_HALF_MS && b == 0));
}

static void test_short_blinks(void)
{
    led_t l;

    led_init(&l);
    led_blink(&l, 2, false);
    CHECK_INT(lit_ms(&l, &ONLINE, LED_LEAD_MS), 0);              /* dark first */
    CHECK_INT(lit_ms(&l, &ONLINE, LED_SHORT_ON_MS), LED_SHORT_ON_MS);
    CHECK_INT(lit_ms(&l, &ONLINE, LED_SHORT_OFF_MS), 0);
    CHECK_INT(lit_ms(&l, &ONLINE, LED_SHORT_ON_MS), LED_SHORT_ON_MS);
    CHECK_INT(lit_ms(&l, &ONLINE, LED_SHORT_OFF_MS), 0);
    CHECK_INT(lit_ms(&l, &ONLINE, 1000), 1000);                  /* back to on */
}

static void test_long_blinks_and_replace(void)
{
    led_t l;

    led_init(&l);
    led_blink(&l, 3, false);
    lit_ms(&l, &ONLINE, LED_LEAD_MS + 50);
    led_blink(&l, 2, true);                                      /* replaces it */
    CHECK_INT(lit_ms(&l, &ONLINE, LED_LEAD_MS), 0);
    CHECK_INT(lit_ms(&l, &ONLINE, LED_LONG_ON_MS), LED_LONG_ON_MS);
    CHECK_INT(lit_ms(&l, &ONLINE, LED_LONG_OFF_MS), 0);
    CHECK_INT(lit_ms(&l, &ONLINE, LED_LONG_ON_MS), LED_LONG_ON_MS);
    CHECK_INT(lit_ms(&l, &ONLINE, LED_LONG_OFF_MS), 0);
    CHECK_INT(lit_ms(&l, &ONLINE, 100), 100);
}

static void test_offline_stays_dark_even_when_blinking(void)
{
    led_t l;

    led_init(&l);
    led_blink(&l, 3, false);
    CHECK_INT(lit_ms(&l, &OFFLINE, 3000), 0);
    CHECK_INT(lit_ms(&l, &ONLINE, 100), 100);                    /* sequence is over */
}

int main(void)
{
    test_steady_states();
    test_short_blinks();
    test_long_blinks_and_replace();
    test_offline_stays_dark_even_when_blinking();
    return TEST_REPORT("test_led");
}
