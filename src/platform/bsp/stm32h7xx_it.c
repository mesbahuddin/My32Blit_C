/**
 * @file stm32h7xx_it.c
 * @brief STM32H7 Cortex-M7 exception and peripheral IRQ handler implementations
 */

#include "stm32h7xx_it.h"
#include "stm32h7xx_hal.h"
#include "bsp_config.h"
#include "engine/power.h"

extern ADC_HandleTypeDef hadc1;
extern ADC_HandleTypeDef hadc3;
extern DMA_HandleTypeDef hdma_adc1;
extern DMA_HandleTypeDef hdma_adc3;
extern I2C_HandleTypeDef hi2c4;

/* NOTE: TIM6_DAC_IRQHandler is defined in brd/audio.c (direct ISR for audio DAC) */

// Charge indicator LED brightness values for software PWM
extern volatile uint8_t charge_led_r;
extern volatile uint8_t charge_led_g;
extern volatile uint8_t charge_led_b;

/*----------------------------------------------------------------------------*/
/*           Cortex Processor Interruption and Exception Handlers             */
/*----------------------------------------------------------------------------*/

static void debug_uart_putc(char c) {
    while (!(USART3->ISR & (1 << 7))) {}
    USART3->TDR = c;
}

static void debug_uart_puts(const char *s) {
    while (*s) {
        if (*s == '\n') {
            debug_uart_putc('\r');
        }
        debug_uart_putc(*s++);
    }
}

static void debug_uart_puthex(uint32_t val) {
    const char hex_chars[] = "0123456789ABCDEF";
    for (int i = 7; i >= 0; i--) {
        debug_uart_putc(hex_chars[(val >> (i * 4)) & 0xF]);
    }
}

/* -------------------------------------------------------------------------- */
/* Crash-log instrumentation                                                   */
/*                                                                             */
/* The fault handlers below used to print to USART3 and then hang forever —    */
/* invisible on the USB CDC and unrecoverable. Instead they now:               */
/*   1. dump the frame to USART3 (keep, for hardware-UART users)               */
/*   2. record the frame at BLIT_CRASH_LOG_ADDR (fixed DTCM address; SRAM is   */
/*      retained across NVIC_SystemReset, and neither firmware .bss/.data nor  */
/*      the standalone app's sections touch that address)                      */
/*   3. NVIC_SystemReset() so the device recovers and main() prints the log    */
/*      over the CDC logger on the next boot.                                  */
/* -------------------------------------------------------------------------- */

static volatile uint32_t *crash_log(void) { return (volatile uint32_t *)BLIT_CRASH_LOG_ADDR; }

void blit_crash_log_store(uint32_t kind, uint32_t pc, uint32_t lr, uint32_t psr,
                          uint32_t cfsr, uint32_t hfsr, uint32_t mmfar, uint32_t bfar) {
    volatile uint32_t *log = crash_log();
    log[0] = BLIT_CRASH_LOG_MAGIC;
    log[1] = kind;
    log[2] = pc;
    log[3] = lr;
    log[4] = psr;
    log[5] = cfsr;
    log[6] = hfsr;
    log[7] = mmfar;
    log[8] = bfar;
    __DSB();
}

int blit_crash_log_consume(uint32_t *kind, uint32_t *pc, uint32_t *lr, uint32_t *psr,
                           uint32_t *cfsr, uint32_t *hfsr, uint32_t *mmfar, uint32_t *bfar) {
    volatile uint32_t *log = crash_log();
    if (log[0] != BLIT_CRASH_LOG_MAGIC) {
        return 0;
    }
    if (kind)  *kind  = log[1];
    if (pc)    *pc    = log[2];
    if (lr)    *lr    = log[3];
    if (psr)   *psr   = log[4];
    if (cfsr)  *cfsr  = log[5];
    if (hfsr)  *hfsr  = log[6];
    if (mmfar) *mmfar = log[7];
    if (bfar)  *bfar  = log[8];
    log[0] = 0; /* consume */
    __DSB();
    return 1;
}

void NMI_Handler(void) {
    debug_uart_puts("\n*** NMI HANDLER ***\n");
    blit_crash_log_store(5, 0, 0, 0, 0, 0, 0, 0);
    NVIC_SystemReset();
    while (1) {}
}

__attribute__((used, noinline)) void hard_fault_handler_c(uint32_t *stack);

__attribute__((naked)) void HardFault_Handler(void) {
    __asm volatile (
        "tst lr, #4\n"
        "ite eq\n"
        "mrseq r0, msp\n"
        "mrsne r0, psp\n"
        "b hard_fault_handler_c\n"
    );
}

