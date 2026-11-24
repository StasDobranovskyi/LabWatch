#ifndef LABWATCH_MPU6050_H
#define LABWATCH_MPU6050_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* One register transaction belongs to one device address and has one result.
 * The port owns transfer timing and recovery; this module owns MPU registers. */
typedef enum { MPU_IO_OK, MPU_IO_NACK, MPU_IO_TIMEOUT, MPU_IO_ERROR } MpuIoStatus;
typedef enum { MPU_REG_READ, MPU_REG_WRITE } MpuDirection;
typedef MpuIoStatus (*MpuExchange)(void *ctx, uint8_t address, MpuDirection direction,
                                  uint8_t reg, uint8_t *bytes, size_t count);
typedef struct { void *ctx; MpuExchange exchange; } MpuPort;
typedef struct { MpuPort port; uint8_t address; bool configured; } Mpu6050;
typedef struct { int32_t accel_mg[3], gyro_mdps[3], temperature_mc; } ImuSample;
MpuIoStatus mpu6050_init(Mpu6050 *device);
MpuIoStatus mpu6050_read(Mpu6050 *device, ImuSample *sample);
void mpu6050_decode(const uint8_t bytes[14], ImuSample *sample);
#endif
