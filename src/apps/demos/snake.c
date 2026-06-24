/**
 * @file    snake.c
 * @brief   Classic Snake game for 32Blit C engine.
 * @details Implements a smooth-scrolling Snake game with:
 *          - High score persistence via SD card.
 *          - Linear interpolation for smooth 60FPS movement between grid updates.
 *          - Audio feedback for eating and death events.
 *          - Visual styling matching the reference C++ project.
 * 
 * @author  Antigravity
 * @date    2026-04-24
 */

#include "engine/app_manager.h"
#include "engine/graphics/surface.h"
#include "engine/graphics/font.h"
#include "engine/graphics/text.h"
#include "engine/graphics/primitive.h"
#include "engine/audio/audio.h"
#include "engine/input.h"
#include "engine/file.h"
#include "engine/engine.h"
#include "logger/logger.h"
#include "stm32h7xx_hal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

/* --- Game Constants --- */
#define GRID_SIZE        12   ///< Size of one grid cell in pixels
#define MAX_SNAKE_LENGTH 200  ///< Maximum body segments
#define SCORE_FILE       "snake.scr" ///< File used to persist high scores
#define UPDATE_INTERVAL  200  ///< Logic update interval in milliseconds

/** @brief 2D Point structure for grid coordinates */
typedef struct {
    int16_t x, y;
} point_t;

/* --- Color Palette (Matching Reference) --- */
static const blit_pen_t PEN_SNAKE         = {0xff, 0x81, 0x53, 255};
static const blit_pen_t PEN_SNAKE_SHADOW  = {0xb5, 0x5f, 0x3c, 255};
static const blit_pen_t PEN_FOOD          = {0x88, 0xd3, 0x5e, 255};
static const blit_pen_t PEN_FOOD_SHADOW   = {0x5d, 0x8c, 0x3d, 255};
static const blit_pen_t PEN_BG_GRID       = {0x61, 0x49, 0x7e, 255};
static const blit_pen_t PEN_DIALOG        = {0x61, 0x49, 0x7e, 255};
static const blit_pen_t PEN_DIALOG_SHADOW = {0x44, 0x34, 0x54, 255};

/* --- Global State --- */
static point_t snake[MAX_SNAKE_LENGTH];       ///< Current grid positions of snake body
static point_t prev_snake[MAX_SNAKE_LENGTH];  ///< Snapshots of positions from last update (for interpolation)
static uint16_t snake_len = 1;                ///< Current length of the snake
static point_t dir = {1, 0};                  ///< Current active movement direction
static point_t next_dir = {1, 0};             ///< Direction queued for next update
static point_t food;                          ///< Current food position
static uint32_t score = 0;                    ///< Current session score
static uint32_t high_score = 0;               ///< Global high score loaded from file
static enum { STATE_PLAYING, STATE_GAME_OVER } state = STATE_GAME_OVER;
static uint32_t last_update = 0;              ///< Last logic update timestamp

/**
 * @brief  Finds a random valid grid position for food.
 */
static void spawn_food(void) {
    bool valid;
    do {
        valid = true;
        food.x = (rand() % (320 / GRID_SIZE)) * GRID_SIZE;
        food.y = (rand() % (240 / GRID_SIZE)) * GRID_SIZE;
        // Ensure food doesn't spawn inside the snake body
        for (int i = 0; i < snake_len; i++) {
            if (food.x == snake[i].x && food.y == snake[i].y) {
                valid = false;
                break;
            }
        }
    } while (!valid);
}

/**
 * @brief  Loads high score from SD card.
 */
static void load_high_score(void) {
    blit_file_t f = blit_file_open(SCORE_FILE, BLIT_FILE_READ);
    if (f.fh) {
        blit_file_read(&f, 0, sizeof(high_score), &high_score);
        blit_file_close(&f);
    }
}

/**
 * @brief  Saves current high score to SD card.
 */
static void save_high_score(void) {
    blit_file_t f = blit_file_open(SCORE_FILE, BLIT_FILE_WRITE);
    if (f.fh) {
        blit_file_write(&f, 0, sizeof(high_score), &high_score);
        blit_file_close(&f);
    }
}

/**
 * @brief  Plays a short triangle-wave beep when food is eaten.
 */
