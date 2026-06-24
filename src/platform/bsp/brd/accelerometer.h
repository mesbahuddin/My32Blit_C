#ifndef BSP_ACCELEROMETER_H
#define BSP_ACCELEROMETER_H

#include <stdint.h>
#include <stdbool.h>
#include "engine/types/vec3.h"

typedef enum {
    ACCEL_TYPE_UNKNOWN = 0,
    ACCEL_TYPE_MSA301,
    ACCEL_TYPE_LIS3DH
} bsp_accel_type_t;

/**
 * @brief Initialize the accelerometer
 */
bool bsp_accelerometer_init(void);

/**
 * @brief Update accelerometer data from I2C buffer
 */
void bsp_accelerometer_update_raw(const uint8_t *buffer);

/**
 * @brief Get normalized tilt vector
 */
blit_vec3_t bsp_accelerometer_get_tilt(void);

// Internal getters for I2C manager
uint16_t bsp_accelerometer_get_address(void);
uint8_t bsp_accelerometer_get_reg(void);
bool bsp_accelerometer_is_detected(void);

#endif // BSP_ACCELEROMETER_H
