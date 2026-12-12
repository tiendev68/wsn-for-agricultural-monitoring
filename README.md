# Wireless Sensor Network (WSN)

A LoRa-based Wireless Sensor Network for agricultural environmental monitoring, using STM32F103 sensor nodes and an ESP32 gateway to collect and transmit sensor data to ThingsBoard through MQTT.

## 1. Project Overview

This project implements a wireless sensor network designed to monitor environmental conditions in agricultural fields.

Each sensor node collects temperature, air humidity, and soil moisture data, then transmits the measurements wirelessly to an ESP32 gateway using LoRa communication.

The gateway receives and processes sensor packets before forwarding telemetry data to ThingsBoard via Wi-Fi and MQTT.

### Key Features

- Multi-sensor data acquisition using STM32F103.
- Temperature and air humidity measurement using SHT31.
- Soil moisture measurement using an analog sensor.
- LoRa wireless communication using SX1278.
- Custom MAC frame structure with JOIN and DATA packet types.
- CRC-based packet integrity checking.
- ESP32-based LoRa gateway.
- MQTT communication with ThingsBoard.
- Remote telemetry monitoring.

## 2. System Architecture

```text
                 SENSOR NODE
              STM32F103C8T6
        ┌─────────────────────────┐
        │                         │
        │   SHT31 Sensor          │
        │   (I2C)                 │
        │                         │
        │   Soil Moisture Sensor  │
        │   (ADC)                 │
        │                         │
        │   Sensor Processing     │
        │                         │
        │   MAC Layer             │
        │   - JOIN Request        │
        │   - DATA Frame          │
        │   - CRC16               │
        │                         │
        └───────────┬─────────────┘
                    │
                 SPI│
                    ▼
               SX1278 LoRa
                    │
                    │
          LoRa Wireless Link
                    │
                    ▼
               SX1278 LoRa
                    │
                 SPI│
                    ▼
              ESP32 Gateway
        ┌─────────────────────────┐
        │   LoRa Packet Receiver  │
        │                         │
        │   MAC Frame Processing  │
        │                         │
        │   Node Management       │
        │                         │
        │   Wi-Fi Connectivity    │
        │                         │
        │   MQTT Client           │
        └───────────┬─────────────┘
                    │
                 Wi-Fi
                    │
                    ▼
              ThingsBoard
           Cloud Monitoring
```

## 3. Hardware Components

### Sensor Node

| Component                       | Function                                 | Interface |
|---                              |---                                       |---        |
| STM32F103C8T6                   | Main microcontroller                     | -         |
| SHT31                           | Temperature and air humidity measurement | I2C       |
| Capacitive Soil Moisture Sensor | Soil moisture measurement                | ADC       |
| SX1278                          | LoRa wireless communication              | SPI       |
| Battery                         | Power supply                             | -         |

### Gateway

| Component   | Function                 |
|---          |---                       |
| ESP32       | Gateway controller       |
| SX1278      | LoRa packet reception    |
| Wi-Fi       | Internet connectivity    |
| ThingsBoard | Cloud telemetry platform |

## 4. Firmware Architecture

The firmware is divided into two main components.

### 4.1 STM32 Sensor Node

**Development environment:** STM32CubeIDE / Keil MDK

**Framework:** STM32 HAL

#### Main Modules

| Module        | Responsibility                                          |
|---            |---                                                      |
| `Core`        | MCU initialization and application control              |
| `I2C_SHT31`   | SHT31 sensor driver                                     |
| `ADC_SOIL`    | Soil moisture acquisition and ADC processing            |
| `SPI_SX1278`  | SX1278 register access and LoRa communication           |
| `MAC_LAYER_F` | MAC frame construction, parsing, and node communication |

#### Communication Interfaces

- I2C: Communicates with the SHT31 sensor.
- ADC: Acquires analog soil moisture measurements.
- SPI: Interfaces with the SX1278 LoRa transceiver.
- GPIO: Controls sensor power and peripheral signals.

#### MAC Layer

The MAC layer provides the communication interface between the application and the LoRa physical layer.

Implemented packet types:

- `JOIN`: Requests network registration.
- `DATA_SENSOR`: Transmits sensor measurements.

The MAC layer includes:

- Frame construction and parsing.
- Node identification.
- CRC16 packet integrity checking.
- PHY transmission and reception callbacks.
- JOIN and sensor data handling.

### 4.2 ESP32 Gateway

**Development environment:** PlatformIO

**Framework:** Arduino

The gateway firmware handles wireless packet reception, node management, data processing, and cloud communication.

Main responsibilities:

1. Initialize the LoRa transceiver.
2. Receive wireless packets.
3. Validate MAC frames and CRC.
4. Process JOIN requests and allocate node IDs.
5. Decode sensor measurements.
6. Maintain node data.
7. Connect to Wi-Fi.
8. Publish telemetry to ThingsBoard using MQTT.

