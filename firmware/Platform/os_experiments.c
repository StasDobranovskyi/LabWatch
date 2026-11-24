/* Isolated kernel experiments. This binary is not the LabWatch application. */
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "semphr.h"
#include "board.h"
#include "runtime.h"
#include "rtos_support.h"
#include "logfmt.h"
#include "build_id.h"
#include "main.h"

static TaskHandle_t coord,low,high,middle;
static SemaphoreHandle_t mutex,binary,selected;
static QueueHandle_t queue;
static volatile uint32_t wait_us,low_progress,checksum,notify_started,notify_delay;
static volatile uint32_t periodic_count,periodic_max_jitter,isr_count;
static void parked(void) { for(;;)(void)ulTaskNotifyTake(pdTRUE,portMAX_DELAY); }
static void busy_ms(uint32_t ms) {
    uint32_t start=HAL_GetTick();
    while((uint32_t)(HAL_GetTick()-start)<ms) __asm volatile("nop");
}
static void low_task(void *unused) {
    (void)unused;
    for(;;) {
        (void)ulTaskNotifyTake(pdTRUE,portMAX_DELAY);
        if(LW_OS_DIAG==1) {
            configASSERT(xSemaphoreTake(selected,0)==pdPASS);
            xTaskNotifyGive(coord);
            (void)ulTaskNotifyTake(pdTRUE,portMAX_DELAY);
            for(volatile unsigned n=0;n<80000;++n)checksum+=n;
            xSemaphoreGive(selected);
            xTaskNotifyGive(coord);
        } else if(LW_OS_DIAG==3) {
            for(;;){++low_progress;vTaskDelay(1);}
        } else if(LW_OS_DIAG==4) {
            unsigned value;
            while(xQueueReceive(queue,&value,0)==pdPASS)++low_progress;
            xTaskNotifyGive(coord);
        } else if(LW_OS_DIAG==6) {
            for(unsigned n=0;n<100;++n) {
                GPIOA->BSRR=GPIO_PIN_8;
                notify_started=lw_os_clock();
                xTaskNotifyGive(high);
                (void)ulTaskNotifyTake(pdTRUE,portMAX_DELAY);
                GPIOA->BSRR=(uint32_t)GPIO_PIN_8<<16;
                lw_printf("NOTIFY n=%u delay_us=%lu\r\n",n,(unsigned long)notify_delay);
                vTaskDelay(pdMS_TO_TICKS(5));
            }
            xTaskNotifyGive(coord);
        } else if(LW_OS_DIAG==7) {
            for(;;){busy_ms(10);vTaskDelay(1);}
        }
    }
}
__attribute__((noinline)) static void use_stack(void) {
    volatile uint8_t used[512];
    for(unsigned n=0;n<sizeof used;++n)used[n]=(uint8_t)(n+checksum);
    for(unsigned n=0;n<sizeof used;++n)checksum+=used[n];
    vTaskDelay(1);
}
static void high_task(void *unused) {
    (void)unused;
    for(;;) {
        (void)ulTaskNotifyTake(pdTRUE,portMAX_DELAY);
        if(LW_OS_DIAG==1) {
            uint32_t start=lw_os_clock();
            configASSERT(xSemaphoreTake(selected,pdMS_TO_TICKS(1000))==pdPASS);
            wait_us=lw_os_clock()-start;
            xSemaphoreGive(selected);xTaskNotifyGive(coord);
        } else if(LW_OS_DIAG==2) {
            lw_printf("STACK before free_words=%u check=%u\r\n",(unsigned)uxTaskGetStackHighWaterMark(NULL),(unsigned)configCHECK_FOR_STACK_OVERFLOW);
            use_stack();
            lw_printf("STACK after free_words=%u checksum=%lu\r\n",(unsigned)uxTaskGetStackHighWaterMark(NULL),(unsigned long)checksum);
            xTaskNotifyGive(coord);
        } else if(LW_OS_DIAG==3) {
            GPIOA->BSRR=GPIO_PIN_8;
            busy_ms(200);
            GPIOA->BSRR=(uint32_t)GPIO_PIN_8<<16;
            xTaskNotifyGive(coord);
        } else if(LW_OS_DIAG==6) {
            GPIOB->BSRR=GPIO_PIN_0;
            notify_delay=lw_os_clock()-notify_started;
            GPIOB->BSRR=(uint32_t)GPIO_PIN_0<<16;
            xTaskNotifyGive(low);
        } else if(LW_OS_DIAG==8) {
            GPIOA->BSRR=GPIO_PIN_8;
            bool value;uint32_t time;
            while(board_pir_event(&value,&time)) {}
            ++isr_count;
            GPIOA->BSRR=(uint32_t)GPIO_PIN_8<<16;
            if(isr_count==100){xTaskNotifyGive(coord);parked();}
        } else if(LW_OS_DIAG==7) {
            TickType_t phase=xTaskGetTickCount();uint32_t previous=HAL_GetTick();
            for(unsigned n=0;n<10000;++n) {
                (void)xTaskDelayUntil(&phase,pdMS_TO_TICKS(20));
                GPIOA->BSRR=GPIO_PIN_8;
                uint32_t now=HAL_GetTick(),dt=now-previous;
                uint32_t jitter=dt>20?dt-20:20-dt;
                if(jitter>periodic_max_jitter)periodic_max_jitter=jitter;
                previous=now;++periodic_count;
                GPIOA->BSRR=(uint32_t)GPIO_PIN_8<<16;
            }
            xTaskNotifyGive(coord);
        }
    }
}
static void middle_task(void *unused) {
    (void)unused;
    for(;;){(void)ulTaskNotifyTake(pdTRUE,portMAX_DELAY);busy_ms(160);}
}
static uint32_t runtime_of(const char *name) {
    TaskStatus_t states[6];uint32_t total;
    UBaseType_t n=uxTaskGetSystemState(states,6,&total);
    for(UBaseType_t i=0;i<n;++i)if(states[i].pcTaskName[0]==name[0])return states[i].ulRunTimeCounter;
    return UINT32_MAX;
}
static void controller(void *unused) {
    (void)unused;
    /* Admit the RFC2217 observer before the deliberately short/fatal tests. */
    vTaskDelay(pdMS_TO_TICKS(1500));
    lw_printf("DIAG source=%s\r\n",BUILD_ID);
    lw_printf("DIAG start mode=%u tick_hz=%u heap=%u\r\n",(unsigned)LW_OS_DIAG,(unsigned)configTICK_RATE_HZ,(unsigned)configTOTAL_HEAP_SIZE);
    if(LW_OS_DIAG==1) {
        for(unsigned kind=0;kind<2;++kind)for(unsigned trial=0;trial<30;++trial) {
            selected=kind?binary:mutex;
            xTaskNotifyGive(low);
            (void)ulTaskNotifyTake(pdTRUE,portMAX_DELAY); /* low owns the resource */
            xTaskNotifyGive(high);xTaskNotifyGive(middle);xTaskNotifyGive(low);
            /* Both the low completion and high acquisition must finish. */
            (void)ulTaskNotifyTake(pdFALSE,portMAX_DELAY);
            (void)ulTaskNotifyTake(pdFALSE,portMAX_DELAY);
            vTaskDelay(pdMS_TO_TICKS(180));
            lw_printf("INVERSION kind=%s n=%u wait_us=%lu\r\n",kind?"binary":"mutex",trial,(unsigned long)wait_us);
        }
    } else if(LW_OS_DIAG==2) {
        xTaskNotifyGive(high);
        (void)ulTaskNotifyTake(pdTRUE,pdMS_TO_TICKS(1000));
        lw_printf("STACK controller_alive check=%u\r\n",(unsigned)configCHECK_FOR_STACK_OVERFLOW);
    } else if(LW_OS_DIAG==3) {
        xTaskNotifyGive(low);vTaskDelay(pdMS_TO_TICKS(20));
        for(unsigned trial=0;trial<30;++trial) {
            uint32_t before=low_progress,rt=runtime_of("journal"),idle=runtime_of("IDLE");
            xTaskNotifyGive(high);(void)ulTaskNotifyTake(pdTRUE,portMAX_DELAY);
            uint32_t during=low_progress-before,low_rt=runtime_of("journal")-rt,idle_rt=runtime_of("IDLE")-idle;
            vTaskDelay(pdMS_TO_TICKS(100));
            lw_printf("STARVE n=%u blocked_progress=%lu recovery_progress=%lu low_us=%lu idle_us=%lu\r\n",trial,
                (unsigned long)during,(unsigned long)(low_progress-before-during),(unsigned long)low_rt,(unsigned long)idle_rt);
        }
    } else if(LW_OS_DIAG==4) {
        for(unsigned trial=0;trial<30;++trial) {
            unsigned kept=0,lost=0;
            for(unsigned n=0;n<100;++n) {
                if(xQueueSend(queue,&n,0)==pdPASS)++kept;else ++lost;
            }
            uint32_t start=lw_os_clock();unsigned value=101;
            BaseType_t result=xQueueSend(queue,&value,pdMS_TO_TICKS(10));
            uint32_t waited=lw_os_clock()-start;
            xTaskNotifyGive(low);(void)ulTaskNotifyTake(pdTRUE,portMAX_DELAY);
            lw_printf("QUEUE n=%u accepted=%u lost=%u timeout=%u wait_us=%lu drained=%lu\r\n",trial,kept,lost,result!=pdPASS,(unsigned long)waited,(unsigned long)low_progress);
            vTaskDelay(pdMS_TO_TICKS(100));
        }
    } else if(LW_OS_DIAG==6) {
        xTaskNotifyGive(low);(void)ulTaskNotifyTake(pdTRUE,portMAX_DELAY);
    } else if(LW_OS_DIAG==8) {
        bool value;uint32_t time;
        while(board_pir_event(&value,&time)) {}
        lw_os_bind_front(high);
        (void)ulTaskNotifyTake(pdTRUE,portMAX_DELAY);
        lw_os_bind_front(NULL);
        lw_printf("ISR_NOTIFY n=%lu\r\n",(unsigned long)isr_count);
    } else if(LW_OS_DIAG==7) {
        xTaskNotifyGive(low);xTaskNotifyGive(high);
        (void)ulTaskNotifyTake(pdTRUE,portMAX_DELAY);
        lw_printf("PERIODIC n=%lu period_ms=20 abs_jitter_max_ms=%lu\r\n",(unsigned long)periodic_count,(unsigned long)periodic_max_jitter);
    }
    lw_os_report();lw_printf("DIAG done mode=%u\r\n",(unsigned)LW_OS_DIAG);parked();
}
#ifndef LW_DIAG_STACK_WORDS
#define LW_DIAG_STACK_WORDS 256
#endif
void runtime_init(void) {
    board_init();
    GPIO_InitTypeDef pin={0};pin.Pin=GPIO_PIN_8;pin.Mode=GPIO_MODE_OUTPUT_PP;HAL_GPIO_Init(GPIOA,&pin);
    pin.Pin=GPIO_PIN_0;HAL_GPIO_Init(GPIOB,&pin);
    lw_printf("BOOT product=LabWatch-OS-DIAG source=%s base=%s\r\n",BUILD_ID,GIT_BASE);
    if(LW_OS_DIAG==5) {
        uint32_t begin=HAL_GetTick();
        while((uint32_t)(HAL_GetTick()-begin)<2000) {}
    }
    if(LW_OS_DIAG==1) {
        mutex=xSemaphoreCreateMutex();binary=xSemaphoreCreateBinary();
        configASSERT(mutex&&binary);xSemaphoreGive(binary);
    }
    if(LW_OS_DIAG==4){queue=xQueueCreate(4,sizeof(unsigned));configASSERT(queue);}
    configASSERT(xTaskCreate(controller,"coord",256,NULL,4,&coord)==pdPASS);
    if(LW_OS_DIAG!=5) {
        configASSERT(xTaskCreate(low_task,"journal",192,NULL,1,&low)==pdPASS);
        configASSERT(xTaskCreate(high_task,"front",LW_DIAG_STACK_WORDS,NULL,3,&high)==pdPASS);
        if(LW_OS_DIAG==1)configASSERT(xTaskCreate(middle_task,"sensor",96,NULL,2,&middle)==pdPASS);
    }
}
void runtime_poll(void) { lw_os_set_started();vTaskStartScheduler();configASSERT(0); }
