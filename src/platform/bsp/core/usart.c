/**
 * @file    usart.c
 * @brief   USART3 driver implementation for 32Blit RetroGo console
 * @details Provides USART3 peripheral configuration and initialization.
 *          Based on STM32CubeMX generated code with custom enhancements.
 */

#include "usart.h"
#include "error_handler.h"

/* Private variables ---------------------------------------------------------*/
UART_HandleTypeDef huart3;

/* Private function prototypes -----------------------------------------------*/
static void bsp_usart_msp_init(UART_HandleTypeDef* uartHandle);
static void bsp_usart_msp_deinit(UART_HandleTypeDef* uartHandle);

/* Exported functions --------------------------------------------------------*/

/**
 * @brief   Initialize USART3 peripheral
 * @details Configures USART3 with 115200 baud, 8 data bits, 1 stop bit, no parity.
 *          FIFO is enabled for improved performance.
 * @return  None (calls Error_Handler() on failure)
 */
void
bsp_usart_init(void)
{
    huart3.Instance                    = USART3;
    huart3.Init.BaudRate               = 115200;
    huart3.Init.WordLength             = UART_WORDLENGTH_8B;
    huart3.Init.StopBits               = UART_STOPBITS_1;
    huart3.Init.Parity                 = UART_PARITY_NONE;
    huart3.Init.Mode                   = UART_MODE_TX;
    huart3.Init.HwFlowCtl              = UART_HWCONTROL_NONE;
    huart3.Init.OverSampling           = UART_OVERSAMPLING_16;
    huart3.Init.OneBitSampling         = UART_ONE_BIT_SAMPLE_DISABLE;
    huart3.Init.ClockPrescaler         = UART_PRESCALER_DIV1;
    huart3.AdvancedInit.AdvFeatureInit = UART_ADVFEATURE_NO_INIT;

    if (HAL_UART_Init(&huart3) != HAL_OK)
    {
        Error_Handler();
    }
}

/* HAL Callback Overrides ----------------------------------------------------*/

/**
 * @brief   HAL UART MSP Initialization
 * @details Called by HAL_UART_Init(). Redirects to bsp_usart_msp_init().
 * @param   uartHandle Pointer to UART handle
 */
void
HAL_UART_MspInit(UART_HandleTypeDef* uartHandle)
{
    bsp_usart_msp_init(uartHandle);
}

/**
 * @brief   HAL UART MSP De-Initialization
 * @details Called by HAL_UART_DeInit(). Redirects to bsp_usart_msp_deinit().
 * @param   uartHandle Pointer to UART handle
 */
void
HAL_UART_MspDeInit(UART_HandleTypeDef* uartHandle)
{
    bsp_usart_msp_deinit(uartHandle);
}

/* Private functions ---------------------------------------------------------*/

/**
 * @brief   Internal MSP initialization for USART3
 * @details Configures MCU-specific hardware (Clocks, GPIO).
 *          @note TX-only configuration.
 */
static void
bsp_usart_msp_init(UART_HandleTypeDef* uartHandle)
{
    GPIO_InitTypeDef         GPIO_InitStruct     = {0};
    RCC_PeriphCLKInitTypeDef PeriphClkInitStruct = {0};

    if (uartHandle->Instance == USART3)
    {
        /* Configure USART3 clock source */
        PeriphClkInitStruct.PeriphClockSelection      = RCC_PERIPHCLK_USART3;
        PeriphClkInitStruct.Usart234578ClockSelection = RCC_USART234578CLKSOURCE_D2PCLK1;
        if (HAL_RCCEx_PeriphCLKConfig(&PeriphClkInitStruct) != HAL_OK)
        {
            Error_Handler();
        }

        /* Peripheral clock enable */
        __HAL_RCC_USART3_CLK_ENABLE();
        __HAL_RCC_GPIOC_CLK_ENABLE();

        /**USART3 GPIO Configuration
        PC10     ------> USART3_TX
        */
        GPIO_InitStruct.Pin       = GPIO_PIN_10;
        GPIO_InitStruct.Mode      = GPIO_MODE_AF_PP;
        GPIO_InitStruct.Pull      = GPIO_PULLUP;
        GPIO_InitStruct.Speed     = GPIO_SPEED_FREQ_HIGH;
        GPIO_InitStruct.Alternate = GPIO_AF7_USART3;
        HAL_GPIO_Init(GPIOC, &GPIO_InitStruct);
    }
}

/**
 * @brief   Internal MSP de-initialization for USART3
 */
static void
bsp_usart_msp_deinit(UART_HandleTypeDef* uartHandle)
{
    if (uartHandle->Instance == USART3)
    {
        /* Peripheral clock disable */
        __HAL_RCC_USART3_CLK_DISABLE();

        /**USART3 GPIO Configuration
        PC10     ------> USART3_TX
        */
        HAL_GPIO_DeInit(GPIOC, GPIO_PIN_10);
    }
}

void debug_uart_putc(char c) {
    while (!(USART3->ISR & (1 << 7))) {}
    USART3->TDR = c;
}

void debug_uart_puts(const char *s) {
    while (*s) {
        if (*s == '\n') {
            debug_uart_putc('\r');
        }
        debug_uart_putc(*s++);
    }
}

/* END OF FILE ----------------------------------------------------------------*/