## 5. LoRa Communication Configuration

The current firmware configuration includes:

| Parameter        | Value   |
|---               |---      |
| Transceiver      | SX1278  |
| Frequency        | 433 MHz |
| Spreading Factor | SF7     |
| Bandwidth        | 125 kHz |
| Coding Rate      | 4/5     |
| Transmit Power   | 14 dBm  |
| Preamble Length  | 10      |
| CRC              | Enabled |

The sensor nodes and gateway must use compatible LoRa radio configurations.

## 6. Data Flow

The system operates through the following sequence:

1. **Sensor Acquisition:** STM32 reads temperature, air humidity, and soil moisture.
2. **Data Processing:** Sensor measurements are converted into application-level values.
3. **Packet Construction:** The MAC layer constructs a data frame containing node identification and sensor measurements.
4. **Wireless Transmission:** SX1278 transmits the packet to the ESP32 gateway.
5. **Packet Reception:** The gateway receives and validates the packet.
6. **Data Processing:** The gateway extracts sensor values and associates them with the corresponding node.
7. **Cloud Transmission:** The ESP32 publishes telemetry to ThingsBoard through MQTT.
8. **Monitoring:** Sensor measurements become available on the ThingsBoard dashboard.

## 7. Cloud Integration

The gateway uses Wi-Fi and MQTT to communicate with ThingsBoard.

Example telemetry fields:

| Telemetry Key   | Description          |
|---              |---                   |
| `temperature1`  | Node 1 temperature   |
| `humidityAir1`  | Node 1 air humidity  |
| `humiditySoil1` | Node 1 soil moisture |

The telemetry naming convention associates measurements with their corresponding node IDs.

## 8. Repository Structure

```text
WSN/
│
├──doc/
│   └── WSN_DOC.pdf
│
├── Node_x/
│   ├── Core/
│   │   ├── Inc/
│   │   └── Src/
│   │
│   ├── Drivers/
│   │
│   ├── ADC_SOIL/
│   │
│   ├── I2C_SHT31/
│   │
│   ├── SPI_SX1278/
│   │
│   ├── MAC_LAYER_F/
│   │
│   ├── MDK-ARM/
│   │
│   └── Node_x.ioc
│
└── Gateway_ESP32/
    ├── include/
    ├── lib/
    ├── src/
    │   └── main.cpp
    ├── platformio.ini
    └── ...
```

## 9. Development and Build

### STM32 Sensor Node

1. Open the STM32 project using STM32CubeIDE or Keil MDK.
2. Configure the STM32F103C8T6 target and peripheral settings.
3. Build the firmware.
4. Flash the firmware to the sensor node.
5. Connect the sensors and SX1278 module according to the hardware configuration.

### ESP32 Gateway

1. Open the `Gateway_ESP32` directory using PlatformIO.
2. Configure the Wi-Fi credentials.
3. Configure the ThingsBoard MQTT access token and server settings.
4. Verify the LoRa radio configuration.
5. Build and upload the firmware to ESP32.
6. Open the serial monitor to observe gateway operation.

**Security note:** Do not commit actual Wi-Fi passwords, MQTT access tokens, or other credentials to a public repository. Use a separate local configuration file excluded from Git.

## 10. Current Implementation Scope

The current source code implements the main sensor acquisition, LoRa communication, gateway processing, and MQTT telemetry pipeline.

The following areas require further development or validation:

- Reliable packet reception and error recovery.
- Complete interrupt-driven LoRa reception.
- Node timeout detection and network maintenance.
- Time synchronization and scheduled communication.
- Low-power operation and battery optimization.
- Extended multi-node communication testing.

## 11. Future Improvements

- Implement a more robust MAC scheduling mechanism.
- Improve packet delivery reliability with acknowledgment and retransmission.
- Implement complete node timeout management.
- Optimize power consumption for battery-powered sensor nodes.
- Improve network scalability and communication reliability.
- Perform field testing under different environmental and radio conditions.

## 12. Technologies Used

**Hardware**
- STM32F103C8T6
- ESP32
- SX1278 LoRa Transceiver
- SHT31 Temperature and Humidity Sensor
- Capacitive Soil Moisture Sensor

**Firmware**
- Embedded C
- C++
- STM32 HAL
- GPIO / ADC / I2C / SPI
- LoRa Communication
- Custom MAC Layer
- CRC8 / CRC16

**IoT & Cloud**
- Wi-Fi
- MQTT
- ThingsBoard

**Development Tools**
- STM32CubeIDE
- Keil MDK
- PlatformIO
- STM32CubeMX

---

**Project Category:** Embedded Systems | Wireless Sensor Networks | IoT

**Focus:** Sensor interfacing, embedded firmware development, LoRa communication, gateway integration, and IoT cloud connectivity.