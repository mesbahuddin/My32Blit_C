#ifndef BSP_BRD_INPUT_H
#define BSP_BRD_INPUT_H

#include <stdbool.h>

/**
 * @brief Initialize button GPIOs and Joystick ADC
 */
void bsp_input_init(void);

/**
 * @brief Update engine global input state (blit_buttons, blit_joystick)
 */
void bsp_input_update(void);

void bsp_input_load_calibration(void);
bool bsp_input_save_calibration(void);
bool bsp_input_capture_center(void);

#endif // BSP_BRD_INPUT_H

