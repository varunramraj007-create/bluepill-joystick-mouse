/* tuning.h - every number that shapes how the mouse feels, in one place.
 *
 * Units are in the names: _MS milliseconds, _CPS counts per second (one
 * count is one step of the cursor before the OS's own acceleration),
 * _NPS wheel notches per second. Deflections are 0..1 of full travel.
 */
#ifndef TUNING_H
#define TUNING_H

#define TICK_MS                  1u       /* the pipeline runs every 1 ms     */
#define TICKS_PER_S              1000.0f

/* ADC: 12 bits, 0..3.3 V */
#define ADC_MAX                  4095u
#define ADC_MID                  2048u

/* Start-up calibration of the stick's rest point */
#define STICK_CAL_SAMPLES        64u
#define STICK_CAL_MAX_SPREAD     82u      /* 2 % of the range: still enough   */
#define STICK_CAL_MAX_TRIES      20u      /* then accept what we have         */
#define STICK_REST_MIN           1024u    /* 25 % ... a rest point outside    */
#define STICK_REST_MAX           3071u    /* ... 75 % means a loose wire      */
#define STICK_TRAVEL_START       0.80f    /* assumed travel until measured    */

#define STICK_DEADZONE           0.10f    /* radius in which nothing moves    */

/* Speed = top speed * (CURVE_LINEAR * m + (1 - CURVE_LINEAR) * m^3) */
#define CURVE_LINEAR             0.25f

#define SPEED_SLOW_CPS           300.0f
#define SPEED_NORMAL_CPS         700.0f
#define SPEED_FAST_CPS           1500.0f

/* Rim boost: hold the stick at the rim to go faster */
#define RIM_LEVEL                0.95f
#define RIM_DELAY_MS             400u
#define RIM_RAMP_MS              600u
#define RIM_BOOST_MAX            2.0f

#define SCROLL_MAX_NPS           20.0f

#define DEBOUNCE_MS              5u
#define CLICK_QUIET_MS           60u      /* pointer held after a click       */
#define SPEED_TAP_MAX_MS         1000u    /* shorter press: next speed        */
#define RECENTER_HOLD_MS         2000u    /* longer, stick released: re-centre */

#define REPORT_MAX_COUNT         127      /* per report and axis              */
#define ACCUM_MAX_BACKLOG        254      /* at most two reports' worth waits */

#endif
