/**
 * @file       bsp.c
 * @brief      Board Support Package (BSP) implementation for the 32blit STM32H7 console
 * @details    Implements the two-stage hardware initialization sequence.
 */

#include "bsp.h"
#include "core/usart.h"
#include "core/timers.h"
#include "brd/display.h"
#include "brd/audio.h"
#include "brd/input.h"
#include "brd/vibe.h"
#include "brd/accelerometer.h"
#include "brd/bq24295.h"
#include "brd/sd_card.h"
#include "core/adc.h"
#include "core/spi.h"
#include "core/rng.h"
#include "core/i2c_manager.h"
#include "brd/leds.h"
#include "brd/backlight.h"
#include "core/quadspi.h"
#include "usb_manager.h"
#include "engine/input.h"
#include "engine/menu_system.h"
#include <math.h>
#include "logger/logger.h"
#include <string.h>

/* Private function prototypes -----------------------------------------------*/
static HAL_StatusTypeDef init_stage0(void);
static HAL_StatusTypeDef init_stage1(void);
static HAL_StatusTypeDef mpu_init(void);
static HAL_StatusTypeDef init_sys_clocks(void);
static HAL_StatusTypeDef init_periph_clocks(void);
static HAL_StatusTypeDef init_gpio(void);
static HAL_StatusTypeDef init_nvic(void);

/* Exported functions --------------------------------------------------------*/

/**
 * @brief   Initialize Board Support Package and all components
 * @return  true on success, false on failure
 */
bool
bsp_init(void)
{
    if (init_stage0() != HAL_OK)
    {
        return false;
    }

    if (init_stage1() != HAL_OK)
    {
        return false;
    }

    /* Initialize board peripherals */
    bsp_leds_init();
    bsp_backlight_init();

    return true;
}

/**
 * @brief Sync engine output variables (vibration, LED, backlight) to hardware
 */
void bsp_sync_outputs(void) {
    // 1. Sync Vibration (0.0 - 1.0 -> 0 - 255)
    float vibration = isfinite(blit_vibration) ? blit_vibration : 0.0f;
    if (vibration < 0 || blit_menu_system_is_active()) vibration = 0;
    if (vibration > 1) vibration = 1;
    bsp_vibe_set((uint8_t)(vibration * 255.0f));

    // 2. Sync LED (blit_pen_t -> RGB)
    bsp_led_set_rgb(blit_LED.r, blit_LED.g, blit_LED.b);

    // 3. Sync Backlight (0.0 - 1.0 -> 0 - 255)
    float backlight = isfinite(blit_backlight) ? blit_backlight : 1.0f;
    if (backlight < 0) backlight = 0;
    if (backlight > 1) backlight = 1;
    if (blit_menu_system_is_active()) backlight = 1;
    bsp_backlight_set((uint8_t)(backlight * blit_menu_backlight_limit() * 255.0f));
}

/* Private functions ---------------------------------------------------------*/

/**
 * @brief First stage initialization - core system setup
 * @details Configures MPU, caches, clocks and system interrupts.
 *          PLL1 is configured for 480 MHz SYSCLK from 25 MHz HSE.
 * @return HAL_OK if successful, HAL_ERROR otherwise
 */
static HAL_StatusTypeDef
init_stage0(void)
{
    mpu_init();

    /* Enable instruction and data caches for better performance */
    SCB_EnableICache();
    SCB_EnableDCache();

    /* Reset of all peripherals, Initializes the Flash interface and Systick */
    HAL_Init();

    /* Enable SYSCFG Clock */
    __HAL_RCC_SYSCFG_CLK_ENABLE();

    /* Initialize system clocks to 480 MHz */
    if (init_sys_clocks() != HAL_OK)
    {
        return HAL_ERROR;
    }

    return HAL_OK;
}

/**
 * @brief Second stage initialization - peripherals setup
 * @details Initializes peripheral clocks, GPIO pins, and UART for logging.
 *          Configures PLL3 for LTDC pixel clock (≈14.1 MHz).
 * @return HAL_OK if successful, HAL_ERROR otherwise
 */
