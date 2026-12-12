#include "main.h"
#include <stdbool.h>

extern SPI_HandleTypeDef hspi1;

#define LORA_NSS_GPIO_Port GPIOA
#define LORA_NSS_Pin       GPIO_PIN_4   // PA4

#define LORA_RST_GPIO_Port GPIOB
#define LORA_RST_Pin       GPIO_PIN_1   // PB1

#define LORA_DIO0_GPIO_Port GPIOB
#define LORA_DIO0_Pin       GPIO_PIN_0  // PB0 (EXTI)

#define LORA_BAND 433000000UL // 433 MHz default; adjust if needed

volatile bool lora_tx_done = false;
volatile bool lora_rx_done = false;
volatile bool lora_rx_available = false;
uint8_t lora_rx_buffer[256];
int lora_rx_len = 0;

static inline void lora_nss_low(void)  { HAL_GPIO_WritePin(LORA_NSS_GPIO_Port, LORA_NSS_Pin, GPIO_PIN_RESET); }
static inline void lora_nss_high(void) { HAL_GPIO_WritePin(LORA_NSS_GPIO_Port, LORA_NSS_Pin, GPIO_PIN_SET); }

uint8_t lora_spi_read(uint8_t reg)
{
    uint8_t tx[2] = { reg & 0x7F, 0x00 }; // MSB=0 for read
    uint8_t rx[2] = {0};
    lora_nss_low();
    HAL_SPI_TransmitReceive(&hspi1, tx, rx, 2, 100);
    lora_nss_high();
    return rx[1];
}

void lora_spi_write(uint8_t reg, uint8_t val)
{
    uint8_t tx[2] = { (uint8_t)(reg | 0x80), val }; // MSB=1 for write
    lora_nss_low();
    HAL_SPI_Transmit(&hspi1, tx, 2, 100);
    lora_nss_high();
}

/* Write a buffer to consecutive registers starting at reg */
void lora_spi_write_burst(uint8_t reg, uint8_t *buf, uint8_t len)
{
    uint8_t header = reg | 0x80;
    lora_nss_low();
    HAL_SPI_Transmit(&hspi1, &header, 1, 100);
    HAL_SPI_Transmit(&hspi1, buf, len, 200);
    lora_nss_high();
}

/* Read a burst */
void lora_spi_read_burst(uint8_t reg, uint8_t *buf, uint8_t len)
{
    uint8_t header = reg & 0x7F;
    lora_nss_low();
    HAL_SPI_Transmit(&hspi1, &header, 1, 100);
    HAL_SPI_Receive(&hspi1, buf, len, 200);
    lora_nss_high();
}

/* SX127x register addresses commonly used */
#define REG_OP_MODE             0x01
#define REG_FRF_MSB             0x06
#define REG_FRF_MID             0x07
#define REG_FRF_LSB             0x08
#define REG_PA_CONFIG           0x09
#define REG_LNA                 0x0C
#define REG_FIFO_ADDR_PTR       0x0D
#define REG_FIFO_TX_BASE_ADDR   0x0E
#define REG_FIFO_RX_BASE_ADDR   0x0F
#define REG_FIFO                0x00
#define REG_IRQ_FLAGS           0x12
#define REG_IRQ_FLAGS_MASK      0x11
#define REG_PAYLOAD_LENGTH      0x22
#define REG_MODEM_CONFIG1       0x1D
#define REG_MODEM_CONFIG2       0x1E
#define REG_SYMB_TIMEOUT_LSB    0x1F
#define REG_DIO_MAPPING1        0x40
#define REG_VERSION             0x42
#define REG_PA_DAC              0x4D

/* Utility: set operating mode */
void lora_set_opmode(uint8_t mode)
{
    lora_spi_write(REG_OP_MODE, mode);
}

/* Set frequency (Hz) */
void lora_set_frequency(uint32_t freq)
{
    // FRF = freq * (2^19 / 32e6)
    uint64_t frf = ((uint64_t)freq << 19) / 32000000UL;
    uint8_t frfbuf[3];
    frfbuf[0] = (frf >> 16) & 0xFF;
    frfbuf[1] = (frf >> 8) & 0xFF;
    frfbuf[2] = (frf) & 0xFF;
    lora_spi_write(REG_FRF_MSB, frfbuf[0]);
    lora_spi_write(REG_FRF_MID, frfbuf[1]);
    lora_spi_write(REG_FRF_LSB, frfbuf[2]);
}

/* Basic LoRa init sequence (simple, may need tuning depending on module) */
bool lora_init_basic(void)
{
    // Reset via GPIO
    HAL_GPIO_WritePin(LORA_RST_GPIO_Port, LORA_RST_Pin, GPIO_PIN_RESET);
    HAL_Delay(2);
    HAL_GPIO_WritePin(LORA_RST_GPIO_Port, LORA_RST_Pin, GPIO_PIN_SET);
    HAL_Delay(10);

    uint8_t ver = lora_spi_read(REG_VERSION);
    if (ver == 0x00 || ver == 0xFF) {
        // communication failure
        return false;
    }

    // Put in sleep LORA mode
    lora_set_opmode(0x80 | 0x00); // LoRa + Sleep
    HAL_Delay(5);

    // Set Frequency
    lora_set_frequency(LORA_BAND);

    // Set base addresses
    lora_spi_write(REG_FIFO_TX_BASE_ADDR, 0x00);
    lora_spi_write(REG_FIFO_RX_BASE_ADDR, 0x00);

    // Set LNA boost
    lora_spi_write(REG_LNA, 0x23);

    // PA config (max power)
    lora_spi_write(REG_PA_CONFIG, 0x8F); // PA_BOOST, 17 dBm typical (adjust)

    // PA DAC (high power if needed)
    lora_spi_write(REG_PA_DAC, 0x87);

    // Modem Config: (BW=125kHz, CR=4/5, Explicit header)
    lora_spi_write(REG_MODEM_CONFIG1, 0x72); // example: 7:BW125, 2:CR4/5, 0:Explicit
    // Modem Config2: SF7, CRC on
    lora_spi_write(REG_MODEM_CONFIG2, 0x74); // SF7, CRC on
    lora_spi_write(REG_SYMB_TIMEOUT_LSB, 0x08);

    // IRQ mapping: DIO0 -> TxDone/RxDone (default)
    lora_spi_write(REG_DIO_MAPPING1, 0x00);

    // Clear IRQ flags
    lora_spi_write(REG_IRQ_FLAGS, 0xFF);

    // Put in standby
    lora_set_opmode(0x80 | 0x01); // LoRa + Standby
    HAL_Delay(2);
    return true;
}

