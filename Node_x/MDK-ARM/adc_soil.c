#include "main.h"

extern ADC_HandleTypeDef hadc1;

#define SOIL_PWR_GPIO_Port GPIOA
#define SOIL_PWR_Pin       GPIO_PIN_2   // PA2 as sensor power control

static void sort_uint16(uint16_t *a, int n) {
    // simple insertion sort (n small)
    for (int i = 1; i < n; ++i) {
        uint16_t key = a[i];
        int j = i - 1;
        while (j >= 0 && a[j] > key) {
            a[j+1] = a[j];
            j--;
        }
        a[j+1] = key;
    }
}

uint16_t read_soil_adc_median(void)
{
    const int N = 15;
    uint16_t samples[N];
    // Turn on sensor power
    HAL_GPIO_WritePin(SOIL_PWR_GPIO_Port, SOIL_PWR_Pin, GPIO_PIN_SET);
    HAL_Delay(250); // wait for sensor to stabilize

    for (int i = 0; i < N; ++i) {
        HAL_ADC_Start(&hadc1);
        if (HAL_ADC_PollForConversion(&hadc1, 10) == HAL_OK) {
            samples[i] = HAL_ADC_GetValue(&hadc1);
        } else {
            samples[i] = 0;
        }
        HAL_ADC_Stop(&hadc1);
        HAL_Delay(5);
    }

    // Turn off sensor to save power
    HAL_GPIO_WritePin(SOIL_PWR_GPIO_Port, SOIL_PWR_Pin, GPIO_PIN_RESET);

    sort_uint16(samples, N);
    return samples[N/2];
}

/* Convert ADC (12-bit, Vref 3.3) to soil percent
   The mapping constants below are example starting points for typical Capacitive V1.2:
   - dry_adc ~ 3000
   - wet_adc ~ 1100
   Calibrate on your sensors to find these numbers.
*/
float adc_to_soil_percent(uint16_t adc_val)
{
    const int ADC_DRY = 3000;
    const int ADC_WET = 1100;
    if (adc_val >= ADC_DRY) return 0.0f;
    if (adc_val <= ADC_WET) return 100.0f;
    float p = 100.0f * (float)(ADC_DRY - adc_val) / (float)(ADC_DRY - ADC_WET);
    if (p < 0) p = 0;
    if (p > 100) p = 100;
    return p;
}