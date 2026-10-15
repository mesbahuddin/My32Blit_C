#ifndef BLIT_FILE_H
#define BLIT_FILE_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

typedef enum {
    BLIT_FILE_READ = 1,
    BLIT_FILE_WRITE = 2,
    BLIT_FILE_APPEND = 4,
} blit_file_mode_t;

typedef struct {
    void *fh; // Opaque handle (FIL*)
    uint32_t size;
} blit_file_t;

/**
 * @brief Open a file on the SD card
 * @return blit_file_t with fh != NULL on success
 */
blit_file_t blit_file_open(const char *filename, int mode);

/**
 * @brief Close an open file
 */
void blit_file_close(blit_file_t *file);
bool blit_file_close_checked(blit_file_t *file);
#ifndef BLIT_APP_BUILD
void blit_file_close_all(void);
#endif

/**
 * @brief Read from a file
 * @return Number of bytes read
 */
int32_t blit_file_read(blit_file_t *file, uint32_t offset, uint32_t length, void *buffer);

/**
 * @brief Write to a file
 * @return Number of bytes written
 */
int32_t blit_file_write(blit_file_t *file, uint32_t offset, uint32_t length, const void *buffer);

typedef struct {
    char name[128];
    uint32_t size;
    bool is_dir;
} blit_file_info_t;

/**
 * @brief List files in a directory
 * @return Number of files found, or -1 on error
 */
int32_t blit_file_list(const char *path, blit_file_info_t *out, uint32_t max_count);

/**
 * @brief Create a directory
 */
bool blit_file_mkdir(const char *path);

/**
 * @brief Check if a file exists
 */
bool blit_file_exists(const char *filename);

/**
 * @brief Delete a file
 */
bool blit_file_remove(const char *filename);

/**
 * @brief Rename/move a file
 */
bool blit_file_rename(const char *old_name, const char *new_name);

/**
 * @brief Check if a directory exists
 */
bool blit_directory_exists(const char *path);

/**
 * @brief Get the app's save directory path
 */
bool blit_get_save_path(char *out_path, uint32_t max_len);

/**
 * @brief In-memory file backed by a RAM buffer.
 */
typedef struct {
    uint8_t *data;     ///< Backing buffer
    uint32_t size;     ///< Total size
    uint32_t pos;      ///< Current read/write position
    bool writable;     ///< Allow writes
} blit_memfile_t;

/**
 * @brief Open an in-memory file.
 * @param mf   Struct to fill
 * @param buf  Backing memory (will be used directly, not copied)
 * @param size Buffer size
 * @param mode True for write, false for read
 */
void blit_memfile_open(blit_memfile_t *mf, uint8_t *buf, uint32_t size, bool writable);

/**
 * @brief Read from an in-memory file.
 * @return bytes read
 */
int32_t blit_memfile_read(blit_memfile_t *mf, void *dst, uint32_t len);

/**
 * @brief Write to an in-memory file.
 * @return bytes written
 */
int32_t blit_memfile_write(blit_memfile_t *mf, const void *src, uint32_t len);

/**
 * @brief Seek to position.
 */
int32_t blit_memfile_seek(blit_memfile_t *mf, int32_t offset, int whence);

/** whence values for blit_memfile_seek */
#define BLIT_SEEK_SET 0
#define BLIT_SEEK_CUR 1
#define BLIT_SEEK_END 2

#endif // BLIT_FILE_H
