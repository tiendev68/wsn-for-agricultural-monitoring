#include "main.h"
#include <stdbool.h>
#include <stdio.h>

#include "spi_sx1278.h"

#define NODE_ID 0x0A // example node id (10) - change per node

/*
  Simple packet format (binary):
  [0] version (1)
  [1] msg_type (1) - e.g., 0x01=DATA, 0x02=ACK, 0x03=JOIN_REQ, 0x04=JOIN_ACK
  [2] node_id (1)
  [3] parent_id (1) - for this simple node it's 0xFF (unknown) or assigned by gateway
  [4..] payload (variable)
*/
#define MSG_VER 1
#define MSG_TYPE_DATA 0x01
#define MSG_TYPE_ADV  0x02
#define MSG_TYPE_JR   0x03
#define MSG_TYPE_JOIN_ACK 0x04

uint8_t node_parent = 0xFF; // unknown initially

/* Build and send data packet: temp, hum, soil_percent */
bool send_data_packet(float temp, float hum, float soil)
{
    uint8_t payload[64];
    int idx = 0;
    payload[idx++] = MSG_VER;
    payload[idx++] = MSG_TYPE_DATA;
    payload[idx++] = NODE_ID;
    payload[idx++] = node_parent;

    // encode floats as int16 or as simple ASCII? We'll pack as ASCII for readability
	  int16_t t = (int16_t)(temp * 100);
    int16_t h = (int16_t)(hum * 100);
    int16_t s = (int16_t)(soil * 100);
    int n = snprintf((char*)&payload[idx], sizeof(payload)-idx, "T:%d;H:%d;S:%d", t, h, s);
    if (n < 0) n = 0;
    idx += n;

    // send
    return lora_send_packet(payload, idx);
}

bool send_adv_packet()
{
    uint8_t payload[64];
    int idx = 0;
    payload[idx++] = MSG_VER;
    payload[idx++] = MSG_TYPE_ADV;
    payload[idx++] = NODE_ID;
    // send
    return lora_send_packet(payload, idx);
}

bool send_jr_packet()
{
    uint8_t payload[64];
    int idx = 0;
    payload[idx++] = MSG_VER;
    payload[idx++] = MSG_TYPE_JR;
    payload[idx++] = NODE_ID;
    payload[idx++] = node_parent;
    // send
    return lora_send_packet(payload, idx);
}

/* USER CODE BEGIN 0 */
typedef struct {
    float temperature;
    float humidity;
    float soil;
    uint8_t status; // 0: OK, 1: SHT31 Error
} SensorData;

SensorData last_data;

SensorData collect_sensor_data(void) {
    SensorData data;
    data.status = 0;

    // 1. ??c SHT31 (Nhi?t d? & ?? ?m kh?ng kh?)
    if (sht31_read_temperature_humidity(&data.temperature, &data.humidity) != HAL_OK) {
        data.status = 1; // ??nh d?u l?i c?m bi?n SHT
    }

    // 2. ??c c?m bi?n d? ?m d?t (ADC)
    uint16_t adc_val = read_soil_adc_median();
    data.soil = adc_to_soil_percent(adc_val);

    return data;
}

uint32_t now_ms;

uint32_t t_measurement = 0;
uint32_t t_adc = 0;
uint32_t t_lora = 0;

void Task_Measurement(void)
{
	SensorData current_data = collect_sensor_data();
}

void Task_ADC(void)
{
  // Start ADC, read value
}

void Task_LoRa(void)
{
  // Send packet via SX1278
}
/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_ADC1_Init();
  MX_I2C1_Init();
  MX_SPI1_Init();
  MX_IWDG_Init();
  /* USER CODE BEGIN 2 */
	HAL_GPIO_WritePin(SOIL_PWR_GPIO_Port, SOIL_PWR_Pin, GPIO_PIN_RESET);
  HAL_GPIO_WritePin(LORA_NSS_GPIO_Port, LORA_NSS_Pin, GPIO_PIN_SET);
  HAL_GPIO_WritePin(LORA_RST_GPIO_Port, LORA_RST_Pin, GPIO_PIN_SET);
	
	// Initialize LoRa
  if (!lora_init_basic()) {
    // handle error: LoRa init failed
    // You may retry or indicate by LED blink
	}
	
	// Example: join procedure (simple broadcast join request)
  // For simplicity we skip complex tree building: node sends join req and waits for optional join ack
  uint8_t join_pkt[5] = {MSG_VER, MSG_TYPE_JOIN_REQ, NODE_ID, 0xFF, 0x00};
  lora_send_packet(join_pkt, 5);
  HAL_Delay(200); // wait for potential ack (better to sleep and wait for EXTI)
	

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
	// Main loop: periodic measurement and transmit
  while (1)
  {
		
		now_ms = HAL_GetTick();

        // ?o lay du lieu 30 phut
        if (now_ms - t_measurement >= 1800000)
        {
            t_measurement = now_ms;
            Task_Measurement();
        }

        // Task ADC m?i 1000 ms
        if (now_ms - t_adc >= 1000)
        {
            t_adc = now_ms;
            Task_ADC();
        }

        // Task LoRa m?i 5000 ms
        if (now_ms - t_lora >= 5000)
        {
            t_lora = now_ms;
            Task_LoRa();
        }
		
		SensorData current_data = collect_sensor_data();
    // Send to gateway
    bool ok = send_data_packet(current_data.temperature, current_data.humidity, current_data.soil);
    (void)ok; // could log/LED
		
    // Optional: wait for ACK from gateway for a short window
    uint32_t start = HAL_GetTick();
    while (HAL_GetTick() - start < 1000) {
      if (lora_rx_available) {
        // process incoming
        // very simple: check JOIN_ACK etc.
        if (lora_rx_len >= 4 && lora_rx_buffer[1] == MSG_TYPE_JOIN_ACK) {
          // server may send parent id in payload[4]
          node_parent = lora_rx_buffer[4];
				}
        lora_rx_available = false;
        lora_rx_len = 0;
			}
      HAL_Delay(10);
		}
		
    // Sleep to save energy
    // For prototype: simple HAL_Delay
    // For production: enter STOP mode and wake by RTC/Timer or external interrupt
    HAL_Delay(60000); // example: measure every 60 seconds
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
  }
  /* USER CODE END 3 */
