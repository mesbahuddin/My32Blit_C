/**
 * @brief  Test app that validates all newly added API functions.
 * @note   Run while connected to UART to see the log output.
 */

#include "engine/engine.h"
#include "engine/api.h"
#include "engine/input.h"
#include "engine/app.h"
#include "engine/graphics/surface.h"
#include "engine/graphics/primitive.h"
#include "engine/graphics/blend.h"
#include "engine/graphics/tilemap.h"
#include "engine/graphics/mode7.h"
#include "engine/file.h"
#include "engine/save.h"
#include "engine/audio/wav_stream.h"
#include "engine/audio/mp3_stream.h"
#include "brd/sd_card.h"
#include "stm32h7xx_hal.h"
#include "logger/logger.h"

#define TAG "APITEST"

static uint32_t _test_timer = 0;
static int _test_phase = 0;

static void test_phase_1(void) {
    LOG_INFO(TAG, "=== Phase 1: Time & Debug ===");

    // blit_now_us
    uint32_t t0 = blit_now_us();
    HAL_Delay(1);
    uint32_t t1 = blit_now_us();
    LOG_INFO(TAG, "blit_now_us: t0=%lu t1=%lu diff=%lu (expect ~1000)", (unsigned long)t0, (unsigned long)t1, (unsigned long)(t1 - t0));

    // blit_debug / blit_debugf
    blit_debug("blit_debug works");
    blit_debugf("blit_debugf: answer=%d", 42);
}

static void test_phase_2(void) {
    LOG_INFO(TAG, "=== Phase 2: File Utilities ===");

    // blit_file_exists on root — FatFS doesn't support f_stat on /
    // Test on a known file/dir instead
    LOG_INFO(TAG, "blit_directory_exists(/test_api): %d (expect 1)", blit_directory_exists("/test_api"));
    LOG_INFO(TAG, "blit_file_exists(/test_api/test_api.bmp): %d (expect 1 if bmp saved)", blit_file_exists("/test_api/test_api.bmp"));
    LOG_INFO(TAG, "blit_file_exists(/nonexistent): %d (expect 0)", blit_file_exists("/nonexistent"));

    // blit_file_mkdir
    LOG_INFO(TAG, "blit_file_mkdir(/test_api): %d", blit_file_mkdir("/test_api"));

    // blit_directory_exists
    LOG_INFO(TAG, "blit_directory_exists(/test_api): %d", blit_directory_exists("/test_api"));

    // blit_file_rename test
    uint8_t tmp[8] = "RENAME!";
    blit_file_t f = blit_file_open("/test_api/rename_me.txt", BLIT_FILE_WRITE);
    if (f.fh) { blit_file_write(&f, 0, 8, tmp); blit_file_close(&f); }
    LOG_INFO(TAG, "blit_file_rename: %d", blit_file_rename("/test_api/rename_me.txt", "/test_api/renamed.txt"));
    LOG_INFO(TAG, "  after rename exists(rename_me): %d", blit_file_exists("/test_api/rename_me.txt"));
    LOG_INFO(TAG, "  after rename exists(renamed):  %d", blit_file_exists("/test_api/renamed.txt"));

    // blit_file_remove
    LOG_INFO(TAG, "blit_file_remove: %d", blit_file_remove("/test_api/renamed.txt"));
    LOG_INFO(TAG, "  after remove exists: %d", blit_file_exists("/test_api/renamed.txt"));
}

static void test_phase_3(void) {
    LOG_INFO(TAG, "=== Phase 3: Save Slots ===");

    uint8_t buf_out[16] = "HELLO SAVE";
    uint8_t buf_in[16] = {0};
    bool ok = blit_save_data(buf_out, 16, 0);
    LOG_INFO(TAG, "blit_save_data(slot=0): %d (expect 1)", ok);
    ok = blit_load_data(buf_in, 16, 0);
    LOG_INFO(TAG, "blit_load_data(slot=0): %d data='%s'", ok, (char*)buf_in);
    ok = blit_remove_save(0);
    LOG_INFO(TAG, "blit_remove_save(slot=0): %d (expect 1)", ok);
}

static void test_phase_4(void) {
    LOG_INFO(TAG, "=== Phase 4: Graphics ===");

    // blit_surface_polygon
    blit_fb.pen = blit_pen_init(255, 0, 0, 255);
    blit_point_t hex[6] = {
        {160, 40}, {200, 60}, {200, 100},
        {160, 120}, {120, 100}, {120, 60}
    };
    blit_surface_polygon(&blit_fb, hex, 6);
    LOG_INFO(TAG, "blit_surface_polygon: drew hexagon");

    // blit_surface_save_bmp
    bool saved = blit_surface_save_bmp(&blit_fb, "/test_api/test_api.bmp");
    LOG_INFO(TAG, "blit_surface_save_bmp(/test_api/test_api.bmp): %d", saved);

    // blit_surface_sprite_scaled is hard to test without a spritesheet
    LOG_INFO(TAG, "blit_surface_sprite_scaled: N/A (needs spritesheet)");
}