static HAL_StatusTypeDef
init_stage1(void)
{
    /* Initialize peripheral clocks */
    if (init_periph_clocks() != HAL_OK)
    {
        return HAL_ERROR;
    }

    /* Initialize all board GPIO pins */
    if (init_gpio() != HAL_OK)
    {
        return HAL_ERROR;
    }

    /* Initialize system timers (PWM for LEDs, Backlight, etc.) */
    bsp_timers_init();

    /* Initialize DMA Controller */
    bsp_dma_init();

    /* Initialize USART3 for logging output */
    bsp_usart_init();
    log_init();

    /* Initialize LCD Display Pipeline (SPI4 + LTDC + DMA2D) */
    bsp_display_init();

    /* Initialize Peripherals */
    bsp_leds_init();
    bsp_rng_init();
    bsp_backlight_init();
    bsp_backlight_set(255);
    bsp_adc_init();
    bsp_input_init();
    bsp_vibe_init();

    /* Initialize I2C bus and sensors */
    bsp_i2c_init();
    bsp_i2c_scan();
    bsp_accelerometer_init();
    bsp_battery_charger_init();

    /* Initialize SD Card and Filesystem */
    bsp_sd_card_init();
    bsp_input_load_calibration();

    /* Initialize Audio Subsystem */
    bsp_audio_init();

    /* Initialize QSPI Flash */
    qspi_init();

    /* Initialize USB (Starts in CDC/Logging mode) */
    bsp_usb_init();

    /* Setup NVIC priorities */
    if (init_nvic() != HAL_OK)
    {
        return HAL_ERROR;
    }

    /* P3.3: start the independent watchdog as a last-resort recovery. The
     * SDLPoP game blocks inside its init(), so the app-manager loop (and its
     * watchdog-feed point) never runs — the app feeds the IWDG itself via
     * the wdg_kick API. If the game hangs or faults, the IWDG resets the
     * board after ~15s and the crash-log instrument reports the fault PC on
     * the next boot. */
    bsp_watchdog_init();

    return HAL_OK;
}

/* --- Independent watchdog (P3.3) ---------------------------------------- */

/* STM32H7 IWDG: LSI ~32 kHz, prescaler /256 -> ~125 Hz, reload 1875 -> ~15 s. */
#define IWDG_BASE  0x58004800u
#define IWDG_KR    (*(volatile uint32_t *)(IWDG_BASE + 0x00u))
#define IWDG_PR    (*(volatile uint32_t *)(IWDG_BASE + 0x04u))
#define IWDG_RLR   (*(volatile uint32_t *)(IWDG_BASE + 0x08u))

void bsp_watchdog_init(void) {
    IWDG_KR  = 0x5555u;          /* enable write access to PR/RLR */
    IWDG_PR  = 6u;               /* prescaler /256 */
    IWDG_RLR = 1875u;            /* ~15 s at ~125 Hz */
    IWDG_KR  = 0xAAAAu;          /* reload (kick) */
    IWDG_KR  = 0xCCCCu;          /* start the watchdog */
}

void bsp_watchdog_kick(void) {
    IWDG_KR = 0xAAAAu;           /* reload the counter */
}

/**
 * @brief  Configure the Cortex-M7 Memory Protection Unit (MPU)
 * @details Disables the MPU, maps AXI SRAM D1 (0x24000000, 512 KB) as
 *          Write-Back cacheable + shareable so that DMA2D / LTDC can access
 *          the framebuffer while the D-cache is enabled without coherency issues.
 * @return HAL_OK on success, HAL_ERROR on failure
 */
