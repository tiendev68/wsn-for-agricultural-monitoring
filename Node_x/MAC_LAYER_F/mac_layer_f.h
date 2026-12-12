#ifndef __MAC_LAYER_H
#define __MAC_LAYER_H

#include <stdint.h>
#include <stdbool.h>

/* ================== CONFIG ================== */
#define MAC_SOF     0xAA
#define MAC_VER     0x01

#define MAC_BROADCAST_ID  0xFFFF
#define MAC_NODEID_NONE   0x0000

/* ================== PACKET TYPE ================== */

typedef enum {
    PKT_JOIN        = 0xA1,
    PKT_JOIN_ACK    = 0xB2,
    PKT_DATA_SENSOR = 0xC3,
    PKT_CMD         = 0xD4,   // GW ? Node
    PKT_ACK         = 0xE5,   // Node ? GW
    PKT_TIME_SYNC   = 0xF6,   // GW ? Node
} mac_type_t;

#define CMD_SET_PERIOD   0x01

/* ================== MAC CONTEXT ================== */
typedef struct {
    uint16_t node_id;
    uint16_t period;
    uint8_t  flags;
    uint8_t  joined;
    uint32_t dev_eui;
	  uint32_t time_sync;
	  uint32_t last_uplink_period;
} mac_ctx_t;

extern uint32_t mac_epoch;
extern uint16_t mac_period;
extern uint8_t  mac_slot_len;
extern uint32_t next_tx_time;

/* ================== CALLBACK ================== */
typedef void (*mac_tx_func_t)(uint8_t *data, uint8_t len);
typedef void (*mac_rx_cb_t)(mac_type_t type, uint8_t *payload, uint8_t len);

/* ================== API ================== */
void mac_init(mac_ctx_t *ctx, uint32_t dev_eui);
void mac_register_phy(mac_tx_func_t tx_func);
void mac_register_rx_callback(mac_rx_cb_t cb);

void mac_process_rx(uint8_t *buf, uint8_t len);

void mac_send_join(void);
void mac_send_sensor(int16_t temp_x10,
                     uint16_t humi_x10,
                     uint16_t soil_percent_x10);

bool mac_is_joined(void);
uint16_t mac_get_period(void);
uint16_t mac_get_node_id(void);

#endif
