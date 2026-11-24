#include "cover_light.h"
#include "main.h"

static ADC_HandleTypeDef sensor;
static bool configured;

static void discard_configuration(void) {
    (void)HAL_ADC_DeInit(&sensor);
    configured = false;
}

bool cover_light_prepare(void) {
    if (configured) return true;
    sensor = (ADC_HandleTypeDef){
        .Instance = ADC1,
        .Init = {
            .ClockPrescaler = ADC_CLOCK_SYNC_PCLK_DIV2,
            .Resolution = ADC_RESOLUTION_12B,
            .DataAlign = ADC_DATAALIGN_RIGHT,
            .ScanConvMode = ADC_SCAN_SEQ_FIXED,
            .EOCSelection = ADC_EOC_SINGLE_CONV,
            .NbrOfConversion = 1,
            .ExternalTrigConv = ADC_SOFTWARE_START,
            .ExternalTrigConvEdge = ADC_EXTERNALTRIGCONVEDGE_NONE,
            .Overrun = ADC_OVR_DATA_OVERWRITTEN,
            .SamplingTimeCommon1 = ADC_SAMPLETIME_160CYCLES_5,
            .SamplingTimeCommon2 = ADC_SAMPLETIME_160CYCLES_5,
            .TriggerFrequencyMode = ADC_TRIGGER_FREQ_LOW
        }
    };
    const ADC_ChannelConfTypeDef cover_channel = {
        .Channel = ADC_CHANNEL_0,
        .Rank = ADC_RANK_CHANNEL_NUMBER,
        .SamplingTime = ADC_SAMPLINGTIME_COMMON_1
    };
    if (HAL_ADC_Init(&sensor) != HAL_OK) {
        discard_configuration();
        return false;
    }
    ADC_ChannelConfTypeDef channel = cover_channel;
    if (HAL_ADC_ConfigChannel(&sensor, &channel) != HAL_OK ||
        HAL_ADCEx_Calibration_Start(&sensor) != HAL_OK) {
        discard_configuration();
        return false;
    }
    configured = true;
    return true;
}

bool cover_light_sample(uint16_t *sample) {
    if (!sample || !cover_light_prepare()) return false;
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_4, GPIO_PIN_SET);
    bool started = HAL_ADC_Start(&sensor) == HAL_OK;
    bool converted = started && HAL_ADC_PollForConversion(&sensor, 2) == HAL_OK;
    uint32_t raw = converted ? HAL_ADC_GetValue(&sensor) : 0;
    bool stopped = HAL_ADC_Stop(&sensor) == HAL_OK;
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_4, GPIO_PIN_RESET);
    if (!converted || !stopped || raw > 4095u) {
        discard_configuration();
        return false;
    }
    *sample = (uint16_t)raw;
    return true;
}
