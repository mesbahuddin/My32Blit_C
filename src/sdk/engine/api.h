#ifndef ENGINE_API_H
#define ENGINE_API_H

#include <stdint.h>
#include <stdbool.h>
#include "api_abi.h"

bool blit_api_has_capability(uint32_t capability);

void blit_api_init(void);
void blit_api_update(void);
#ifdef BLIT_APP_BUILD
/* Optional services: new bridges call these only after ABI negotiation. */
void blit_display_flip(void);
void blit_watchdog_kick(void);
void blit_log_tick(void);
void blit_input_tick(void);
void blit_menu_toggle(void);
void blit_menu_tick(void);
int blit_menu_active(void);
#endif

/* Game debug output — prints to UART/serial console */
void blit_debug(const char *message);
void blit_debugf(const char *fmt, ...) __attribute__((format(printf, 1, 2)));

/* CDC serial bridge */
bool blit_cdc_enabled(void);
void blit_cdc_write(const uint8_t *data, uint16_t len);
uint16_t blit_cdc_read(uint8_t *data, uint16_t max_len);

/* I2C bridge */
bool blit_i2c_send(uint8_t addr, uint8_t reg, const uint8_t *data, uint16_t len);
bool blit_i2c_receive(uint8_t addr, uint8_t reg, uint8_t *data, uint16_t len);

#endif // ENGINE_API_H
