#ifndef BSP_I2C_MANAGER_H
#define BSP_I2C_MANAGER_H

#include "stm32h7xx_hal.h"
#include <stdbool.h>
#include <stdint.h>

extern I2C_HandleTypeDef hi2c4;

/**
 * @brief Internal states for the asynchronous I2C state machine
 */
typedef enum {
    I2C_STATE_STOPPED,
    I2C_STATE_DELAY,
    
    I2C_STATE_SEND_ACL,       ///< Sending accelerometer register address
    I2C_STATE_RECV_ACL,       ///< Receiving accelerometer XYZ data
    I2C_STATE_PROC_ACL,       ///< Processing accelerometer data
    
    I2C_STATE_SEND_BAT_STAT,  ///< Sending charger status register address
    I2C_STATE_RECV_BAT_STAT,  ///< Receiving charger status byte
    I2C_STATE_SEND_BAT_FAULT, ///< Sending charger fault register address
    I2C_STATE_RECV_BAT_FAULT, ///< Receiving charger fault byte
    I2C_STATE_PROC_BAT,       ///< Processing battery data
    
    I2C_STATE_SEND_REG_USER,  ///< Sending user-requested register address
    I2C_STATE_DATA_USER,      ///< Transacting user data
    I2C_STATE_DONE_USER       ///< User transaction complete
} bsp_i2c_state_t;

/**
 * @brief Initialize the I2C4 peripheral and manager state
 */
void bsp_i2c_init(void);

/**
 * @brief Advance the I2C state machine (call every frame)
 */
void bsp_i2c_tick(void);

/**
 * @brief Queue a user-defined I2C write
 * @return true if accepted, false if busy
 */
bool bsp_i2c_user_send(uint8_t address_7bit, uint8_t reg, const uint8_t *data, uint16_t len);

/**
 * @brief Queue a user-defined I2C read
 * @return true if accepted, false if busy
 */
bool bsp_i2c_user_receive(uint8_t address_7bit, uint8_t reg, uint8_t *data, uint16_t len);

/**
 * @brief Check if a device exists on the bus (diagnostic)
 */
bool bsp_i2c_is_device_present(uint8_t address_7bit);

/**
 * @brief Perform a full bus scan (blocking, use only at startup)
 */
void bsp_i2c_scan(void);

#endif // BSP_I2C_MANAGER_H
