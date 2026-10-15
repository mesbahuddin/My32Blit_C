#ifndef APP_LAUNCHER_H
#define APP_LAUNCHER_H

#include <stdint.h>

/**
 * @brief  Loads and starts an application from QSPI flash at the given offset.
 * @param  flash_offset physical offset in QSPI flash (e.g. 0x10000)
 */
void blit_app_set_source_path(const char *path);

void blit_app_launch_from_flash(uint32_t flash_offset);

#endif // APP_LAUNCHER_H
