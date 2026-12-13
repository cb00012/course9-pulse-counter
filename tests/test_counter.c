/* Executes the real counter.c on the host with a separate timer/IO model.
 * This does NOT validate the MCU wiring, analog behavior, or silicon registers. */
#include <assert.h>
#include <stdio.h>
#include "counter.h"
#include "hardware.h"
static uint32_t cnt, arr, irq_mask, assertions;
static bool running, one_pulse, pending, green;
#define CHECK(x) do { assert(x); ++assertions; } while (0)
uint32_t irq_lock(void) { uint32_t k=irq_mask; irq_mask=1; return k; }
void irq_unlock(uint32_t k) { irq_mask=k; }
void timer_restart(uint32_t n, bool latch) {
    running=false; arr=n-1; cnt=0; pending=false; one_pulse=latch; running=true;
}
void timer_mode(bool latch) { one_pulse=latch; }
bool timer_pending(void) { return pending; }
void timer_clear_pending(void) { pending=false; }
uint32_t timer_count(void) { return cnt; }
bool timer_running(void) { return running; }
void leds_write(bool result, bool latch, bool fault) { green=result;(void)latch;(void)fault; }
static void pulse(bool service) {
    if (running) {
        if (cnt == arr) { cnt=0; pending=true; if(one_pulse)running=false; }
        else ++cnt;
    }
    if(service && !irq_mask && pending)counter_on_update();
}
int main(void) {
    CHECK(threshold_from_adc(0)==2); CHECK(threshold_from_adc(4095)==100);
    for(uint32_t a=1;a<=4095;a++) {
        CHECK(threshold_from_adc(a)>=threshold_from_adc(a-1));
        CHECK(threshold_from_adc(a)>=2 && threshold_from_adc(a)<=100);
    }
    for(uint32_t n=2;n<=100;n++) {
        counter_init(n);g_millis=0;
        for(uint32_t i=1;i<n;i++){pulse(true);CHECK(g_events==0);CHECK(cnt==i);}
        pulse(true);CHECK(g_events==1 && cnt==0 && green && running);
        g_millis=99;counter_poll();CHECK(g_led==1);
        g_millis=100;counter_poll();CHECK(g_led==0);
        counter_change_mode();CHECK(g_mode==MODE_LATCH);
        for(uint32_t i=0;i<n;i++)pulse(true);
        CHECK(g_latched && !running && green);
        for(uint32_t i=0;i<2*n;i++)pulse(true);
        CHECK(g_events==2 && cnt==0);
        g_millis=10000;counter_poll();CHECK(g_led==1);
        counter_change_mode();CHECK(g_latched && !running && green);
        counter_set_threshold(7);CHECK(g_active_threshold==n && g_requested_threshold==7);
        counter_reset();CHECK(!g_latched && !green && running && arr==6);
    }
    counter_init(5);pulse(true);pulse(true);counter_set_threshold(3);
    CHECK(cnt==0 && arr==2 && g_active_threshold==3);
    pulse(true);pulse(true);CHECK(g_events==0);pulse(true);CHECK(g_events==1);
    /* Pending completion must use the old mode before a mode change. */
    counter_init(2);pulse(false);pulse(false);counter_change_mode();
    CHECK(g_events==1 && !g_latched && g_mode==MODE_LATCH);
    pulse(true);pulse(true);CHECK(g_latched && !running);
    /* RESET cancels an unserviced completion and clears the indicator. */
    counter_init(2);pulse(false);pulse(false);counter_reset();
    CHECK(!pending && !g_led && g_events==0);
    /* Unsigned elapsed time remains valid across millisecond wrap. */
    counter_init(2);g_millis=0xfffffff0U;pulse(true);pulse(true);
    g_millis=0x53U;counter_poll();CHECK(g_led==1);
    g_millis=0x54U;counter_poll();CHECK(g_led==0);
    Button b={0};CHECK(!button_event(&b,true,0));CHECK(!button_event(&b,false,2));
    CHECK(!button_event(&b,true,4));CHECK(!button_event(&b,true,28));
    CHECK(button_event(&b,true,29));CHECK(!button_event(&b,true,1000));
    CHECK(!button_event(&b,false,1001));CHECK(!button_event(&b,false,1026));
    CHECK(!button_event(&b,true,1030));CHECK(button_event(&b,true,1055));
    Button wrap={0};CHECK(!button_event(&wrap,true,0xfffffff0U));
    CHECK(button_event(&wrap,true,9U));
    /* The lock helper must restore an already masked state. */
    irq_mask=1;counter_reset();CHECK(irq_mask==1);
    printf("PASS: %lu assertions; thresholds 2..100; AUTO/LATCH/RESET; pending IRQ; wrap; debounce\n",(unsigned long)assertions);
    return 0;
}
