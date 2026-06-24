#include "engine/app.h"
#include "engine/input.h"
#include "engine/engine.h"
#include "engine/graphics/surface.h"
#include "engine/graphics/text.h"
#include "engine/graphics/font.h"
#include "engine/file.h"
#include "brd/sd_card.h"
#include "logger/logger.h"
#include "stm32h7xx_hal.h"
#include <stdio.h>
#include <string.h>

#define MAX_FILES 10
static blit_file_info_t file_list[MAX_FILES];
static int32_t file_count = 0;
static bool mounted = false;
static uint32_t bench_write_kb_s = 0;
static uint32_t bench_read_kb_s = 0;
static bool benchmarking = false;

#define BENCH_FILE "bench.dat"
#define BENCH_SIZE (512 * 1024) // 512 KB
#define CHUNK_SIZE (32 * 1024)  // 32 KB

static uint8_t bench_buf[CHUNK_SIZE];

static void run_benchmark(void) {
    benchmarking = true;
    bench_write_kb_s = 0;
    bench_read_kb_s = 0;

    LOG_INFO("STORAGE", "Starting benchmark (512KB)...");

    // Prepare buffer with dummy data
    for (int i = 0; i < CHUNK_SIZE; i++) bench_buf[i] = (uint8_t)i;

    // 1. Write Test
    blit_file_t f = blit_file_open(BENCH_FILE, BLIT_FILE_WRITE);
    if (f.fh) {
        uint32_t start = HAL_GetTick();
        for (uint32_t i = 0; i < BENCH_SIZE; i += CHUNK_SIZE) {
            if (blit_file_write(&f, i, CHUNK_SIZE, bench_buf) != CHUNK_SIZE) break;
        }
        uint32_t end = HAL_GetTick();
        uint32_t duration = end - start;
        if (duration > 0) {
            bench_write_kb_s = (BENCH_SIZE / 1024) * 1000 / duration;
        }
        blit_file_close(&f);
    }

    // 2. Read Test
    f = blit_file_open(BENCH_FILE, BLIT_FILE_READ);
    if (f.fh) {
        uint32_t start = HAL_GetTick();
        for (uint32_t i = 0; i < BENCH_SIZE; i += CHUNK_SIZE) {
            if (blit_file_read(&f, i, CHUNK_SIZE, bench_buf) != CHUNK_SIZE) break;
        }
        uint32_t end = HAL_GetTick();
        uint32_t duration = end - start;
        if (duration > 0) {
            bench_read_kb_s = (BENCH_SIZE / 1024) * 1000 / duration;
        }
        blit_file_close(&f);
    }

    // 3. Cleanup
    f_unlink(BENCH_FILE);

    LOG_INFO("STORAGE", "Benchmark complete. Write: %ld KB/s, Read: %ld KB/s", (long)bench_write_kb_s, (long)bench_read_kb_s);
    benchmarking = false;
}

static void init(void) {
    LOG_INFO("STORAGE", "Starting Storage Test init...");
    bsp_sd_card_init(); 
    file_count = blit_file_list("/", file_list, MAX_FILES);
    LOG_INFO("STORAGE", "Initial file list count: %ld", (long)file_count);
    mounted = (file_count >= 0);
}

static void update(uint32_t time) {
    (void)time;
    if (benchmarking) return;

    if (blit_buttons.pressed & BLIT_BUTTON_A) {
        LOG_INFO("STORAGE", "Refreshing SD card...");
        bsp_sd_card_init(); 
        file_count = blit_file_list("/", file_list, MAX_FILES);
        LOG_INFO("STORAGE", "Refresh file list count: %ld", (long)file_count);
        mounted = (file_count >= 0);
    }

    if (mounted && (blit_buttons.pressed & BLIT_BUTTON_X)) {
        run_benchmark();
    }
}

static void render(uint32_t time) {
    (void)time;
    char buf[128];

    blit_fb.pen = (blit_pen_t){20, 30, 20, 255};
    blit_surface_clear(&blit_fb);

    blit_fb.pen = (blit_pen_t){255, 255, 255, 255};
    blit_surface_text(&blit_fb, "STORAGE TEST (SD CARD)", &blit_minimal_font, blit_point_init(10, 10), true, BLIT_ALIGN_LEFT);

    if (!mounted) {
        blit_fb.pen = (blit_pen_t){255, 100, 100, 255};
        blit_surface_text(&blit_fb, "SD CARD NOT DETECTED!", &blit_minimal_font, blit_point_init(10, 50), true, BLIT_ALIGN_LEFT);
        
        char res_buf[32];
        sprintf(res_buf, "Result: %d", bsp_sd_card_get_last_result());
        blit_surface_text(&blit_fb, res_buf, &blit_minimal_font, blit_point_init(10, 65), true, BLIT_ALIGN_LEFT);
    } else {
        if (benchmarking) {
            blit_fb.pen = (blit_pen_t){255, 255, 0, 255};
            blit_surface_text(&blit_fb, "BENCHMARKING...", &blit_minimal_font, blit_point_init(10, 50), true, BLIT_ALIGN_LEFT);
        } else {
            blit_fb.pen = (blit_pen_t){100, 255, 100, 255};
            sprintf(buf, "MOUNTED. FILES IN ROOT: %ld", (long)file_count);
            blit_surface_text(&blit_fb, buf, &blit_minimal_font, blit_point_init(10, 30), true, BLIT_ALIGN_LEFT);

            if (bench_write_kb_s > 0) {
                sprintf(buf, "WRITE: %ld KB/s | READ: %ld KB/s", (long)bench_write_kb_s, (long)bench_read_kb_s);
                blit_fb.pen = (blit_pen_t){100, 200, 255, 255};
                blit_surface_text(&blit_fb, buf, &blit_minimal_font, blit_point_init(10, 42), true, BLIT_ALIGN_LEFT);
            }

            for (int i = 0; i < file_count; i++) {
                blit_fb.pen = file_list[i].is_dir ? (blit_pen_t){255, 255, 100, 255} : (blit_pen_t){200, 200, 200, 255};
                sprintf(buf, "%c %s (%ld bytes)", file_list[i].is_dir ? 'D' : 'F', file_list[i].name, (long)file_list[i].size);
                blit_surface_text(&blit_fb, buf, &blit_minimal_font, blit_point_init(15, 60 + (i * 12)), true, BLIT_ALIGN_LEFT);
            }

            blit_fb.pen = (blit_pen_t){150, 150, 150, 255};
            blit_surface_text(&blit_fb, "X: BENCHMARK | A: REFRESH", &blit_minimal_font, blit_point_init(10, 220), true, BLIT_ALIGN_LEFT);
        }
    }
}

const blit_app_t app_test_storage = {
    .name = "Storage Test",
    .init = init,
    .update = update,
    .render = render
};