static HAL_StatusTypeDef
mpu_init(void)
{
    MPU_Region_InitTypeDef MPU_InitStruct = {0};

    HAL_MPU_Disable();

    /* Configure Region 0: AXI SRAM D1 (512KB) - WB Cacheable + Shareable */
    MPU_InitStruct.Enable           = MPU_REGION_ENABLE;
    MPU_InitStruct.BaseAddress      = 0x24000000;
    MPU_InitStruct.Size             = MPU_REGION_SIZE_512KB;
    MPU_InitStruct.AccessPermission = MPU_REGION_FULL_ACCESS;
    MPU_InitStruct.IsBufferable     = MPU_ACCESS_NOT_BUFFERABLE;
    MPU_InitStruct.IsCacheable      = MPU_ACCESS_CACHEABLE;
    MPU_InitStruct.IsShareable      = MPU_ACCESS_SHAREABLE;
    MPU_InitStruct.Number           = MPU_REGION_NUMBER0;
    MPU_InitStruct.TypeExtField     = MPU_TEX_LEVEL0;
    MPU_InitStruct.SubRegionDisable = 0x00;
    MPU_InitStruct.DisableExec       = MPU_INSTRUCTION_ACCESS_ENABLE;
    HAL_MPU_ConfigRegion(&MPU_InitStruct);

    HAL_MPU_Enable(MPU_PRIVILEGED_DEFAULT);

    return HAL_OK;
}

/**
 * @brief  Configure system oscillators and PLL for 480 MHz CPU clock
 * @details Enables HSE + HSI48, configures PLL1 (HSE × 80 / 2 = 480 MHz
 *          SYSCLK), sets AHB/APB dividers (HCLK = 240 MHz, APBx = 120 MHz)
 *          and programs Flash latency to WS4.
 * @return HAL_OK always (infinite loop on oscillator/PLL failure — critical fault)
 */
static HAL_StatusTypeDef
init_sys_clocks(void)
{
    RCC_OscInitTypeDef RCC_OscInitStruct = {0};
    RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

    HAL_PWREx_ConfigSupply(PWR_LDO_SUPPLY);

    __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE0);
    while (!__HAL_PWR_GET_FLAG(PWR_FLAG_VOSRDY))
    {
        /* Wait for voltage scaling to be ready */
    }

    __HAL_RCC_PLL_PLLSOURCE_CONFIG(RCC_PLLSOURCE_HSE);

    /* HSE ON (25 MHz) -> PLL1 (M=1 N=80 P=2) -> 480 MHz SYSCLK */
    /* HSI48 ON -> USB Clock Source */
    RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE | RCC_OSCILLATORTYPE_HSI48;
    RCC_OscInitStruct.HSEState       = RCC_HSE_ON;
    RCC_OscInitStruct.HSI48State     = RCC_HSI48_ON;
    RCC_OscInitStruct.PLL.PLLState   = RCC_PLL_ON;
    RCC_OscInitStruct.PLL.PLLSource  = RCC_PLLSOURCE_HSE;
    RCC_OscInitStruct.PLL.PLLM       = 1;
    RCC_OscInitStruct.PLL.PLLN       = 80;
    RCC_OscInitStruct.PLL.PLLP       = 2;
    RCC_OscInitStruct.PLL.PLLQ       = 2;
    RCC_OscInitStruct.PLL.PLLR       = 2;
    RCC_OscInitStruct.PLL.PLLRGE     = RCC_PLL1VCIRANGE_3;
    RCC_OscInitStruct.PLL.PLLVCOSEL  = RCC_PLL1VCOWIDE;
    RCC_OscInitStruct.PLL.PLLFRACN   = 0;
    if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
    {
        while (1) { }
    }

    /* Configure AHB/APB dividers (HCLK = 240 MHz, APBx = 120 MHz) */
    RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK | RCC_CLOCKTYPE_PCLK1 |
                                  RCC_CLOCKTYPE_PCLK2 | RCC_CLOCKTYPE_D3PCLK1 | RCC_CLOCKTYPE_D1PCLK1;
    RCC_ClkInitStruct.SYSCLKSource   = RCC_SYSCLKSOURCE_PLLCLK;
    RCC_ClkInitStruct.SYSCLKDivider  = RCC_SYSCLK_DIV1;
    RCC_ClkInitStruct.AHBCLKDivider  = RCC_HCLK_DIV2;
    RCC_ClkInitStruct.APB3CLKDivider = RCC_APB3_DIV2;
    RCC_ClkInitStruct.APB1CLKDivider = RCC_APB1_DIV2;
    RCC_ClkInitStruct.APB2CLKDivider = RCC_APB2_DIV2;
    RCC_ClkInitStruct.APB4CLKDivider = RCC_APB4_DIV2;

    if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_4) != HAL_OK)
    {
        while (1) { }
    }

    /* Enable Clock Recovery System (CRS) for HSI48 USB sync */
    __HAL_RCC_CRS_CLK_ENABLE();
    RCC_CRSInitTypeDef crs_init = {0};
    crs_init.Prescaler = RCC_CRS_SYNC_DIV1;
    crs_init.Source = RCC_CRS_SYNC_SOURCE_USB2; // OTG_HS is USB2 on H7
    crs_init.ReloadValue = __HAL_RCC_CRS_RELOADVALUE_CALCULATE(48000000, 1000);
    crs_init.ErrorLimitValue = RCC_CRS_ERRORLIMIT_DEFAULT;
    crs_init.HSI48CalibrationValue = RCC_CRS_HSI48CALIBRATION_DEFAULT;
    HAL_RCCEx_CRSConfig(&crs_init);

    return HAL_OK;
}

