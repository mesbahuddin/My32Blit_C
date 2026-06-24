#ifndef BLIT_EXECUTABLE_H
#define BLIT_EXECUTABLE_H

#include <stdint.h>
#include <stdbool.h>

/**
 * @file blit_executable.h
 * @brief Definitions for 32Blit .blit binary format
 */

#define BLIT_GAME_MAGIC 0x54494C42 // "BLIT"

#define BLIT_API_VERSION_MAJOR 1
#define BLIT_API_VERSION_MINOR 0

#ifdef BLIT_APP_BUILD
#define FAST_CODE __attribute__((section(".itcm_text")))
#else
#define FAST_CODE
#endif

typedef void (*BlitRenderFunction)(uint32_t);
typedef int (*BlitTickFunction)(uint32_t);
typedef bool (*BlitInitFunction)(uint32_t);

typedef enum {
  BLIT_DEVICE_STM32H7_32BLIT_OLD = 0,
  BLIT_DEVICE_STM32H7_32BLIT = 1,
  BLIT_DEVICE_RP2040 = 2,
  BLIT_DEVICE_RP2350 = 3,
} blit_device_t;

typedef struct {
  uint32_t magic;
  BlitRenderFunction render;
  BlitTickFunction tick;
  BlitInitFunction init;
  uint32_t end;
  uint8_t device_id; 
  uint8_t unused[3];
  uint16_t api_version_major;
  uint16_t api_version_minor;
} blit_game_header_t;

#endif // BLIT_EXECUTABLE_H
