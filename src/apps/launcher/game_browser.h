#ifndef BLIT_GAME_BROWSER_H
#define BLIT_GAME_BROWSER_H

#include <stdint.h>
#include <stdbool.h>
#include "metadata.h"

#define MAX_GAMES 100
#define MAX_PATH_LEN 256

typedef struct {
    char filename[MAX_PATH_LEN];
    bool is_directory;
} blit_game_info_t;

extern blit_game_info_t game_list[MAX_GAMES];
extern int game_count;
extern char current_directory[MAX_PATH_LEN];

/**
 * @brief Scans the current directory on the SD card and populates the game list
 * @return Number of items found (games + directories)
 */
int blit_game_browser_scan(void);

/**
 * @brief Navigate into a subdirectory
 * @param dirname Name of the directory to enter
 * @return true if successful
 */
bool blit_game_browser_enter_directory(const char *dirname);

/**
 * @brief Navigate to parent directory
 * @return true if successful, false if already at root
 */
bool blit_game_browser_go_up(void);

/**
 * @brief Get metadata for a game at the specified index
 * @param index Index in game_list
 * @param metadata Output metadata structure
 * @return true if metadata was successfully retrieved
 */
bool blit_game_browser_get_metadata(int index, blit_metadata_t *metadata);

/**
 * @brief Delete a game file from the SD card
 * @param index Index in game_list
 * @return true if successfully deleted
 */
bool blit_game_browser_delete(int index);

#endif // BLIT_GAME_BROWSER_H
