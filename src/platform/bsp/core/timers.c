/**
 * @file       timers.c
 * @brief      Timer peripheral implementation for the 32Blit console
 * @details    Implements the low-level HAL configurations for the system timers.
 *             Provides internal static functions to initialize each specific 
 *             timer peripheral mapped to the board's hardware layout.
 */
#include "core/timers.h"

/* Timer handles exported for use in PWM drivers (vibe, backlight, etc.) */
TIM_HandleTypeDef htim3;
TIM_HandleTypeDef htim4;
TIM_HandleTypeDef htim15;

/* Private function prototypes */
static HAL_StatusTypeDef init_tim3(void);
static HAL_StatusTypeDef init_tim4(void);
static HAL_StatusTypeDef init_tim15(void);

/**
 * @brief      Initialize all system timers
 * @details    Sequentially calls the hardware-specific initialization routines
 *             for TIM3, TIM4, and TIM15.
 * @return     HAL_StatusTypeDef HAL_OK if all succeed, HAL_ERROR if any fail.
 */
HAL_StatusTypeDef
bsp_timers_init(void)
{
    if (init_tim3() != HAL_OK) return HAL_ERROR;
    if (init_tim4() != HAL_OK) return HAL_ERROR;
    if (init_tim15() != HAL_OK) return HAL_ERROR;

    return HAL_OK;
}

/**
 * @brief      Initialize TIM3 for RGB LED PWM control.
 * @details    Configures TIM3 to generate a 10kHz PWM signal used to drive 
 *             the RGB Status LEDs. 
 *             
 *             Channel Mapping:
 *             - CH2 -> Blue LED (PB5)
 *             - CH3 -> Green LED (PC8)  (Note: Hardware docs map CCR3 to Green)
 *             - CH4 -> Red LED (PC9)    (Note: Hardware docs map CCR4 to Red)
 *             
 *             The timer uses a period of 10000, allowing for high-resolution 
 *             brightness control.
 *
 * @return     HAL_StatusTypeDef HAL_OK on success, HAL_ERROR on failure.
 */
static HAL_StatusTypeDef
init_tim3(void)
{
    TIM_ClockConfigTypeDef sClockSourceConfig = {0};
    TIM_MasterConfigTypeDef sMasterConfig = {0};
    TIM_OC_InitTypeDef sConfigOC = {0};

    __HAL_RCC_TIM3_CLK_ENABLE();

    htim3.Instance = TIM3;
    htim3.Init.Prescaler = 100;
    htim3.Init.CounterMode = TIM_COUNTERMODE_UP;
    htim3.Init.Period = 10000;
    htim3.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
    htim3.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;

    if (HAL_TIM_Base_Init(&htim3) != HAL_OK) return HAL_ERROR;

    sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
    if (HAL_TIM_ConfigClockSource(&htim3, &sClockSourceConfig) != HAL_OK) return HAL_ERROR;

    if (HAL_TIM_PWM_Init(&htim3) != HAL_OK) return HAL_ERROR;

    sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
    sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
    if (HAL_TIMEx_MasterConfigSynchronization(&htim3, &sMasterConfig) != HAL_OK) return HAL_ERROR;

    sConfigOC.OCMode = TIM_OCMODE_PWM1;
    sConfigOC.Pulse = 0;
    sConfigOC.OCPolarity = TIM_OCPOLARITY_LOW;
    sConfigOC.OCFastMode = TIM_OCFAST_DISABLE;

    if (HAL_TIM_PWM_ConfigChannel(&htim3, &sConfigOC, TIM_CHANNEL_2) != HAL_OK) return HAL_ERROR; // Blue
    if (HAL_TIM_PWM_ConfigChannel(&htim3, &sConfigOC, TIM_CHANNEL_3) != HAL_OK) return HAL_ERROR; // Green
    if (HAL_TIM_PWM_ConfigChannel(&htim3, &sConfigOC, TIM_CHANNEL_4) != HAL_OK) return HAL_ERROR; // Red

    HAL_TIM_PWM_Start(&htim3, TIM_CHANNEL_2);
    HAL_TIM_PWM_Start(&htim3, TIM_CHANNEL_3);
    HAL_TIM_PWM_Start(&htim3, TIM_CHANNEL_4);

    return HAL_OK;
}

/**
 * @brief      Initialize TIM4 for the Vibration Motor.
 * @details    Configures TIM4 Channel 1 to drive the haptic vibration motor 
 *             using a 10kHz PWM signal. The period is set to 10000 for fine-
 *             grained intensity control.
 *
 * @return     HAL_StatusTypeDef HAL_OK on success, HAL_ERROR on failure.
 */