static void play_sound_eat(void) {
    blit_audio_channel_t *ch = &blit_channels[0];
    ch->waveforms = BLIT_WAVEFORM_TRIANGLE;
    ch->frequency = 880;
    ch->volume = 0x3000;
    ch->attack_ms = 5;
    ch->decay_ms = 40;
    ch->sustain = 0;
    ch->release_ms = 0;
    ch->adsr_phase = BLIT_ADSR_ATTACK;
}

/**
 * @brief  Plays a noisy explosion sound on game over.
 */
static void play_sound_death(void) {
    blit_audio_channel_t *ch = &blit_channels[1];
    ch->waveforms = BLIT_WAVEFORM_NOISE;
    ch->frequency = 220;
    ch->volume = 0x5000;
    ch->attack_ms = 10;
    ch->decay_ms = 250;
    ch->sustain = 0;
    ch->release_ms = 0;
    ch->adsr_phase = BLIT_ADSR_ATTACK;
}

/**
 * @brief  Resets game state for a new round.
 */
static void reset_game(void) {
    snake_len = 1;
    snake[0] = (point_t){GRID_SIZE * 5, GRID_SIZE * 5};
    memcpy(prev_snake, snake, sizeof(point_t));
    dir = (point_t){1, 0};
    next_dir = (point_t){1, 0};
    score = 0;
    spawn_food();
    state = STATE_PLAYING;
    last_update = HAL_GetTick();
}

/**
 * @brief  Periodic update of game logic.
 * @param  time Current system tick count.
 */
static void update(uint32_t time) {
    if (state == STATE_GAME_OVER) {
        if (blit_buttons.pressed & (BLIT_BUTTON_A | BLIT_BUTTON_X)) {
            reset_game();
        }
        return;
    }

    /* 1. Input Handling (Prevent 180-degree suicide turns) */
    if ((blit_buttons.pressed & BLIT_BUTTON_DPAD_UP) && dir.y == 0)    next_dir = (point_t){0, -1};
    if ((blit_buttons.pressed & BLIT_BUTTON_DPAD_DOWN) && dir.y == 0)  next_dir = (point_t){0, 1};
    if ((blit_buttons.pressed & BLIT_BUTTON_DPAD_LEFT) && dir.x == 0)  next_dir = (point_t){-1, 0};
    if ((blit_buttons.pressed & BLIT_BUTTON_DPAD_RIGHT) && dir.x == 0) next_dir = (point_t){1, 0};

    /* 2. Logic Update Interval */
    if (time - last_update >= UPDATE_INTERVAL) {
        last_update = time;
        dir = next_dir;

        // Save current state as previous to allow smooth visual interpolation
        memcpy(prev_snake, snake, sizeof(point_t) * snake_len);

        point_t head = {snake[0].x + dir.x * GRID_SIZE, snake[0].y + dir.y * GRID_SIZE};

        // Screen Wrapping Logic
        if (head.x < 0) head.x = 320 - GRID_SIZE;
        if (head.x >= 320) head.x = 0;
        if (head.y < 0) head.y = 240 - GRID_SIZE;
        if (head.y >= 240) head.y = 0;

        // Self-collision Check
        for (int i = 1; i < snake_len; i++) {
            if (head.x == snake[i].x && head.y == snake[i].y) {
                state = STATE_GAME_OVER;
                play_sound_death();
                if (score > high_score) {
                    high_score = score;
                    save_high_score();
                }
                return;
            }
        }

        // Food Collision Check
        bool ate = (head.x == food.x && head.y == food.y);

        if (ate) {
            score++;
            play_sound_eat();
            if (snake_len < MAX_SNAKE_LENGTH) {
                // Grow the snake
                memmove(&snake[1], &snake[0], snake_len * sizeof(point_t));
                prev_snake[snake_len] = prev_snake[snake_len - 1];
                snake_len++;
            }
            spawn_food();
        } else {
            // Standard move (shift body)
            memmove(&snake[1], &snake[0], (snake_len - 1) * sizeof(point_t));
        }
        snake[0] = head;
    }
}

/**
 * @brief  Draws a background grid pattern.
 */
static void draw_grid(void) {
    blit_fb.pen = PEN_BG_GRID;
    for (int x = 0; x < 320; x += GRID_SIZE) {
        for (int y = 0; y < 240; y += GRID_SIZE) {
            blit_surface_pixel(&blit_fb, blit_point_init(x, y));
        }
    }
}

