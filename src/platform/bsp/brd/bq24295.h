#ifndef BSP_BQ24295_H
#define BSP_BQ24295_H

#include <stdint.h>
#include <stdbool.h>

#define BQ24295_DEVICE_ADDRESS      (0x6B << 1)

// Registers
#define BQ24295_ID_REGISTER         0x0A
#define BQ24295_SYS_STATUS_REGISTER 0x08
#define BQ24295_SYS_FAULT_REGISTER  0x09
#define BQ24295_POWER_CFG_REGISTER  0x01
#define BQ24295_OP_CONTROL_REGISTER 0x07
#define BQ24295_TIMER_REGISTER      0x05

#define BQ24294_PART_NUMBER         0x03 // Top 3 bits of ID register

typedef enum {
    BATTERY_CHARGE_NOT_CHARGING = 0,
    BATTERY_CHARGE_PRE_CHARGING,
    BATTERY_CHARGE_FAST_CHARGING,
    BATTERY_CHARGE_COMPLETE
} bsp_battery_charge_status_t;

typedef enum {
    BATTERY_VBUS_UNKNOWN = 0,
    BATTERY_VBUS_USB_HOST,
    BATTERY_VBUS_ADAPTER,
    BATTERY_VBUS_OTG
} bsp_battery_vbus_status_t;

/**
 * @brief Initialize the BQ24295 charger
 */
bool bsp_battery_charger_init(void);

/**
 * @brief Update charger status (called by I2C manager)
 */
void bsp_battery_charger_update_status(uint8_t status, uint8_t faults);

/**
 * @brief Get current charge status
 */
bsp_battery_charge_status_t bsp_battery_charger_get_status(void);

/**
 * @brief Get current VBUS status
 */
bsp_battery_vbus_status_t bsp_battery_charger_get_vbus(void);

/**
 * @brief  Returns current battery percentage (0-100).
 */
uint8_t bsp_battery_get_percentage(void);

/**
 * @brief  Returns actual battery voltage.
 */
float bsp_battery_get_voltage(void);

/**
 * @brief  Feed a raw battery voltage reading into the 8-sample running average.
 */
void bsp_battery_update_voltage(float raw_voltage);

/**
 * @brief  Disable the watchdog timer and mask BAT_FAULT interrupt.
 * @note    Called during init to prevent spurious resets.
 */
void bsp_battery_charger_disable_watchdog(void);

/**
 * @brief  Enter shipping mode (disables BATFET, fully powers off).
 * @note   Only QON pin assertion or VBUS application can recover the device.
 *         After calling this, the BQ24295 cuts power to the system after ~10s.
 */
void bsp_battery_charger_shipping_mode(void);

/**
 * @brief  Charge indicator LED brightness values (0-15, software PWM in SysTick).
 *         Open-drain: RESET = LED on (sink), SET = LED off.
 */
extern volatile uint8_t charge_led_r;
extern volatile uint8_t charge_led_g;
extern volatile uint8_t charge_led_b;

#endif // BSP_BQ24295_H
