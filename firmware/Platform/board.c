#include "board.h"
#include "main.h"
#include "rx_rearm.h"
#include "tx_queue.h"
#include "cover_light.h"
#ifdef LW_FREERTOS
#include "rtos_support.h"
#endif

extern UART_HandleTypeDef huart2;
static volatile uint16_t rx_head, rx_tail;
static volatile bool rx_overflow;
static uint8_t rx_byte, rx_ring[256];
#ifdef LW_FREERTOS
/* Only line completion timestamps are consumed. A 16-bit millisecond age covers
 * 65.5 s of backlog, well beyond the 100 ms command deadline; old data stays late. */
static uint16_t rx_time_ms[256];
#else
static uint32_t rx_time[256];
#endif
static LwRxRearm rx_rearm;
static LwTxQueue tx;
static bool start_tx(const uint8_t *bytes,uint16_t count,void *unused) {
    (void)unused;
    return HAL_UART_Transmit_IT(&huart2,(uint8_t *)bytes,count)==HAL_OK;
}
static void service_tx(void) { lw_tx_pump(&tx,start_tx,NULL); }
int board_put_char(int value) {
    uint8_t byte=(uint8_t)value;
    return board_write_line((const char *)&byte,1)?value:-1;
}
void HAL_UART_TxCpltCallback(UART_HandleTypeDef *uart) {
    if(uart!=&huart2)return;
    lw_tx_complete(&tx);
    service_tx();
}
bool board_tx_overflow(void) {
    uint32_t mask=__get_PRIMASK();__disable_irq();
    bool rejected=lw_tx_take_rejected(&tx);
    if(!mask)__enable_irq();
    return rejected;
}
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *uart) {
    if (uart != &huart2) return;
    uint16_t next = (uint16_t)((rx_head + 1u) & 255u);
    if (next == rx_tail) rx_overflow = true;
    else {
        rx_ring[rx_head] = rx_byte;
#ifdef LW_FREERTOS
        rx_time_ms[rx_head]=(uint16_t)HAL_GetTick();
#else
        rx_time[rx_head] = board_micros();
#endif
        rx_head = next;
    }
    rx_rearm_request(&rx_rearm);
    board_rx_service();
#ifdef LW_FREERTOS
    lw_os_notify_front();
#endif
}
static volatile uint32_t uart_ore_events;
void HAL_UART_ErrorCallback(UART_HandleTypeDef *uart) {
    if (uart == &huart2) { if(uart->ErrorCode & HAL_UART_ERROR_ORE) ++uart_ore_events; rx_overflow = true; rx_rearm_request(&rx_rearm); board_rx_service(); }
}
static int arm_uart_rx(void *context) {
    (void)context;
    return (int)HAL_UART_Receive_IT(&huart2, &rx_byte, 1);
}
void board_rx_service(void) {
    uint32_t mask=__get_PRIMASK();__disable_irq();
    (void)rx_rearm_service(&rx_rearm,arm_uart_rx,NULL);
    service_tx();
    if(!mask)__enable_irq();
}
LwRxDiagnostic board_rx_diagnostic(void) {
    uint32_t mask=__get_PRIMASK();__disable_irq();
    LwRxDiagnostic d={rx_rearm.attempts,rx_rearm.failures,(uint32_t)huart2.RxState,huart2.ErrorCode,
      rx_rearm.last_status,rx_rearm.pending,
      (huart2.Instance->CR1 & USART_CR1_RXNEIE_RXFNEIE)!=0,
      (huart2.Instance->ISR & USART_ISR_ORE)!=0,uart_ore_events};
    if(!mask)__enable_irq();
    return d;
}
int board_get_char_at(uint32_t *time) {
    if (rx_head == rx_tail) return -1;
    uint8_t value = rx_ring[rx_tail];
#ifdef LW_FREERTOS
    uint32_t ms=HAL_GetTick();
    *time=(ms-(uint16_t)((uint16_t)ms-rx_time_ms[rx_tail]))*1000u;
#else
    *time = rx_time[rx_tail];
#endif
    rx_tail = (uint16_t)((rx_tail + 1u) & 255u);
    return value;
}
int board_get_char(void) { uint32_t t;return board_get_char_at(&t); }
bool board_rx_overflow(void) {
    uint32_t mask = __get_PRIMASK();
    __disable_irq(); bool value = rx_overflow; rx_overflow = false;
    if (!mask) __enable_irq();
    return value;
}
bool board_motion(void) { return HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_1) == GPIO_PIN_SET; }
void board_led(bool on) { HAL_GPIO_WritePin(GPIOA, GPIO_PIN_5, on ? GPIO_PIN_SET : GPIO_PIN_RESET); }
bool board_read_light(uint16_t *value) { return cover_light_sample(value); }
void HAL_ADC_MspInit(ADC_HandleTypeDef *handle) {
    if (handle->Instance == ADC1) __HAL_RCC_ADC_CLK_ENABLE();
}
void board_init(void) {
    GPIO_InitTypeDef gpio = {0};
    __HAL_RCC_GPIOA_CLK_ENABLE(); __HAL_RCC_GPIOB_CLK_ENABLE();
    gpio.Pin = GPIO_PIN_1; gpio.Mode = GPIO_MODE_IT_RISING_FALLING; gpio.Pull = GPIO_PULLDOWN; HAL_GPIO_Init(GPIOA, &gpio);
    gpio.Pin = GPIO_PIN_4; gpio.Mode = GPIO_MODE_OUTPUT_PP; gpio.Pull = GPIO_NOPULL; HAL_GPIO_Init(GPIOA, &gpio);
    gpio.Pin = GPIO_PIN_0; gpio.Mode = GPIO_MODE_ANALOG; HAL_GPIO_Init(GPIOA, &gpio);
    gpio.Pin = GPIO_PIN_6 | GPIO_PIN_7 | GPIO_PIN_10; gpio.Mode = GPIO_MODE_OUTPUT_PP; gpio.Pull = GPIO_NOPULL; HAL_GPIO_Init(GPIOA, &gpio);
    HAL_NVIC_SetPriority(EXTI0_1_IRQn,1,0); HAL_NVIC_EnableIRQ(EXTI0_1_IRQn);
    (void)cover_light_prepare();
    HAL_NVIC_SetPriority(USART2_IRQn, 2, 0); HAL_NVIC_EnableIRQ(USART2_IRQn);
    rx_rearm_request(&rx_rearm);board_rx_service();
}
bool board_write_line(const char *line,size_t n) {
    uint32_t mask=__get_PRIMASK();__disable_irq();
    bool accepted=lw_tx_submit(&tx,(const uint8_t *)line,n);
    if(accepted)service_tx();
    if(!mask)__enable_irq();
    return accepted;
}
