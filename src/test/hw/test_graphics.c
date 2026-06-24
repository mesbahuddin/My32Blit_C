#include "engine/graphics/surface.h"
#include "engine/graphics/primitive.h"
#include "engine/graphics/text.h"
#include "engine/graphics/tilemap.h"
#include "brd/display.h"
#include "logger/logger.h"
#include "stm32h7xx_hal.h"

static uint8_t test_tiles[16 * 16];
static uint8_t test_sprite_data[32 * 32 * 2];

void test_graphics(void) {
    LOG_INFO("TEST", "Starting Graphics Test...");

    uint8_t *fb = bsp_display_get_framebuffer();
    blit_surface_t screen;
    blit_surface_init(&screen, fb, BLIT_FORMAT_RGB565, blit_size_init(320, 240));

    // Clear screen to dark grey-blue
    screen.pen = blit_pen_init(39, 39, 56, 255);
    blit_surface_clear(&screen);

    // Draw a grid of colored rectangles
    for (int y = 0; y < 4; y++) {
        for (int x = 0; x < 4; x++) {
            screen.pen = blit_pen_init(x * 64, y * 64, 128, 255);
            blit_surface_fill_rect(&screen, blit_rect_init(10 + x * 40, 10 + y * 40, 30, 30));
        }
    }

    // Draw a green circle in the center
    screen.pen = blit_pen_init(0, 255, 0, 255);
    blit_surface_circle(&screen, blit_point_init(160, 120), 40);

    // Draw white crossing lines
    screen.pen = blit_pen_init(255, 255, 255, 255);
    blit_surface_line(&screen, blit_point_init(0, 0), blit_point_init(319, 239));
    blit_surface_line(&screen, blit_point_init(319, 0), blit_point_init(0, 239));

    // Draw a yellow triangle
    screen.pen = blit_pen_init(255, 255, 0, 255);
    blit_surface_triangle(&screen, 
        blit_point_init(240, 20), 
        blit_point_init(290, 80), 
        blit_point_init(190, 80)
    );

    // Draw some text
    screen.pen = blit_pen_init(255, 255, 255, 255);
    blit_surface_text(&screen, "32Blit C Port", &blit_outline_font, blit_point_init(10, 200), true, BLIT_ALIGN_LEFT);
    
    screen.pen = blit_pen_init(200, 200, 255, 255);
    blit_surface_text(&screen, "Phase 3: Text & Sprites", &blit_minimal_font, blit_point_init(10, 215), true, BLIT_ALIGN_LEFT);

    blit_surface_text_rect(&screen, "CENTER", &blit_fat_font, blit_rect_init(0, 0, 320, 240), true, BLIT_ALIGN_CENTER_CENTER);

    // Tilemap test
    blit_surface_t sprites;
    blit_surface_init(&sprites, test_sprite_data, BLIT_FORMAT_RGB565, blit_size_init(32, 32));
    for(int i=0; i<32*32; i++) ((uint16_t*)test_sprite_data)[i] = (uint16_t)((i % 32) << 11 | (i / 32) << 5); 

    blit_tilemap_t tm;
    blit_tilemap_init(&tm, test_tiles, NULL, blit_size_init(16, 16), &sprites);
    tm.repeat = BLIT_TILEMAP_REPEAT;
    for(int i=0; i<16*16; i++) test_tiles[i] = (uint8_t)(i % 16);
    
    blit_tilemap_draw(&tm, &screen, blit_rect_init(50, 50, 80, 80), NULL, NULL);

    // Flip to display
    bsp_display_flip();
    LOG_INFO("TEST", "Graphics Test Complete (Check Screen)");
}
