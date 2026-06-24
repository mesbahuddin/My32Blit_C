/**
 * @file    i2c_manager.c
 * @brief   Asynchronous I2C bus manager for 32Blit sensors.
 * @details Implements a non-blocking state machine to poll I2C devices 
 *          (Accelerometer, Battery Charger) without stalling the game loop.
 *          
 *          The manager cycle:
 *          1. Poll Accelerometer data (X/Y/Z).
 *          2. Poll Battery status and faults from BQ24295.
 *          3. Process any pending high-priority user I2C requests.
 *          4. Delay to prevent bus congestion.
 * 
 * @author  Antigravity
 * @date    2026-04-24
 */

#include "i2c_manager.h"
#include "stm32h7xx_hal.h"
#include "bsp_config.h"

/* Forward declarations for component-specific updates */
extern void bsp_accelerometer_update_raw(const uint8_t *buffer);
extern void bsp_battery_charger_update_status(uint8_t status, uint8_t faults);
extern uint16_t bsp_accelerometer_get_address(void);
extern uint8_t bsp_accelerometer_get_reg(void);
extern bool bsp_accelerometer_is_detected(void);

I2C_HandleTypeDef hi2c4; ///< Handle for the I2C4 peripheral

/* --- Internal State Management --- */
static bsp_i2c_state_t _state = I2C_STATE_SEND_ACL;
static bsp_i2c_state_t _next_state = I2C_STATE_SEND_ACL;
static uint32_t _delay_until = 0;

static uint8_t _i2c_buffer[6]; ///< Shared transfer buffer
static uint8_t _i2c_reg;        ///< Register address buffer

/* User-triggered request storage */
static uint8_t _user_addr = 0;
static uint8_t _user_reg = 0;
static bool _user_recv = false;
static uint8_t *_user_buf = NULL;
static uint16_t _user_buf_len = 0;

/* Bitmap of detected devices (7-bit address index) */
static uint8_t _devices_found[16];

/**
 * @brief  Initialize the I2C4 peripheral and internal state.
 */
void bsp_i2c_init(void) {
    hi2c4.Instance = I2C4;
    // Timing for 120MHz I2C clock @ 100kHz
    hi2c4.Init.Timing = 0x307075B1; 
    hi2c4.Init.OwnAddress1 = 0;
    hi2c4.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
    hi2c4.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
    hi2c4.Init.OwnAddress2 = 0;
    hi2c4.Init.OwnAddress2Masks = I2C_OA2_NOMASK;
    hi2c4.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
    hi2c4.Init.NoStretchMode = I2C_NOSTRETCH_DISABLE;
    HAL_I2C_Init(&hi2c4);

    HAL_I2CEx_ConfigAnalogFilter(&hi2c4, I2C_ANALOGFILTER_ENABLE);
    HAL_I2CEx_ConfigDigitalFilter(&hi2c4, 0);

    _state = I2C_STATE_SEND_ACL;
    _user_addr = 0;
}

/**
 * @brief  Helper to queue a non-blocking delay in the state machine.
 */
static void i2c_delay(uint32_t ms, bsp_i2c_state_t next) {
    _delay_until = HAL_GetTick() + ms;
    _next_state = next;
    _state = I2C_STATE_DELAY;
}

/**
 * @brief  Main I2C polling tick. Processes the next step in the async chain.
 * @note   Must be called frequently from the main loop.
 */
