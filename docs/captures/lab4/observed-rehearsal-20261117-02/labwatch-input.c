/* LabWatch-specific deterministic sensor and command input instrument.
 * The official Wokwi API header is the only shared source. */
#include "wokwi-api.h"
#include <string.h>
static uint8_t registers[128], pointer;
static bool address_byte;
static pin_t pir,adc,sda_force,tx;
static timer_t serial_timer;
static uint32_t scenario,millis,serial_pos,serial_length,serial_bit;
static uint8_t serial_bytes[2048];
static void serial_step(void *context) {
    (void)context;
    if(serial_pos>=serial_length){pin_write(tx,HIGH);timer_stop(serial_timer);return;}
    uint8_t c=serial_bytes[serial_pos];
    pin_write(tx,serial_bit==0?LOW:serial_bit<=8?((c>>(serial_bit-1))&1):HIGH);
    if(++serial_bit==10){serial_bit=0;++serial_pos;}
}
static void command(const char *line,unsigned repeat) {
    if(serial_pos<serial_length)return;
    serial_pos=serial_length=serial_bit=0;
    for(unsigned n=0;n<repeat;++n)for(const char *p=line;*p&&serial_length<sizeof serial_bytes;++p)serial_bytes[serial_length++]=(uint8_t)*p;
    serial_step(0);timer_start_ns(serial_timer,8681,true);
}
static bool connect(void *ctx,uint32_t addr,bool read) {
    (void)ctx;(void)addr;address_byte=!read;
    return !((scenario==3||scenario==4)&&millis<5000);
}
static uint8_t read_reg(void *ctx){(void)ctx;uint8_t r=registers[pointer&127];pointer++;return r;}
static bool write_reg(void *ctx,uint8_t v){(void)ctx;if(address_byte){pointer=v;address_byte=false;}else{registers[pointer&127]=v;pointer++;}return true;}
static void word(unsigned reg,int value){registers[reg]=(uint16_t)value>>8;registers[reg+1]=(uint16_t)value;}
static void tick(void *ctx) {
    (void)ctx;millis+=10;unsigned phase=0;bool pulse=false,tilt=false,fault=false;
    if(scenario==1) {pulse=millis>=15000&&(millis%200)<100;}
    if(scenario==2) {
        const unsigned starts[6]={15000,80000,160000,225000,300000,365000};
        for(unsigned n=0;n<6;++n)if(millis>=starts[n]&&millis<starts[n]+60000){phase=(millis-starts[n])%2000;pulse=phase<900;tilt=(n&1)!=0;}
        if(millis>=435000&&millis<445000)pulse=(millis%2000)<900;
        if(millis>=450000&&millis<460000){fault=true;pulse=(millis%2000)<900;}
    }
    if(scenario==6){pulse=millis>=32000&&millis<34000;}
    if(scenario==5){pulse=millis>=15000&&(millis%30000)<1000;}
    if(scenario==4){pulse=(millis%2000)<900;fault=millis>=30000&&millis<50000;}
    pin_write(pir,pulse);pin_dac_write(adc,5.0f*(pulse&&scenario!=5?2200:1000)/4095.0f);
    pin_mode(sda_force,fault?OUTPUT_LOW:INPUT);
    int x=pulse&&scenario!=5?(tilt?3277:26214):0;
    if(scenario==6&&millis<31000)x=((millis/100)%2)?2458:-2458;
    word(0x3b,x);word(0x3d,0);word(0x3f,pulse&&tilt?16056:16384);
    word(0x41,0);word(0x43,0);word(0x45,0);word(0x47,0);
    if(millis==1000)command("version\n",1);
    if(scenario==6&&millis==1500)command("mode work\n",1);
    if(scenario==6&&millis==2000)command("calibrate\n",1);
    if(scenario==6&&millis==35000)command("stats\nstorage\n",1);
    if(scenario==5&&millis==3000)command("mode work\n",1);
    if(scenario==5&&millis==4000)command("calibrate\n",1);
    if(scenario==5&&millis>=60000&&(millis%60000)==0)command("status\n",1);
    /* Drive final statistics on the same physical RX pin as all other inputs.
     * RFC2217 output is collected, but its TX cannot override this driver. */
    if(scenario==5&&millis>=250000&&(millis%240000)==10000)command("stats\nstorage\n",1);
    if((scenario==1||scenario==2||scenario==4)&&millis==2000)command("calibrate\n",1);
    if(scenario==2) {
        if(millis==145000)command("mode work\n",1);
        if(millis==146000)command("calibrate\n",1);
        if(millis==290000)command("mode service\n",1);
        if(millis==430000)command("mode idle\n",1);
        if(millis==432000)command("not-a-command\n",1);
        if(millis==470000)command("stats\nstorage\n",1);
    }
    if(scenario==1) {
        if(millis>=20000&&millis<=185000&&(millis%5000)==0)command("journal dump\n",1);
        if(millis>=20000&&millis<185000&&(millis%1000)==500)command("status\n",10);
        if(millis==190000)command("stats\nstorage\n",1);
    }
    if(scenario==4) {
        if(millis==6500)command("calibrate\n",1);
        if(millis==55000)command("calibrate\n",1);
        if(millis>=70000&&millis<80000&&(millis%1000)==0)command("status\n",2);
        if(millis>=90000&&millis<100000&&(millis%1000)==0)command("status\n",10);
        if(millis>=110000&&millis<120000&&(millis%1000)==0)command("status\n",20);
        if(millis>=130000&&millis<140000&&(millis%1000)==0)command("status\n",40);
        if(millis==150000)command("status\n",100);
        if(millis==170000)command("stats\nstorage\n",1);
    }
    if((scenario==0||scenario==3)&&millis==145000)command("stats\nstorage\n",1);
}
void chip_init(void) {
    scenario=attr_read(attr_init("scenario",0));pir=pin_init("PIR",OUTPUT_LOW);adc=pin_init("ADC",ANALOG);
    sda_force=pin_init("SDA_FORCE",INPUT);tx=pin_init("UART_TX",OUTPUT_HIGH);
    registers[0x75]=0x68;word(0x3f,16384);pin_dac_write(adc,5.0f*1000/4095.0f);
    i2c_config_t bus={.address=0x68,.scl=pin_init("SCL",INPUT_PULLUP),.sda=pin_init("SDA",INPUT_PULLUP),.connect=connect,.read=read_reg,.write=write_reg};i2c_init(&bus);
    timer_config_t serial={.callback=serial_step};serial_timer=timer_init(&serial);
    timer_config_t clock={.callback=tick};timer_t timer=timer_init(&clock);timer_start(timer,10000,true);
}
