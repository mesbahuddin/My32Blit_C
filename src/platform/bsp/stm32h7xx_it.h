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

#ifdef __cplusplus
}
#endif

#endif /* __STM32H7xx_IT_H */