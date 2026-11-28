#include "mpu6050.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
typedef struct {uint8_t id, data[14]; unsigned writes; BusResult read_error, write_error;} Fixture;
static BusResult read_reg(void *ctx,uint8_t addr,uint8_t reg,uint8_t *out,size_t size) {
    Fixture *f=ctx;
    if (addr!=0x68) return BUS_NACK;
    if (f->read_error) return f->read_error;
    if (reg==0x75) {assert(size==1); *out=f->id;}
    else {assert(reg==0x3b && size==14); memcpy(out,f->data,14);}
    return BUS_OK;
}
static BusResult write_reg(void *ctx,uint8_t addr,uint8_t reg,const uint8_t *out,size_t size) {
    Fixture *f=ctx; assert(addr==0x68);
    if (!f->writes++) {assert(reg==0x6b && size==1 && out[0]==1);}
    else {const uint8_t cfg[]={19,3,0,0}; assert(reg==0x19 && size==4 && !memcmp(cfg,out,4));}
    return f->write_error;
}
int main(void) {
    Fixture f={.id=0x67,.data={0x11,0x20,0xf4,0,0x40,0,0xff,0x56,0,0x83,0xff,0x7d,0,0}};
    Mpu6050 sensor={{&f,read_reg,write_reg},0x69};
    assert(mpu6050_init(&sensor)==BUS_NACK);
    sensor.address=0x68; assert(mpu6050_init(&sensor)==BUS_BAD_ID && !f.writes);
    f.id=0x68; f.write_error=BUS_TIMEOUT; assert(mpu6050_init(&sensor)==BUS_TIMEOUT);
    f.writes=0; f.write_error=BUS_OK; assert(mpu6050_init(&sensor)==BUS_OK && f.writes==2);
    ImuSample s; assert(mpu6050_read(&sensor,&s)==BUS_OK);
    assert(s.accel_mg[0]==268 && s.accel_mg[1]==-188 && s.accel_mg[2]==1000);
    assert(s.gyro_mdps[0]==1000 && s.gyro_mdps[1]==-1000 && s.temperature_mc==36030);
    f.read_error=BUS_TIMEOUT; assert(mpu6050_read(&sensor,&s)==BUS_TIMEOUT && s.accel_mg[0]==268);
    /* First measured burst on the component stand, 0x3B..0x48. */
    const uint8_t captured[]={0x14,0x00,0xf4,0x00,0x3c,0x00,0xef,0x5c,0x04,0x9b,0xf9,0x59,0,0};
    memcpy(f.data,captured,sizeof captured); f.read_error=BUS_OK;
    assert(mpu6050_read(&sensor,&s)==BUS_OK);
    assert(s.accel_mg[0]==313 && s.accel_mg[1]==-188 && s.accel_mg[2]==938);
    assert(s.gyro_mdps[0]==9000 && s.gyro_mdps[1]==-13000 && s.gyro_mdps[2]==0);
    puts("registers: id, address, configuration, timeout, signed scales and recovery passed");
    return 0;
}