/**
 * @brief  Enable GPIO and peripheral bus clocks
 * @details Enables GPIOA–E/H AHB clocks, then configures PLL3 as the
 *          LTDC pixel clock source (≈ 14.1 MHz), HSI48 for USB FS,
 *          D2PCLK1 for SPI4, and D3PCLK1 for I2C4.
 * @return HAL_OK on success, HAL_ERROR if any peripheral clock init fails
 */
static HAL_StatusTypeDef
init_periph_clocks(void)
{
    /* Enable all GPIO AHB clocks */
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();
    __HAL_RCC_GPIOC_CLK_ENABLE();
    __HAL_RCC_GPIOD_CLK_ENABLE();
    __HAL_RCC_GPIOE_CLK_ENABLE();
    __HAL_RCC_GPIOH_CLK_ENABLE();

    RCC_PeriphCLKInitTypeDef PeriphClkInitStruct = {0};
    /* PLL3 as LTDC pixel clock: PLL3M=6, N=129, R=46 -> ≈14.1 MHz */
    PeriphClkInitStruct.PeriphClockSelection = RCC_PERIPHCLK_LTDC | RCC_PERIPHCLK_USB | RCC_PERIPHCLK_RNG | RCC_PERIPHCLK_ADC;
    PeriphClkInitStruct.UsbClockSelection    = RCC_USBCLKSOURCE_HSI48;
    PeriphClkInitStruct.RngClockSelection    = RCC_RNGCLKSOURCE_HSI48;
    PeriphClkInitStruct.AdcClockSelection    = RCC_ADCCLKSOURCE_PLL2;
    PeriphClkInitStruct.PLL3.PLL3M           = 6;
    PeriphClkInitStruct.PLL3.PLL3N           = 129;
    PeriphClkInitStruct.PLL3.PLL3P           = 2;
    PeriphClkInitStruct.PLL3.PLL3Q           = 2;
    PeriphClkInitStruct.PLL3.PLL3R           = 46;
    PeriphClkInitStruct.PLL3.PLL3RGE         = RCC_PLL3VCIRANGE_1;
    PeriphClkInitStruct.PLL3.PLL3VCOSEL       = RCC_PLL3VCOWIDE;
    PeriphClkInitStruct.PLL3.PLL3FRACN       = 0;
    /* PLL2 for ADC clock: HSE=25MHz, M=2→VCOin=12.5MHz, N=12→VCO=150MHz,
       P=1→150MHz, DIV8→18.75MHz (within 20MHz limit for 16-bit ADC) */
    PeriphClkInitStruct.PLL2.PLL2M           = 2;
    PeriphClkInitStruct.PLL2.PLL2N           = 12;
    PeriphClkInitStruct.PLL2.PLL2P           = 1;
    PeriphClkInitStruct.PLL2.PLL2Q           = 2;
    PeriphClkInitStruct.PLL2.PLL2R           = 2;
    PeriphClkInitStruct.PLL2.PLL2RGE         = RCC_PLL2VCIRANGE_3;
    PeriphClkInitStruct.PLL2.PLL2VCOSEL      = RCC_PLL2VCOWIDE;
    PeriphClkInitStruct.PLL2.PLL2FRACN       = 0;
    if (HAL_RCCEx_PeriphCLKConfig(&PeriphClkInitStruct) != HAL_OK)
    {
        return HAL_ERROR;
    }

    __HAL_RCC_LTDC_CLK_ENABLE();

    /* SPI4 clock source: D2PCLK1 */
    memset(&PeriphClkInitStruct, 0, sizeof(PeriphClkInitStruct));
    PeriphClkInitStruct.PeriphClockSelection = RCC_PERIPHCLK_SPI4;
    PeriphClkInitStruct.Spi45ClockSelection  = RCC_SPI45CLKSOURCE_D2PCLK1;
    if (HAL_RCCEx_PeriphCLKConfig(&PeriphClkInitStruct) != HAL_OK)
    {
        return HAL_ERROR;
    }

    __HAL_RCC_SPI4_CLK_ENABLE();

    /* I2C4 clock source: D3PCLK1 */
    memset(&PeriphClkInitStruct, 0, sizeof(PeriphClkInitStruct));
    PeriphClkInitStruct.PeriphClockSelection = RCC_PERIPHCLK_I2C4;
    PeriphClkInitStruct.I2c4ClockSelection   = RCC_I2C4CLKSOURCE_D3PCLK1;
    if (HAL_RCCEx_PeriphCLKConfig(&PeriphClkInitStruct) != HAL_OK)
    {
        return HAL_ERROR;
    }

    __HAL_RCC_I2C4_CLK_ENABLE();

    /* QSPI clock enable */
    __HAL_RCC_QSPI_CLK_ENABLE();
    __HAL_RCC_QSPI_FORCE_RESET();
    __HAL_RCC_QSPI_RELEASE_RESET();

    return HAL_OK;
}

