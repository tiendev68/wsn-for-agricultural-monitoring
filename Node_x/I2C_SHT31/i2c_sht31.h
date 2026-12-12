#ifndef __SHT31_H
#define __SHT31_H

#include "stm32f1xx_hal.h"

#define SHT31_ADDR (0x44 << 1)

HAL_StatusTypeDef SHT31_Read(float *temperature, float *humidity);

#endif
