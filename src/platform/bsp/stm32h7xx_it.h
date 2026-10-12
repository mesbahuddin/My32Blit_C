/**
 * @file stm32h7xx_it.h
 * @brief STM32H7 interrupt handler declarations for the 32blit BSP
 * @details Declares the Cortex-M7 core exception handlers (NMI, HardFault,
 *          MemManage, BusFault, UsageFault, SVC, DebugMon, PendSV, SysTick)
 *          and the project-specific peripheral IRQ handlers.
 *          Implementations live in `stm32h7xx_it.c`.
 */

#ifndef __STM32H7xx_IT_H
#define __STM32H7xx_IT_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void NMI_Handler(void);        /**< @brief Non-Maskable Interrupt handler */
void HardFault_Handler(void);  /**< @brief Hard fault exception handler */
void MemManage_Handler(void);  /**< @brief Memory management fault handler */
void BusFault_Handler(void);   /**< @brief Bus fault handler */
void UsageFault_Handler(void); /**< @brief Usage fault (undefined instruction) handler */
void SVC_Handler(void);        /**< @brief SuperVisor Call handler */
void DebugMon_Handler(void);   /**< @brief Debug monitor handler */
void PendSV_Handler(void);     /**< @brief Pendable SVC handler */
void SysTick_Handler(void);    /**< @brief System tick timer — calls HAL_IncTick() */

/* Crash-log instrumentation: on a core fault the handler records the frame to
 * a fixed DTCM address (survives NVIC_SystemReset) and resets instead of
 * hanging. main() prints the log over the CDC logger on the next boot.
 * Kind codes: 1=HardFault 2=MemManage 3=BusFault 4=UsageFault 5=NMI. */
#define BLIT_CRASH_LOG_ADDR  0x20018000u
#define BLIT_CRASH_LOG_MAGIC 0x434C4F47u /* "CLOG" */
void blit_crash_log_store(uint32_t kind, uint32_t pc, uint32_t lr, uint32_t psr,
                          uint32_t cfsr, uint32_t hfsr, uint32_t mmfar, uint32_t bfar);
int blit_crash_log_consume(uint32_t *kind, uint32_t *pc, uint32_t *lr, uint32_t *psr,
                           uint32_t *cfsr, uint32_t *hfsr, uint32_t *mmfar, uint32_t *bfar);

#ifdef __cplusplus
}
#endif

#endif /* __STM32H7xx_IT_H */