/**
 * @brief  Configure all board GPIO pins to their required modes
 * @details Sets up: status RGB LEDs (TIM3 AF), charge indicator LEDs
 *          (open-drain), USB OTG HS D+/D- (AF12), QSPI flash (AF9/10),
 *          SPI1 for SD card (AF5), SPI4 for display (AF5), I2C4 (AF4),
 *          DAC1 (analog), joystick axes (analog), all buttons (input +
 *          pull-up), vibration motor (TIM4 AF2), backlight (TIM15 AF4),
 *          audio amp shutdown, SD CS/detect, LTDC parallel RGB interface.
 * @return HAL_OK always
 */
static HAL_StatusTypeDef
init_gpio(void)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};

    /* Initial safe output states */
    HAL_GPIO_WritePin(GPIOC, LED_CHG_RED_Pin | LED_CHG_GREEN_Pin | LED_CHG_BLUE_Pin, GPIO_PIN_SET);
    HAL_GPIO_WritePin(AMP_SHUTDOWN_GPIO_Port, AMP_SHUTDOWN_Pin, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(GPIOA, DISP_CS_Pin | DISP_RESET_Pin | SD_SPI1_CS_Pin, GPIO_PIN_SET);
    HAL_GPIO_WritePin(USB_SWAP_GPIO_Port, USB_SWAP_Pin, GPIO_PIN_RESET);

    /* Charge LEDs (Active Low) */
    HAL_GPIO_WritePin(LED_CHG_RED_Port, LED_CHG_RED_Pin, GPIO_PIN_SET);
    HAL_GPIO_WritePin(LED_CHG_GREEN_Port, LED_CHG_GREEN_Pin, GPIO_PIN_SET);
    HAL_GPIO_WritePin(LED_CHG_BLUE_Port, LED_CHG_BLUE_Pin, GPIO_PIN_SET);

    /* Status RGB LEDs (TIM3 AF) */
    GPIO_InitStruct.Pin       = LED_RED_Pin | LED_GREEN_Pin;
    GPIO_InitStruct.Mode      = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Pull      = GPIO_NOPULL;
    GPIO_InitStruct.Speed     = GPIO_SPEED_FREQ_LOW;
    GPIO_InitStruct.Alternate = GPIO_AF2_TIM3;
    HAL_GPIO_Init(GPIOC, &GPIO_InitStruct);

    GPIO_InitStruct.Pin = LED_BLUE_Pin;
    HAL_GPIO_Init(LED_BLUE_GPIO_Port, &GPIO_InitStruct);

    /* Charge Indicator LEDs (Open-Drain) */
    GPIO_InitStruct.Pin   = LED_CHG_RED_Pin;
    GPIO_InitStruct.Mode  = GPIO_MODE_OUTPUT_OD;
    GPIO_InitStruct.Pull  = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    HAL_GPIO_Init(LED_CHG_RED_Port, &GPIO_InitStruct);

    GPIO_InitStruct.Pin = LED_CHG_GREEN_Pin | LED_CHG_BLUE_Pin;
    HAL_GPIO_Init(GPIOE, &GPIO_InitStruct);

    /* USB OTG HS (AF12) - Ignoring ID pin to force Device mode */
    GPIO_InitStruct.Pin       = GPIO_PIN_14 | GPIO_PIN_15;
    GPIO_InitStruct.Mode      = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Pull      = GPIO_NOPULL;
    GPIO_InitStruct.Speed     = GPIO_SPEED_FREQ_LOW;
    GPIO_InitStruct.Alternate = GPIO_AF12_OTG2_FS;
    HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

    /* USB VBUS detect */
    GPIO_InitStruct.Pin       = GPIO_PIN_13;
    GPIO_InitStruct.Mode      = GPIO_MODE_INPUT;
    GPIO_InitStruct.Pull      = GPIO_NOPULL;
    GPIO_InitStruct.Alternate = 0;
    HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

    GPIO_InitStruct.Pin  = USB_SWAP_Pin;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(USB_SWAP_GPIO_Port, &GPIO_InitStruct);

    /* QSPI Flash (AF9/10) */
    GPIO_InitStruct.Pin       = GPIO_PIN_2;
    GPIO_InitStruct.Mode      = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Pull      = GPIO_NOPULL;
    GPIO_InitStruct.Speed     = GPIO_SPEED_FREQ_VERY_HIGH;
    GPIO_InitStruct.Alternate = GPIO_AF9_QUADSPI;
    HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

    GPIO_InitStruct.Pin       = GPIO_PIN_7 | GPIO_PIN_8 | GPIO_PIN_9 | GPIO_PIN_10;
    GPIO_InitStruct.Alternate = GPIO_AF10_QUADSPI;
    HAL_GPIO_Init(GPIOE, &GPIO_InitStruct);

    GPIO_InitStruct.Pin       = GPIO_PIN_11;
    GPIO_InitStruct.Alternate = GPIO_AF9_QUADSPI;
    HAL_GPIO_Init(GPIOC, &GPIO_InitStruct);

    /* SPI1 (SD Card, AF5) */
    GPIO_InitStruct.Pin       = SD_SPI1_MOSI_Pin;
    GPIO_InitStruct.Mode      = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Pull      = GPIO_NOPULL;
    GPIO_InitStruct.Speed     = GPIO_SPEED_FREQ_VERY_HIGH;
    GPIO_InitStruct.Alternate = GPIO_AF5_SPI1;
    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

    GPIO_InitStruct.Pin = SD_SPI1_MISO_Pin;
    GPIO_InitStruct.Pull = GPIO_PULLUP;
    HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

    GPIO_InitStruct.Pin = SD_SPI1_SCK_Pin;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

    /* Display Control */
    GPIO_InitStruct.Pin   = DISP_CS_Pin | DISP_RESET_Pin;
    GPIO_InitStruct.Mode  = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull  = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

    /* SPI4 (Display, AF5) */
    GPIO_InitStruct.Pin       = DISP_SPI4_MOSI_Pin | DISP_SPI4_SCK_Pin;
    GPIO_InitStruct.Mode      = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Pull      = GPIO_NOPULL;
    GPIO_InitStruct.Speed     = GPIO_SPEED_FREQ_LOW;
    GPIO_InitStruct.Alternate = GPIO_AF5_SPI4;
    HAL_GPIO_Init(GPIOE, &GPIO_InitStruct);

    /* I2C4 (AF4) */
    GPIO_InitStruct.Pin       = GPIO_PIN_12 | GPIO_PIN_13;
    GPIO_InitStruct.Mode      = GPIO_MODE_AF_OD;
    GPIO_InitStruct.Pull      = GPIO_NOPULL;
    GPIO_InitStruct.Speed     = GPIO_SPEED_FREQ_LOW;
    GPIO_InitStruct.Alternate = GPIO_AF4_I2C4;
    HAL_GPIO_Init(GPIOD, &GPIO_InitStruct);

    /* DAC1 (Analog) */
    GPIO_InitStruct.Pin       = GPIO_PIN_5;
    GPIO_InitStruct.Mode      = GPIO_MODE_ANALOG;
    GPIO_InitStruct.Pull      = GPIO_NOPULL;
    GPIO_InitStruct.Alternate = 0;
    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

    /* Joystick Axes (Analog) */
    GPIO_InitStruct.Pin  = JOYSTICK_Y_Pin | JOYSTICK_X_Pin;
    GPIO_InitStruct.Mode = GPIO_MODE_ANALOG;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(GPIOC, &GPIO_InitStruct);

    GPIO_InitStruct.Pin  = JOYSTICK_BTN_Pin;
    GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
    GPIO_InitStruct.Pull = GPIO_PULLUP;
    HAL_GPIO_Init(GPIOC, &GPIO_InitStruct);

    /* D-pad and Action Buttons (Input + Pull-up) */
    GPIO_InitStruct.Pin = DPAD_UP_Pin | DPAD_LEFT_Pin | DPAD_DOWN_Pin | DPAD_RIGHT_Pin |
                          BTN_X_Pin | BTN_Y_Pin | BTN_A_Pin | BTN_B_Pin;
    GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
    GPIO_InitStruct.Pull = GPIO_PULLUP;
    HAL_GPIO_Init(GPIOD, &GPIO_InitStruct);

    GPIO_InitStruct.Pin = BTN_MENU_Pin;
    HAL_GPIO_Init(GPIOD, &GPIO_InitStruct);

    GPIO_InitStruct.Pin  = BTN_HOME_Pin;
    GPIO_InitStruct.Mode = GPIO_MODE_IT_RISING_FALLING;
    GPIO_InitStruct.Pull = GPIO_PULLDOWN;
    HAL_GPIO_Init(GPIOD, &GPIO_InitStruct);

    /* USER Extension Headers */
    GPIO_InitStruct.Pin  = USER_LEFT1_Pin | USER_RIGHT1_Pin;
    GPIO_InitStruct.Mode = GPIO_MODE_ANALOG;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(GPIOC, &GPIO_InitStruct);

    GPIO_InitStruct.Pin  = USER_LEFT2_Pin | USER_RIGHT2_Pin;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(GPIOC, &GPIO_InitStruct);

    /* Battery Sense (Analog) */
    GPIO_InitStruct.Pin  = BATTERY_SENSE_Pin;
    GPIO_InitStruct.Mode = GPIO_MODE_ANALOG;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(GPIOC, &GPIO_InitStruct);

    /* Extension GPIO */
    GPIO_InitStruct.Pin  = EXTENSION_GPIO_Pin;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(GPIOC, &GPIO_InitStruct);

    /* Vibration Motor (TIM4 AF2) */
    GPIO_InitStruct.Pin       = VIBE_EN_Pin;
    GPIO_InitStruct.Mode      = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Pull      = GPIO_NOPULL;
    GPIO_InitStruct.Speed     = GPIO_SPEED_FREQ_VERY_HIGH;
    GPIO_InitStruct.Alternate = GPIO_AF2_TIM4;
    HAL_GPIO_Init(VIBE_EN_GPIO_Port, &GPIO_InitStruct);

    /* Backlight PWM (TIM15 AF4) */
    GPIO_InitStruct.Pin       = DISP_BL_EN_Pin;
    GPIO_InitStruct.Mode      = GPIO_MODE_AF_OD;
    GPIO_InitStruct.Pull      = GPIO_PULLUP;
    GPIO_InitStruct.Speed     = GPIO_SPEED_FREQ_HIGH;
    GPIO_InitStruct.Alternate = GPIO_AF4_TIM15;
    HAL_GPIO_Init(DISP_BL_EN_GPIO_Port, &GPIO_InitStruct);

    /* Audio Amp Shutdown Control */
    GPIO_InitStruct.Pin       = AMP_SHUTDOWN_Pin;
    GPIO_InitStruct.Mode      = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull      = GPIO_PULLUP;
    GPIO_InitStruct.Speed     = GPIO_SPEED_FREQ_LOW;
    GPIO_InitStruct.Alternate = 0;
    HAL_GPIO_Init(AMP_SHUTDOWN_GPIO_Port, &GPIO_InitStruct);

    /* SD Card Control */
    GPIO_InitStruct.Pin  = SD_SPI1_CS_Pin;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull = GPIO_PULLUP;
    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

    GPIO_InitStruct.Pin  = SD_DETECT_Pin;
    GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
    GPIO_InitStruct.Pull = GPIO_PULLUP;
    HAL_GPIO_Init(SD_DETECT_GPIO_Port, &GPIO_InitStruct);

    /* Firmware Version Identification Pin */
    GPIO_InitStruct.Pin  = VERSION_Pin;
    GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
    GPIO_InitStruct.Pull = GPIO_PULLUP;
    HAL_GPIO_Init(VERSION_GPIO_Port, &GPIO_InitStruct);

    /* LTDC Parallel RGB Interface (AF14/9/13) */
    uint32_t ltdc_a14 = GPIO_PIN_4 | GPIO_PIN_1 | GPIO_PIN_11 | GPIO_PIN_9 | GPIO_PIN_6 | GPIO_PIN_3;
    uint32_t ltdc_b9  = GPIO_PIN_0 | GPIO_PIN_1;
    uint32_t ltdc_b14 = GPIO_PIN_10 | GPIO_PIN_11 | GPIO_PIN_8 | GPIO_PIN_9;
    uint32_t ltdc_c14 = GPIO_PIN_6 | GPIO_PIN_7;
    uint32_t ltdc_d14 = GPIO_PIN_3 | GPIO_PIN_6;
    uint32_t ltdc_e14 = GPIO_PIN_13 | GPIO_PIN_14 | GPIO_PIN_15 | GPIO_PIN_11 | GPIO_PIN_12;

    GPIO_InitStruct.Mode  = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Pull  = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;

    GPIO_InitStruct.Pin       = ltdc_a14;
    GPIO_InitStruct.Alternate = GPIO_AF14_LTDC;
    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

    GPIO_InitStruct.Pin       = ltdc_b9;
    GPIO_InitStruct.Alternate = GPIO_AF9_LTDC;
    HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

    GPIO_InitStruct.Pin       = ltdc_b14;
    GPIO_InitStruct.Alternate = GPIO_AF14_LTDC;
    HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

    GPIO_InitStruct.Pin       = ltdc_c14;
    GPIO_InitStruct.Alternate = GPIO_AF14_LTDC;
    HAL_GPIO_Init(GPIOC, &GPIO_InitStruct);

    GPIO_InitStruct.Pin       = ltdc_d14;
    GPIO_InitStruct.Alternate = GPIO_AF14_LTDC;
    HAL_GPIO_Init(GPIOD, &GPIO_InitStruct);

    // LTDC Parallel RGB Interface (AF14/9/13) 
    GPIO_InitStruct.Pin       = ltdc_e14;
    GPIO_InitStruct.Alternate = GPIO_AF14_LTDC;
    HAL_GPIO_Init(GPIOE, &GPIO_InitStruct);

    GPIO_InitStruct.Pin       = GPIO_PIN_8;
    GPIO_InitStruct.Alternate = GPIO_AF13_LTDC;
    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

    return HAL_OK;
}

/**
 * @brief  Configure NVIC interrupt priorities and enable peripheral IRQs
 * @details Currently a stub — peripheral IRQs are enabled inside each
 *          driver's own init call. Reserved for future centralised
 *          priority configuration.
 * @return HAL_OK always
 */
static HAL_StatusTypeDef
init_nvic(void)
{
    return HAL_OK;
}

/* END OF FILE ----------------------------------------------------------------*/