#include "board.h"
#include "main.h"

extern UART_HandleTypeDef huart2;
static ADC_HandleTypeDef converter;
static bool converter_ready, tx_lost;
static uint8_t inbox[64], arriving;
static volatile uint8_t head, tail;
static volatile bool rx_lost;

/* One interrupt owns head. Foreground owns tail; the ring always keeps one
 * slot empty. TX uses the peripheral directly and has no software queue. */
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *port) {
    if (port != &huart2) return;
    uint8_t next = (head + 1u) % sizeof inbox;
    if (next == tail) rx_lost = true;
    else { inbox[head] = arriving; head = next; }
    HAL_UART_Receive_IT(port, &arriving, 1);
}
void HAL_UART_ErrorCallback(UART_HandleTypeDef *port) {
    if (port == &huart2) {
        rx_lost = true;
        HAL_UART_Receive_IT(port, &arriving, 1);
    }
}
int board_get_char(void) {
    if (tail == head) return -1;
    int c = inbox[tail];
    tail = (tail + 1u) % sizeof inbox;
    return c;
}
bool board_rx_overflow(void) {
    uint32_t mask = __get_PRIMASK();
    __disable_irq();
    bool was_lost = rx_lost;
    rx_lost = false;
    __set_PRIMASK(mask);
    return was_lost;
}
int board_put_char(int c) {
    uint32_t began = HAL_GetTick();
    while (!(USART2->ISR & USART_ISR_TXE_TXFNF)) {
        if (HAL_GetTick() - began >= 2) {tx_lost = true; return -1;}
    }
    USART2->TDR = (uint8_t)c;
    return c;
}
bool board_tx_overflow(void) {bool lost=tx_lost; tx_lost=false; return lost;}

static bool prepare_converter(void) {
    __HAL_RCC_ADC_CLK_ENABLE();
    converter.Instance = ADC1;
    converter.Init.ClockPrescaler = ADC_CLOCK_SYNC_PCLK_DIV2;
    converter.Init.Resolution = ADC_RESOLUTION_12B;
    converter.Init.ScanConvMode = ADC_SCAN_SEQ_FIXED;
    converter.Init.NbrOfConversion = 1;
    converter.Init.EOCSelection = ADC_EOC_SINGLE_CONV;
    converter.Init.Overrun = ADC_OVR_DATA_OVERWRITTEN;
    converter.Init.ExternalTrigConv = ADC_SOFTWARE_START;
    converter.Init.SamplingTimeCommon1 = ADC_SAMPLETIME_160CYCLES_5;
    converter.Init.SamplingTimeCommon2 = ADC_SAMPLETIME_160CYCLES_5;
    ADC_ChannelConfTypeDef channel = {.Channel=ADC_CHANNEL_0,.Rank=ADC_RANK_CHANNEL_NUMBER,
                                      .SamplingTime=ADC_SAMPLINGTIME_COMMON_1};
    return HAL_ADC_Init(&converter)==HAL_OK &&
        HAL_ADC_ConfigChannel(&converter,&channel)==HAL_OK &&
        HAL_ADCEx_Calibration_Start(&converter)==HAL_OK;
}
bool board_read_light(uint16_t *value) {
    if (!converter_ready) converter_ready = prepare_converter();
    if (!converter_ready) return false;
    GPIOA->BSRR = GPIO_PIN_4;
    bool ready = HAL_ADC_Start(&converter)==HAL_OK && HAL_ADC_PollForConversion(&converter,2)==HAL_OK;
    uint16_t code = ready ? HAL_ADC_GetValue(&converter) : 0;
    ready = HAL_ADC_Stop(&converter)==HAL_OK && ready;
    GPIOA->BRR = GPIO_PIN_4;
    if (ready) *value=code;
    else {HAL_ADC_DeInit(&converter); converter_ready=false;}
    return ready;
}
bool board_motion(void) {return (GPIOA->IDR & GPIO_PIN_1)!=0;}
void board_led(bool on) {GPIOA->BSRR=on ? GPIO_PIN_5 : (uint32_t)GPIO_PIN_5 << 16;}
void board_init(void) {
    GPIO_InitTypeDef input={.Pin=GPIO_PIN_0,.Mode=GPIO_MODE_ANALOG,.Pull=GPIO_NOPULL};
    HAL_GPIO_Init(GPIOA,&input);
    input.Pin=GPIO_PIN_1; input.Mode=GPIO_MODE_INPUT; input.Pull=GPIO_PULLDOWN;
    HAL_GPIO_Init(GPIOA,&input);
    input.Pin=GPIO_PIN_4;input.Mode=GPIO_MODE_OUTPUT_PP;input.Pull=GPIO_NOPULL;
    HAL_GPIO_Init(GPIOA,&input);
    HAL_NVIC_SetPriority(USART2_IRQn,2,0);
    HAL_NVIC_EnableIRQ(USART2_IRQn);
    HAL_UART_Receive_IT(&huart2,&arriving,1);
}

