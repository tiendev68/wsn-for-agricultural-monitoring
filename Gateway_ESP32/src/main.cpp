#include <WiFi.h>
#include <Arduino_MQTT_Client.h>
#include <ThingsBoard.h>
#include <Attribute_Request.h>
#include <Shared_Attribute_Update.h>

#include <Arduino.h>
#include <SPI.h>
#include <LoRa.h>

// SPI pins
#define LORA_SCK   18
#define LORA_MISO  19
#define LORA_MOSI  23
#define LORA_SS     5
#define LORA_RST   2
#define LORA_DIO0  4

void setup() {
    Serial.begin(9600);

    SPI.begin(LORA_SCK, LORA_MISO, LORA_MOSI, LORA_SS);

    LoRa.setPins(LORA_SS, LORA_RST, LORA_DIO0);

    if (!LoRa.begin(433E6)) {
        Serial.println("LoRa init failed");
        while (true);
    }

    // Cấu hình PHY (nên giống node STM32)
    LoRa.setSpreadingFactor(7);
    LoRa.setSignalBandwidth(125E3);
    LoRa.setCodingRate4(5);
    LoRa.enableCrc();
    LoRa.setPreambleLength(10);


    Serial.println("LoRa init OK");
}

#define MAX_NODES  2
#define PERIOD     30
#define SLOT_LEN   2

typedef struct {
    bool     used;
    uint16_t node_id;
    uint32_t dev_eui;
    uint32_t last_seen;
} node_entry_t;

node_entry_t node_table[MAX_NODES+1];

struct NodeData {
  float temp;
  float humAir;
  float humSoil;
  bool  updated;
};

NodeData node[MAX_NODES+1];   // node[1], node[2], node[3]

#define GW_ID 0x01

