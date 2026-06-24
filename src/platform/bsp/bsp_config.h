/**
 * @file bsp_config.h
 * @brief Board-level hardware pin map and compile-time constants for the 32blit STM32H7 console
 * @details Defines:
 *          - Display resolution (`DISP_WIDTH` / `DISP_HEIGHT`)
 *          - GPIO pin/port macros for all on-board peripherals: status LEDs,
 *            charge indicator LEDs, display SPI4 + control pins, audio amp
 *            shutdown, joystick axes/button, D-pad and action buttons, SD card
 *            SPI1 + CS + detect, vibration motor, backlight, battery sense,
 *            USB OTG FS, QSPI flash, extension header, and firmware version pin.
 *
 * @note   All pin macros follow the `<SIGNAL>_Pin` / `<SIGNAL>_GPIO_Port` convention
 *         so they can be passed directly to `HAL_GPIO_Init()` / `HAL_GPIO_ReadPin()`.
 */

#ifndef BSP_CONFIG_H
#define BSP_CONFIG_H

/* INCLUDES ------------------------------------------------------------------*/
#include "stm32h7xx_hal.h"
#include <stdint.h>

/* EXPORTED DEFINE -----------------------------------------------------------*/
/** @defgroup BSP_Config_Display Display dimensions
 * @{ */
#define DISP_WIDTH      320  ///< LCD framebuffer width in pixels
#define DISP_HEIGHT     240  ///< LCD framebuffer height in pixels
/** @} */

/* BOARD PIN MAP -------------------------------------------------------------*/

/*
 * LEDs
 * RED        PC8
 * GREEN      PC9
 * BLUE       PB5
 */
#define LED_RED_Pin              GPIO_PIN_9
#define LED_RED_GPIO_Port        GPIOC

#define LED_GREEN_Pin            GPIO_PIN_8
#define LED_GREEN_GPIO_Port      GPIOC

#define LED_BLUE_Pin             GPIO_PIN_5
#define LED_BLUE_GPIO_Port       GPIOB

/*
 * Charge indicator LEDs
 * RED        PC12
 * GREEN      PE0
 * BLUE       PE1
 */
#define LED_CHG_RED_Pin          GPIO_PIN_12
#define LED_CHG_RED_Port         GPIOC

#define LED_CHG_GREEN_Pin        GPIO_PIN_0
#define LED_CHG_GREEN_Port       GPIOE

#define LED_CHG_BLUE_Pin         GPIO_PIN_1
#define LED_CHG_BLUE_Port        GPIOE

/*
 * DISP Control Pins
 * SPI4 SCK     PE2
 * SPI4 MOSI    PE6
 * DISP CS      PA0
 * DISP RESET   PA2
 * DISP BACKLIGHT PE5
 */
#define DISP_SPI4_SCK_Pin        GPIO_PIN_2
#define DISP_SPI4_SCK_GPIO_Port  GPIOE
#define DISP_SPI4_MOSI_Pin       GPIO_PIN_6
#define DISP_SPI4_MOSI_GPIO_Port GPIOE
#define DISP_CS_Pin              GPIO_PIN_0
#define DISP_CS_GPIO_Port        GPIOA
#define DISP_BL_EN_Pin           GPIO_PIN_5
#define DISP_BL_EN_GPIO_Port     GPIOE
#define DISP_RESET_Pin           GPIO_PIN_2
#define DISP_RESET_GPIO_Port     GPIOA

#define AMP_SHUTDOWN_Pin         GPIO_PIN_13
#define AMP_SHUTDOWN_GPIO_Port   GPIOC

#define VERSION_Pin              GPIO_PIN_3
#define VERSION_GPIO_Port        GPIOE

#define USER_LEFT2_Pin           GPIO_PIN_14
#define USER_LEFT2_GPIO_Port     GPIOC
#define USER_RIGHT2_Pin          GPIO_PIN_15
#define USER_RIGHT2_GPIO_Port    GPIOC
#define USER_LEFT1_Pin           GPIO_PIN_1
#define USER_LEFT1_GPIO_Port     GPIOC
#define USER_RIGHT1_Pin          GPIO_PIN_2
#define USER_RIGHT1_GPIO_Port    GPIOC

#define DPAD_UP_Pin              GPIO_PIN_9
#define DPAD_UP_GPIO_Port        GPIOD
#define DPAD_LEFT_Pin            GPIO_PIN_10
#define DPAD_LEFT_GPIO_Port      GPIOD
#define DPAD_DOWN_Pin            GPIO_PIN_14
#define DPAD_DOWN_GPIO_Port      GPIOD
#define DPAD_RIGHT_Pin           GPIO_PIN_15
#define DPAD_RIGHT_GPIO_Port     GPIOD
#define BTN_X_Pin                GPIO_PIN_0
#define BTN_X_GPIO_Port          GPIOD
#define BTN_Y_Pin                GPIO_PIN_1
#define BTN_Y_GPIO_Port          GPIOD
#define BTN_A_Pin                GPIO_PIN_2
#define BTN_A_GPIO_Port          GPIOD
#define BTN_B_Pin                GPIO_PIN_4
#define BTN_B_GPIO_Port          GPIOD
#define BTN_MENU_Pin             GPIO_PIN_5
#define BTN_MENU_GPIO_Port       GPIOD
#define BTN_HOME_Pin             GPIO_PIN_7
#define BTN_HOME_GPIO_Port       GPIOD

#define JOYSTICK_Y_Pin           GPIO_PIN_0
#define JOYSTICK_Y_GPIO_Port     GPIOC
#define JOYSTICK_X_Pin           GPIO_PIN_4
#define JOYSTICK_X_GPIO_Port     GPIOC
#define JOYSTICK_BTN_Pin         GPIO_PIN_5
#define JOYSTICK_BTN_GPIO_Port   GPIOC
#define JOYSTICK_BUTTON_Pin      JOYSTICK_BTN_Pin
#define JOYSTICK_BUTTON_GPIO_Port JOYSTICK_BTN_GPIO_Port

#define BATTERY_SENSE_Pin        GPIO_PIN_3
#define BATTERY_SENSE_GPIO_Port  GPIOC

#define SD_SPI1_MOSI_Pin         GPIO_PIN_7
#define SD_SPI1_MOSI_GPIO_Port   GPIOA

#define USB_SWAP_Pin             GPIO_PIN_8
#define USB_SWAP_GPIO_Port       GPIOD

#define SD_DETECT_Pin            GPIO_PIN_11
#define SD_DETECT_GPIO_Port      GPIOD

#define USB_DFU_DM___LTDC_R4_Pin GPIO_PIN_11
#define USB_DFU_DM___LTDC_R4_GPIO_Port GPIOA
#define USB_DFU_DP_Pin           GPIO_PIN_12
#define USB_DFU_DP_GPIO_Port     GPIOA

#define SD_SPI1_CS_Pin           GPIO_PIN_15
#define SD_SPI1_CS_GPIO_Port     GPIOA

#define EXTENSION_GPIO_Pin       GPIO_PIN_10
#define EXTENSION_GPIO_GPIO_Port GPIOC

#define SD_SPI1_SCK_Pin          GPIO_PIN_3
#define SD_SPI1_SCK_GPIO_Port    GPIOB
#define SD_SPI1_MISO_Pin         GPIO_PIN_4
#define SD_SPI1_MISO_GPIO_Port   GPIOB

#define VIBE_EN_Pin              GPIO_PIN_6
#define VIBE_EN_GPIO_Port        GPIOB

#endif /* BSP_CONFIG_H */
