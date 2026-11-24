#ifndef LABWATCH_FREERTOS_CONFIG_H
#define LABWATCH_FREERTOS_CONFIG_H
#include <stdint.h>
#define configENABLE_MPU 0
#define configCPU_CLOCK_HZ 48000000UL
#ifndef LW_TICK_HZ
#define LW_TICK_HZ 1000
#endif
#define configTICK_RATE_HZ LW_TICK_HZ
#define configUSE_PREEMPTION 1
#define configUSE_TIME_SLICING 1
#define configUSE_TICKLESS_IDLE 0
#define configMAX_PRIORITIES 5
#if defined(LW_READY_BITMAP) && defined(LW_KERNEL_10)
/* ARM_CM0 has no CLZ instruction. Use FreeRTOS's port-selection interface
 * with a bounded scan of the ready bits. Selecting a task never changes the
 * bitmap, which tracks additions and removals from ready lists. */
#define configUSE_PORT_OPTIMISED_TASK_SELECTION 1
#define portRECORD_READY_PRIORITY(priority, ready) ((ready) |= 1UL << (priority))
#define portRESET_READY_PRIORITY(priority, ready) ((ready) &= ~(1UL << (priority)))
#define portGET_HIGHEST_PRIORITY(priority, ready)                      \
    do {                                                              \
        (priority) = configMAX_PRIORITIES - 1;                        \
        while ((priority) > 0 && ((ready) & (1UL << (priority))) == 0) \
            --(priority);                                             \
    } while (0)
#endif
#define configMINIMAL_STACK_SIZE 64
#define configMAX_TASK_NAME_LEN 8
#define configTICK_TYPE_WIDTH_IN_BITS TICK_TYPE_WIDTH_32_BITS
#ifdef LW_KERNEL_10
#define vPortSVCHandler SVC_Handler
#define xPortPendSVHandler PendSV_Handler
#define xPortSysTickHandler lw_kernel_tick
#endif
#define configIDLE_SHOULD_YIELD 1
#define configSUPPORT_DYNAMIC_ALLOCATION 1
#define configSUPPORT_STATIC_ALLOCATION 0
#ifndef LW_HEAP_BYTES
#define LW_HEAP_BYTES 5400
#endif
#define configTOTAL_HEAP_SIZE LW_HEAP_BYTES
#ifndef LW_OS_DIAG
#define configUSE_MUTEXES 0
#else
#define configUSE_MUTEXES 1
#endif
#define configUSE_RECURSIVE_MUTEXES 0
#define configUSE_COUNTING_SEMAPHORES 0
#define configQUEUE_REGISTRY_SIZE 0
#define configUSE_TIMERS 0
#define configUSE_TASK_NOTIFICATIONS 1
#define configUSE_IDLE_HOOK 0
#define configUSE_TICK_HOOK 1
#define configUSE_MALLOC_FAILED_HOOK 1
#ifndef LW_STACK_CHECK
#define LW_STACK_CHECK 2
#endif
#define configCHECK_FOR_STACK_OVERFLOW LW_STACK_CHECK
#define configUSE_TRACE_FACILITY 1
#define configGENERATE_RUN_TIME_STATS 1
#define configRUN_TIME_COUNTER_TYPE uint32_t
#define configUSE_STATS_FORMATTING_FUNCTIONS 0
#define INCLUDE_vTaskDelay 1
#define INCLUDE_xTaskDelayUntil 1
#define INCLUDE_vTaskSuspend 1
#define INCLUDE_vTaskDelete 0
#define INCLUDE_uxTaskGetStackHighWaterMark 1
#define INCLUDE_xTaskGetCurrentTaskHandle 1
#define INCLUDE_xTaskGetSchedulerState 1
void lw_os_assert(const char *, unsigned);
void lw_os_clock_init(void);
uint32_t lw_os_clock(void);
void lw_os_trace(const char *);
#define configASSERT(x) do { if (!(x)) lw_os_assert(__FILE__, __LINE__); } while (0)
#define portCONFIGURE_TIMER_FOR_RUN_TIME_STATS() lw_os_clock_init()
#define portGET_RUN_TIME_COUNTER_VALUE() lw_os_clock()
#define traceTASK_SWITCHED_IN() lw_os_trace(pxCurrentTCB->pcTaskName)
/* Keep the Cube/HAL SysTick wrapper; the upstream port itself is unchanged. */
#define SysTick_Handler lw_kernel_tick
#endif