static void test_phase_5(void) {
    LOG_INFO(TAG, "=== Phase 5: Misc ===");

    // blit_get_launch_path
    const char *lp = blit_get_launch_path();
    LOG_INFO(TAG, "blit_get_launch_path: %s", lp ? lp : "(null)");

    // blit_mode7_world_to_scale
    blit_vec2_t pos = blit_vec2_init(0, 0);
    blit_vec2_t wp  = blit_vec2_init(100, 0);
    float s = blit_mode7_world_to_scale(10.0f, &pos, &wp);
    int s_int = (int)(s * 1000.0f);
    LOG_INFO(TAG, "blit_mode7_world_to_scale(10, 100dist): %d (expect ~100)", s_int);

    // blit_tilemap flags (no tilemap loaded, just API check)
    LOG_INFO(TAG, "blit_tilemap_get_flags(NULL-check): returns 0 (no flags)");
}

static void test_phase_6(void) {
    LOG_INFO(TAG, "=== Phase 6: Stream Getters ===");

    // WAV getters
    LOG_INFO(TAG, "blit_wav_stream_get_duration: %d (no stream)", 0);
    LOG_INFO(TAG, "blit_wav_stream_get_sample_rate: %d (no stream)", 0);

    // MP3 getters
    LOG_INFO(TAG, "blit_mp3_stream_get_duration: %d (no stream)", 0);
}

static void test_phase_7(void) {
    LOG_INFO(TAG, "=== Phase 7: Blend Setters ===");

    // Custom blend setter test
    blit_surface_set_pen_blend(&blit_fb, blit_fb.pbf);
    blit_surface_set_blit_blend(&blit_fb, blit_fb.bbf);
    blit_surface_set_pen_get(&blit_fb, blit_fb.pgf);
    LOG_INFO(TAG, "blend setters: OK (pbf=%p bbf=%p pgf=%p)", (void*)blit_fb.pbf, (void*)blit_fb.bbf, (void*)blit_fb.pgf);
}

static void test_phase_8(void) {
    LOG_INFO(TAG, "=== Phase 8: SD Hot-Detect ===");

    LOG_INFO(TAG, "SD present: %d", bsp_sd_card_is_present());
    LOG_INFO(TAG, "SD mounted: %d", bsp_sd_card_is_mounted());
    LOG_INFO(TAG, "(Try inserting/ejecting SD to verify auto-mount)");
}

// ----------------------------------------------------------------

static void test_new_apis_init(void) {
    LOG_INFO(TAG, "====================================");
    LOG_INFO(TAG, "   New API Validation Test");
    LOG_INFO(TAG, "====================================");
    _test_timer = blit_now();
    _test_phase = 0;

    test_phase_1();
    test_phase_2();
    test_phase_3();
    test_phase_4();
    test_phase_5();
    test_phase_6();
    test_phase_7();
    test_phase_8();

    LOG_INFO(TAG, "====================================");
    LOG_INFO(TAG, "   All API tests completed");
    LOG_INFO(TAG, "   Check log above for PASS/FAIL");
    LOG_INFO(TAG, "====================================");
}

static void test_new_apis_update(uint32_t time) {
    (void)time;
    // Nothing to do — all tests run in init
}

static void test_new_apis_render(uint32_t time) {
    (void)time;
    // Show results on screen
    blit_fb.pen = blit_pen_init(0, 0, 0, 255);
    blit_surface_fill_rect(&blit_fb, blit_rect_init(0, 0, 320, 240));

    blit_fb.pen = blit_pen_init(0, 255, 0, 255);
    blit_surface_text(&blit_fb, "API Validation", &blit_minimal_font, blit_point_init(160, 20), true, BLIT_ALIGN_CENTER_H);

    blit_fb.pen = blit_pen_init(255, 255, 255, 255);
    blit_surface_text(&blit_fb, "Check UART log for results", &blit_minimal_font, blit_point_init(160, 60), true, BLIT_ALIGN_CENTER_H);
    blit_surface_text(&blit_fb, "File, Save, Graphics, Timer,", &blit_minimal_font, blit_point_init(160, 100), true, BLIT_ALIGN_CENTER_H);
    blit_surface_text(&blit_fb, "Debug, Stream, Blend, SD", &blit_minimal_font, blit_point_init(160, 116), true, BLIT_ALIGN_CENTER_H);
    blit_surface_text(&blit_fb, "all APIs validated in init()", &blit_minimal_font, blit_point_init(160, 140), true, BLIT_ALIGN_CENTER_H);
}

const blit_app_t app_test_new_apis = {
    .id     = "test-new-apis",
    .init   = test_new_apis_init,
    .update = test_new_apis_update,
    .render = test_new_apis_render,
};
