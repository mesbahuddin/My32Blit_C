#ifndef BLIT_APP_H
#define BLIT_APP_H

#include <stdint.h>

/**
 * @brief 32blit application interface
 */
typedef struct {
    const char* id;
    const char* name;
    
    /**
     * @brief Called once when the app starts
     */
    void (*init)(void);
    
    /**
     * @brief Called every frame for logic (fixed or variable rate)
     * @param time Current system time in milliseconds
     */
    void (*update)(uint32_t time);
    
    /**
     * @brief Called every frame for drawing
     * @param time Current system time in milliseconds
     */
    void (*render)(uint32_t time);
} blit_app_t;

#endif // BLIT_APP_H