/* Send packet via LoRa (blocking until TX done if using IRQ) */
bool lora_send_packet(uint8_t *data, uint8_t len)
{
    // set to standby
    lora_set_opmode(0x80 | 0x01);

    // set FIFO addr ptr to tx base
    lora_spi_write(REG_FIFO_ADDR_PTR, 0x00);

    // write payload to FIFO
    lora_spi_write_burst(REG_FIFO, data, len);

    // set payload length
    lora_spi_write(REG_PAYLOAD_LENGTH, len);

    // clear irq flags
    lora_spi_write(REG_IRQ_FLAGS, 0xFF);

    // set DIO0 as TxDone
    lora_spi_write(REG_DIO_MAPPING1, 0x40); // DIO0 => 01 (TxDone) (value may vary)

    // set mode to TX
    lora_set_opmode(0x80 | 0x03); // LoRa + Transmit

    // wait for TX done (use IRQ)
    uint32_t start = HAL_GetTick();
    while (!lora_tx_done) {
        if ((HAL_GetTick() - start) > 5000) {
            // timeout
            return false;
        }
        HAL_Delay(1);
    }
    lora_tx_done = false;
    // clear flags
    lora_spi_write(REG_IRQ_FLAGS, 0xFF);
    return true;
}

/* Called from EXTI IRQ: DIO0 PB0 -> TxDone or RxDone */
void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
    if (GPIO_Pin == LORA_DIO0_Pin) {
        uint8_t irq = lora_spi_read(REG_IRQ_FLAGS);
        // TxDone
        if (irq & 0x08) {
            lora_tx_done = true;
        }
        // RxDone
        if (irq & 0x40) {
            // read payload length and FIFO rx bytes
            uint8_t len = lora_spi_read(0x13); // RegRxNbBytes
            uint8_t fifoAddr = lora_spi_read(REG_FIFO_RX_BASE_ADDR);
            lora_spi_write(REG_FIFO_ADDR_PTR, fifoAddr);
            if (len > (sizeof(lora_rx_buffer)-1)) len = (sizeof(lora_rx_buffer)-1);
            lora_spi_read_burst(REG_FIFO, lora_rx_buffer, len);
            lora_rx_len = len;
            lora_rx_available = true;
            lora_spi_write(REG_IRQ_FLAGS, 0xFF); // clear
            lora_rx_done = true;
        }
        // clear IRQ bits
        lora_spi_write(REG_IRQ_FLAGS, 0xFF);
    }
}


#define MODE_STDBY         0x01
#define MODE_CAD           0x07
#define IRQ_CAD_DONE_MASK  0x04
#define IRQ_CAD_DETECT_MASK 0x01

bool isChannelFree() {
    // 1. Chuy?n v? Standby tru?c khi sang CAD
    lora_spi_write(REG_OP_MODE, MODE_STDBY);
    
    // 2. Xóa các c? ng?t cu
    lora_spi_write(REG_IRQ_FLAGS, 0xFF); 
    
    // 3. Kích ho?t ch? d? CAD
    lora_spi_write(REG_OP_MODE, MODE_CAD);
    
    // 4. Ch? cho d?n khi CAD hoàn t?t (thu?ng m?t vài ms tùy SF)
    uint8_t irqFlags = 0;
    while (!(irqFlags & IRQ_CAD_DONE_MASK)) {
        irqFlags = lora_spi_read(REG_IRQ_FLAGS);
    }
    
    // 5. Ki?m tra xem có phát hi?n tín hi?u LoRa không
    if (irqFlags & IRQ_CAD_DETECT_MASK) {
        // Có tín hi?u! Kênh dang b?n
        lora_spi_write(REG_IRQ_FLAGS, 0xFF); // Xóa c?
        return false;
    }
    
    // Kênh tr?ng
    lora_spi_write(REG_IRQ_FLAGS, 0xFF); // Xóa c?
    return true;
}

uint8_t LoRa_Get_Random_Byte() {
    return lora_spi_read(0x2C); // RegRssiWideband
}

void LoRa_Transmit_With_LBT(uint8_t* data, uint8_t len) {
    uint8_t attempts = 0;
    while (attempts < 5) {
        if (isChannelFree()) {
            // Th?c hi?n truy?n d? li?u ? dây
            lora_send_packet(data, len);
            return;
        }
        // N?u kênh b?n, ch? ng?u nhiên t? 100-500ms
        HAL_Delay(100 + (LoRa_Get_Random_Byte() % 400));
        attempts++;
    }
    // Ghi log: Không th? g?i sau 5 l?n th?
}