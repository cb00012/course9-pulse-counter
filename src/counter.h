#ifndef COUNTER_H
#define COUNTER_H
#include <stdbool.h>
#include <stdint.h>

#define MODE_AUTO 0U
#define MODE_LATCH 1U
#define DEBOUNCE_MS 25U
#define LED_TIME_MS 100U

typedef struct {
    bool stable;
    bool candidate;
    uint32_t changed;
} Button;

extern volatile uint32_t g_millis, g_adc_raw, g_adc_filtered;
extern volatile uint32_t g_requested_threshold, g_active_threshold;
extern volatile uint32_t g_mode, g_latched, g_led, g_running;
extern volatile uint32_t g_count, g_events, g_resets, g_adc_fault;

uint32_t threshold_from_adc(uint32_t adc);
bool button_event(Button *button, bool raw, uint32_t now);
void counter_init(uint32_t threshold);
void counter_set_threshold(uint32_t threshold);
void counter_reset(void);
void counter_change_mode(void);
void counter_on_update(void);
void counter_poll(void);
#endif
