#include "counter.h"
#include "hardware.h"

volatile uint32_t g_millis, g_adc_raw, g_adc_filtered;
volatile uint32_t g_requested_threshold = 2U, g_active_threshold = 2U;
volatile uint32_t g_mode, g_latched, g_led, g_running;
volatile uint32_t g_count, g_events, g_resets, g_adc_fault;
static uint32_t led_started;

static uint32_t bounded(uint32_t n)
{
    return n < 2U ? 2U : (n > 100U ? 100U : n);
}

uint32_t threshold_from_adc(uint32_t adc)
{
    if (adc > 4095U) { adc = 4095U; }
    return 2U + adc * 98U / 4095U;
}

bool button_event(Button *b, bool raw, uint32_t now)
{
    if (raw != b->candidate) {
        b->candidate = raw;
        b->changed = now;
    }
    if (b->candidate != b->stable &&
        (uint32_t)(now - b->changed) >= DEBOUNCE_MS) {
        b->stable = b->candidate;
        return b->stable; /* One event on press, none while held/released. */
    }
    return false;
}

void counter_on_update(void)
{
    if (!timer_pending()) { return; }
    timer_clear_pending();
    ++g_events;
    g_led = 1U;
    led_started = g_millis;
    if (g_mode == MODE_LATCH) {
        g_latched = 1U; /* OPM stopped CEN in hardware at the Nth edge. */
    }
    g_running = timer_running();
    leds_write(true, g_mode == MODE_LATCH, g_adc_fault != 0U);
}

void counter_init(uint32_t n)
{
    g_mode = MODE_AUTO;
    g_events = 0U;
    g_resets = 0U;
    g_requested_threshold = bounded(n);
    counter_reset();
    g_resets = 0U; /* Initial start is not a user reset. */
}

void counter_set_threshold(uint32_t n)
{
    n = bounded(n);
    uint32_t key = irq_lock();
    counter_on_update(); /* Account for an old result under its original threshold. */
    if (n != g_requested_threshold) {
        g_requested_threshold = n;
        if (g_latched == 0U) {
            /* A new threshold starts a new counting cycle, explicitly and atomically.
             * Do not silently mix pulses counted with two different thresholds.
             * External edges during this short reconfiguration are outside the new cycle. */
            timer_restart(n, g_mode == MODE_LATCH);
            g_active_threshold = n;
            g_count = 0U;
            g_running = 1U;
        }
        /* If latched: keep the result; apply the requested threshold on RESET. */
    }
    irq_unlock(key);
}

void counter_reset(void)
{
    uint32_t key = irq_lock();
    /* Reset deliberately discards a pending old result and starts a new cycle. */
    timer_restart(g_requested_threshold, g_mode == MODE_LATCH);
    g_active_threshold = g_requested_threshold;
    g_count = 0U;
    g_latched = 0U;
    g_led = 0U;
    g_running = 1U;
    ++g_resets;
    leds_write(false, g_mode == MODE_LATCH, g_adc_fault != 0U);
    irq_unlock(key);
}

void counter_change_mode(void)
{
    uint32_t key = irq_lock();
    counter_on_update(); /* Complete a pending event under the OLD mode. */
    g_mode ^= 1U;
    if (g_latched == 0U) {
        /* Mode transitions define a fresh cycle, avoiding a partially counted
         * cycle whose overflow would straddle two different OPM settings. */
        timer_restart(g_requested_threshold, g_mode == MODE_LATCH);
        g_active_threshold = g_requested_threshold;
        g_count = 0U;
    } else {
        timer_mode(g_mode == MODE_LATCH);
    }
    /* A latched result is released only by RESET, never by changing mode. */
    g_running = timer_running();
    leds_write(g_led != 0U, g_mode == MODE_LATCH, g_adc_fault != 0U);
    irq_unlock(key);
}

void counter_poll(void)
{
    uint32_t key = irq_lock();
    counter_on_update();
    if (g_led != 0U && g_latched == 0U &&
        (uint32_t)(g_millis - led_started) >= LED_TIME_MS) {
        g_led = 0U;
    }
    g_count = timer_count(); /* Periodic snapshot, not every external edge. */
    g_running = timer_running();
    leds_write(g_led != 0U, g_mode == MODE_LATCH, g_adc_fault != 0U);
    irq_unlock(key);
}
