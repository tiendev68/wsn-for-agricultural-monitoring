/*#include "spi_sx1278.h"
#include "stdbool.h"

 | SOF | VER | NODE_ID | TYPE | LEN | PAYLOAD | CRC16 | 
   0x0001 ? 0x00FF   // node thu?ng
   0xFF00            // broadcast



#define MAC_SOF 0xAA
#define MAC_VER 0x01

uint16_t node_id = 0x0000; // chua c� ID
uint16_t node_period = 30; // default 30s
uint8_t  ack_enable = 0;
uint8_t  joined = 0;
uint32_t dev_eui = 0x12345678; // g�n c?ng ho?c d?c UID STM32
uint8_t  flags;

typedef enum {
    PKT_DATA_SENSOR   = 0x01,   // sensor data
    PKT_JOIN   = 0x02,   // node join
    PKT_JOIN_ACK    = 0x03,   // gateway ack
    PKT_CMD    = 0x04,    // l?nh di?u khi?n
	  PKT_ADV    = 0x10
} mac_type_t;

uint16_t crc16_ccitt(const uint8_t *data, uint16_t len)
{
    uint16_t crc = 0xFFFF;

    while (len--) {
        crc ^= (*data++) << 8;
        for (uint8_t i = 0; i < 8; i++) {
            if (crc & 0x8000)
                crc = (crc << 1) ^ 0x1021;
            else
                crc <<= 1;
        }
    }
    return crc;
}

uint8_t build_mac_frame(
    uint8_t *buf,
    uint16_t node_id,
    uint8_t type,
    uint8_t *payload,
    uint8_t payload_len)
{
    uint8_t i = 0;

    buf[i++] = 0xAA;               // SOF
    buf[i++] = 0x01;               // VER
    buf[i++] = node_id >> 8;
    buf[i++] = node_id & 0xFF;
    buf[i++] = type;
    buf[i++] = payload_len;

    for (uint8_t j = 0; j < payload_len; j++)
        buf[i++] = payload[j];

    uint16_t crc = crc16_ccitt(buf, i);
    buf[i++] = crc >> 8;
    buf[i++] = crc & 0xFF;

    return i; // frame length
}

bool parse_mac_frame(uint8_t *buf, uint8_t len) {
    if (len < 9) return false;
    if (buf[0] != 0xAA) return false;

    uint8_t payload_len = buf[5];
    if (len != payload_len + 8) return false;

    uint16_t crc_rx = (buf[len-2] << 8) | buf[len-1];
    uint16_t crc_cal = crc16_ccitt(buf, len-2);

    return (crc_rx == crc_cal);
}


void handle_rx(uint8_t *buf, uint8_t len)
{
    if (!parse_mac_frame(buf, len)) return;

    uint16_t node_id = (buf[2] << 8) | buf[3];
    uint8_t type = buf[4];

    if (node_id == 0xFFFF && type == PKT_ADV) {
        uint8_t *pl = &buf[6];

        uint8_t gw_id = pl[0];
        uint16_t period = (pl[1] << 8) | pl[2];
        uint8_t flags = pl[3];

        // Luu c?u h�nh
        node_period = period;
        ack_enable = flags & 0x01;

        joined = 1;
    }
}

void send_join(LoRa* _LoRa)
{
    uint8_t payload[6];

    payload[0] = dev_eui >> 24;
    payload[1] = dev_eui >> 16;
    payload[2] = dev_eui >> 8;
    payload[3] = dev_eui;
    payload[4] = 0x01;   // sensor node
    payload[5] = 0x01;   // fw v1

    uint8_t frame[32];
    uint8_t len = build_mac_frame(
        frame,
        0x0000,         // chua c� NodeID
        PKT_JOIN,
        payload,
        sizeof(payload)
    );

    LoRa_transmit(_LoRa, frame, len, 500);
}

void handle_join_ack(uint8_t *buf)
{
    if (buf[4] != PKT_JOIN_ACK) return;

    node_id = (buf[2] << 8) | buf[3];

    uint8_t *pl = &buf[6];
    node_period = (pl[1] << 8) | pl[2];
    flags = pl[3];

    joined = 1;
}

void node_send_sensor_data(LoRa* _LoRa,int16_t temp_x10,
                           uint16_t humi_x10,
                           uint8_t soil_percent)
{
    uint8_t payload[5];

    payload[0] = temp_x10 >> 8;
    payload[1] = temp_x10 & 0xFF;

    payload[2] = humi_x10 >> 8;
    payload[3] = humi_x10 & 0xFF;

    payload[4] = soil_percent;

    uint8_t frame[32];
    uint8_t flen = build_mac_frame(
        frame,
        node_id,
        PKT_DATA_SENSOR,   // = 0x01
        payload,
        sizeof(payload)
    );

    LoRa_transmit(_LoRa, frame, flen, 500);
}*/


