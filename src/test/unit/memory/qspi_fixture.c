#include "core/quadspi.h"
#include <string.h>
uint32_t driver_length, driver_command_count, driver_transmit_count, driver_poll_count;
uint32_t driver_fail_command_at, driver_fail_transmit_at, driver_fail_poll_at;
uint32_t driver_fail_receive, driver_fail_map, driver_fail_abort;
uint32_t driver_page_addresses[8], driver_page_lengths[8], driver_page_count;
uint8_t driver_buffer[1024];
void *memset(void *pointer, int value, size_t count) {
    uint8_t *p = pointer; while (count--) *p++ = value; return pointer;
}
void HAL_Delay(uint32_t ms) { (void)ms; }
void Error_Handler(void) { for (;;) {} }
HAL_StatusTypeDef HAL_QSPI_Init(QSPI_HandleTypeDef *h) { h->State = HAL_QSPI_STATE_READY; return HAL_OK; }
HAL_StatusTypeDef HAL_QSPI_Abort(QSPI_HandleTypeDef *h) { (void)h; return driver_fail_abort ? HAL_ERROR : HAL_OK; }
HAL_StatusTypeDef HAL_QSPI_MemoryMapped(QSPI_HandleTypeDef *h, QSPI_CommandTypeDef *cmd, QSPI_MemoryMappedTypeDef *cfg) {
    (void)cmd; (void)cfg; if (driver_fail_map) return HAL_ERROR; h->State = HAL_QSPI_STATE_BUSY_MEM_MAPPED; return HAL_OK;
}
HAL_StatusTypeDef HAL_QSPI_Command(QSPI_HandleTypeDef *h, QSPI_CommandTypeDef *cmd, uint32_t timeout) {
    (void)h; (void)timeout;
    if (++driver_command_count == driver_fail_command_at) return HAL_ERROR;
    if (cmd->Instruction == QUAD_IN_FAST_PROG_CMD && driver_page_count < 8) {
        driver_page_addresses[driver_page_count] = cmd->Address;
        driver_page_lengths[driver_page_count++] = cmd->NbData;
    }
    return HAL_OK;
}
HAL_StatusTypeDef HAL_QSPI_Transmit(QSPI_HandleTypeDef *h, uint8_t *data, uint32_t timeout) {
    (void)h; (void)data; (void)timeout;
    return ++driver_transmit_count == driver_fail_transmit_at ? HAL_ERROR : HAL_OK;
}
HAL_StatusTypeDef HAL_QSPI_Receive(QSPI_HandleTypeDef *h, uint8_t *data, uint32_t timeout) {
    (void)h; (void)data; (void)timeout; return driver_fail_receive ? HAL_ERROR : HAL_OK;
}
HAL_StatusTypeDef HAL_QSPI_AutoPolling(QSPI_HandleTypeDef *h, QSPI_CommandTypeDef *cmd, QSPI_AutoPollingTypeDef *cfg, uint32_t timeout) {
    (void)h; (void)cmd; (void)cfg; (void)timeout;
    return ++driver_poll_count == driver_fail_poll_at ? HAL_ERROR : HAL_OK;
}
uint32_t driver_write(uint32_t offset) { return qspi_write_buffer(offset, driver_buffer, driver_length); }
uint32_t driver_erase(uint32_t offset) { return qspi_sector_erase(offset); }
uint32_t driver_read(uint32_t offset) { return qspi_read_buffer(offset, driver_buffer, driver_length); }
uint32_t driver_map(void) { return qspi_enable_memorymapped_mode(); }
