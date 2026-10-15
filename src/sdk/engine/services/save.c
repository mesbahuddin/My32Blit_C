#include "save.h"
#include "engine/crc32.h"
#include "ff.h"
#include <stdio.h>
#include <string.h>

#define SAVE_LIMIT 65536u
#define SAVE_MAGIC 0x31565342u /* BSV1 */
#define ID_LIMIT 48u
typedef struct {
    uint32_t magic;
    uint16_t version;
    int16_t slot;
    uint32_t size, crc, header_crc;
} save_header_t;
_Static_assert(sizeof(save_header_t) == 20, "Save envelope layout");
_Static_assert(offsetof(save_header_t, header_crc) == 16, "Save envelope CRC position");
static char current_identity[ID_LIMIT + 1];
static bool context_used;

static bool valid_identity(const char *id) {
    if (!id || !id[0]) return false;
    for (unsigned i = 0; i <= ID_LIMIT; ++i) {
        unsigned char ch = (unsigned char)id[i];
        if (!ch) return i != 0;
        if (i == ID_LIMIT || !((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
            (ch >= '0' && ch <= '9') || ch == '_' || ch == '-')) return false;
    }
    return false;
}
static void copy_identity(char *dest, const char *identity) {
    while (*identity) {
        char ch = *identity++;
        *dest++ = ch >= 'A' && ch <= 'Z' ? (char)(ch + 'a' - 'A') : ch;
    }
    *dest = 0;
}
void blit_save_set_context(const char *identity) {
    current_identity[0] = 0;
    context_used = false;
    if (valid_identity(identity)) copy_identity(current_identity, identity);
}
const char *blit_save_current_identity(void) {
    return current_identity[0] ? current_identity : NULL;
}
bool blit_set_save_identity(const char *identity) {
    if (!valid_identity(identity) || !current_identity[0]) return false;
    char canonical[ID_LIMIT + 1];
    copy_identity(canonical, identity);
    if (context_used) return !strcmp(current_identity, canonical);
    strcpy(current_identity, canonical);
    return true;
}
static bool paths(int slot, char *main, char *stage, char *backup) {
    if ((slot < -1 || slot > 9) || !current_identity[0]) return false;
    context_used = true;
    if (slot < 0) snprintf(main, 96, "/save/%s/default.bsv", current_identity);
    else snprintf(main, 96, "/save/%s/slot%d.bsv", current_identity, slot);
    snprintf(stage, 100, "%s.tmp", main);
    snprintf(backup, 100, "%s.bak", main);
    return true;
}
static bool exact_read(FIL *file, void *data, UINT size) {
    UINT got = 0;
    return f_read(file, data, size, &got) == FR_OK && got == size;
}
/* A NULL destination validates without copying. UINT32_MAX accepts any length
 * while checking whether the old primary is worth retaining as a backup. */
static bool read_record(const char *path, int slot, uint32_t expected, void *dest) {
    FIL file;
    if (f_open(&file, path, FA_READ) != FR_OK) return false;
    save_header_t header;
    bool ok = exact_read(&file, &header, sizeof(header)) && header.magic == SAVE_MAGIC &&
        header.version == 1 && header.slot == slot && header.size <= SAVE_LIMIT &&
        (expected == UINT32_MAX || expected == header.size) &&
        f_size(&file) == sizeof(header) + header.size &&
        header.header_crc == ~blit_crc32_update(UINT32_MAX, &header, 16);
    uint8_t scratch[512];
    uint32_t crc = UINT32_MAX;
    for (uint32_t position = 0; ok && position < header.size;) {
        UINT length = header.size - position < sizeof(scratch) ? header.size - position : sizeof(scratch);
        ok = exact_read(&file, scratch, length);
        if (ok) crc = blit_crc32_update(crc, scratch, length);
        position += length;
    }
    if (ok) ok = ~crc == header.crc;
    /* Corrupt/truncated records never touch the caller's destination. */
    if (ok && dest && header.size) ok = f_lseek(&file, sizeof(header)) == FR_OK && exact_read(&file, dest, header.size);
    if (f_close(&file) != FR_OK) ok = false;
    return ok;
}
static bool unlink_if_present(const char *path) {
    FRESULT result = f_unlink(path);
    return result == FR_OK || result == FR_NO_FILE;
}
bool blit_save_data(const void *data, uint32_t size, int slot) {
    if ((!data && size) || size > SAVE_LIMIT) return false;
    char main[96], stage[100], backup[100], directory[64];
    if (!paths(slot, main, stage, backup)) return false;
    FRESULT result = f_mkdir("/save");
    if (result != FR_OK && result != FR_EXIST) return false;
    snprintf(directory, sizeof(directory), "/save/%s", current_identity);
    result = f_mkdir(directory);
    if (result != FR_OK && result != FR_EXIST) return false;
    save_header_t header = {SAVE_MAGIC, 1, (int16_t)slot, size,
        ~blit_crc32_update(UINT32_MAX, data, size), 0};
    header.header_crc = ~blit_crc32_update(UINT32_MAX, &header, 16);
    FIL file;
    if (f_open(&file, stage, FA_CREATE_ALWAYS | FA_WRITE) != FR_OK) return false;
    UINT wrote = 0;
    bool ok = f_write(&file, &header, sizeof(header), &wrote) == FR_OK && wrote == sizeof(header);
    for (uint32_t position = 0; ok && position < size;) {
        UINT length = size - position < 512u ? size - position : 512u;
        ok = f_write(&file, (const uint8_t *)data + position, length, &wrote) == FR_OK && wrote == length;
        position += length;
    }
    if (f_close(&file) != FR_OK) ok = false;
    if (!ok || !read_record(stage, slot, size, NULL)) return false;
    /* Rotate only verified data. A corrupt primary never replaces a good backup. */
    if (read_record(main, slot, UINT32_MAX, NULL)) {
        if (!unlink_if_present(backup) || f_rename(main, backup) != FR_OK) return false;
    } else if (!unlink_if_present(main)) return false;
    return f_rename(stage, main) == FR_OK;
}
bool blit_load_data(void *data, uint32_t size, int slot) {
    if ((!data && size) || size > SAVE_LIMIT) return false;
    char main[96], stage[100], backup[100];
    if (!paths(slot, main, stage, backup)) return false;
    return read_record(main, slot, size, data) || read_record(backup, slot, size, data);
}
bool blit_remove_save(int slot) {
    char main[96], stage[100], backup[100];
    if (!paths(slot, main, stage, backup)) return false;
    bool ok = unlink_if_present(main);
    if (!unlink_if_present(stage)) ok = false;
    if (!unlink_if_present(backup)) ok = false;
    return ok;
}
