#ifndef LABWATCH_MPU_I2C_HAL_H
#define LABWATCH_MPU_I2C_HAL_H
#include "mpu6050.h"
/* Uses I2C1 after the existing HAL board initialization. */
MpuPort mpu_i2c_port(void);
#endif
