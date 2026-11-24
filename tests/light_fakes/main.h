#ifndef LIGHT_FAKE_MAIN_H
#define LIGHT_FAKE_MAIN_H
#include <stdint.h>
typedef struct { uint32_t ClockPrescaler,Resolution,DataAlign,ScanConvMode,EOCSelection,NbrOfConversion,ExternalTrigConv,ExternalTrigConvEdge,Overrun,SamplingTimeCommon1,SamplingTimeCommon2,TriggerFrequencyMode; } ADC_InitTypeDef;
typedef struct { void *Instance; ADC_InitTypeDef Init; } ADC_HandleTypeDef;
typedef struct { uint32_t Channel,Rank,SamplingTime; } ADC_ChannelConfTypeDef;
#define ADC1 ((void *)1)
#define GPIOA ((void *)2)
#define GPIO_PIN_4 16
#define GPIO_PIN_SET 1
#define GPIO_PIN_RESET 0
#define HAL_OK 0
#define ADC_CLOCK_SYNC_PCLK_DIV2 1
#define ADC_RESOLUTION_12B 2
#define ADC_DATAALIGN_RIGHT 3
#define ADC_SCAN_SEQ_FIXED 4
#define ADC_EOC_SINGLE_CONV 5
#define ADC_SOFTWARE_START 6
#define ADC_EXTERNALTRIGCONVEDGE_NONE 7
#define ADC_OVR_DATA_OVERWRITTEN 8
#define ADC_SAMPLETIME_160CYCLES_5 9
#define ADC_TRIGGER_FREQ_LOW 10
#define ADC_CHANNEL_0 0
#define ADC_RANK_CHANNEL_NUMBER 11
#define ADC_SAMPLINGTIME_COMMON_1 12
int HAL_ADC_Init(ADC_HandleTypeDef *);
int HAL_ADC_DeInit(ADC_HandleTypeDef *);
int HAL_ADC_ConfigChannel(ADC_HandleTypeDef *, ADC_ChannelConfTypeDef *);
int HAL_ADCEx_Calibration_Start(ADC_HandleTypeDef *);
int HAL_ADC_Start(ADC_HandleTypeDef *);
int HAL_ADC_PollForConversion(ADC_HandleTypeDef *, uint32_t);
uint32_t HAL_ADC_GetValue(ADC_HandleTypeDef *);
int HAL_ADC_Stop(ADC_HandleTypeDef *);
void HAL_GPIO_WritePin(void *, int, int);
#endif