void bsp_i2c_tick(void) {
    if (_state == I2C_STATE_STOPPED) return;

    // Handle non-blocking delays
    if (_state == I2C_STATE_DELAY) {
        if (HAL_GetTick() >= _delay_until) {
            _state = _next_state;
        }
        return;
    }

    // Error recovery: Re-init on bus fault
    if (HAL_I2C_GetError(&hi2c4) != HAL_I2C_ERROR_NONE) {
        HAL_I2C_Init(&hi2c4);
        _state = I2C_STATE_SEND_ACL;
        return;
    }

    // Wait if the peripheral is still processing the previous request
    if (HAL_I2C_GetState(&hi2c4) != HAL_I2C_STATE_READY || (__HAL_I2C_GET_FLAG(&hi2c4, I2C_FLAG_BUSY))) {
        return;
    }

    switch (_state) {
        /* --- Accelerometer Sequence --- */
        case I2C_STATE_SEND_ACL:
            if (!bsp_accelerometer_is_detected()) {
                _state = I2C_STATE_SEND_BAT_STAT;
                break;
            }
            _i2c_reg = bsp_accelerometer_get_reg();
            HAL_I2C_Master_Transmit_IT(&hi2c4, bsp_accelerometer_get_address(), &_i2c_reg, 1);
            _state = I2C_STATE_RECV_ACL;
            break;

        case I2C_STATE_RECV_ACL:
            HAL_I2C_Master_Receive_IT(&hi2c4, bsp_accelerometer_get_address(), _i2c_buffer, 6);
            _state = I2C_STATE_PROC_ACL;
            break;

        case I2C_STATE_PROC_ACL:
            bsp_accelerometer_update_raw(_i2c_buffer);
            _state = I2C_STATE_SEND_BAT_STAT;
            break;

        /* --- Battery Charger Sequence --- */
        case I2C_STATE_SEND_BAT_STAT:
            _i2c_reg = 0x08; // BQ24295_SYS_STATUS_REGISTER
            HAL_I2C_Master_Transmit_IT(&hi2c4, (0x6B << 1), &_i2c_reg, 1);
            _state = I2C_STATE_RECV_BAT_STAT;
            break;

        case I2C_STATE_RECV_BAT_STAT:
            HAL_I2C_Master_Receive_IT(&hi2c4, (0x6B << 1), _i2c_buffer, 1);
            _state = I2C_STATE_SEND_BAT_FAULT;
            break;

        case I2C_STATE_SEND_BAT_FAULT:
            _i2c_reg = 0x09; // BQ24295_SYS_FAULT_REGISTER
            HAL_I2C_Master_Transmit_IT(&hi2c4, (0x6B << 1), &_i2c_reg, 1);
            _state = I2C_STATE_RECV_BAT_FAULT;
            break;

        case I2C_STATE_RECV_BAT_FAULT:
            HAL_I2C_Master_Receive_IT(&hi2c4, (0x6B << 1), _i2c_buffer + 1, 1);
            _state = I2C_STATE_PROC_BAT;
            break;

        case I2C_STATE_PROC_BAT:
            bsp_battery_charger_update_status(_i2c_buffer[0], _i2c_buffer[1]);
            _state = I2C_STATE_SEND_REG_USER;
            break;

        /* --- User-Driven Requests --- */
        case I2C_STATE_SEND_REG_USER:
            if (_user_addr) {
                HAL_I2C_Master_Transmit_IT(&hi2c4, _user_addr << 1, &_user_reg, 1);
                _state = _user_buf_len ? I2C_STATE_DATA_USER : I2C_STATE_DONE_USER;
            } else {
                // Cycle complete, wait before next poll
                i2c_delay(16, I2C_STATE_SEND_ACL);
            }
            break;

        case I2C_STATE_DATA_USER:
            if (_user_recv) {
                HAL_I2C_Master_Receive_IT(&hi2c4, _user_addr << 1, _user_buf, _user_buf_len);
            } else {
                HAL_I2C_Master_Transmit_IT(&hi2c4, _user_addr << 1, _user_buf, _user_buf_len);
            }
            _state = I2C_STATE_DONE_USER;
            break;

        case I2C_STATE_DONE_USER:
            _user_addr = 0;
            i2c_delay(16, I2C_STATE_SEND_ACL);
            break;
            
        default: break;
    }
}

/**
 * @brief  Queue a user-level write request.
 */
bool bsp_i2c_user_send(uint8_t address, uint8_t reg, const uint8_t *data, uint16_t len) {
    if (_user_addr) return false;
    _user_addr = address;
    _user_reg = reg;
    _user_recv = false;
    _user_buf = (uint8_t *)data;
    _user_buf_len = len;
    return true;
}

/**
 * @brief  Queue a user-level read request.
 */
bool bsp_i2c_user_receive(uint8_t address, uint8_t reg, uint8_t *data, uint16_t len) {
    if (_user_addr) return false;
    _user_addr = address;
    _user_reg = reg;
    _user_recv = true;
    _user_buf = data;
    _user_buf_len = len;
    return true;
}

/**
 * @brief  Synchronously scans the entire bus to identify present devices.
 * @note   Performs blocking I2C calls. Should only be used during init or calibration.
 */
void bsp_i2c_scan(void) {
    for (uint8_t i = 1; i < 128; i++) {
        if (HAL_I2C_IsDeviceReady(&hi2c4, (uint16_t)(i << 1), 2, 5) == HAL_OK) {
            _devices_found[i / 8] |= (1 << (i % 8));
        } else {
            _devices_found[i / 8] &= ~(1 << (i % 8));
        }
    }
}

/**
 * @brief  Check if a specific address was found during the last scan.
 */
bool bsp_i2c_is_device_present(uint8_t address_7bit) {
    return (_devices_found[address_7bit / 8] & (1 << (address_7bit % 8))) != 0;
}

/**
 * @brief  I2C Hardware MSP Initialization.
 */
void HAL_I2C_MspInit(I2C_HandleTypeDef* i2cHandle) {
    if (i2cHandle->Instance == I2C4) {
        __HAL_RCC_I2C4_CLK_ENABLE();
        HAL_NVIC_SetPriority(I2C4_EV_IRQn, 0, 0);
        HAL_NVIC_EnableIRQ(I2C4_EV_IRQn);
        HAL_NVIC_SetPriority(I2C4_ER_IRQn, 0, 0);
        HAL_NVIC_EnableIRQ(I2C4_ER_IRQn);
    }
}
