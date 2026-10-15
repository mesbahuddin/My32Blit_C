#include "flash_status.h"

static flash_status_t status;
__attribute__((weak)) void flash_status_changed(const flash_status_t *value) { (void)value; }
const flash_status_t *flash_status_get(void) { return &status; }
void flash_status_start(flash_operation_t operation) {
    status = (flash_status_t){.operation = operation, .stage = FLASH_STAGE_OPEN};
    flash_status_changed(&status);
}
void flash_status_progress(flash_stage_t stage, uint32_t completed, uint32_t total) {
    status.stage = stage;
    status.total = total;
    status.completed = completed > total ? total : completed;
    flash_status_changed(&status);
}
void flash_status_touch(void) { status.flash_touched = true; }
void flash_status_fail(flash_error_t error) {
    /* Preserve the primary cause when cleanup also fails. */
    if (!status.error) status.error = error;
}
void flash_status_finish(bool success) {
    if (success) flash_status_progress(FLASH_STAGE_READY, 1, 1);
    else flash_status_changed(&status);
}
const char *flash_stage_name(flash_stage_t stage) {
    static const char *const names[] = {"OPENING SD FILE", "CHECKING RELOCATIONS",
        "VERIFYING SD DATA", "CHECKING ASSET CACHE", "ERASING FLASH",
        "WRITING FLASH", "VERIFYING FLASH", "COMMITTING", "READY"};
    return (unsigned)stage < sizeof(names) / sizeof(*names) ? names[stage] : "STORAGE";
}
const char *flash_error_name(flash_error_t error) {
    static const char *const names[] = {"NONE", "STORAGE BUSY OR UNSAFE", "SD FILE UNAVAILABLE",
        "SD READ/SEEK FAILED", "INVALID PACKAGE FORMAT", "INCOMPATIBLE API",
        "IMAGE OUTSIDE PARTITION", "INVALID RELOCATIONS", "NOT ENOUGH MEMORY",
        "PACKAGE CHECKSUM MISMATCH", "FLASH ERASE FAILED", "FLASH WRITE FAILED",
        "FLASH READBACK FAILED", "SD DATA CHANGED", "SD CLOSE FAILED",
        "FLASH MAPPING FAILED", "CACHE RECORD FAILED", "GAME DATA NOT FOUND"};
    return (unsigned)error < sizeof(names) / sizeof(*names) ? names[error] : "STORAGE FAILED";
}
const char *flash_error_hint(flash_error_t error) {
    switch (error) {
        case FLASH_ERROR_FORMAT: case FLASH_ERROR_API: case FLASH_ERROR_BOUNDS:
        case FLASH_ERROR_RELOCATION: case FLASH_ERROR_CRC:
            return "REBUILD / RECOPY THE PACKAGE";
        case FLASH_ERROR_MEMORY: case FLASH_ERROR_CONTEXT:
            return "RESTART THE DEVICE AND RETRY";
        case FLASH_ERROR_ASSET_MISSING:
            return "COPY THE GAME DATA TO SD";
        case FLASH_ERROR_OPEN: case FLASH_ERROR_READ: case FLASH_ERROR_CHANGED:
        case FLASH_ERROR_CLOSE: case FLASH_ERROR_RECORD:
            return "CHECK THE SD CARD AND FILES";
        default: return "RETRY; IF REPEATED CHECK FLASH";
    }
}
