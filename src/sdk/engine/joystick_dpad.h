#ifndef BLIT_JOYSTICK_DPAD_H
#define BLIT_JOYSTICK_DPAD_H

#include "input.h"

/* Previous state must contain only directions synthesized from the stick.
 * Physical D-pad presses must never prime the stick's release thresholds. */
static inline uint32_t blit_joystick_dpad(float x, float y, uint32_t previous) {
    uint32_t state = 0;
    if (x > ((previous & BLIT_BUTTON_DPAD_RIGHT) ? 0.35f : 0.45f)) state |= BLIT_BUTTON_DPAD_RIGHT;
    if (x < ((previous & BLIT_BUTTON_DPAD_LEFT) ? -0.35f : -0.45f)) state |= BLIT_BUTTON_DPAD_LEFT;
    if (y > ((previous & BLIT_BUTTON_DPAD_DOWN) ? 0.35f : 0.45f)) state |= BLIT_BUTTON_DPAD_DOWN;
    if (y < ((previous & BLIT_BUTTON_DPAD_UP) ? -0.35f : -0.45f)) state |= BLIT_BUTTON_DPAD_UP;
    return state;
}

#endif