__attribute__((used, noinline)) void hard_fault_handler_c(uint32_t *stack) {
    uint32_t lr  = stack[5];
    uint32_t pc  = stack[6];
    uint32_t psr = stack[7];

    uint32_t cfsr = SCB->CFSR;
    uint32_t hfsr = SCB->HFSR;
    uint32_t mmfar = SCB->MMFAR;
    uint32_t bfar = SCB->BFAR;

    debug_uart_puts("\n*** HARD FAULT ***\n");
    debug_uart_puts("PC   = 0x"); debug_uart_puthex(pc); debug_uart_puts("\n");
    debug_uart_puts("LR   = 0x"); debug_uart_puthex(lr); debug_uart_puts("\n");
    debug_uart_puts("PSR  = 0x"); debug_uart_puthex(psr); debug_uart_puts("\n");
    debug_uart_puts("CFSR = 0x"); debug_uart_puthex(cfsr); debug_uart_puts("\n");
    debug_uart_puts("BFAR = 0x"); debug_uart_puthex(bfar); debug_uart_puts("\n");

    blit_crash_log_store(1, pc, lr, psr, cfsr, hfsr, mmfar, bfar);
    NVIC_SystemReset();
    while (1) {}
}

void MemManage_Handler(void) {
    debug_uart_puts("\n*** MEM MANAGE FAULT ***\n");
    uint32_t cfsr = SCB->CFSR;
    uint32_t mmfar = SCB->MMFAR;
    blit_crash_log_store(2, 0, 0, 0, cfsr, 0, mmfar, 0);
    NVIC_SystemReset();
    while (1) {}
}

void BusFault_Handler(void) {
    debug_uart_puts("\n*** BUS FAULT ***\n");
    uint32_t cfsr = SCB->CFSR;
    uint32_t bfar = SCB->BFAR;
    blit_crash_log_store(3, 0, 0, 0, cfsr, 0, 0, bfar);
    NVIC_SystemReset();
    while (1) {}
}

void UsageFault_Handler(void) {
    debug_uart_puts("\n*** USAGE FAULT ***\n");
    uint32_t cfsr = SCB->CFSR;
    blit_crash_log_store(4, 0, 0, 0, cfsr, 0, 0, 0);
    NVIC_SystemReset();
    while (1) {}
}
void SVC_Handler(void) {}
void DebugMon_Handler(void) {}
void PendSV_Handler(void) {}
void SysTick_Handler(void) {
    HAL_IncTick();
    // Software PWM for charge indicator LEDs (16-cycle period @ 1kHz → ~62Hz PWM)
    uint32_t cycle = HAL_GetTick() & 0x0000000F;
    HAL_GPIO_WritePin(LED_CHG_RED_Port,   LED_CHG_RED_Pin,
        charge_led_r > cycle ? GPIO_PIN_RESET : GPIO_PIN_SET);
    HAL_GPIO_WritePin(LED_CHG_GREEN_Port, LED_CHG_GREEN_Pin,
        charge_led_g > cycle ? GPIO_PIN_RESET : GPIO_PIN_SET);
    HAL_GPIO_WritePin(LED_CHG_BLUE_Port,  LED_CHG_BLUE_Pin,
        charge_led_b > cycle ? GPIO_PIN_RESET : GPIO_PIN_SET);
}

/*----------------------------------------------------------------------------*/
/* STM32H7xx Peripheral Interrupt Handlers                                    */
/*----------------------------------------------------------------------------*/

/**
 * @brief This function handles ADC1 and ADC2 global interrupts.
 */
void ADC_IRQHandler(void)
{
    HAL_ADC_IRQHandler(&hadc1);
}

/**
 * @brief This function handles ADC3 global interrupt.
 */
void ADC3_IRQHandler(void)
{
    HAL_ADC_IRQHandler(&hadc3);
}

/**
 * @brief This function handles DMA1 stream 0 global interrupt (ADC1).
 */
void DMA1_Stream0_IRQHandler(void)
{
    HAL_DMA_IRQHandler(&hdma_adc1);
}

/**
 * @brief This function handles DMA1 stream 1 global interrupt (ADC3).
 */
void DMA1_Stream1_IRQHandler(void)
{
    HAL_DMA_IRQHandler(&hdma_adc3);
}

/* NOTE: DMA1_Stream2_IRQHandler removed — audio no longer uses DMA */

/**
 * @brief This function handles I2C4 event interrupt.
 */
void I2C4_EV_IRQHandler(void)
{
    HAL_I2C_EV_IRQHandler(&hi2c4);
}

/**
 * @brief This function handles I2C4 error interrupt.
 */
void I2C4_ER_IRQHandler(void)
{
    HAL_I2C_ER_IRQHandler(&hi2c4);
}

/**
 * @brief This function handles EXTI line[9:5] interrupts.
 *        HOME button (PD7) is on EXTI line 7 in this range.
 */
void EXTI9_5_IRQHandler(void)
{
    if(__HAL_GPIO_EXTI_GET_IT(GPIO_PIN_7) != RESET)
    {
        __HAL_GPIO_EXTI_CLEAR_IT(GPIO_PIN_7);
        blit_power_wake_interrupt();
    }
}

/* END OF FILE ----------------------------------------------------------------*/