/* Opt-in destructive cache/recovery test. Never linked into standard firmware.
 * Uses app-cache offset 6 MiB and Doom's asset partition. SD WAD is read-only;
 * its verified cache is restored before returning to the normal launcher. */
#include "flash_storage.h"
#include "flash_installer.h"
#include "core/quadspi.h"
#include "ff.h"
#include "bsp.h"
#include "logger/logger.h"
#include <stdint.h>
#include <string.h>

volatile uint32_t blit_storage_fail_copy_after = UINT32_MAX;
volatile uint32_t blit_storage_test_erases;
volatile uint32_t blit_storage_hwtest_mask;
static const char *fixture = "/settings/p3_20261015.tmp";

static bool create_fixture(void) {
    FIL file;
    if (f_open(&file, fixture, FA_CREATE_NEW | FA_WRITE) != FR_OK) return false;
    uint8_t bytes[256];
    for (unsigned i = 0; i < sizeof(bytes); ++i) bytes[i] = (uint8_t)(i * 37u);
    UINT wrote = 0;
    bool ok = f_write(&file, bytes, sizeof(bytes), &wrote) == FR_OK && wrote == sizeof(bytes);
    if (f_close(&file) != FR_OK) ok = false;
    return ok;
}
static bool change_fixture(void) {
    FIL file;
    if (f_open(&file, fixture, FA_WRITE) != FR_OK) return false;
    const uint8_t changed = 0x73; /* Byte 128 was 0x80. First 12 unchanged. */
    UINT wrote = 0;
    bool ok = f_lseek(&file, 128) == FR_OK &&
        f_write(&file, &changed, 1, &wrote) == FR_OK && wrote == 1;
    if (f_close(&file) != FR_OK) ok = false;
    return ok;
}
static bool record_missing(void) {
    FIL file;
    FRESULT result = f_open(&file, "/settings/qspi08.dat", FA_READ);
    if (result == FR_OK) f_close(&file);
    return result == FR_NO_FILE;
}
static const char *find_wad(void) {
    static const char *paths[] = {"/games/doom-data/doom1.wad", "/doom-data/doom1.wad", "/doom1.wad"};
    for (unsigned i = 0; i < 3; ++i) {
        FIL file;
        if (f_open(&file, paths[i], FA_READ) == FR_OK) {
            if (f_close(&file) != FR_OK) return NULL;
            return paths[i];
        }
    }
    return NULL;
}
static bool check(bool passed, unsigned bit, const char *name) {
    if (passed) blit_storage_hwtest_mask |= 1u << bit;
    LOG_INFO("P3TEST", "%s: %s mask=%03lX", name, passed ? "PASS" : "FAIL", blit_storage_hwtest_mask);
    bsp_watchdog_kick();
    return passed;
}
void blit_storage_hwtest_run(void) {
    const char *wad = find_wad();
    if (!wad || !create_fixture()) {
        LOG_ERROR("P3TEST", "Prerequisite failed; no cache changed (fixture must not already exist)");
        return;
    }
    uint32_t erased = blit_storage_test_erases;
    check(!flash_validate_from_sd("/games/p3_bad_crc.blit", 0) &&
          erased == blit_storage_test_erases, 0, "corrupt preflight before erase");

    /* Partial image must retain erased magic, then a real retry must succeed. */
    blit_storage_fail_copy_after = 4096;
    bool partial = !flash_install_from_sd("/games/p1_memory.blit", 0x600000);
    uint32_t magic = 0;
    bool read_ok = qspi_read_buffer(0x600000, (uint8_t *)&magic, 4) == HAL_OK;
    check(partial && read_ok && magic == UINT32_MAX, 1, "partial app uncommitted");
    blit_storage_fail_copy_after = UINT32_MAX;
    check(flash_install_from_sd("/games/p1_memory.blit", 0x600000) &&
          qspi_read_buffer(0x600000, (uint8_t *)&magic, 4) == HAL_OK &&
          magic == 0x54494C42u, 2, "app retry committed");

    bool first = flash_cache_file(fixture, BLIT_DOOM_ASSET_OFFSET);
    check(first, 3, "fixture first cache");
    erased = blit_storage_test_erases;
    check(first && flash_cache_file(fixture, BLIT_DOOM_ASSET_OFFSET) &&
          erased == blit_storage_test_erases, 4, "full verified hit without erase");
    erased = blit_storage_test_erases;
    check(change_fixture() && flash_cache_file(fixture, BLIT_DOOM_ASSET_OFFSET) &&
          erased < blit_storage_test_erases, 5, "same header changed body refresh");

    /* Force a miss, erase, then a controlled copy failure; no validity record. */
    bool invalidated = f_unlink("/settings/qspi08.dat") == FR_OK;
    blit_storage_fail_copy_after = 0;
    check(invalidated && !flash_cache_file(fixture, BLIT_DOOM_ASSET_OFFSET) && record_missing(),
          6, "interrupted cache invalid");
    blit_storage_fail_copy_after = UINT32_MAX;
    check(flash_cache_file(fixture, BLIT_DOOM_ASSET_OFFSET), 7, "cache retry verified");

    /* Always restore the user's real WAD cache, including on a failed test. */
    check(flash_cache_file(wad, BLIT_DOOM_ASSET_OFFSET), 8, "real Doom WAD restored");
    if (f_unlink(fixture) != FR_OK) LOG_ERROR("P3TEST", "Fixture cleanup failed");
    LOG_INFO("P3TEST", "DONE mask=%03lX expected=1FF (controlled failures, not physical power loss)", blit_storage_hwtest_mask);
}
