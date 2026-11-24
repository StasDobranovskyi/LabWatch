#include "mpu_i2c_hal.h"
#include "main.h"
#ifdef LW_FREERTOS
#include "FreeRTOS.h"
#include "task.h"
#include "rtos_support.h"
#endif

/* I2C1 was configured by Cube/HAL. Each request owns one deadline and each
 * phase ends with STOP. Pacing prevents an early TXIS from overwriting TXDR
 * while the address or preceding byte is still on the wire in Wokwi. */
enum { BUDGET_MS = 15, MAX_DATA = 16, GUARD_US = 120 };

typedef struct { uint32_t start; } Transaction;
static bool expired(const Transaction *t) {
    return (uint32_t)(HAL_GetTick()-t->start)>=BUDGET_MS;
}
static MpuIoStatus status(const Transaction *t,uint32_t wanted) {
    for (;;) {
        uint32_t flags=I2C1->ISR;
        if(flags&I2C_ISR_NACKF)return MPU_IO_NACK;
        if(flags&(I2C_ISR_BERR|I2C_ISR_ARLO|I2C_ISR_OVR))return MPU_IO_ERROR;
        if(expired(t))return MPU_IO_TIMEOUT;
        if(flags&wanted)return MPU_IO_OK;
    }
}
/* SysTick counts down at SystemCoreClock with a one millisecond period.
 * Keep this separate from the application's deliberately millisecond clock. */
static MpuIoStatus guard(const Transaction *t) {
    uint32_t left=(SystemCoreClock/1000000u)*GUARD_US;
    uint32_t previous=SysTick->VAL;
    while(left) {
        if(expired(t))return MPU_IO_TIMEOUT;
        uint32_t current=SysTick->VAL;
        uint32_t delta=previous>=current?previous-current:previous+SysTick->LOAD+1u-current;
        if(delta>=left)break;
        left-=delta;previous=current;
    }
    return MPU_IO_OK;
}
static void clear_flags(void) {
    I2C1->ICR=I2C_ICR_STOPCF|I2C_ICR_NACKCF|I2C_ICR_BERRCF|I2C_ICR_ARLOCF|I2C_ICR_OVRCF;
}
static void abort_transfer(void) {
    /* Reset PE so a failed or incomplete transfer cannot poison the next
     * attempt. It does not claim to release a physically held SDA line. */
    I2C1->CR2|=I2C_CR2_STOP;
    I2C1->CR1&=~I2C_CR1_PE;
    I2C1->CR1|=I2C_CR1_PE;
    clear_flags();I2C1->CR2=0;
}
static MpuIoStatus send_phase(Transaction *t,uint8_t addr,uint8_t reg,
                               const uint8_t *data,size_t n) {
    clear_flags();
    I2C1->CR2=((uint32_t)addr<<1)|((uint32_t)(n+1u)<<16)|I2C_CR2_AUTOEND|I2C_CR2_START;
    MpuIoStatus rc=guard(t);
    for(size_t i=0;rc==MPU_IO_OK && i<=n;++i) {
        rc=status(t,I2C_ISR_TXIS);
        if(rc!=MPU_IO_OK)break;
        I2C1->TXDR=i?data[i-1u]:reg;
        rc=guard(t);
    }
    if(rc==MPU_IO_OK)rc=status(t,I2C_ISR_STOPF);
    if(rc==MPU_IO_OK){clear_flags();rc=guard(t);}
    return rc;
}
static MpuIoStatus exchange(void *ctx,uint8_t addr,MpuDirection dir,
                            uint8_t reg,uint8_t *bytes,size_t n) {
    (void)ctx;
    if(!bytes||!n||n>MAX_DATA||addr>127u||(dir!=MPU_REG_READ&&dir!=MPU_REG_WRITE))return MPU_IO_ERROR;
#ifdef LW_FREERTOS
    bool locked=false;
#endif
    Transaction t={HAL_GetTick()};
    MpuIoStatus rc=send_phase(&t,addr,reg,bytes,dir==MPU_REG_WRITE?n:0);
    if(rc==MPU_IO_OK&&dir==MPU_REG_READ) {
#ifdef LW_FREERTOS
        /* This polling model keeps receiving 90us bytes while a task is
         * preempted. Bound the receive phase without task preemption;
         * IRQs and the existing 15ms HAL deadline remain active. */
        if(lw_os_started()){vTaskSuspendAll();locked=true;}
#endif
        I2C1->CR2=((uint32_t)addr<<1)|((uint32_t)n<<16)|I2C_CR2_RD_WRN|I2C_CR2_AUTOEND|I2C_CR2_START;
        for(size_t i=0;rc==MPU_IO_OK&&i<n;++i) {
            rc=status(&t,I2C_ISR_RXNE);
            if(rc==MPU_IO_OK)bytes[i]=(uint8_t)I2C1->RXDR;
        }
        if(rc==MPU_IO_OK)rc=status(&t,I2C_ISR_STOPF);
    }
    if(rc!=MPU_IO_OK)abort_transfer();
    else {clear_flags();I2C1->CR2=0;}
#ifdef LW_FREERTOS
    if(locked)(void)xTaskResumeAll();
#endif
    return rc;
}
MpuPort mpu_i2c_port(void) { return (MpuPort){NULL,exchange}; }
