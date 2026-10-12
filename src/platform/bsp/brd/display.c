/**
 * @file       display.c
 * @brief      LCD display pipeline — full parity with reference 32blit-sdk
 * @details    Supports hires, lores (4-step DMA2D upscale), and hires_palette
 *             modes with interrupt-driven async DMA2D pipeline.
 */
#include "brd/display.h"
#include "core/spi.h"
#include "core/ltdc.h"
#include "core/dma2d.h"
#include "bsp_config.h"
#include "error_handler.h"
#include "stm32h7xx_ll_dma2d.h"
#include <string.h>
#include "logger/logger.h"



/* Linker symbols for framebuffers */
extern char __ltdc_start[];
extern char __ltdc_end[];
extern char __fb_start[];
extern char __fb_end[];

/* Display state — matches reference display.cpp lines 70-88 */
static volatile bool needs_render = false;
static volatile uint32_t dma2d_step_count = 0;

static blit_screen_mode_t mode = BLIT_SCREEN_MODE_HIRES;
static blit_screen_mode_t requested_mode = BLIT_SCREEN_MODE_HIRES;
static blit_pixel_format_t format = BLIT_FORMAT_RGB565;
static blit_pixel_format_t requested_format = BLIT_FORMAT_RGB565;
static bool need_ltdc_mode_update = false;

/* Palette — stored as ARGB8888 (4 bytes per entry) for CLUT hardware */
static uint8_t palette[256 * 4];
static int palette_needs_update = 0;
static uint8_t palette_update_delay = 0;

/* Forward declarations — static flip functions */
static void flip(void);
static void dma2d_hires_flip(void);
static void dma2d_hires_pal_flip(void);
static void dma2d_lores_flip(void);
static void dma2d_lores_flip_step2(void);
static void dma2d_lores_flip_step3(void);
static void dma2d_lores_flip_step4(void);
static void update_ltdc_for_mode(void);

/* Forward declaration — public function called before its definition */
void bsp_display_enable_vblank(void);

/*----------------------------------------------------------------------------*/
/* Initialization                                                             */
/*----------------------------------------------------------------------------*/

void bsp_display_init(void)
{
    /* 1. Initialize SPI4 for display commands */
    bsp_spi4_init();

    /* 2. Hardware reset of the display controller */
    HAL_GPIO_WritePin(DISP_RESET_GPIO_Port, DISP_RESET_Pin, GPIO_PIN_RESET);
    HAL_Delay(100);
    HAL_GPIO_WritePin(DISP_RESET_GPIO_Port, DISP_RESET_Pin, GPIO_PIN_SET);
    HAL_Delay(100);

    /* 3. Send BGR swap command over SPI4 */
    uint8_t lcd_bgr[2] = { 0x19, 0xFC };
    HAL_GPIO_WritePin(DISP_CS_GPIO_Port, DISP_CS_Pin, GPIO_PIN_RESET);
    bsp_spi4_transmit(lcd_bgr, 2, HAL_MAX_DELAY);
    HAL_GPIO_WritePin(DISP_CS_GPIO_Port, DISP_CS_Pin, GPIO_PIN_SET);
    HAL_Delay(100);

    /* 4. Pull CS Low permanently for parallel LTDC operation */
    HAL_GPIO_WritePin(DISP_CS_GPIO_Port, DISP_CS_Pin, GPIO_PIN_RESET);
    HAL_Delay(100);

    /* 5. Initialize LTDC with the hardware front buffer address */
    bsp_ltdc_init((uint32_t)__ltdc_start);

    /* 6. Clear both buffers to black */
    memset(__ltdc_start, 0, 320 * 240 * 2);
    memset(__fb_start, 0, __fb_end - __fb_start);

    /* 7. Initialize DMA2D for hardware acceleration */
    bsp_dma2d_init();

    /* 8. Enable LTDC and DMA2D interrupts */
    HAL_NVIC_SetPriority(LTDC_IRQn, 4, 4);
    HAL_NVIC_EnableIRQ(LTDC_IRQn);

    HAL_NVIC_SetPriority(DMA2D_IRQn, 4, 4);
    HAL_NVIC_EnableIRQ(DMA2D_IRQn);

    /* 9. Initial state */
    needs_render = true;
}

