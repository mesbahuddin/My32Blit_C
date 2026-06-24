#ifndef BLIT_POWER_H
#define BLIT_POWER_H

#include <stdint.h>
#include <stdbool.h>

typedef enum {
    BLIT_POWER_IDLE = 0,
    BLIT_POWER_SLEEP_FADE,
    BLIT_POWER_SLEEP,
    BLIT_POWER_OFF_FADE,
    BLIT_POWER_OFF
} blit_power_state_t;

void blit_power_init(void);
void blit_power_tick(uint32_t now_ms, bool input_active);
void blit_power_off_request(void);
void blit_power_wake_interrupt(void);
blit_power_state_t blit_power_get_state(void);

#endif // BLIT_POWER_H
