/**
  ******************************************************************************
  * @file           : main.c
  * @project        : STM32F042K6 CAN Master (STM32 <-> Arduino node)
  * @author         : Megavarshini
  * @brief          : Main program body for the CAN bus master.
  ******************************************************************************
  * @details
  *   The STM32F042K6 (Nucleo-32) acts as the CAN master at 500 kbit/s and
  *   talks to an Arduino Uno node (MCP2515 + TJA1050).
  *
  *   Behaviour:
  *     - Sends an LED-blink command frame on ID 0x123.
  *     - Waits 200 ms, then sends a print/value-request frame on ID 0x345
  *       (payload value toggles between 0 and 1).
  *     - Repeats every 2 seconds.
  *     - Received frames (acks, heartbeat 0x202, sensor data 0x201) are
  *       handled in the RX FIFO0 interrupt callback and printed over UART.
  *
  *   Hardware:
  *     - CAN RX = PA11, CAN TX = PA12 (via TJA1050 transceiver)
  *     - USART2 @ 115200 8N1, printf() retargeted for debug output
  *     - PB3 = onboard LED (Nucleo-32 LD3)
  *
  *   Clock:
  *     - HSI (8 MHz) / 2 x PLL 12 = 48 MHz SYSCLK = HCLK = PCLK1
  *
  *   CAN bit timing (48 MHz / 6 / (1 + 13 + 2) = 500 kHz):
  *     - Prescaler = 6, BS1 = 13 TQ, BS2 = 2 TQ, SJW = 1 TQ
  ******************************************************************************

  */

#include "stm32f0xx_hal.h"
#include "can_app.h"
#include <stdio.h>

CAN_HandleTypeDef hcan;
UART_HandleTypeDef huart2;

static void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_CAN_Init(void);
static void MX_USART2_UART_Init(void);
void Error_Handler(void);

/**
  * @brief  Retargets printf() to USART2 for debug logging.
  * @param  file : File descriptor (unused).
  * @param  ptr  : Pointer to the data to transmit.
  * @param  len  : Number of bytes to transmit.
  * @retval Number of bytes written (always len).
  * @author Megavarshini
  */


int _write(int file, char *ptr, int len)
{
    HAL_UART_Transmit(&huart2, (uint8_t *)ptr, len, HAL_MAX_DELAY);
    return len;
}

int main(void)
{
    HAL_Init();
    SystemClock_Config();

    MX_GPIO_Init();
    MX_USART2_UART_Init();
    MX_CAN_Init();

    CANAPP_Init(&hcan);

    printf("STM32F042K6 CAN master ready\r\n");

    uint8_t toggle = 0;

    while (1) {
        /* Frame #1: LED blink command on 0x123 */
        CANAPP_SendLedCommand(&hcan, FC_LED_BLINK);
        HAL_GPIO_TogglePin(GPIOB, GPIO_PIN_3); /* onboard LED, Nucleo-32 LD3 */
        HAL_Delay(200);

        /* Frame #2: print/value-request command on 0x345 */
        toggle ^= 1;
        CANAPP_SendPrintCommand(&hcan, toggle);
        HAL_GPIO_TogglePin(GPIOB, GPIO_PIN_3);

        HAL_Delay(2000); /* "Delay 2 sec" / repeat */
    }
}

/* Called by HAL_CAN_IRQHandler() when a new message lands in RX FIFO0 */

/**
  * @brief  CAN RX FIFO0 message-pending callback (overrides the HAL weak one).
  * @details Called from HAL_CAN_IRQHandler() when a frame arrives in FIFO0.
  *          Forwards the event to the CAN application layer.
  * @param  hcan_ : Pointer to the CAN handle that received the message.
  * @retval None
  * @author Megavarshini
  */

void HAL_CAN_RxFifo0MsgPendingCallback(CAN_HandleTypeDef *hcan_)
{
    CANAPP_RxFifo0Callback(hcan_);
}

/**
  * @brief  CAN peripheral initialisation.
  * @details 500 kbit/s, normal mode, standard bit timing
  *          (Prescaler 6, BS1 13 TQ, BS2 2 TQ, SJW 1 TQ).
  *          Auto wake-up and auto retransmission enabled; time-triggered
  *          mode, auto bus-off, FIFO locking and TX FIFO priority disabled.
  *          Use CAN_MODE_LOOPBACK for bench testing without a bus.
  * @retval None
  * @author Megavarshini
  */


static void MX_CAN_Init(void)
{
    hcan.Instance = CAN;
    hcan.Init.Prescaler = 6;
    hcan.Init.Mode = CAN_MODE_NORMAL;      /* use CAN_MODE_LOOPBACK for bench test */
    hcan.Init.SyncJumpWidth = CAN_SJW_1TQ;
    hcan.Init.TimeSeg1 = CAN_BS1_13TQ;
    hcan.Init.TimeSeg2 = CAN_BS2_2TQ;
    hcan.Init.TimeTriggeredMode = DISABLE;
    hcan.Init.AutoBusOff = DISABLE;
    hcan.Init.AutoWakeUp = ENABLE;          /* "Automatic Wake-up - enable" */
    hcan.Init.AutoRetransmission = ENABLE;  /* "Automatic Retransmission - enable" */
    hcan.Init.ReceiveFifoLocked = DISABLE;
    hcan.Init.TransmitFifoPriority = DISABLE;
    if (HAL_CAN_Init(&hcan) != HAL_OK) {
        Error_Handler();
    }
}

/**
  * @brief  USART2 initialisation (debug / printf console).
  * @details 115200 baud, 8 data bits, 1 stop bit, no parity, no flow control.
  * @retval None
  * @author Megavarshini
  */


static void MX_USART2_UART_Init(void)
{
    huart2.Instance = USART2;
    huart2.Init.BaudRate = 115200;
    huart2.Init.WordLength = UART_WORDLENGTH_8B;
    huart2.Init.StopBits = UART_STOPBITS_1;
    huart2.Init.Parity = UART_PARITY_NONE;
    huart2.Init.Mode = UART_MODE_TX_RX;
    huart2.Init.HwFlowCtl = UART_HWCONTROL_NONE;
    huart2.Init.OverSampling = UART_OVERSAMPLING_16;
    if (HAL_UART_Init(&huart2) != HAL_OK) {
        Error_Handler();
    }
}

static void MX_GPIO_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};

    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();

    /* PB3 -- onboard LED (Nucleo-32 LD3) */
    GPIO_InitStruct.Pin = GPIO_PIN_3;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

    /* NOTE: PA11 (CAN_RX) / PA12 (CAN_TX) alternate-function mapping is
     * generated by CubeMX's MX_CAN_Init() AF config -- let CubeMX own this
     * block if you regenerate the project rather than hand-editing it. */
}

static void SystemClock_Config(void)
{
    RCC_OscInitTypeDef RCC_OscInitStruct = {0};
    RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

    RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
    RCC_OscInitStruct.HSIState = RCC_HSI_ON;
    RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
    RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
    RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSI;
    RCC_OscInitStruct.PLL.PLLMUL = RCC_PLL_MUL12; /* 8MHz/2 * 12 = 48MHz */
    RCC_OscInitStruct.PLL.PREDIV = RCC_PREDIV_DIV2;
    if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK) {
        Error_Handler();
    }

    RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK
                                 | RCC_CLOCKTYPE_PCLK1;
    RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
    RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
    RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
    if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_1) != HAL_OK) {
        Error_Handler();
    }
}

void Error_Handler(void)
{
    __disable_irq();
    while (1) { }
}
