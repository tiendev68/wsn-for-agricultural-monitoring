#ifndef __SOIL_SENSOR_H
#define __SOIL_SENSOR_H

#include "stm32f1xx_hal.h"

/* ========= USER CONFIG ========= */
extern ADC_HandleTypeDef hadc1;

#define SOIL_PWR_GPIO_Port GPIOA
#define SOIL_PWR_Pin       GPIO_PIN_2

#define SOIL_ADC_DRY   3000   // calibrate!
#define SOIL_ADC_WET   1100   // calibrate!
/* =============================== */

uint16_t Soil_ReadAdcMedian(void);
float    Soil_AdcToPercent(uint16_t adc);

#endif
