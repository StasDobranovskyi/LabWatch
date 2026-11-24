#ifndef TEST_I2C_HAL_H
#define TEST_I2C_HAL_H
#include <stdint.h>
#include <stdbool.h>
typedef struct { uint32_t CR1,CR2,ISR,ICR,TXDR,RXDR; } FakeI2C;
typedef struct { uint32_t LOAD,VAL; } FakeSysTick;
extern FakeI2C mock_i2c;
extern FakeSysTick mock_tick;
extern uint32_t SystemCoreClock;
#define I2C1 (&mock_i2c)
#define SysTick (&mock_tick)
#define I2C_ISR_TXIS (1u<<1)
#define I2C_ISR_RXNE (1u<<2)
#define I2C_ISR_NACKF (1u<<4)
#define I2C_ISR_STOPF (1u<<5)
#define I2C_ISR_BERR (1u<<8)
#define I2C_ISR_ARLO (1u<<9)
#define I2C_ISR_OVR (1u<<10)
#define I2C_ICR_STOPCF I2C_ISR_STOPF
#define I2C_ICR_NACKCF I2C_ISR_NACKF
#define I2C_ICR_BERRCF I2C_ISR_BERR
#define I2C_ICR_ARLOCF I2C_ISR_ARLO
#define I2C_ICR_OVRCF I2C_ISR_OVR
#define I2C_CR1_PE 1u
#define I2C_CR2_RD_WRN (1u<<10)
#define I2C_CR2_START (1u<<13)
#define I2C_CR2_STOP (1u<<14)
#define I2C_CR2_AUTOEND (1u<<25)
uint32_t HAL_GetTick(void);
#endif