/*#define MAC_MAX_PAYLOAD 24

typedef struct {
    uint8_t  dst;      // 0x00 = gateway
    uint8_t  src;      // node ID
    uint8_t  type;     // DATA / ACK / BEACON
    uint8_t  seq;      // sequence number
    uint8_t  len;      // payload length
    uint8_t  payload[MAC_MAX_PAYLOAD];
    uint16_t crc;      // CRC-16
} __attribute__((packed)) mac_frame_t;

#define MAC_TYPE_DATA    0x01
#define MAC_TYPE_ACK     0x02
#define MAC_TYPE_BEACON  0x03   // gateway ph�t

typedef enum {
    MAC_IDLE,
    MAC_TX,
    MAC_WAIT_ACK,
    MAC_SLEEP
} mac_state_t;

#define MAC_GATEWAY_ID     0x00
#define MAC_BROADCAST_ID   0xFF

#define MAC_ACK_TIMEOUT    200   // ms
#define MAC_MAX_RETRY      3
#define MAC_BACKOFF_MIN    20    // ms
#define MAC_BACKOFF_MAX    200

static uint8_t my_id;
static uint8_t seq = 0;
static uint8_t retry = 0;
static uint8_t wait_ack_seq = 0xFF;
static mac_state_t mac_state = MAC_IDLE;
static uint32_t ack_timer = 0;

void MAC_Init(uint8_t node_id)
{
    my_id = node_id;
    mac_state = MAC_IDLE;
}

uint8_t MAC_SendData(uint8_t *data, uint8_t len)
{
    if(mac_state != MAC_IDLE) return 0;

    mac_frame_t frame;
    frame.dst  = MAC_GATEWAY_ID;
    frame.src  = my_id;
    frame.type = MAC_TYPE_DATA;
    frame.seq  = seq++;
    frame.len  = len;
    memcpy(frame.payload, data, len);
    frame.crc = MAC_CRC16((uint8_t*)&frame, 5 + len);

    PHY_Send((uint8_t*)&frame, 7 + len);

    wait_ack_seq = frame.seq;
    retry = 0;
    ack_timer = MAC_ACK_TIMEOUT;
    mac_state = MAC_WAIT_ACK;

    return 1;
}

void MAC_Task(void)
{
    uint8_t buf[64];
    uint8_t len = PHY_Receive(buf, sizeof(buf));

    if(len){
        MAC_OnReceive(buf, len);
    }

    if(mac_state == MAC_WAIT_ACK){
        if(ack_timer){
            ack_timer--;
        } else {
            if(retry++ < MAC_MAX_RETRY){
                uint32_t backoff = rand() %
                    (MAC_BACKOFF_MAX - MAC_BACKOFF_MIN)
                    + MAC_BACKOFF_MIN;
                HAL_Delay(backoff);
                mac_state = MAC_IDLE;
            } else {
                mac_state = MAC_IDLE; // b? frame
            }
        }
    }
}*/
