# STM32-Arduino CAN Bus Communication

A CAN bus master/slave link between an STM32F042K6 (Nucleo-32) and an Arduino
Uno, with a Python tool for decoding logged CAN traffic.

## Architecture

```
STM32F042K6 (master) --CANH/CANL (120R terminated)-- TJA1050 --SPI-- MCP2515 --- Arduino Uno (node)
```

- **STM32F042K6** runs the bxCAN peripheral as bus master at 500 kbit/s.
  - CAN RX = PA11, CAN TX = PA12, through a TJA1050 transceiver.
  - Bit timing: Prescaler = 6, BS1 = 13 TQ, BS2 = 2 TQ, SJW = 1 TQ on a 48 MHz
    APB clock (48 MHz / 6 / 16 = 500 kHz).
  - Sends two command frames in a loop: `0x123` (LED-blink command) and
    `0x345` (print/value-request command), and waits for the Arduino's
    acknowledgement frame on the same IDs.
  - Implements a heartbeat model: `0x201` = sensor data, `0x202` = heartbeat,
    both handled in `HAL_CAN_RxFifo0MsgPendingCallback`.
- **Arduino Uno** + **MCP2515** CAN controller + **TJA1050** transceiver act
  as the node.
  - SPI wiring: CS → D10, SI → D11, SO → D12, SCK → D13, INT → D2.
  - On `0x123`, blinks the built-in LED and replies with an ack. On `0x345`,
    prints the requested value to Serial and replies with an ack.
  - Sends a heartbeat every 5 s and sensor data every 10 s using non-blocking
    `millis()` timing.
- **`python-can-logger/`** decodes logged CAN frames from a CSV/serial
  capture by arbitration ID, either from a saved log file or a live serial
  port.

## Repo contents

```
stm32-can/              STM32CubeIDE source files (Core/Src, Core/Inc)
arduino-can-node/       Arduino sketch for the MCP2515 CAN node
python-can-logger/      Python CAN frame decoder
```

## Build

- **STM32**: generate a project in STM32CubeIDE for an STM32F042K6 target
  with CAN + USART2 enabled, drop these `Core/Src`/`Core/Inc` files in, and
  build.
- **Arduino**: open the `.ino` in Arduino IDE, install the `autowp-mcp2515`
  library via Library Manager, select "Arduino Uno", and compile/upload.
- **Python**: `pip install pyserial` for live `--serial` mode, then
  `python can_logger.py capture.log`.