/*----------------------------------------------------------------------------*/
/* Public API                                                                 */
/*----------------------------------------------------------------------------*/

uint8_t* bsp_display_get_framebuffer(void)
{
    return (uint8_t *)__fb_start;
}

void bsp_display_flip(void)
{
    /* Wait for any active DMA2D transfer to complete before starting a new VBlank cycle.
       This prevents conflicts and deadlocks by waiting in thread context. */
    uint32_t t0 = HAL_GetTick();
    while (DMA2D->CR & DMA2D_CR_START) {
        /* P3.3: timeout so a stuck DMA2D can't hang a blocking game (SDLPoP
         * calls this from its present path). Skip the frame instead. */
        if ((HAL_GetTick() - t0) > 200) return;
    }

    bsp_display_enable_vblank();

    while (!needs_render) {
        /* Wait for VBlank interrupt chain to complete */
        if ((HAL_GetTick() - t0) > 200) return;   /* P3.3: same timeout */
    }
}

void bsp_display_clear(uint16_t color)
{
    bsp_dma2d_fill(__fb_start, 320, 240, 0, color);
}

void bsp_display_set_mode(blit_screen_mode_t new_mode, blit_pixel_format_t new_format)
{
    requested_mode = new_mode;
    requested_format = new_format;
}

void bsp_display_set_palette(const uint8_t *colours, int num_cols)
{
    if (num_cols > 256) num_cols = 256;
    memcpy(palette, colours, num_cols * 4);
    palette_update_delay = 1;
    palette_needs_update = num_cols;
}

blit_screen_mode_t bsp_display_get_mode(void)
{
    return mode;
}

blit_pixel_format_t bsp_display_get_format(void)
{
    return format;
}

/*----------------------------------------------------------------------------*/
/* VBlank Interrupt Enable (matches reference lines 103-118)                  */
/*----------------------------------------------------------------------------*/

void bsp_display_enable_vblank(void)
{
    /* Apply deferred mode change at VBlank boundary */
    if (mode != requested_mode || format != requested_format) {
        mode = requested_mode;
        format = requested_format;
        need_ltdc_mode_update = true;
    }

    /* Set needs_render to false BEFORE enabling the line interrupt
       to prevent race conditions if the interrupt fires immediately. */
    needs_render = false;

    /* Trigger line interrupt at scanline 252 */
    LTDC->LIPCR = 252;

    /* Enable line interrupt */
    LTDC->IER |= LTDC_IT_LI;
}

/*----------------------------------------------------------------------------*/
/* LTDC IRQ Handler (matches reference lines 29-41)                          */
/*----------------------------------------------------------------------------*/

void LTDC_IRQHandler(void)
{
    if (LTDC->ISR & LTDC_ISR_LIF) {
        /* Disable line interrupt and clear flag */
        LTDC->IER &= ~LTDC_IT_LI;
        LTDC->ICR = LTDC_FLAG_LI;



        /* Flip the framebuffer to the LTDC buffer */
        flip();
    }
}

/*----------------------------------------------------------------------------*/
/* DMA2D IRQ Handler (matches reference lines 43-67)                         */
/*----------------------------------------------------------------------------*/

void DMA2D_IRQHandler(void)
{
    DMA2D->IFCR = (uint32_t)(0x1F);

    uint32_t count = dma2d_step_count;

    switch (count) {
        case 3:
            needs_render = true;
            dma2d_lores_flip_step2();
            break;
        case 2:
            dma2d_lores_flip_step3();
            break;
        case 1:
            dma2d_lores_flip_step4();
            break;
        case 0:
            /* Hires and hires_palette go directly to case 0 */
            CLEAR_BIT(DMA2D->CR, DMA2D_CR_TCIE | DMA2D_CR_TEIE | DMA2D_CR_CEIE);
            if (mode != BLIT_SCREEN_MODE_LORES) {
                needs_render = true;
            }
            break;
    }
}

/*----------------------------------------------------------------------------*/
/* Flip Dispatcher (matches reference lines 366-381)                          */
/*----------------------------------------------------------------------------*/

