#include "mac_layer_f.h"
#include <string.h>

/* ================== PRIVATE ================== */
static mac_ctx_t *mac;
static mac_tx_func_t phy_tx;
static mac_rx_cb_t app_rx_cb;

uint32_t mac_epoch;
uint16_t mac_period;
uint8_t mac_slot_len;
uint32_t next_tx_time;
/* ================== CRC ================== */
static uint16_t crc16_ccitt(const uint8_t *data, uint16_t len)
{
    uint16_t crc = 0xFFFF;
    while (len--) {
        crc ^= (*data++) << 8;
        for (uint8_t i = 0; i < 8; i++)
            crc = (crc & 0x8000) ? (crc << 1) ^ 0x1021 : (crc << 1);
    }
    return crc;
}

/* ================== FRAME ================== */
static uint8_t mac_build_frame(uint8_t *buf,
                               uint16_t node_id,
                               mac_type_t type,
                               uint8_t *payload,
                               uint8_t payload_len)
{
    uint8_t i = 0;

    buf[i++] = MAC_SOF;
    buf[i++] = MAC_VER;
    buf[i++] = node_id >> 8;
    buf[i++] = node_id & 0xFF;
    buf[i++] = type;
    buf[i++] = payload_len;

    if (payload_len)
        memcpy(&buf[i], payload, payload_len);

    i += payload_len;

    uint16_t crc = crc16_ccitt(buf, i);
    buf[i++] = crc >> 8;
    buf[i++] = crc & 0xFF;

    return i;
}

static bool mac_parse_frame(uint8_t *buf, uint8_t len)
{
    if (len < 8) return false;
    if (buf[0] != MAC_SOF) return false;
	  if (buf[1] != MAC_VER) return false;

    uint8_t plen = buf[5];
    if (len != plen + 8) return false;

    uint16_t crc_rx  = (buf[len-2] << 8) | buf[len-1];
    uint16_t crc_cal = crc16_ccitt(buf, len-2);

    return (crc_rx == crc_cal);
}

/* ================== PUBLIC ================== */
void mac_init(mac_ctx_t *ctx, uint32_t dev_eui)
{
    mac = ctx;
    memset(mac, 0, sizeof(mac_ctx_t));
    mac->dev_eui = dev_eui;
    mac->period  = 30;
}

void mac_register_phy(mac_tx_func_t tx_func)
{
    phy_tx = tx_func;
}

void mac_register_rx_callback(mac_rx_cb_t cb)
{
    app_rx_cb = cb;
}

bool mac_is_joined(void)
{
    return (mac && mac->joined);
}

uint16_t mac_get_period(void)
{
    return mac->period;
}

uint16_t mac_get_node_id(void)
{
    return mac->node_id;
}

/* ================== TX ================== */
void mac_send_join(void)
{
    uint8_t payload[6];

    payload[0] = mac->dev_eui >> 24;
    payload[1] = mac->dev_eui >> 16;
    payload[2] = mac->dev_eui >> 8;
    payload[3] = mac->dev_eui;
    payload[4] = 0x01;
    payload[5] = 0x01;

    uint8_t frame[32];
    uint8_t len = mac_build_frame(frame,
                                  MAC_NODEID_NONE,
                                  PKT_JOIN,
                                  payload,
                                  sizeof(payload));

    if (phy_tx) phy_tx(frame, len);
}

void mac_send_sensor(int16_t temp_x10,
                     uint16_t humi_x10,
                     uint16_t soil_percent_x10)
{
    if (!mac->joined) return;

    uint8_t payload[6];

    payload[0] = temp_x10 >> 8;
    payload[1] = temp_x10;

    payload[2] = humi_x10 >> 8;
    payload[3] = humi_x10;

    payload[4] = soil_percent_x10 >> 8;
	  payload[5] = soil_percent_x10;

    uint8_t frame[32];
    uint8_t len = mac_build_frame(frame,
                                  mac->node_id,
                                  PKT_DATA_SENSOR,
                                  payload,
                                  sizeof(payload));

    if (phy_tx) phy_tx(frame, len);
}

/* ================== RX ================== */
void mac_process_rx(uint8_t *buf, uint8_t len)
{
    if (!mac || !mac_parse_frame(buf, len)) return;

    uint16_t nid = (buf[2] << 8) | buf[3];
    mac_type_t type = buf[4];
    uint8_t plen = buf[5];
    uint8_t *pl = &buf[6];

    if (type == PKT_JOIN_ACK && plen >= 4 && nid != MAC_NODEID_NONE) {
        mac->node_id = nid;
        mac->period  = (pl[1] << 8) | pl[2];
        mac->flags   = pl[3];
        mac->joined  = 1;
        return;
    }
		
	if (!mac->joined)
        return;
		
    if (nid != mac->node_id && nid != MAC_BROADCAST_ID)
        return;

    if (app_rx_cb)
        app_rx_cb(type, pl, plen);
}
