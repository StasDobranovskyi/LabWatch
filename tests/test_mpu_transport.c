#include "mpu_i2c_hal.h"
#include "main.h"
#include <assert.h>
#include <stdio.h>
FakeI2C mock_i2c;
FakeSysTick mock_tick={47999,47999};
uint32_t SystemCoreClock=48000000;
static uint32_t tick,calls,timeout_after;
uint32_t HAL_GetTick(void){
 mock_tick.VAL=(mock_tick.VAL+48000-2400)%48000;
 if(timeout_after && ++calls>=timeout_after)tick+=15;
 return tick;
}
int main(void){
 MpuPort p=mpu_i2c_port();uint8_t b[3]={2,3,4};
 mock_i2c.CR1=I2C_CR1_PE;mock_i2c.ISR=I2C_ISR_TXIS|I2C_ISR_RXNE|I2C_ISR_STOPF;mock_i2c.RXDR=0x68;
 assert(p.exchange(p.ctx,0x68,MPU_REG_READ,0x75,b,3)==MPU_IO_OK);
 assert(b[0]==0x68&&b[1]==0x68&&b[2]==0x68&&mock_i2c.TXDR==0x75&&mock_i2c.CR2==0);
 b[0]=2;b[1]=3;b[2]=4;
 assert(p.exchange(p.ctx,0x68,MPU_REG_WRITE,0x19,b,3)==MPU_IO_OK&&mock_i2c.TXDR==4);
 mock_i2c.ISR=I2C_ISR_NACKF;
 assert(p.exchange(p.ctx,0x68,MPU_REG_READ,0x75,b,1)==MPU_IO_NACK&&mock_i2c.CR2==0&&(mock_i2c.CR1&I2C_CR1_PE));
 mock_i2c.ISR=I2C_ISR_BERR;
 assert(p.exchange(p.ctx,0x68,MPU_REG_READ,0x75,b,1)==MPU_IO_ERROR);
 mock_i2c.ISR=0;calls=0;timeout_after=6;
 assert(p.exchange(p.ctx,0x68,MPU_REG_READ,0x75,b,1)==MPU_IO_TIMEOUT);
 /* Missing STOP and RXNE must both consume the same bounded deadline. */
 mock_i2c.ISR=I2C_ISR_TXIS;tick=0;calls=0;timeout_after=20;
 assert(p.exchange(p.ctx,0x68,MPU_REG_WRITE,0x19,b,1)==MPU_IO_TIMEOUT);
 mock_i2c.ISR=I2C_ISR_TXIS|I2C_ISR_STOPF;tick=0;calls=0;timeout_after=20;
 assert(p.exchange(p.ctx,0x68,MPU_REG_READ,0x75,b,1)==MPU_IO_TIMEOUT);
 timeout_after=0;mock_i2c.ISR=I2C_ISR_TXIS;
 assert(p.exchange(p.ctx,128,MPU_REG_READ,0,b,1)==MPU_IO_ERROR);
 assert(p.exchange(p.ctx,0x68,MPU_REG_READ,0,NULL,1)==MPU_IO_ERROR);
 assert(p.exchange(p.ctx,0x68,MPU_REG_READ,0,b,0)==MPU_IO_ERROR);
 assert(p.exchange(p.ctx,0x68,(MpuDirection)9,0,b,1)==MPU_IO_ERROR);
 puts("MPU register transport: argument validation, status and deadline passed");
}
