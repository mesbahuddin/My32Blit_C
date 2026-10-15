#ifndef BLIT_FLASH_STATUS_H
#define BLIT_FLASH_STATUS_H
#include <stdint.h>
#include <stdbool.h>

typedef enum { FLASH_OP_PACKAGE, FLASH_OP_ASSET } flash_operation_t;
typedef enum {
    FLASH_STAGE_OPEN, FLASH_STAGE_RELOCATIONS, FLASH_STAGE_SOURCE,
    FLASH_STAGE_CACHE, FLASH_STAGE_ERASE, FLASH_STAGE_WRITE,
    FLASH_STAGE_READBACK, FLASH_STAGE_COMMIT, FLASH_STAGE_READY
} flash_stage_t;
typedef enum {
    FLASH_ERROR_NONE, FLASH_ERROR_CONTEXT, FLASH_ERROR_OPEN, FLASH_ERROR_READ,
    FLASH_ERROR_FORMAT, FLASH_ERROR_API, FLASH_ERROR_BOUNDS, FLASH_ERROR_RELOCATION,
    FLASH_ERROR_MEMORY, FLASH_ERROR_CRC, FLASH_ERROR_ERASE, FLASH_ERROR_WRITE,
    FLASH_ERROR_READBACK, FLASH_ERROR_CHANGED, FLASH_ERROR_CLOSE, FLASH_ERROR_MAP,
    FLASH_ERROR_RECORD, FLASH_ERROR_ASSET_MISSING
} flash_error_t;
typedef struct {
    flash_operation_t operation;
    flash_stage_t stage;
    flash_error_t error;
    uint32_t completed, total;
    bool flash_touched;
} flash_status_t;

/* Foreground-only, one serialized storage operation. Observer must not call
 * storage, allocate, execute QSPI code or start another install. */
void flash_status_start(flash_operation_t operation);
void flash_status_progress(flash_stage_t stage, uint32_t completed, uint32_t total);
void flash_status_touch(void);
void flash_status_fail(flash_error_t error);
void flash_status_finish(bool success);
const flash_status_t *flash_status_get(void);
void flash_status_changed(const flash_status_t *status);
const char *flash_stage_name(flash_stage_t stage);
const char *flash_error_name(flash_error_t error);
const char *flash_error_hint(flash_error_t error);
#endif
