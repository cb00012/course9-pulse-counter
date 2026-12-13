#ifndef HARDWARE_H
#define HARDWARE_H
#include <stdbool.h>
#include <stdint.h>

void hardware_init(void);
bool hardware_adc_read(uint16_t *value);
bool hardware_reset_pressed(void);
bool hardware_mode_pressed(void);
void hardware_demo_start(void);
uint32_t irq_lock(void);
void irq_unlock(uint32_t previous);
void timer_restart(uint32_t threshold, bool latch);
void timer_mode(bool latch);
bool timer_pending(void);
void timer_clear_pending(void);
uint32_t timer_count(void);
bool timer_running(void);
void leds_write(bool result, bool latch_mode, bool fault);
#endif
