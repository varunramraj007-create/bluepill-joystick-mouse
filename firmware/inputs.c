/* inputs.c - ADC, buttons and LED on the Blue Pill. */
#include "inputs.h"

#include <libopencm3/stm32/adc.h>

#include "board.h"
#include "buttons.h"
#include "clock.h"

#define ADC_OVERSAMPLE  4u      /* averaging 4 halves the noise */

static void adc_init(void)
{
    rcc_periph_clock_enable(RCC_ADC1);
    gpio_set_mode(STICK_PORT, GPIO_MODE_INPUT, GPIO_CNF_INPUT_ANALOG,
                  STICK_X_PIN | STICK_Y_PIN);
    adc_power_off(ADC1);
    adc_disable_scan_mode(ADC1);
    adc_set_single_conversion_mode(ADC1);
    adc_disable_external_trigger_regular(ADC1);
    adc_set_right_aligned(ADC1);
    /* 28.5 + 12.5 cycles at 12 MHz = 3.4 us; the pots are 10 kOhm, well
     * within what this sample time can charge. 8 conversions = 27 us. */
    adc_set_sample_time_on_all_channels(ADC1, ADC_SMPR_SMP_28DOT5CYC);
    adc_power_on(ADC1);
    delay_ms(2);
    adc_reset_calibration(ADC1);
    adc_calibrate(ADC1);
}

static uint16_t adc_read_channel(uint8_t channel)
{
    uint8_t sequence[1] = { channel };

    adc_set_regular_sequence(ADC1, 1, sequence);
    adc_start_conversion_direct(ADC1);
    while (!adc_eoc(ADC1)) {
    }
    return (uint16_t)adc_read_regular(ADC1);
}

static uint16_t adc_mean(uint8_t channel)
{
    uint32_t sum = 0;

    for (uint32_t i = 0; i < ADC_OVERSAMPLE; i++) {
        sum += adc_read_channel(channel);
    }
    return (uint16_t)((sum + ADC_OVERSAMPLE / 2u) / ADC_OVERSAMPLE);
}

void inputs_init(void)
{
    rcc_periph_clock_enable(RCC_GPIOA);
    rcc_periph_clock_enable(RCC_GPIOB);
    rcc_periph_clock_enable(RCC_GPIOC);
    gpio_set_mode(BUTTON_PORT, GPIO_MODE_INPUT, GPIO_CNF_INPUT_PULL_UPDOWN, BUTTON_PINS);
    gpio_set(BUTTON_PORT, BUTTON_PINS);           /* ODR = 1 selects pull-up */
    gpio_set_mode(LED_PORT, GPIO_MODE_OUTPUT_2_MHZ, GPIO_CNF_OUTPUT_PUSHPULL, LED_PIN);
    led_set(0);
    adc_init();
}

void inputs_read_stick(uint16_t *x, uint16_t *y)
{
    *x = adc_mean(STICK_X_CHANNEL);
    *y = adc_mean(STICK_Y_CHANNEL);
}

uint8_t inputs_read_buttons(void)
{
    uint16_t low = (uint16_t)~gpio_get(BUTTON_PORT, BUTTON_PINS);   /* pressed = low */
    uint8_t b = 0;

    b |= (low & BUTTON_LEFT) ? BTN_LEFT : 0u;
    b |= (low & BUTTON_RIGHT) ? BTN_RIGHT : 0u;
    b |= (low & BUTTON_MIDDLE) ? BTN_MIDDLE : 0u;
    b |= (low & BUTTON_SCROLL) ? BTN_SCROLL : 0u;
    b |= (low & BUTTON_SPEED) ? BTN_SPEED : 0u;
    return b;
}

void led_set(int on)
{
    if (on) {
        gpio_clear(LED_PORT, LED_PIN);          /* active low */
    } else {
        gpio_set(LED_PORT, LED_PIN);
    }
}
