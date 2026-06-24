/**
 * @file    bq24295.c
 * @brief   Battery Charger Driver for BQ24295.
 * @details Implements configuration and status monitoring for the onboard 
 *          TI BQ24295 PMIC. Handles charge enabling, VBUS detection, and 
 *          fault reporting.
 * 
 * @author  Antigravity
 * @date    2026-04-24
 */

#include "brd/bq24295.h"
#include "core/i2c_manager.h"
#include "core/adc.h"
#include "stm32h7xx_hal.h"

/* --- Internal State --- */
static uint8_t _status = 0; ///< Cached register 0x08 (System Status)
static uint8_t _faults = 0; ///< Cached register 0x09 (Faults)

// Charge indicator LED brightness values (0-15, software PWM in SysTick)
volatile uint8_t charge_led_r = 0;
volatile uint8_t charge_led_g = 0;
volatile uint8_t charge_led_b = 0;

// 8-sample running average for battery voltage smoothing
#define VOLTAGE_SAMPLES 8
static float _vbat_buffer[VOLTAGE_SAMPLES] = {0};
static uint8_t _vbat_index = 0;
static uint8_t _vbat_count = 0;

/** @brief Synchronous register read (init only) */
static uint8_t read_reg(uint8_t reg) {
    uint8_t result = 0;
    HAL_I2C_Master_Transmit(&hi2c4, BQ24295_DEVICE_ADDRESS, &reg, 1, 100);
    HAL_I2C_Master_Receive(&hi2c4, BQ24295_DEVICE_ADDRESS, &result, 1, 100);
    return result;
}

/** @brief Synchronous register write (init only) */
static void write_reg(uint8_t reg, uint8_t data) {
    uint8_t buf[2] = {reg, data};
    HAL_I2C_Master_Transmit(&hi2c4, BQ24295_DEVICE_ADDRESS, buf, 2, 100);
}

/**
 * @brief  Initialize the PMIC and enable the charging circuit.
 * @return true if communication succeeded and device ID matches.
 */
bool bsp_battery_charger_init(void) {
    uint8_t id = read_reg(BQ24295_ID_REGISTER);
    
    // Part number bits are the top 3 bits of the ID register
    if ((id >> 5) != BQ24294_PART_NUMBER) {
        return false;
    }

    /* Configure Power Options */
    uint8_t cfg = read_reg(BQ24295_POWER_CFG_REGISTER);
    cfg |= 0x10; // Bit 4 (CHG_CONFIG): Enable charging
    write_reg(BQ24295_POWER_CFG_REGISTER, cfg);

    /* Disable watchdog to prevent spurious timer resets */
    bsp_battery_charger_disable_watchdog();

    return true;
}

/**
 * @brief  Updates the driver with new status/fault snapshots.
 * @note   Called by the i2c_manager after a successful background read.
 *         Also updates charge indicator LEDs based on charge state.
 */
void bsp_battery_charger_update_status(uint8_t status, uint8_t faults) {
    // Only update LEDs when status changes
    if (_status != status) {
        _status = status;

        // Map charge status to LED colors (open-drain: 0=on, 15=full brightness)
        switch (bsp_battery_charger_get_status()) {
            case BATTERY_CHARGE_NOT_CHARGING:
                charge_led_r = 15; charge_led_g = 0;  charge_led_b = 0;  // Red
                break;
            case BATTERY_CHARGE_PRE_CHARGING:
                charge_led_r = 15; charge_led_g = 0;  charge_led_b = 15; // Magenta
                break;
            case BATTERY_CHARGE_FAST_CHARGING:
                charge_led_r = 0;  charge_led_g = 0;  charge_led_b = 15; // Blue
                break;
            case BATTERY_CHARGE_COMPLETE:
                charge_led_r = 0;  charge_led_g = 15; charge_led_b = 0;  // Green
                break;
        }
    }
    _faults = faults;
}

/**
 * @brief  Feed a raw battery voltage reading into the smoothing filter.
 * @param  raw_voltage  Instantaneous battery voltage (V).
 */
void bsp_battery_update_voltage(float raw_voltage) {
    _vbat_buffer[_vbat_index] = raw_voltage;
    _vbat_index = (_vbat_index + 1) % VOLTAGE_SAMPLES;
    if (_vbat_count < VOLTAGE_SAMPLES) _vbat_count++;
}

/**
 * @brief  Returns the current charging phase.
 * @return bsp_battery_charge_status_t enumeration.
 */
bsp_battery_charge_status_t bsp_battery_charger_get_status(void) {
    // Bits [5:4] of Register 0x08
    return (bsp_battery_charge_status_t)((_status >> 4) & 0x03);
}

/**
 * @brief  Returns the detected VBUS power source.
 * @return bsp_battery_vbus_status_t enumeration.
 */
bsp_battery_vbus_status_t bsp_battery_charger_get_vbus(void) {
    // Bits [7:6] of Register 0x08
    return (bsp_battery_vbus_status_t)((_status >> 6) & 0x03);
}

/**
 * @brief  Returns current battery percentage (0-100) using smoothed voltage.
 */
uint8_t bsp_battery_get_percentage(void) {
    float vbat = bsp_battery_get_voltage();

    // Standard LiPo Discharge Curve Approximation
    if (vbat >= 4.15f) return 100;
    if (vbat <= 3.40f) return 0;

    // Linear mapping between 3.4V and 4.15V
    float pct = (vbat - 3.40f) / (4.15f - 3.40f) * 100.0f;
    return (uint8_t)pct;
}

/**
 * @brief  Returns smoothed battery voltage from running average.
 */
float bsp_battery_get_voltage(void) {
    if (_vbat_count == 0) {
        uint16_t raw = bsp_adc_read_raw(ADC_CHANNEL_BATTERY);
        return ((float)raw / 65535.0f) * 6.6f;
    }
    float sum = 0.0f;
    for (uint8_t i = 0; i < _vbat_count; i++) {
        sum += _vbat_buffer[i];
    }
    return sum / (float)_vbat_count;
}

void bsp_battery_charger_shipping_mode(void) {
    // Step 1: Disable watchdog timer (bits [5:4] = 0b00)
    uint8_t timer_val = read_reg(BQ24295_TIMER_REGISTER);
    timer_val &= 0b11001111;
    write_reg(BQ24295_TIMER_REGISTER, timer_val);

    // Step 2: Set BATFET_DIS bit (bit 5) in OP_CONTROL register (0x07)
    uint8_t val = read_reg(BQ24295_OP_CONTROL_REGISTER);
    val |= (1 << 5);  // bit 5 = BATTFET_Disable per reference SDK
    write_reg(BQ24295_OP_CONTROL_REGISTER, val);
}

void bsp_battery_charger_disable_watchdog(void) {
    // Clear bits [5:4] in TIMER register to disable watchdog
    uint8_t timer_val = read_reg(BQ24295_TIMER_REGISTER);
    timer_val &= 0b11001111;
    write_reg(BQ24295_TIMER_REGISTER, timer_val);
}
