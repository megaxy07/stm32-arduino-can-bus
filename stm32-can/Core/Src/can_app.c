/**
  ******************************************************************************
  * @file           : can_app.c
  * @project        : STM32F042K6 CAN Master (STM32 <-> Arduino node)
  * @author         : Megavarshini
  * @date           : 16-Dec-2026
  * @brief          : CAN application layer (master side) using STM32 HAL bxCAN.
  ******************************************************************************
  * @details
  *   Implements the CAN master logic for the link between the STM32F042K6
  *   and the Arduino node (MCP2515 + TJA1050).
  *
  *   CAN IDs (standard 11-bit):
  *     0x123  STM32 -> Arduino : LED blink command
  *     0x345  STM32 -> Arduino : print / value-request command
  *     0x201  Arduino -> STM32 : sensor data
  *     0x202  Arduino -> STM32 : heartbeat
  *
  *   Frame format (command frames, DLC = 2):
  *     Byte 0 = function code (0x01 LED blink, 0x02 print value)
  *     Byte 1 = value
  *   The Arduino acknowledges a command on the same ID with data[0] = 0x01.
  *
  *   Wiring:
  *     PA11 (CAN_RX) <- TJA1050 RXD
  *     PA12 (CAN_TX) -> TJA1050 TXD
  *     CANH / CANL   -> bus with 120 ohm termination at both ends
  *
  *   Bit timing (HCLK = 48 MHz, 500 kbit/s):
  *     Prescaler = 6, BS1 = 13 TQ, BS2 = 2 TQ, SJW = 1 TQ
  ******************************************************************************

  */

#include "can_app.h"
#include <stdio.h>
#include <string.h>

static CAN_TxHeaderTypeDef TxHeader;
static CAN_RxHeaderTypeDef RxHeader;
static uint8_t TxData[8];
static uint8_t RxData[8];
static uint32_t TxMailbox;

/* software flag: set once the Arduino acks the last command we sent */
volatile int g_dataCheckAck = 0;

void CANAPP_Init(CAN_HandleTypeDef *hcan)
{
    CAN_FilterTypeDef filt = {0};

    /* Accept everything in FIFO0 -- filters narrowed once the exact ID set used on the bus is final. */
    filt.FilterBank = 0;
    filt.FilterMode = CAN_FILTERMODE_IDMASK;
    filt.FilterScale = CAN_FILTERSCALE_32BIT;
    filt.FilterIdHigh = 0x0000;
    filt.FilterIdLow = 0x0000;
    filt.FilterMaskIdHigh = 0x0000;
    filt.FilterMaskIdLow = 0x0000;
    filt.FilterFIFOAssignment = CAN_RX_FIFO0;
    filt.FilterActivation = ENABLE;
    filt.SlaveStartFilterBank = 14;

    HAL_CAN_ConfigFilter(hcan, &filt);
    HAL_CAN_Start(hcan);
    HAL_CAN_ActivateNotification(hcan, CAN_IT_RX_FIFO0_MSG_PENDING);

    TxHeader.IDE = CAN_ID_STD;      /* standard 11-bit ID */
    TxHeader.RTR = CAN_RTR_DATA;
    TxHeader.DLC = 2;               /* [function_code][value] */
    TxHeader.TransmitGlobalTime = DISABLE;
}

static void CANAPP_Send(CAN_HandleTypeDef *hcan, uint32_t id, uint8_t fc, uint8_t value)
{
    TxHeader.StdId = id;
    TxData[0] = fc;
    TxData[1] = value;

    /* HAL_CAN_AddTxMessage fails silently into TxMailbox if all 3 mailboxes
     * are busy; wait for a free one first (bxCAN has 3 TX mailboxes). */
    while (HAL_CAN_GetTxMailboxesFreeLevel(hcan) == 0) { }

    HAL_CAN_AddTxMessage(hcan, &TxHeader, TxData, &TxMailbox);
}

void CANAPP_SendLedCommand(CAN_HandleTypeDef *hcan, uint8_t value)
{
    g_dataCheckAck = 0;
    CANAPP_Send(hcan, CAN_ID_LED_CMD, FC_LED_BLINK, value);
}

void CANAPP_SendPrintCommand(CAN_HandleTypeDef *hcan, uint8_t value)
{
    g_dataCheckAck = 0;
    CANAPP_Send(hcan, CAN_ID_PRINT_CMD, FC_PRINT_VALUE, value);
}

/* Call this from HAL_CAN_RxFifo0MsgPendingCallback() in main.c */
void CANAPP_RxFifo0Callback(CAN_HandleTypeDef *hcan)
{
    if (HAL_CAN_GetRxMessage(hcan, CAN_RX_FIFO0, &RxHeader, RxData) != HAL_OK) {
        return;
    }

    switch (RxHeader.StdId) {
    case CAN_ID_LED_CMD:
    case CAN_ID_PRINT_CMD:
        /* Arduino's ack frame: same ID, data[0] == FC_ACK */
        if (RxData[0] == FC_ACK) {
            g_dataCheckAck = 1;
            printf("ACK received on ID 0x%03lX, val=%d\r\n",
                   (unsigned long)RxHeader.StdId, RxData[1]);
        }
        break;

    case CAN_ID_HEARTBEAT:
        printf("Heartbeat %d\r\n", RxData[0]);
        break;

    case CAN_ID_SENSOR_DATA:
        printf("Sensor data %d\r\n", RxData[0]);
        break;

    default:
        break;
    }
}