static void flip(void)
{
    /* Switch LTDC mode if needed (RGB565 ↔ L8 for palette) */
    if (need_ltdc_mode_update) {
        update_ltdc_for_mode();
        need_ltdc_mode_update = false;
    }

    if (mode == BLIT_SCREEN_MODE_LORES) {
        dma2d_lores_flip();
    } else {
        if (format == BLIT_FORMAT_P)
            dma2d_hires_pal_flip();
        else
            dma2d_hires_flip();
    }
}

/*----------------------------------------------------------------------------*/
/* DMA2D Hires Flip (matches reference lines 187-214)                        */
/*----------------------------------------------------------------------------*/

static void dma2d_hires_flip(void)
{
    /* Flush cache for source data */
    uint32_t cache_size = 320 * 240 * 3; /* max: RGB888 */
    SCB_CleanInvalidateDCache_by_Addr((uint32_t *)__fb_start, cache_size);

    /* DMA2D M2M with Pixel Format Conversion */
    MODIFY_REG(DMA2D->CR, DMA2D_CR_MODE, LL_DMA2D_MODE_M2M_PFC);

    /* Source format */
    if (format == BLIT_FORMAT_RGB565)
        MODIFY_REG(DMA2D->FGPFCCR, DMA2D_FGPFCCR_CM, LL_DMA2D_INPUT_MODE_RGB565);
    else
        MODIFY_REG(DMA2D->FGPFCCR, DMA2D_FGPFCCR_CM, LL_DMA2D_INPUT_MODE_RGB888);

    DMA2D->FGMAR = (uintptr_t)__fb_start;

    /* Output: always RGB565 */
    MODIFY_REG(DMA2D->OPFCCR, DMA2D_OPFCCR_CM, LL_DMA2D_OUTPUT_MODE_RGB565);
    DMA2D->OMAR = (uintptr_t)__ltdc_start;

    DMA2D->NLR = (320 << 16) | 240;
    DMA2D->FGOR = 0;
    DMA2D->OOR = 0;

    /* Enable interrupts and start */
    SET_BIT(DMA2D->CR, DMA2D_CR_TCIE | DMA2D_CR_TEIE | DMA2D_CR_CEIE);
    dma2d_step_count = 0;
    DMA2D->CR |= DMA2D_CR_START;
}

/*----------------------------------------------------------------------------*/
/* DMA2D Hires Palette Flip (matches reference lines 216-250)                 */
/*----------------------------------------------------------------------------*/

static void dma2d_hires_pal_flip(void)
{
    /* Flush cache — palette data is 1 byte/pixel */
    SCB_CleanInvalidateDCache_by_Addr((uint32_t *)__fb_start, 320 * 240 * 1);

    /* DMA2D M2M — copy palette-indexed data as ARGB8888 (quarter width trick) */
    MODIFY_REG(DMA2D->CR, DMA2D_CR_MODE, LL_DMA2D_MODE_M2M);
    MODIFY_REG(DMA2D->FGPFCCR, DMA2D_FGPFCCR_CM, LL_DMA2D_INPUT_MODE_ARGB8888);
    DMA2D->FGMAR = (uintptr_t)__fb_start;
    MODIFY_REG(DMA2D->OPFCCR, DMA2D_OPFCCR_CM, LL_DMA2D_OUTPUT_MODE_ARGB8888);

    /* Target: offset past the main RGB565 LTDC buffer area */
    DMA2D->OMAR = (uintptr_t)((uint32_t)__ltdc_start + 320 * 240 * 1);

    DMA2D->NLR = (80 << 16) | 240;
    DMA2D->FGOR = 0;
    DMA2D->OOR = 0;

    SET_BIT(DMA2D->CR, DMA2D_CR_TCIE | DMA2D_CR_TEIE | DMA2D_CR_CEIE);
    dma2d_step_count = 0;
    DMA2D->CR |= DMA2D_CR_START;

    /* Update CLUT while DMA2D is running (reference lines 243-249) */
    if (palette_needs_update && palette_update_delay-- == 0) {
        for (int i = 0; i < palette_needs_update; i++) {
            uint8_t *entry = &palette[i * 4];
            LTDC_Layer1->CLUTWR = (i << 24)
                | (entry[0] << 16)   /* Red */
                | (entry[1] << 8)    /* Green */
                | entry[2];          /* Blue */
        }
        LTDC->SRCR = LTDC_SRCR_IMR;
        palette_needs_update = 0;
    }
}

