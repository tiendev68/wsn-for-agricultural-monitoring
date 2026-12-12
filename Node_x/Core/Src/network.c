#include "main.h"
#include <stdbool.h>
#include <stdio.h>

#include "spi_sx1278.c"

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
#define MSG_TYPE_ACK  0x02
#define MSG_TYPE_JOIN_REQ 0x03
#define MSG_TYPE_JOIN_ACK 0x04

uint8_t node_parent = 0xFF; // unknown initially

/* Build and send data packet: temp, hum, soil_percent */
bool send_data_packet(float temp, float hum, float soil_percent)
{
    uint8_t payload[64];
    int idx = 0;
    payload[idx++] = MSG_VER;
    payload[idx++] = MSG_TYPE_DATA;
    payload[idx++] = NODE_ID;
    payload[idx++] = node_parent;

    // encode floats as int16 or as simple ASCII? We'll pack as ASCII for readability
    int n = snprintf((char*)&payload[idx], sizeof(payload)-idx, "T:%.2f;H:%.2f;S:%.1f", temp, hum, soil_percent);
    if (n < 0) n = 0;
    idx += n;

    // send
    return lora_send_packet(payload, idx);
}