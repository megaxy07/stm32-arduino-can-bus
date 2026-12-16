/*
 * arduino_can_node.ino
 *
 * Arduino Uno + MCP2515 (SPI) + TJA1050 transceiver acting as the CAN
 * slave/node for the STM32F042K6 master.
 *
 * Library: autowp-mcp2515 (Arduino IDE -> Library Manager -> "mcp2515"
 * by autowp).
 *
 * Wiring:
 *   MCP2515 CS   -> D10
 *   MCP2515 SI   -> D11 (MOSI)
 *   MCP2515 SO   -> D12 (MISO)
 *   MCP2515 SCK  -> D13
 *   MCP2515 INT  -> D2  (not strictly required by this sketch, wired anyway)
 *   MCP2515 VCC  -> 5V, GND -> GND
 *   TJA1050 CANH/CANL -> CAN bus, 120R termination at both bus ends
 *
 * Behaviour:
 *   - 0x123 (LED-blink cmd) with data[0]==0x01 -> blink built-in LED, ack
 *     back on 0x123 with data[0]==0x01 (ack byte).
 *   - 0x345 (print cmd) with data[0]==0x02 -> print data[1] to Serial, ack
 *     back on 0x345 with data[0]==0x01.
 *   - Sends heartbeat (0x202) every 5s and sensor data (0x201) every 10s,
 *     using millis() -- no delay() inside loop()
 *    .
 */

#include <SPI.h>
#include <mcp2515.h>

#define CAN_ID_LED_CMD      0x123
#define CAN_ID_PRINT_CMD    0x345
#define CAN_ID_SENSOR_DATA  0x201
#define CAN_ID_HEARTBEAT    0x202

#define FC_LED_BLINK   0x01
#define FC_PRINT_VALUE 0x02
#define FC_ACK         0x01

const int MCP2515_CS_PIN = 10;
MCP2515 mcp2515(MCP2515_CS_PIN);

const int LED_PIN = LED_BUILTIN;

unsigned long lastHeartbeatMillis = 0;
unsigned long lastSensorMillis = 0;
const unsigned long HEARTBEAT_INTERVAL_MS = 5000;
const unsigned long SENSOR_INTERVAL_MS = 10000;
uint8_t heartbeatCounter = 0;
uint8_t sensorCounter = 0;

void sendFrame(uint32_t id, uint8_t fc, uint8_t value)
{
    struct can_frame frame;
    frame.can_id = id;
    frame.can_dlc = 2;
    frame.data[0] = fc;
    frame.data[1] = value;
    mcp2515.sendMessage(&frame);
}

void setup()
{
    Serial.begin(115200);
    pinMode(LED_PIN, OUTPUT);

    SPI.begin();
    mcp2515.reset();
    mcp2515.setBitrate(CAN_500KBPS, MCP_8MHZ); /* match STM32 500 kbit/s; use
                                                   MCP_16MHZ if your MCP2515
                                                   board has a 16MHz crystal */
    mcp2515.setNormalMode();

    Serial.println(F("Arduino CAN node ready"));
}

void loop()
{
    struct can_frame rxFrame;

    if (mcp2515.readMessage(&rxFrame) == MCP2515::ERROR_OK) {
        switch (rxFrame.can_id) {
        case CAN_ID_LED_CMD:
            if (rxFrame.data[0] == FC_LED_BLINK) {
                digitalWrite(LED_PIN, !digitalRead(LED_PIN));
                Serial.println(F("LED toggled (cmd 0x123)"));
                sendFrame(CAN_ID_LED_CMD, FC_ACK, rxFrame.data[1]);
            }
            break;

        case CAN_ID_PRINT_CMD:
            if (rxFrame.data[0] == FC_PRINT_VALUE) {
                Serial.print(F("Value received: "));
                Serial.println(rxFrame.data[1]);
                sendFrame(CAN_ID_PRINT_CMD, FC_ACK, rxFrame.data[1]);
            }
            break;

        default:
            break;
        }
    }

    unsigned long now = millis();

    if (now - lastHeartbeatMillis >= HEARTBEAT_INTERVAL_MS) {
        lastHeartbeatMillis = now;
        sendFrame(CAN_ID_HEARTBEAT, 0x00, heartbeatCounter++);
    }

    if (now - lastSensorMillis >= SENSOR_INTERVAL_MS) {
        lastSensorMillis = now;
        sendFrame(CAN_ID_SENSOR_DATA, 0x00, sensorCounter++);
    }
}
