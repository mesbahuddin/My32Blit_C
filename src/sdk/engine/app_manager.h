#ifndef BLIT_APP_MANAGER_H
#define BLIT_APP_MANAGER_H

#include "app.h"

/**
 * @brief Initialize the app manager
 */
void blit_app_manager_init(void);
/* Flush app handles, stop callbacks/PCM and neutralize outputs before reset. */
void blit_app_manager_prepare_exit(void);

/**
 * @brief Set the active application
 */
void blit_app_manager_set_app(const blit_app_t *app);

/**
 * @brief Run the main engine loop (blocks forever)
 */
void blit_app_manager_run(void);

/**
 * @brief Get current frames per second
 */
uint32_t blit_app_manager_get_fps(void);

/**
 * @brief Get the currently active application
 */
const blit_app_t* blit_app_manager_get_app(void);

/**
 * @brief Show an error overlay message for a specified duration
 * @param message The error message to display
 * @param duration_ms Duration in milliseconds to show the overlay
 */
void blit_app_manager_show_error_overlay(const char *message, uint32_t duration_ms);

#endif // BLIT_APP_MANAGER_H
