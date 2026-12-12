#include "adc_soil.h"

/* ======= LOCAL CONFIG ======= */
#define SOIL_SAMPLE_COUNT  15
#define SOIL_STABLE_DELAY  100   // ms
#define SOIL_SAMPLE_DELAY  5     // ms
/* ============================ */

static void sort_uint16(uint16_t *a, int n)
{
    for (int i = 1; i < n; i++)
    {
        uint16_t key = a[i];
        int j = i - 1;
        while (j >= 0 && a[j] > key)
        {
            a[j + 1] = a[j];
            j--;
        }
        a[j + 1] = key;
    }
}

uint16_t Soil_ReadAdcMedian(void)
{
    uint16_t samples[SOIL_SAMPLE_COUNT];

    /* Power ON sensor */
    HAL_GPIO_WritePin(SOIL_PWR_GPIO_Port, SOIL_PWR_Pin, GPIO_PIN_SET);
    HAL_Delay(SOIL_STABLE_DELAY);

    HAL_ADC_Start(&hadc1);

    for (int i = 0; i < SOIL_SAMPLE_COUNT; i++)
    {
        if (HAL_ADC_PollForConversion(&hadc1, 10) == HAL_OK)
            samples[i] = HAL_ADC_GetValue(&hadc1) & 0x0FFF;
        else
            samples[i] = 0;

        HAL_Delay(SOIL_SAMPLE_DELAY);
    }

    HAL_ADC_Stop(&hadc1);

    /* Power OFF sensor */
    HAL_GPIO_WritePin(SOIL_PWR_GPIO_Port, SOIL_PWR_Pin, GPIO_PIN_RESET);

    sort_uint16(samples, SOIL_SAMPLE_COUNT);
    return samples[SOIL_SAMPLE_COUNT / 2];
}

float Soil_AdcToPercent(uint16_t adc)
{
    if (adc >= SOIL_ADC_DRY) return 0.0f;
    if (adc <= SOIL_ADC_WET) return 100.0f;

    float percent = 100.0f *
        (float)(SOIL_ADC_DRY - adc) /
        (float)(SOIL_ADC_DRY - SOIL_ADC_WET);

    if (percent < 0) percent = 0;
    if (percent > 100) percent = 100;
    return percent;
}
