#include "FreeRTOS.h"
#include "task.h"
#undef SysTick_Handler
#include "main.h"
#include "board.h"
#include "rtos_support.h"
#include "logfmt.h"
static bool started;
static TaskHandle_t front;
static uint32_t switches;

bool lw_os_started(void) { return started; }
void lw_os_set_started(void) { started = true; }
void lw_os_bind_front(void *handle) { front = handle; }
void lw_os_notify_front(void) {
    if (!started || !front) return;
    BaseType_t wake = pdFALSE;
    vTaskNotifyGiveFromISR(front, &wake);
    portYIELD_FROM_ISR(wake);
}
void lw_os_clock_init(void) {
    GPIO_InitTypeDef pins={0};
    pins.Pin=GPIO_PIN_3|GPIO_PIN_4|GPIO_PIN_5;
    pins.Mode=GPIO_MODE_OUTPUT_PP; pins.Pull=GPIO_NOPULL;
    HAL_GPIO_Init(GPIOB,&pins);
}
uint32_t lw_os_clock(void) {
    /* Stateless aligned read avoids model-dependent reentrancy in timer epochs.
     * Quantisation is 1 ms (10 ms at tick100). Fine timing comes from native VCD.
     * The microsecond representation wraps after 71.58 min; runs stay below it. */
    return HAL_GetTick()*1000u;
}
void lw_os_trace(const char *name) {
    unsigned id=name[0]=='f'?1:name[0]=='s'?2:name[0]=='j'?3:0;
    GPIOB->BSRR=((3u & ~id)<<19)|(id<<3);
    ++switches;
}
void lw_os_tick_begin(void) { GPIOB->BSRR=GPIO_PIN_5; }
void lw_os_tick_end(void) { GPIOB->BSRR=(uint32_t)GPIO_PIN_5<<16; }
void vApplicationTickHook(void) { (void)lw_os_clock(); }
/* Fatal output bypasses the IRQ queue: hooks may run with interrupts masked. */
static void fatal(const char *reason,const char *detail) {
    __disable_irq();
    const char *parts[]={"FATAL ",reason," ",detail,"\r\n"};
    extern UART_HandleTypeDef huart2;
    for (unsigned p=0;p<5;++p) for (const char *s=parts[p];*s;++s) {
        while (!(huart2.Instance->ISR & USART_ISR_TXE_TXFNF)) {}
        huart2.Instance->TDR=(uint8_t)*s;
    }
    for (;;) {}
}
void lw_os_assert(const char *file,unsigned line) { (void)file;(void)line;fatal("assert","API"); }
void vApplicationMallocFailedHook(void) { fatal("malloc","heap_exhausted"); }
void vApplicationStackOverflowHook(TaskHandle_t task,char *name) { (void)task;fatal("stack",name); }
void lw_os_report(void) {
#ifdef LW_OS_DIAG
    static TaskStatus_t states[6];
#else
    static TaskStatus_t states[4];
#endif
    uint32_t total;
    UBaseType_t n=uxTaskGetSystemState(states,sizeof states/sizeof states[0],&total);
    lw_printf("OS tick_hz=%u heap_total=%u heap_free=%u heap_min=%u switches=%lu runtime_clock_resolution_us=%u msp_used=%lu\r\n",
        (unsigned)configTICK_RATE_HZ,(unsigned)configTOTAL_HEAP_SIZE,
        (unsigned)xPortGetFreeHeapSize(),(unsigned)xPortGetMinimumEverFreeHeapSize(),
        (unsigned long)switches,(unsigned)(1000000/configTICK_RATE_HZ),(unsigned long)board_stack_used());
    /* Report milliseconds to retain the existing 32-bit UART formatter over S2. */
    for (UBaseType_t i=0;i<n;++i) {
        lw_printf("TASK name=%s runtime_ms=%lu total_ms=%lu free_min_words=%u priority=%u state=%u\r\n",
            states[i].pcTaskName,(unsigned long)(states[i].ulRunTimeCounter/1000),
            (unsigned long)(total/1000),(unsigned)states[i].usStackHighWaterMark,
            (unsigned)states[i].uxCurrentPriority,(unsigned)states[i].eCurrentState);
        vTaskDelay(1);
    }
}