/* The model may expose TXIS before the virtual wire clocks the last byte.
 * One 0.125 ms guard is longer than nine 100 kHz clocks. */
static void tx_guard(void) {
    uint32_t start=SysTick->VAL, period=SysTick->LOAD+1, cycles=SystemCoreClock/8000u;
    while ((start + period - SysTick->VAL) % period < cycles) {}
}
static BusResult flag_before(uint32_t wanted,uint32_t started) {
    while (HAL_GetTick()-started < 16) {
        uint32_t flags=I2C1->ISR;
        if (flags & I2C_ISR_NACKF) return BUS_NACK;
        if (flags & (I2C_ISR_BERR|I2C_ISR_ARLO|I2C_ISR_OVR)) return BUS_ERROR;
        if (flags & wanted) return BUS_OK;
    }
    return BUS_TIMEOUT;
}
static BusResult phase(uint8_t address,uint8_t reg,const uint8_t *out,uint8_t *in,size_t n,uint32_t start) {
    unsigned count=in ? n : n+1;
    I2C1->ICR=I2C_ICR_STOPCF|I2C_ICR_NACKCF|I2C_ICR_BERRCF|I2C_ICR_ARLOCF|I2C_ICR_OVRCF;
    I2C1->CR2=(address<<1)|(count<<16)|I2C_CR2_START|I2C_CR2_AUTOEND|(in?I2C_CR2_RD_WRN:0u);
    if (!in) tx_guard();
    BusResult rc=BUS_OK;
    for (unsigned k=0;rc==BUS_OK && k<count;++k) {
        rc=flag_before(in?I2C_ISR_RXNE:I2C_ISR_TXIS,start);
        if (rc==BUS_OK) {
            if (in) in[k]=(uint8_t)I2C1->RXDR;
            else { I2C1->TXDR=k ? out[k-1] : reg; tx_guard(); }
        }
    }
    if (rc==BUS_OK) rc=flag_before(I2C_ISR_STOPF,start);
    if (rc!=BUS_OK) {
        I2C1->CR2|=I2C_CR2_STOP;
        I2C1->CR1&=~I2C_CR1_PE;
        I2C1->CR1|=I2C_CR1_PE;
    } else tx_guard();
    I2C1->CR2=0;
    return rc;
}
static BusResult read_registers(void *ctx,uint8_t addr,uint8_t reg,uint8_t *in,size_t n) {
    (void)ctx;
    if (!in || !n || n>255 || addr>127) return BUS_ERROR;
    uint32_t start=HAL_GetTick();
    BusResult rc=phase(addr,reg,0,0,0,start);
    return rc==BUS_OK ? phase(addr,reg,0,in,n,start) : rc;
}
static BusResult write_registers(void *ctx,uint8_t addr,uint8_t reg,const uint8_t *out,size_t n) {
    (void)ctx;
    if (!out || !n || n>254 || addr>127) return BUS_ERROR;
    return phase(addr,reg,out,0,n,HAL_GetTick());
}
SensorBus board_sensor_bus(void) { return (SensorBus){.read=read_registers,.write=write_registers}; }