/*----------------------------------------------------------------------------*/
/* DMA2D Lores Flip — Step 1 (matches reference lines 252-296)               */
/*----------------------------------------------------------------------------*/

static void dma2d_lores_flip(void)
{
    /* Flush cache for source data (160x120 max RGB888) */
    SCB_CleanInvalidateDCache_by_Addr((uint32_t *)__fb_start, 160 * 120 * 3);

    /* Palette update for lores (reference lines 256-266) */
    if (format == BLIT_FORMAT_P && palette_needs_update && palette_update_delay-- == 0) {
        SCB_CleanInvalidateDCache_by_Addr((uint32_t *)palette, palette_needs_update * 4);

        DMA2D->FGCMAR = (uint32_t)palette;
        MODIFY_REG(DMA2D->FGPFCCR, DMA2D_FGPFCCR_CCM | DMA2D_FGPFCCR_CS,
                   (palette_needs_update - 1) << DMA2D_FGPFCCR_CS_Pos);
        DMA2D->FGPFCCR |= DMA2D_FGPFCCR_START;
        while (DMA2D->FGPFCCR & DMA2D_FGPFCCR_START) {}

        palette_needs_update = 0;
    }

    /* Step 1: Convert source format → RGB565, write to bottom half of LTDC buffer */
    MODIFY_REG(DMA2D->CR, DMA2D_CR_MODE, LL_DMA2D_MODE_M2M_PFC);

    if (format == BLIT_FORMAT_RGB565)
        MODIFY_REG(DMA2D->FGPFCCR, DMA2D_FGPFCCR_CM, LL_DMA2D_INPUT_MODE_RGB565);
    else if (format == BLIT_FORMAT_P)
        MODIFY_REG(DMA2D->FGPFCCR, DMA2D_FGPFCCR_CM, LL_DMA2D_INPUT_MODE_L8);
    else
        MODIFY_REG(DMA2D->FGPFCCR, DMA2D_FGPFCCR_CM, LL_DMA2D_INPUT_MODE_RGB888);

    DMA2D->FGMAR = (uintptr_t)__fb_start;
    MODIFY_REG(DMA2D->OPFCCR, DMA2D_OPFCCR_CM, LL_DMA2D_OUTPUT_MODE_RGB565);

    /* Bottom half of LTDC buffer: skip every other pixel with OOR=1 */
    DMA2D->OMAR = (uintptr_t)__ltdc_start + 320 * 120 * 2;
    DMA2D->NLR = (1 << 16) | (160 * 120);
    DMA2D->FGOR = 0;
    DMA2D->OOR = 1;

    SET_BIT(DMA2D->CR, DMA2D_CR_TCIE | DMA2D_CR_TEIE | DMA2D_CR_CEIE);
    dma2d_step_count = 3;
    DMA2D->CR |= DMA2D_CR_START;
}

/*----------------------------------------------------------------------------*/
/* DMA2D Lores Flip — Step 2 (matches reference lines 298-319)              */
/*----------------------------------------------------------------------------*/

static void dma2d_lores_flip_step2(void)
{
    MODIFY_REG(DMA2D->CR, DMA2D_CR_MODE, LL_DMA2D_MODE_M2M);
    MODIFY_REG(DMA2D->FGPFCCR, DMA2D_FGPFCCR_CM, LL_DMA2D_INPUT_MODE_RGB565);
    MODIFY_REG(DMA2D->OPFCCR, DMA2D_OPFCCR_CM, LL_DMA2D_OUTPUT_MODE_RGB565);

    DMA2D->FGMAR = (uintptr_t)__ltdc_start + 320 * 120 * 2;
    DMA2D->OMAR  = (uintptr_t)__ltdc_start + 320 * 120 * 2 + 2;

    DMA2D->NLR = (1 << 16) | (160 * 120);
    DMA2D->FGOR = 1;
    DMA2D->OOR = 1;

    dma2d_step_count = 2;
    DMA2D->CR |= DMA2D_CR_START;
}

