#ifndef CAN_APP_H
#define CAN_APP_H

#include "stm32f0xx_hal.h"
#include <stdint.h>

/* ---- CAN IDs used by this project ---------------- */
#define CAN_ID_LED_CMD        0x123U   /* STM32 -> Arduino : blink LED       */
#define CAN_ID_PRINT_CMD      0x345U   /* STM32 -> Arduino : print value     */
#define CAN_ID_SENSOR_DATA    0x201U   /* Arduino -> STM32 : sensor data     */
#define CAN_ID_HEARTBEAT      0x202U   /* Arduino -> STM32 : heartbeat       */

#define FC_LED_BLINK          0x01U    /* function-code / command byte       */
#define FC_PRINT_VALUE        0x02U
#define FC_ACK                0x01U    /* ack byte returned by the Arduino   */

void CANAPP_Init(CAN_HandleTypeDef *hcan);
void CANAPP_SendLedCommand(CAN_HandleTypeDef *hcan, uint8_t value);
void CANAPP_SendPrintCommand(CAN_HandleTypeDef *hcan, uint8_t value);
void CANAPP_RxFifo0Callback(CAN_HandleTypeDef *hcan);

#endif /* CAN_APP_H */
