/**
 * @file    accelerometer.c
 * @brief   Unified driver for 32Blit Accelerometers (MSA301 and LIS3DH).
 * @details This driver automatically detects the specific accelerometer model 
 *          present on the board and normalizes the data for engine use. 
 *          It utilizes a running average filter to smooth jitter and 
 *          provides a normalized 3D tilt vector.
 * 
 * @author  Antigravity
 * @date    2026-04-24
 */

#include "brd/accelerometer.h"
#include "core/i2c_manager.h"
#include "running_average.h"
#include "logger/logger.h"
#include <math.h>

/* I2C Slave Addresses (shifted for HAL) */
#define MSA301_DEVICE_ADDRESS       (0x26 << 1)
#define LIS3DH_DEVICE_ADDRESS       (0x18 << 1)

/* --- Internal State --- */
static bsp_accel_type_t _type = ACCEL_TYPE_UNKNOWN; ///< Detected hardware type
static uint16_t _i2c_address = 0;                   ///< Active I2C address
static uint8_t _data_reg = 0;                       ///< Register to start reading from

/* Filtering buffers (8-sample depth) */
static float _avg_x_buf[8], _avg_y_buf[8], _avg_z_buf[8];
static running_average_t _avg_x, _avg_y, _avg_z;

/** @brief Synchronous register read (for init only) */
static uint8_t read_reg(uint16_t addr, uint8_t reg) {
    uint8_t res = 0;
    HAL_I2C_Master_Transmit(&hi2c4, addr, &reg, 1, 100);
    HAL_I2C_Master_Receive(&hi2c4, addr, &res, 1, 100);
    return res;
}

/** @brief Synchronous register write (for init only) */
static void write_reg(uint16_t addr, uint8_t reg, uint8_t val) {
    uint8_t buf[2] = {reg, val};
    HAL_I2C_Master_Transmit(&hi2c4, addr, buf, 2, 100);
}

/**
 * @brief  Probes the I2C bus and initializes the detected accelerometer.
 * @return true if hardware was found and initialized.
 */
bool bsp_accelerometer_init(void) {
    // Initialize smoothing filters
    running_average_init(&_avg_x, _avg_x_buf, 8);
    running_average_init(&_avg_y, _avg_y_buf, 8);
    running_average_init(&_avg_z, _avg_z_buf, 8);

    /* 1. Try LIS3DH (Official Console V1/V2) */
    uint8_t id_lis3dh = read_reg(LIS3DH_DEVICE_ADDRESS, 0x0F);
    if (id_lis3dh == 0x33) {
        LOG_INFO("ACCEL", "LIS3DH detected");
        _type = ACCEL_TYPE_LIS3DH;
        _i2c_address = LIS3DH_DEVICE_ADDRESS;
        _data_reg = 0x28 | 0x80; // OUT_X_L | AUTO_INC
        write_reg(_i2c_address, 0x20, 0x57); // 100Hz, XYZ enable
        write_reg(_i2c_address, 0x23, 0x88); // BDU, High Res
        return true;
    }

    /* 2. Try MSA301 (Alternative Console/Production batches) */
    uint8_t id_msa301 = read_reg(MSA301_DEVICE_ADDRESS, 0x01);
    if (id_msa301 == 0x13) {
        LOG_INFO("ACCEL", "MSA301 detected");
        _type = ACCEL_TYPE_MSA301;
        _i2c_address = MSA301_DEVICE_ADDRESS;
        _data_reg = 0x02;
        write_reg(_i2c_address, 0x10, 0x06); // 62.5Hz
        write_reg(_i2c_address, 0x11, 0x00); // Normal mode
        write_reg(_i2c_address, 0x12, 0x0F); // Swap/Polarity config
        return true;
    }

    LOG_ERROR("ACCEL", "No accelerometer found! (LIS=%02X MSA=%02X)", id_lis3dh, id_msa301);
    return false;
}

/**
 * @brief  Updates the internal filters with new raw data.
 * @param  buffer 6-byte buffer containing X_L, X_H, Y_L, Y_H, Z_L, Z_H.
 * @note   Called by the i2c_manager after a successful background read.
 */
void bsp_accelerometer_update_raw(const uint8_t *buffer) {
    if (_type == ACCEL_TYPE_UNKNOWN) return;

    // Convert raw bits to 14-bit integer
    int16_t rx = ((int16_t)buffer[1] << 6) | (buffer[0] >> 2);
    int16_t ry = ((int16_t)buffer[3] << 6) | (buffer[2] >> 2);
    int16_t rz = ((int16_t)buffer[5] << 6) | (buffer[4] >> 2);

    running_average_add(&_avg_x, (float)rx);
    running_average_add(&_avg_y, (float)ry);
    running_average_add(&_avg_z, (float)rz);
}

/**
 * @brief  Returns the current normalized tilt vector.
 * @return blit_vec3_t normalized to magnitude 1.0 (approx).
 */
blit_vec3_t bsp_accelerometer_get_tilt(void) {
    blit_vec3_t tilt = {0.0f, 0.0f, 0.0f};
    if (_type == ACCEL_TYPE_UNKNOWN) return tilt;

    float ax = running_average_get(&_avg_x);
    float ay = running_average_get(&_avg_y);
    float az = running_average_get(&_avg_z);

    // Normalize coordinate systems (Hardware-specific orientation)
    if (_type == ACCEL_TYPE_MSA301) {
        tilt.x = ax; tilt.y = ay; tilt.z = -az;
    } else {
        tilt.x = -ax; tilt.y = -ay; tilt.z = -az;
    }

    // Convert to unit vector
    float mag = sqrtf(tilt.x * tilt.x + tilt.y * tilt.y + tilt.z * tilt.z);
    if (mag > 0.0001f) {
        tilt.x /= mag; tilt.y /= mag; tilt.z /= mag;
    }
    return tilt;
}

/** @brief Returns active I2C slave address. */
uint16_t bsp_accelerometer_get_address(void) { return _i2c_address; }

/** @brief Returns first register of data block. */
uint8_t bsp_accelerometer_get_reg(void) { return _data_reg; }

/** @brief Returns true if hardware was detected. */
bool bsp_accelerometer_is_detected(void) { return _type != ACCEL_TYPE_UNKNOWN; }