/*----------------------------------------------------------------------------*/
/* DMA2D Lores Flip — Step 3 (matches reference lines 321-342)              */
/*----------------------------------------------------------------------------*/

static void dma2d_lores_flip_step3(void)
{
    MODIFY_REG(DMA2D->CR, DMA2D_CR_MODE, LL_DMA2D_MODE_M2M);
    MODIFY_REG(DMA2D->FGPFCCR, DMA2D_FGPFCCR_CM, LL_DMA2D_INPUT_MODE_ARGB8888);
    MODIFY_REG(DMA2D->OPFCCR, DMA2D_OPFCCR_CM, LL_DMA2D_OUTPUT_MODE_ARGB8888);

    DMA2D->FGMAR = (uintptr_t)__ltdc_start + 320 * 120 * 2;
    DMA2D->OMAR  = (uintptr_t)__ltdc_start;

    DMA2D->NLR = (160 << 16) | 120;
    DMA2D->FGOR = 0;
    DMA2D->OOR = 160;

    dma2d_step_count = 1;
    DMA2D->CR |= DMA2D_CR_START;
}

/*----------------------------------------------------------------------------*/
/* DMA2D Lores Flip — Step 4 (matches reference lines 344-364)              */
/*----------------------------------------------------------------------------*/

static void dma2d_lores_flip_step4(void)
{
    MODIFY_REG(DMA2D->CR, DMA2D_CR_MODE, LL_DMA2D_MODE_M2M);
    MODIFY_REG(DMA2D->FGPFCCR, DMA2D_FGPFCCR_CM, LL_DMA2D_INPUT_MODE_ARGB8888);
    MODIFY_REG(DMA2D->OPFCCR, DMA2D_OPFCCR_CM, LL_DMA2D_OUTPUT_MODE_ARGB8888);

    DMA2D->FGMAR = (uintptr_t)__ltdc_start;
    DMA2D->OMAR  = (uintptr_t)__ltdc_start + 320 * 2;

    DMA2D->NLR = (160 << 16) | 120;
    DMA2D->FGOR = 160;
    DMA2D->OOR = 160;

    dma2d_step_count = 0;
    DMA2D->CR |= DMA2D_CR_START;
}

/*----------------------------------------------------------------------------*/
/* LTDC Mode Update (matches reference lines 439-454)                        */
/*----------------------------------------------------------------------------*/

static void update_ltdc_for_mode(void)
{
    if (mode != BLIT_SCREEN_MODE_LORES && format == BLIT_FORMAT_P) {
        /* Palette mode: L8 format with CLUT */
        LTDC_Layer1->PFCR  = LTDC_PIXEL_FORMAT_L8;
        LTDC_Layer1->CFBAR = (uint32_t)__ltdc_start + 320 * 240 * 1;
        LTDC_Layer1->CFBLR = ((320 * 1) << LTDC_LxCFBLR_CFBP_Pos)
                           | (((320 * 1) + 7) << LTDC_LxCFBLR_CFBLL_Pos);
        LTDC_Layer1->CR   |= LTDC_LxCR_CLUTEN;

        /* Load full CLUT on mode switch */
        for (int i = 0; i < 256; i++) {
            uint8_t *entry = &palette[i * 4];
            LTDC_Layer1->CLUTWR = (i << 24)
                | (entry[0] << 16)
                | (entry[1] << 8)
                | entry[2];
        }
        palette_needs_update = 0;
    } else {
        /* RGB565 mode */
        LTDC_Layer1->PFCR  = LTDC_PIXEL_FORMAT_RGB565;
        LTDC_Layer1->CFBAR = (uint32_t)__ltdc_start;
        LTDC_Layer1->CFBLR = ((320 * 2) << LTDC_LxCFBLR_CFBP_Pos)
                           | (((320 * 2) + 7) << LTDC_LxCFBLR_CFBLL_Pos);
        LTDC_Layer1->CR   &= ~LTDC_LxCR_CLUTEN;
    }

    LTDC->SRCR = LTDC_SRCR_IMR;
}

const uint8_t* bsp_display_get_palette(void)
{
    return palette;
}

/* END OF FILE ----------------------------------------------------------------*/
