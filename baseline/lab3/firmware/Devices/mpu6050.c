#include "mpu6050.h"
#include <string.h>

enum { REG_RATE=0x19, REG_SAMPLE=0x3b, REG_POWER=0x6b, REG_ID=0x75 };
/* 50 Hz, DLPF 3, ±250 dps, ±2 g. Configuration is committed only after
 * identity, power state and all four acquisition bytes are read back. */
static const uint8_t wanted[4]={19,3,0,0};
static MpuIoStatus access_registers(Mpu6050 *device,MpuDirection direction,
                                    uint8_t reg,uint8_t *data,size_t count) {
    if(!device || !device->port.exchange || !data || !count || device->address>0x7f)
        return MPU_IO_ERROR;
    return device->port.exchange(device->port.ctx,device->address,direction,reg,data,count);
}
MpuIoStatus mpu6050_init(Mpu6050 *device) {
    if(!device)return MPU_IO_ERROR;
    device->configured=false;
    uint8_t id=0,power=1,configured[sizeof wanted];
    MpuIoStatus status=access_registers(device,MPU_REG_READ,REG_ID,&id,1);
    if(status!=MPU_IO_OK)return status;
    if(id!=0x68)return MPU_IO_ERROR;
    status=access_registers(device,MPU_REG_WRITE,REG_POWER,&power,1);
    if(status!=MPU_IO_OK)return status;
    uint8_t settings[sizeof wanted];memcpy(settings,wanted,sizeof settings);
    status=access_registers(device,MPU_REG_WRITE,REG_RATE,settings,sizeof settings);
    if(status!=MPU_IO_OK)return status;
    status=access_registers(device,MPU_REG_READ,REG_RATE,configured,sizeof configured);
    if(status!=MPU_IO_OK)return status;
    if(memcmp(configured,wanted,sizeof wanted))return MPU_IO_ERROR;
    status=access_registers(device,MPU_REG_READ,REG_POWER,&power,1);
    if(status!=MPU_IO_OK)return status;
    if((power&0x7f)!=1)return MPU_IO_ERROR;
    device->configured=true;
    return MPU_IO_OK;
}
static int32_t sample_word(const uint8_t *p) {
    uint32_t value=((uint32_t)p[0]<<8)|p[1];
    return value>=32768u?(int32_t)value-65536:(int32_t)value;
}
void mpu6050_decode(const uint8_t frame[14],ImuSample *sample) {
    for(unsigned axis=0;axis<3;++axis) {
        sample->accel_mg[axis]=sample_word(frame+2*axis)*1000/16384;
        sample->gyro_mdps[axis]=sample_word(frame+8+2*axis)*1000/131;
    }
    sample->temperature_mc=36530+sample_word(frame+6)*1000/340;
}
MpuIoStatus mpu6050_read(Mpu6050 *device,ImuSample *sample) {
    if(!device || !device->configured || !sample)return MPU_IO_ERROR;
    uint8_t frame[14];
    MpuIoStatus status=access_registers(device,MPU_REG_READ,REG_SAMPLE,frame,sizeof frame);
    if(status!=MPU_IO_OK){device->configured=false;return status;}
    ImuSample next;mpu6050_decode(frame,&next);*sample=next;
    return MPU_IO_OK;
}
