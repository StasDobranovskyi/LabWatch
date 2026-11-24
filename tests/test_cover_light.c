#include "cover_light.h"
#include "main.h"
#include <assert.h>
#include <stdio.h>

enum { INIT=1, CHANNEL, CALIBRATE, START, POLL, STOP };
static int failed, init_count, reset_count, marker, polls;
static uint32_t reading=1234;
int HAL_ADC_Init(ADC_HandleTypeDef *a) { ++init_count; assert(a->Instance==ADC1); assert(a->Init.Resolution==ADC_RESOLUTION_12B); return failed==INIT; }
int HAL_ADC_DeInit(ADC_HandleTypeDef *a) { (void)a; ++reset_count; return 0; }
int HAL_ADC_ConfigChannel(ADC_HandleTypeDef *a,ADC_ChannelConfTypeDef *c) { (void)a; assert(c->Channel==ADC_CHANNEL_0); return failed==CHANNEL; }
int HAL_ADCEx_Calibration_Start(ADC_HandleTypeDef *a) { (void)a; return failed==CALIBRATE; }
int HAL_ADC_Start(ADC_HandleTypeDef *a) { (void)a; return failed==START; }
int HAL_ADC_PollForConversion(ADC_HandleTypeDef *a,uint32_t timeout) { (void)a; assert(timeout==2); ++polls; return failed==POLL; }
uint32_t HAL_ADC_GetValue(ADC_HandleTypeDef *a) { (void)a; return reading; }
int HAL_ADC_Stop(ADC_HandleTypeDef *a) { (void)a; return failed==STOP; }
void HAL_GPIO_WritePin(void *p,int pin,int value) { assert(p==GPIOA && pin==GPIO_PIN_4); marker=value; }
int main(void) {
 uint16_t sample=77;
 assert(!cover_light_sample(NULL)); assert(init_count==0);
 for(int failure=INIT;failure<=CALIBRATE;++failure) {
  failed=failure; assert(!cover_light_sample(&sample)); assert(sample==77); assert(marker==0);
 }
 failed=0; assert(cover_light_sample(&sample)); assert(sample==1234); int setups=init_count;
 assert(cover_light_sample(&sample)); assert(init_count==setups);
 for(int failure=START;failure<=STOP;++failure) {
  sample=77; failed=failure; int old_polls=polls; assert(!cover_light_sample(&sample)); assert(sample==77 && marker==0);
  if(failure==START) assert(polls==old_polls);
  failed=0; assert(cover_light_sample(&sample)); assert(sample==1234 && init_count>setups); setups=init_count;
 }
 reading=4096; sample=77; assert(!cover_light_sample(&sample)); assert(sample==77 && marker==0);
 reading=4095; assert(cover_light_sample(&sample)); assert(sample==4095); assert(reset_count>=7);
 puts("cover light: initialization, fault isolation and recovery passed");
}
