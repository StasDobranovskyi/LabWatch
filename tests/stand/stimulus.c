/* Scripted LabWatch instrument connector: DAC, PIR, MPU register interface and RX. */
#include "wokwi-api.h"
#include <stdint.h>
static pin_t pir, light, tx;
static timer_t uart_timer;
static uint32_t elapsed_ms;
static uint8_t mem[128], reg;
static bool pointer_byte;
static const char *message;
static unsigned bit;
static void serial_tick(void *ignored) {
    (void)ignored;
    unsigned char octet=*message;
    if(!octet) { timer_stop(uart_timer); return; }
    pin_write(tx,bit == 0 ? LOW : bit == 9 ? HIGH : (octet >> (bit-1)) & 1u);
    if(++bit == 10) {bit=0; ++message;}
}
static void tx_line(const char *line) {
    message=line;bit=0;
    timer_start_ns(uart_timer,8681,true);
}
static bool addressed(void *unused,uint32_t addr,bool read) {
    (void)unused;(void)addr;
    pointer_byte=!read;
    return elapsed_ms<17000 || elapsed_ms>=19500;
}
static bool write_byte(void *unused,uint8_t value) {
    (void)unused;
    if(pointer_byte) {reg=value;pointer_byte=false;}
    else mem[(reg++)&127]=value;
    return true;
}
static uint8_t read_byte(void *unused) {(void)unused;return mem[(reg++)&127];}
static void word(unsigned at,int value) {mem[at]=(uint16_t)value>>8;mem[at+1]=(uint8_t)value;}
static void stimulus(void *unused) {
    (void)unused;
    elapsed_ms+=10;
    unsigned t=elapsed_ms;
    bool tilt=t>=13500 && t<14400;
    bool lid=(t>=4300 && t<4900)||tilt||(t>=17900 && t<18700);
    bool visitor=(t>=3000 && t<3190)||tilt||(t>=18100 && t<18400);
    pin_write(pir,visitor);
    pin_dac_write(light,lid?1.1f:3.0f);
    word(0x3b,tilt?4473:t>=12200&&t<12280?5800:0);
    word(0x3f,tilt?15761:16384);
    if (t==800) tx_line("calibrate\n");
    if (t==21500) tx_line("mode service\n");
    if (t==22200) tx_line("mode idle\n");
}
void chip_init(void) {
    pir=pin_init("PIR",OUTPUT_LOW);light=pin_init("LDR",ANALOG);tx=pin_init("TX",OUTPUT_HIGH);
    mem[0x75]=0x68;word(0x3f,16384);pin_dac_write(light,3.0f);
    i2c_config_t slave={.address=0x68,.scl=pin_init("SCL",INPUT_PULLUP),
        .sda=pin_init("SDA",INPUT_PULLUP),.connect=addressed,.read=read_byte,.write=write_byte};
    i2c_init(&slave);
    timer_config_t uart={.callback=serial_tick}, scenario={.callback=stimulus};
    uart_timer=timer_init(&uart);
    timer_start(timer_init(&scenario),10000,true);
}
