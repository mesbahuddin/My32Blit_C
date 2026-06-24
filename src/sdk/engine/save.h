#ifndef BLIT_SAVE_H
#define BLIT_SAVE_H

#include <stdint.h>
#include <stdbool.h>

/**
 * @brief Saves a block of data to a specific save slot.
 * @param data Pointer to the data buffer.
 * @param size Size of the data in bytes.
 * @param slot Save slot number (0-9). -1 uses default.
 * @return True on success.
 */
bool blit_save_data(const void *data, uint32_t size, int slot);

/**
 * @brief Loads a block of data from a specific save slot.
 * @param data Pointer to the data buffer to fill.
 * @param size Size of the data expected.
 * @param slot Save slot number (0-9). -1 uses default.
 * @return True if data was loaded, false if no save exists or error.
 */
bool blit_load_data(void *data, uint32_t size, int slot);

/**
 * @brief Removes a save slot's data.
 * @param slot Save slot number (0-9). -1 uses default.
 * @return True on success.
 */
bool blit_remove_save(int slot);

#endif // BLIT_SAVE_H
