#include "i2c_sht31.h"

extern I2C_HandleTypeDef hi2c1;

static uint8_t SHT31_CheckCRC(uint8_t *data, uint8_t len)
{
    uint8_t crc = 0xFF;
    for (uint8_t i = 0; i < len; i++)
    {
        crc ^= data[i];
        for (uint8_t j = 0; j < 8; j++)
        {
            if (crc & 0x80) crc = (crc << 1) ^ 0x31;
            else crc <<= 1;
        }
    }
    return crc;
}

HAL_StatusTypeDef SHT31_Read(float *temperature, float *humidity)
{
    uint8_t cmd[2] = {0x24, 0x00}; // High repeatability

    if (HAL_I2C_Master_Transmit(&hi2c1, SHT31_ADDR, cmd, 2, 100) != HAL_OK)
        return HAL_ERROR;

    HAL_Delay(15);

    uint8_t data[6];
    if (HAL_I2C_Master_Receive(&hi2c1, SHT31_ADDR, data, 6, 100) != HAL_OK)
        return HAL_ERROR;

    if (SHT31_CheckCRC(&data[0], 2) != data[2]) return HAL_ERROR;
    if (SHT31_CheckCRC(&data[3], 2) != data[5]) return HAL_ERROR;

    uint16_t rawT = (data[0] << 8) | data[1];
    uint16_t rawH = (data[3] << 8) | data[4];

    *temperature = -45.0f + 175.0f * ((float)rawT / 65535.0f);
    *humidity    = 100.0f * ((float)rawH / 65535.0f);

    return HAL_OK;
}
