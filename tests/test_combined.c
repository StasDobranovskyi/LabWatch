#include "runtime.h"
#include "board.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static uint32_t clock_ms;
static unsigned attempts, light_calls, led_calls;
static const char *input="";
uint32_t HAL_GetTick(void) {return clock_ms;}
static BusResult bus_read(void *ctx,uint8_t addr,uint8_t reg,uint8_t *v,size_t n) {
    (void)ctx; ++attempts;
    if(addr!=0x68) return BUS_NACK;
    if(clock_ms>=1050 && clock_ms<2850) return BUS_TIMEOUT;
    if(reg==0x75) {*v=0x68;return BUS_OK;}
    assert(reg==0x3b && n==14);memset(v,0,n);v[4]=0x40;return BUS_OK;
}
static BusResult bus_write(void *ctx,uint8_t a,uint8_t r,const uint8_t *v,size_t n) {
    (void)ctx;(void)a;(void)r;(void)v;(void)n;return BUS_OK;
}
SensorBus board_sensor_bus(void) {return (SensorBus){NULL,bus_read,bus_write};}
void board_init(void) {}
bool board_motion(void) {return clock_ms>=1647 && clock_ms<1700;}
bool board_read_light(uint16_t *v) {
    ++light_calls; *v=clock_ms>=1200 ? 900 : 2900;return clock_ms!=2000;
}
void board_led(bool on) {(void)on;++led_calls;}
int board_get_char(void) {return *input ? *input++ : -1;}
bool board_rx_overflow(void) {return false;}
bool board_tx_overflow(void) {return false;}
int main(void) {
    runtime_init();
    unsigned after_loss=0;
    for(clock_ms=0;clock_ms<=4100;++clock_ms) {
        if(clock_ms==400) input="status\n";
        if(clock_ms==750) input="mode service\n";
        if(clock_ms==1500) after_loss=attempts;
        if(clock_ms==1800) assert(attempts==after_loss);
        runtime_poll();
    }
    assert(light_calls==83 && led_calls==4101);
    puts("combined: ADC count, bounded retries and continuous dispatch passed");
    return 0;
}