/**
 * @brief  Main render loop (60FPS).
 * @param  time Current system tick count.
 */
static void render(uint32_t time) {
    // 1. Clear Screen & Draw Grid
    blit_fb.pen = (blit_pen_t){0, 0, 0, 255};
    blit_surface_clear(&blit_fb);
    draw_grid();

    // 2. Calculate Interpolation Factor (0.0 to 1.0)
    // This allows the snake to move smoothly across the screen even though 
    // logic only updates every 200ms.
    float t = (float)(time - last_update) / (float)UPDATE_INTERVAL;
    if (t > 1.0f) t = 1.0f;

    // 3. Draw Food
    blit_fb.pen = PEN_FOOD_SHADOW;
    blit_surface_fill_rect(&blit_fb, blit_rect_init(food.x + 2, food.y + 2, GRID_SIZE, GRID_SIZE));
    blit_fb.pen = PEN_FOOD;
    blit_surface_fill_rect(&blit_fb, blit_rect_init(food.x, food.y, GRID_SIZE, GRID_SIZE));

    // 4. Draw Snake Body with Interpolation
    for (int i = 0; i < snake_len; i++) {
        float x = (float)prev_snake[i].x;
        float y = (float)prev_snake[i].y;
        float dx = (float)snake[i].x - x;
        float dy = (float)snake[i].y - y;

        // Handle interpolation across screen-wrapping edges
        if (fabsf(dx) > GRID_SIZE) dx = (dx > 0) ? (dx - 320) : (dx + 320);
        if (fabsf(dy) > GRID_SIZE) dy = (dy > 0) ? (dy - 240) : (dy + 240);

        float draw_x = x + dx * t;
        float draw_y = y + dy * t;

        // Clamp coordinates for safety
        if (draw_x < 0) draw_x += 320;
        if (draw_x >= 320) draw_x -= 320;
        if (draw_y < 0) draw_y += 240;
        if (draw_y >= 240) draw_y -= 240;

        // Draw shadow then segment
        blit_fb.pen = PEN_SNAKE_SHADOW;
        blit_surface_fill_rect(&blit_fb, blit_rect_init((int)draw_x + 2, (int)draw_y + 2, GRID_SIZE, GRID_SIZE));
        blit_fb.pen = PEN_SNAKE;
        blit_surface_fill_rect(&blit_fb, blit_rect_init((int)draw_x, (int)draw_y, GRID_SIZE, GRID_SIZE));
    }

    // 5. Draw HUD
    char buf[32];
    sprintf(buf, "Score: %u", (unsigned)score);
    blit_fb.pen = (blit_pen_t){255, 255, 255, 255};
    blit_surface_text(&blit_fb, buf, &blit_minimal_font, blit_point_init(5, 5), true, BLIT_ALIGN_LEFT);

    // 6. Draw Game Over Dialog
    if (state == STATE_GAME_OVER) {
        int dialog_w = 260;
        int bx = (320 - dialog_w) / 2;
        blit_fb.pen = PEN_DIALOG_SHADOW;
        blit_surface_fill_rect(&blit_fb, blit_rect_init(bx + 3, 43, dialog_w, 160));
        blit_fb.pen = PEN_DIALOG;
        blit_surface_fill_rect(&blit_fb, blit_rect_init(bx, 40, dialog_w, 160));

        blit_fb.pen = (blit_pen_t){255, 255, 255, 255};
        blit_surface_text(&blit_fb, "GAME OVER", &blit_minimal_font, blit_point_init(160, 90), true, BLIT_ALIGN_CENTER_CENTER);
        sprintf(buf, "Score: %u", (unsigned)score);
        blit_surface_text(&blit_fb, buf, &blit_minimal_font, blit_point_init(160, 110), true, BLIT_ALIGN_CENTER_CENTER);
        blit_surface_text(&blit_fb, "Press A to Restart", &blit_minimal_font, blit_point_init(160, 140), true, BLIT_ALIGN_CENTER_CENTER);
    }
}

/**
 * @brief  Initialize the snake application.
 */
static void init(void) {
    load_high_score();
    state = STATE_GAME_OVER;
}

/** @brief Exported app interface */
const blit_app_t app_snake = {
    .name = "Snake Game",
    .init = init,
    .update = update,
    .render = render
};