typedef enum {
    PKT_JOIN        = 0xA1,
    PKT_JOIN_ACK    = 0xB2,
    PKT_DATA_SENSOR = 0xC3,
    PKT_CMD         = 0xD4,   // GW ? Node
    PKT_ACK         = 0xE5,   // Node ? GW
    PKT_TIME_SYNC   = 0xF6,   // GW ? Node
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

int find_node_by_dev_eui(uint32_t dev_eui)
{
    for (int i = 0; i < MAX_NODES; i++) {
        if (node_table[i].used &&
            node_table[i].dev_eui == dev_eui) {
            return i;
        }
    }
    return -1;
}


uint16_t allocate_node_id(uint32_t dev_eui)
{
    /* 1. Node đã JOIN trước đó */
    int idx = find_node_by_dev_eui(dev_eui);
    if (idx >= 0) {
        node_table[idx].last_seen = millis();
        return node_table[idx].node_id;
    }

    /* 2. Node mới → cấp ID */
    for (int i = 0; i < MAX_NODES; i++) {
        if (!node_table[i].used) {
            node_table[i].used      = true;
            node_table[i].node_id   = i + 1;   // ID: 1..MAX_NODES
            node_table[i].dev_eui   = dev_eui;
            node_table[i].last_seen = millis();
            return node_table[i].node_id;
        }
    }

    /* 3. Hết slot */
    return 0;
}

void gw_send_time_sync(uint16_t node_id)
{
    uint32_t now = millis() / 1000;

    uint8_t payload[7];
    payload[0] = now >> 24;
    payload[1] = now >> 16;
    payload[2] = now >> 8;
    payload[3] = now;

    payload[4] = PERIOD >> 8;
    payload[5] = PERIOD;

    payload[6] = SLOT_LEN;   // ví dụ 2s

    uint8_t frame[32];
    uint8_t len = build_mac_frame(
        frame, node_id, PKT_TIME_SYNC, payload, 7
    );

    LoRa.beginPacket();
    LoRa.write(frame, len);
    LoRa.endPacket();
}

void handle_join(uint8_t *buf, uint8_t len)
{
    if (!parse_mac_frame(buf, len)) return;
    if (buf[4] != PKT_JOIN) return;

    uint32_t dev_eui =
        (buf[6] << 24) | (buf[7] << 16) |
        (buf[8] << 8)  | buf[9];

    uint16_t new_id = allocate_node_id(dev_eui);

    if (new_id == 0) return; // reject nếu table full

    uint8_t payload[4];
    payload[0] = GW_ID;
    payload[1] = 0x00;
    payload[2] = PERIOD;    // period 30s
    payload[3] = 0x01;  // flags

    uint8_t frame[32];
    uint8_t flen = build_mac_frame(
        frame,
        new_id,
        PKT_JOIN_ACK,
        payload,
        sizeof(payload)
    );

    LoRa.beginPacket();
    LoRa.write(frame, flen);
    LoRa.endPacket();
    Serial.println("handle_join");
}

void gw_handle_data(uint8_t *buf, uint8_t len)
{
    if (len < 8) return;
    if (buf[4] != PKT_DATA_SENSOR) return;

    uint16_t node_id = (buf[2] << 8) | buf[3];
    uint8_t *pl = &buf[6];
    uint8_t plen    = buf[5];

    if (plen != 6) return;

    int16_t temp_x10  = (pl[0] << 8) | pl[1];
    uint16_t humi_x10 = (pl[2] << 8) | pl[3];
    uint16_t soil      = (pl[4] << 8) | pl[5];

    node[node_id].temp    = temp_x10 / 10.0f;
    node[node_id].humAir  = humi_x10 / 10.0f;
    node[node_id].humSoil = soil / 10.0f;
    node_table[node_id].last_seen = millis();
    node[node_id].updated = true;

    Serial.printf(
        "Node %d | T=%.1fC | H=%.1f%% | Soil=%.1f%%\n",
        node_id, node[node_id].temp, node[node_id].humAir, node[node_id].humSoil
    );
    Serial.println("gw_handle_data");
}

void gw_send_cmd(uint16_t node_id, uint8_t cmd, uint16_t value)
{
    uint8_t payload[3];
    payload[0] = cmd;
    payload[1] = value >> 8;
    payload[2] = value;

    uint8_t frame[32];
    uint8_t len = build_mac_frame(
        frame, node_id, PKT_CMD, payload, 3
    );

    LoRa.beginPacket();
    LoRa.write(frame, len);
    LoRa.endPacket();
}

void gw_check_node_timeout()
{
    uint32_t now = millis();
    for (int i = 0; i < MAX_NODES; i++) {
        if (node_table[i].used && now - node_table[i].last_seen > 60000) {
            node_table[i].used = false;
            Serial.printf("Node %d offline\n", i);
        }
    }
}


void gw_process_rx(uint8_t *buf, uint8_t len)
{
    if (!parse_mac_frame(buf, len))
        return;

    uint8_t type = buf[4];

    switch (type)
    {
        case PKT_JOIN:
            handle_join(buf, len);
            break;

        case PKT_DATA_SENSOR:
            gw_handle_data(buf, len);
            break;

        default:
            break;
    }
    Serial.println("gw_process_rx");
}

// WiFi Configuration
constexpr char WIFI_SSID[] = "SSID";
constexpr char WIFI_PASSWORD[] = "PASSWORD";

// ThingsBoard Configuration
constexpr char TOKEN[] = "TOKEN";
constexpr char THINGSBOARD_SERVER[] = "thingsboard.cloud";
constexpr uint16_t THINGSBOARD_PORT = 1883U;

// Hardware Pins
#define LED_PIN 2
// ThingsBoard Attributes
constexpr const char LED_STATE_ATTR[] = "ledState";
constexpr size_t MAX_ATTRIBUTES = 3U;
constexpr uint64_t REQUEST_TIMEOUT_MICROSECONDS = 5000U * 1000U;

// Global Objects
WiFiClient wifiClient;
Arduino_MQTT_Client mqttClient(wifiClient);
Attribute_Request<1U, MAX_ATTRIBUTES> attr_request;
Shared_Attribute_Update<1U, MAX_ATTRIBUTES> shared_update;

const std::array<IAPI_Implementation *, 2U> apis = {
    &attr_request,
    &shared_update
};

ThingsBoard tb(mqttClient, 1024U, Default_Max_Stack_Size, apis);

bool ledState = false;

constexpr std::array<const char *, 1U> SHARED_ATTRIBUTES_LIST = {LED_STATE_ATTR};

// Process shared attributes received from ThingsBoard
void processSharedAttributes(const JsonObjectConst &data)
{
  bool attributeFound = false;
  
  for (auto it = data.begin(); it != data.end(); ++it)
  {
    if (strcmp(it->key().c_str(), LED_STATE_ATTR) == 0)
    {
      ledState = it->value().as<bool>();
      digitalWrite(LED_PIN, ledState);
      
      Serial.print("LED state updated from shared attributes: ");
      Serial.println(ledState ? "ON" : "OFF");
      attributeFound = true;
      break;
    }
  }

  if (!attributeFound)
  {
    Serial.println("LED value not found in shared attributes, using current state");
  }
}

void requestTimedOut()
{
  Serial.println("Timeout: No response from ThingsBoard within 5 seconds.");
}

const Shared_Attribute_Callback<MAX_ATTRIBUTES> attributes_callback(
  &processSharedAttributes, 
  SHARED_ATTRIBUTES_LIST.cbegin(), 
  SHARED_ATTRIBUTES_LIST.cend()
);

const Attribute_Request_Callback<MAX_ATTRIBUTES> attribute_shared_request_callback(
  &processSharedAttributes, 
  REQUEST_TIMEOUT_MICROSECONDS, 
  &requestTimedOut, 
  SHARED_ATTRIBUTES_LIST
);

void InitWiFi() 
{
  Serial.println("Connecting to WiFi...");
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  
  while (WiFi.status() != WL_CONNECTED) 
  {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nWiFi connected!");
  Serial.print("IP address: ");
  Serial.println(WiFi.localIP());
}

const bool reconnect() 
{
  const wl_status_t status = WiFi.status();
  
  if (status == WL_CONNECTED) {
    return true;
  }
  
  InitWiFi();
  return true;
}

void setup_WiFi()
{
  Serial.begin(9600);
  pinMode(LED_PIN, OUTPUT);
  
  digitalWrite(LED_PIN, LOW);
  ledState = false;
  
  InitWiFi();
}

void handleThingsBoard()
{
  if (!reconnect())
    return;

  if (!tb.connected())
  {
    if (!tb.connect(THINGSBOARD_SERVER, TOKEN, THINGSBOARD_PORT))
      return;

    shared_update.Shared_Attributes_Subscribe(attributes_callback);
    attr_request.Shared_Attributes_Request(attribute_shared_request_callback);
  }

  tb.loop();
}

void handleLoRa()
{
    int packetSize = LoRa.parsePacket();
    if (!packetSize) return;

    uint8_t buf[64];
    int len = 0;

    while (LoRa.available())
        buf[len++] = LoRa.read();

    gw_process_rx(buf, len);
}

void handleTelemetry()
{
  static uint32_t lastSend = 0;
  if (millis() - lastSend < 30000)
    return;

  lastSend = millis();

  for (int i = 1; i <= MAX_NODES; i++)
  {
    if (!node[i].updated) continue;

    tb.sendTelemetryData(("temperature" + String(i)).c_str(), node[i].temp);
    tb.sendTelemetryData(("humidityAir" + String(i)).c_str(), node[i].humAir);
    tb.sendTelemetryData(("humiditySoil" + String(i)).c_str(), node[i].humSoil);

    node[i].updated = false;
  }
}


void loop()
{
  
  // Check WiFi connection
  if (!reconnect())
  {
    delay(1000);
    return;
  }
  handleThingsBoard();
  handleLoRa();
  handleTelemetry();
}