static HAL_StatusTypeDef
init_tim4(void)
{
    TIM_ClockConfigTypeDef sClockSourceConfig = {0};
    TIM_MasterConfigTypeDef sMasterConfig = {0};
    TIM_OC_InitTypeDef sConfigOC = {0};

    __HAL_RCC_TIM4_CLK_ENABLE();

    htim4.Instance = TIM4;
    htim4.Init.Prescaler = 117;
    htim4.Init.CounterMode = TIM_COUNTERMODE_UP;
    htim4.Init.Period = 10000;
    htim4.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
    htim4.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;

    if (HAL_TIM_Base_Init(&htim4) != HAL_OK) return HAL_ERROR;

    sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
    if (HAL_TIM_ConfigClockSource(&htim4, &sClockSourceConfig) != HAL_OK) return HAL_ERROR;

    if (HAL_TIM_PWM_Init(&htim4) != HAL_OK) return HAL_ERROR;

    sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
    sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
    if (HAL_TIMEx_MasterConfigSynchronization(&htim4, &sMasterConfig) != HAL_OK) return HAL_ERROR;

    sConfigOC.OCMode = TIM_OCMODE_PWM1;
    sConfigOC.Pulse = 0;
    sConfigOC.OCPolarity = TIM_OCPOLARITY_HIGH;
    sConfigOC.OCFastMode = TIM_OCFAST_DISABLE;

    if (HAL_TIM_PWM_ConfigChannel(&htim4, &sConfigOC, TIM_CHANNEL_1) != HAL_OK) return HAL_ERROR;

    HAL_TIM_PWM_Start(&htim4, TIM_CHANNEL_1);

    return HAL_OK;
}

/**
 * @brief      Initialize TIM15 for the LCD Backlight.
 * @details    Configures TIM15 Channel 1 to drive the display backlight. 
 *             Note that the backlight hardware logic is Active Low, hence 
 *             the OC polarity is configured as TIM_OCPOLARITY_LOW.
 *
 * @return     HAL_StatusTypeDef HAL_OK on success, HAL_ERROR on failure.
 */
static HAL_StatusTypeDef
init_tim15(void)
{
    TIM_MasterConfigTypeDef sMasterConfig = {0};
    TIM_OC_InitTypeDef sConfigOC = {0};
    TIM_BreakDeadTimeConfigTypeDef sBreakDeadTimeConfig = {0};

    __HAL_RCC_TIM15_CLK_ENABLE();

    htim15.Instance = TIM15;
    /* Doc-spec: APB2 timer clock (240MHz) / (1023+1) / (1024) ≈ 229 Hz */
    htim15.Init.Prescaler = 1023; 
    htim15.Init.CounterMode = TIM_COUNTERMODE_UP;
    htim15.Init.Period = 1024;
    htim15.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
    htim15.Init.RepetitionCounter = 0;
    htim15.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;

    if (HAL_TIM_PWM_Init(&htim15) != HAL_OK) return HAL_ERROR;

    sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
    sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
    if (HAL_TIMEx_MasterConfigSynchronization(&htim15, &sMasterConfig) != HAL_OK) return HAL_ERROR;

    sConfigOC.OCMode = TIM_OCMODE_PWM1;
    sConfigOC.Pulse = 0;
    sConfigOC.OCPolarity = TIM_OCPOLARITY_LOW; // Inverted per doc
    sConfigOC.OCNPolarity = TIM_OCNPOLARITY_HIGH;
    sConfigOC.OCFastMode = TIM_OCFAST_DISABLE;
    sConfigOC.OCIdleState = TIM_OCIDLESTATE_RESET;
    sConfigOC.OCNIdleState = TIM_OCNIDLESTATE_RESET;
    if (HAL_TIM_PWM_ConfigChannel(&htim15, &sConfigOC, TIM_CHANNEL_1) != HAL_OK) return HAL_ERROR;

    __HAL_TIM_DISABLE_OCxPRELOAD(&htim15, TIM_CHANNEL_1);

    sBreakDeadTimeConfig.OffStateRunMode = TIM_OSSR_DISABLE;
    sBreakDeadTimeConfig.OffStateIDLEMode = TIM_OSSI_DISABLE;
    sBreakDeadTimeConfig.LockLevel = TIM_LOCKLEVEL_OFF;
    sBreakDeadTimeConfig.DeadTime = 0;
    sBreakDeadTimeConfig.BreakState = TIM_BREAK_DISABLE;
    sBreakDeadTimeConfig.BreakPolarity = TIM_BREAKPOLARITY_HIGH;
    sBreakDeadTimeConfig.BreakFilter = 0;
    sBreakDeadTimeConfig.AutomaticOutput = TIM_AUTOMATICOUTPUT_DISABLE;
    if (HAL_TIMEx_ConfigBreakDeadTime(&htim15, &sBreakDeadTimeConfig) != HAL_OK) return HAL_ERROR;

    HAL_TIM_PWM_Start(&htim15, TIM_CHANNEL_1);

    return HAL_OK;
}
