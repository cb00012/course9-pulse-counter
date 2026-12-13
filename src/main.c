#include "stm32f4xx.h"
#include "counter.h"
#include "hardware.h"

void SysTick_Handler(void) { ++g_millis; }
void TIM2_IRQHandler(void) { counter_on_update(); }

int main(void)
{
    Button reset = {0}, mode = {0};
    uint32_t last_sample = 0U, last_poll = 0U;
    uint16_t adc = 0U;
    uint32_t candidate = 2U, candidate_since = 0U;
    hardware_init();
    SystemCoreClockUpdate();
    if (SysTick_Config(SystemCoreClock / 1000U) != 0U) {
        leds_write(false, false, true);
        for (;;) { }
    }
    uint32_t started = g_millis;
    while ((uint32_t)(g_millis - started) < 2U) { }
    g_adc_fault = !hardware_adc_read(&adc);
    g_adc_raw = adc;
    g_adc_filtered = adc;
    counter_init(threshold_from_adc(adc));
    candidate = g_requested_threshold;
    hardware_demo_start(); /* PA6 must be wired to PA5 for loopback. */
    for (;;) {
        uint32_t now = g_millis;
        if ((uint32_t)(now - last_sample) >= 10U) {
            last_sample = now;
            if (hardware_adc_read(&adc)) {
                g_adc_fault = 0U;
                g_adc_raw = adc;
                /* First-order integer low-pass; the 12-bit endpoints remain reachable. */
                g_adc_filtered = (3U * g_adc_filtered + adc + 2U) / 4U;
                if (adc == 0U || adc == 4095U) { g_adc_filtered = adc; }
                uint32_t proposed = threshold_from_adc(g_adc_filtered);
                if (proposed != candidate) {
                    candidate = proposed;
                    candidate_since = now;
                } else if ((uint32_t)(now - candidate_since) >= 150U) {
                    counter_set_threshold(candidate);
                }
            } else {
                g_adc_fault = 1U; /* Keep the last valid threshold. */
            }
        }
        if (now != last_poll) {
            last_poll = now;
            if (button_event(&mode, hardware_mode_pressed(), now)) {
                counter_change_mode();
            }
            if (button_event(&reset, hardware_reset_pressed(), now)) {
                counter_reset(); /* RESET has priority if both buttons are pressed. */
            }
            counter_poll();
        }
    }
}
