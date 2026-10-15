#include "menu_system.h"
#include "menu.h"
#include "input.h"
#include "power.h"
#include "audio/audio.h"
#include "brd/backlight.h"
#include "brd/input.h"
#include "brd/bq24295.h"
#include "brd/display.h"
#include "graphics/primitive.h"
#include "graphics/text.h"
#include "graphics/font.h"
#include "graphics/surface.h"
#include "engine.h"
#include "app_manager.h"
#include "blit_executable.h"
#include "stm32h7xx_hal.h"
#include "ff.h"
#include <stdio.h>
#include <string.h>
#include "logger/logger.h"

#define COL_BG      20,20,28,200
#define COL_BAR_BG  40,45,55,255
#define COL_BAR_FG  0,150,220,255
#define COL_HEADER  0,100,200,220
#define COL_TEXT    220,220,240,255
#define COL_DIM     130,130,150,255
#define COL_ACCENT  255,220,80,255
#define BAR_W    75
#define BAR_H    14
#define PAD_X    12

/* Full 256-entry app palette snapshot (saved when the menu opens in palette
 * mode). The menu only uses the first 12 indices, but the screenshot needs
 * the app's real palette to convert L8 indices -> RGB, and the menu must
 * restore the whole palette on close. */
static blit_pen_t menu_saved_colours[256];
static const blit_pen_t menu_colours[] = {
    {0, 0, 0, 0},             // 0
    {30, 30, 50, 200},        // 1: COL_BG
    {220, 220, 240, 255},     // 2: COL_TEXT
    {40, 45, 55, 255},        // 3: COL_BAR_BG
    {0, 150, 220, 255},       // 4: COL_BAR_FG
    {0, 100, 200, 220},       // 5: COL_HEADER
    {130, 130, 150, 255},     // 6: COL_DIM
    {255, 220, 80, 255},      // 7: COL_ACCENT
    {255, 128, 0, 255},       // 8: battery unknown / warning
    {0, 255, 0, 255},         // 9: battery ok
    {255, 0, 0, 255},         // 10: battery critical
    {100, 100, 255, 255}      // 11: battery charging
};

static inline blit_pen_t get_menu_pen(const blit_surface_t *fb, int index) {
    if (fb->format == BLIT_FORMAT_P) {
        return blit_pen_init(0, 0, 0, index);
    } else {
        return menu_colours[index];
    }
}

enum { PG_MAIN, PG_BATTERY, PG_ABOUT, PG_STICK_CENTER };
static int page = PG_MAIN;
static bool menu_active = false;
static int selected = 0;
static int volume_val = 100;
static int brightness_val = 255;
float blit_menu_backlight_limit(void) { return (float)brightness_val / 255.0f; }
static uint32_t repeat_timer = 0;
static const char *center_status = "Release stick; A:Save";

// --- Helpers ---
static const char *charge_str(void) {
    switch(bsp_battery_charger_get_status()) {
        case BATTERY_CHARGE_PRE_CHARGING: return "Pre Charging";
        case BATTERY_CHARGE_FAST_CHARGING: return "Fast Charging";
        case BATTERY_CHARGE_COMPLETE: return "Complete";
        default: return "Not Charging";
    }
}

static const char *vbus_str(void) {
    switch(bsp_battery_charger_get_vbus()) {
        case BATTERY_VBUS_USB_HOST: return "USB Host";
        case BATTERY_VBUS_ADAPTER: return "Adapter";
        case BATTERY_VBUS_OTG: return "OTG";
        default: return "Unknown";
    }
}

static void take_screenshot(void) {
    bool is_palette = (blit_fb.format == BLIT_FORMAT_P);

    // The menu overwrote palette entries 0..11 with menu colours when it
    // opened. Snapshot the current (menu) palette so we can restore it after,
    // then restore the app's real palette so the re-rendered frame and the
    // L8->RGB conversion both use the app's colours.
    uint8_t menu_pal_save[12 * 4];
    memcpy(menu_pal_save, bsp_display_get_palette(), sizeof(menu_pal_save));
    if (is_palette) {
        bsp_display_set_palette((const uint8_t *)menu_saved_colours, 256);
        /* The app's index-0 clear is a no-op (P-format pen blend treats
         * pen->a == transparent_index == 0 as transparent), so the menu's
         * overlay pixels are still in the framebuffer. Erase them so the
         * re-rendered app frame is captured cleanly. */
        memset(bsp_display_get_framebuffer(), 0, blit_fb.bounds.w * blit_fb.bounds.h);
    }

    // Re-render the active app (without overlay menu) to the framebuffer first
    const blit_app_t *app = blit_app_manager_get_app();
    if (app && app->render) {
        app->render(HAL_GetTick());
    }

    // Get current framebuffer
    int w = blit_fb.bounds.w;
    int h = blit_fb.bounds.h;
    uint8_t *fb = bsp_display_get_framebuffer();

    // Palette source for L8 -> RGB. We restored the app's full palette before
    // re-rendering, so bsp_display_get_palette() now reflects the app's real
    // colours (and is freshest if the app updated its palette during render).
    const uint8_t *pal = is_palette ? bsp_display_get_palette() : NULL;

    // Open file on SD
    FIL f;
    char path[32];
    FRESULT fr = FR_OK;
    int n;
    for(n = 0; n < 100; n++) {
        snprintf(path, sizeof(path), "/games/shot%02d.bmp", n);
        fr = f_open(&f, path, FA_CREATE_NEW | FA_WRITE);
        if(fr == FR_OK) break;
    }
    if(fr != FR_OK) {
        LOG_ERROR("MENU", "Screenshot failed to create file (error %d)", fr);
        return;
    }

    // Write 24-bit BMP header
    uint32_t row_size = (w * 3 + 3) & ~3;
    uint32_t data_size = row_size * h;
    uint32_t file_size = 14 + 40 + data_size;
    uint8_t hdr[14] = {'B','M', 0,0,0,0, 0,0, 0,0, 54,0,0,0};
    uint8_t info[40] = {40,0,0,0, 0,0,0,0, 0,0,0,0, 1,0, 24,0, 0,0,0,0, 0,0,0,0, 0,0,0,0, 0,0,0,0, 0,0,0,0, 0,0,0,0};
    memcpy(hdr+2, &file_size, 4); memcpy(info+4, &w, 4); memcpy(info+8, &h, 4);
    UINT bw; 
    
    f_write(&f, hdr, 14, &bw);
    f_write(&f, info, 40, &bw);

    // Convert to BGR888 (BMP format), bottom-up.
    // Palette (L8) mode: framebuffer holds palette indices -> look up RGB.
    // RGB565 mode: framebuffer holds 16-bit pixels directly.
    for(int y = h-1; y >= 0; y--) {
        uint8_t row[320*3+3] = {0};
        for(int x = 0; x < w; x++) {
            if (is_palette) {
                uint8_t idx = fb[y * w + x];
                row[x*3+0] = pal[idx * 4 + 2];       // B
                row[x*3+1] = pal[idx * 4 + 1];       // G
                row[x*3+2] = pal[idx * 4 + 0];       // R
            } else {
                uint16_t p = ((uint16_t*)fb)[y * w + x];
                row[x*3+0] = (p & 0x1F) << 3;       // B
                row[x*3+1] = ((p>>5) & 0x3F) << 2;   // G
                row[x*3+2] = ((p>>11) & 0x1F) << 3;  // R
            }
        }
        f_write(&f, row, row_size, &bw);
    }
    
    f_close(&f);

    // Restore the menu palette so the overlay keeps its colours
    if (is_palette) {
        bsp_display_set_palette(menu_pal_save, 12);
    }

    LOG_INFO("MENU", "Saved screenshot to %s", path);
}

void blit_menu_system_init(void) { menu_active = false; }
void blit_menu_system_toggle(void) {
    if (menu_active) {
        menu_active = false;
        if (blit_fb.format == BLIT_FORMAT_P) {
            /* Restore the full app palette (menu only uses indices 0..11) */
            bsp_display_set_palette((const uint8_t *)menu_saved_colours, 256);
            /* The app's own clear may be a no-op for palette index 0
             * (P-format pen blend treats pen->a == transparent_index == 0
             * as "transparent"), so the menu overlay pixels would otherwise
             * linger in the framebuffer and get mixed with the game. Erase
             * them explicitly so the app's next render starts clean. */
            memset(bsp_display_get_framebuffer(), 0, blit_fb.bounds.w * blit_fb.bounds.h);
        }
    } else {
        menu_active = true;
        page = PG_MAIN;
        selected = 0;
        if (blit_fb.format == BLIT_FORMAT_P) {
            const uint8_t *active_palette = bsp_display_get_palette();
            memcpy(menu_saved_colours, active_palette, 256 * 4);
            bsp_display_set_palette((const uint8_t *)menu_colours, 12);
        }
    }
}
bool blit_menu_system_is_active(void) { return menu_active; }

static void draw_slider_bar(blit_surface_t *fb, int x, int y, int bw, int bh, float val, const char *label) {
    blit_pen_t bg = get_menu_pen(fb, 3); blit_pen_t fg = get_menu_pen(fb, 4); blit_pen_t txt = get_menu_pen(fb, 2);
    fb->pen = bg; blit_surface_fill_rect(fb, blit_rect_init(x, y, bw, bh));
    if(val > 0.01f) { fb->pen = fg; blit_surface_fill_rect(fb, blit_rect_init(x, y, (int)(bw * val), bh)); }
    if(label) { fb->pen = txt; blit_surface_text(fb, label, &blit_minimal_font, blit_point_init(x + bw + 4, y + 1), true, BLIT_ALIGN_LEFT); }
}

void blit_menu_system_update(void) {
    if(!menu_active) return;
    
    static uint32_t last_logged_buttons = 0xFFFFFFFF;
    if (blit_input.buttons.state != last_logged_buttons) {
        last_logged_buttons = blit_input.buttons.state;
        LOG_INFO("MENU", "State: 0x%08lX, Pressed: 0x%08lX", blit_input.buttons.state, blit_input.buttons.pressed);
    }

    if(blit_buttons_pressed(BLIT_BUTTON_B)) {
        if(page != PG_MAIN) { page = PG_MAIN; selected = 0; return; }
        blit_menu_system_toggle(); return;
    }
    if(page == PG_STICK_CENTER) {
        if(blit_buttons_released(BLIT_BUTTON_A)) {
            center_status = bsp_input_capture_center() ? "Saved. B:Back" : "Save failed. A:Retry";
        }
        return;
    }
    if(page != PG_MAIN) return; // info pages don't update

    if(blit_buttons_pressed(BLIT_BUTTON_DPAD_UP)) { if(selected > 0) selected--; else selected = 8; }
    if(blit_buttons_pressed(BLIT_BUTTON_DPAD_DOWN)) { if(selected < 8) selected++; else selected = 0; }

    bool repeat = false;
    if(selected < 2) {
        if(blit_buttons_state(BLIT_BUTTON_DPAD_LEFT) || blit_buttons_state(BLIT_BUTTON_DPAD_RIGHT)) {
            repeat_timer++; if(repeat_timer == 1 || (repeat_timer >= 20 && repeat_timer % 5 == 0)) repeat = true;
        } else { repeat_timer = 0; }
    }
    if(selected == 0 && repeat) {
        if(blit_buttons_state(BLIT_BUTTON_DPAD_LEFT) && volume_val > 0) volume_val--;
        if(blit_buttons_state(BLIT_BUTTON_DPAD_RIGHT) && volume_val < 100) volume_val++;
        blit_audio_set_volume((float)volume_val / 100.0f);
    }
    if(selected == 1 && repeat) {
        if(blit_buttons_state(BLIT_BUTTON_DPAD_LEFT) && brightness_val > 0) brightness_val--;
        if(blit_buttons_state(BLIT_BUTTON_DPAD_RIGHT) && brightness_val < 255) brightness_val++;
        bsp_backlight_set((uint8_t)brightness_val);
    }
    if(selected == 2 && (blit_buttons_released(BLIT_BUTTON_A) || blit_buttons_pressed(BLIT_BUTTON_DPAD_LEFT) || blit_buttons_pressed(BLIT_BUTTON_DPAD_RIGHT))) {
        blit_input_joystick_dpad_decoupled = !blit_input_joystick_dpad_decoupled;
        if (!bsp_input_save_calibration()) {
            blit_input_joystick_dpad_decoupled = !blit_input_joystick_dpad_decoupled;
            LOG_ERROR("MENU", "Could not save input setting");
        }
    }
    if(selected == 8 && blit_buttons_released(BLIT_BUTTON_A)) {
        page = PG_STICK_CENTER;
        center_status = "Release stick; A:Save";
        return;
    }
    if(selected == 4 && blit_buttons_released(BLIT_BUTTON_A)) { page = PG_BATTERY; return; }
    if(selected == 5 && blit_buttons_released(BLIT_BUTTON_A)) { page = PG_ABOUT; return; }
    if(selected == 6 && blit_buttons_released(BLIT_BUTTON_A)) { blit_power_off_request(); return; }
    if(selected == 7 && blit_buttons_released(BLIT_BUTTON_A)) { blit_app_manager_prepare_exit(); HAL_Delay(50); NVIC_SystemReset(); }
    if(selected == 3 && blit_buttons_released(BLIT_BUTTON_A)) { take_screenshot(); }
}

void blit_menu_system_render(blit_surface_t *fb) {
    if(!menu_active || !fb) return;
    int w = fb->bounds.w, h = fb->bounds.h;

    // Scale coordinates relative to 320x240 baseline
    #define SCALE_X(v) ((v) * w / 320)
    #define SCALE_Y(v) ((v) * h / 240)

    int bw = (w < 200) ? 30 : SCALE_X(BAR_W);
    int hh = SCALE_Y(24); // header height
    int pad_x = SCALE_X(PAD_X);
    int head_y = SCALE_Y(6);
    int sub_y = SCALE_Y(40);
    int line_h = SCALE_Y(16);

    blit_pen_t bg = get_menu_pen(fb, 1); fb->pen = bg; blit_surface_fill_rect(fb, blit_rect_init(0, 0, w, h));
    blit_pen_t hdr = get_menu_pen(fb, 5); fb->pen = hdr; blit_surface_fill_rect(fb, blit_rect_init(0, 0, w, hh));
    blit_pen_t txt = get_menu_pen(fb, 2); fb->pen = txt; blit_pen_t dim = get_menu_pen(fb, 6);

    if(page == PG_STICK_CENTER) {
        fb->pen = txt;
        blit_surface_text(fb, "Stick Center", &blit_minimal_font, blit_point_init(pad_x, head_y), true, BLIT_ALIGN_LEFT);
        blit_surface_text(fb, center_status, &blit_minimal_font, blit_point_init(pad_x, sub_y), true, BLIT_ALIGN_LEFT);
        char axes[48];
        snprintf(axes, sizeof(axes), "X:%d%%  Y:%d%%", (int)(blit_joystick.x * 100), (int)(blit_joystick.y * 100));
        blit_surface_text(fb, axes, &blit_minimal_font, blit_point_init(pad_x, sub_y + line_h * 2), true, BLIT_ALIGN_LEFT);
        blit_surface_text(fb, "B:Back", &blit_minimal_font, blit_point_init(pad_x, h - 10), true, BLIT_ALIGN_LEFT);
        return;
    }

    // --- SUBPAGE: Battery Info ---
    if(page == PG_BATTERY) {
        fb->pen = txt; blit_surface_text(fb, "Battery Info", &blit_minimal_font, blit_point_init(pad_x, head_y), true, BLIT_ALIGN_LEFT);
        char buf[64];
        int mv = (int)(bsp_battery_get_voltage() * 1000.0f);
        snprintf(buf, sizeof(buf), "Voltage: %d mV  %d%%", mv, bsp_battery_get_percentage());
        fb->pen = txt; blit_surface_text(fb, buf, &blit_minimal_font, blit_point_init(pad_x, sub_y), true, BLIT_ALIGN_LEFT); sub_y += line_h;
        fb->pen = dim; blit_surface_text(fb, "Status:", &blit_minimal_font, blit_point_init(pad_x, sub_y), true, BLIT_ALIGN_LEFT); sub_y += line_h;
        fb->pen = txt; blit_surface_text(fb, charge_str(), &blit_minimal_font, blit_point_init(pad_x, sub_y), true, BLIT_ALIGN_LEFT); sub_y += line_h;
        fb->pen = dim; blit_surface_text(fb, "VBUS:", &blit_minimal_font, blit_point_init(pad_x, sub_y), true, BLIT_ALIGN_LEFT); sub_y += line_h;
        fb->pen = txt; blit_surface_text(fb, vbus_str(), &blit_minimal_font, blit_point_init(pad_x, sub_y), true, BLIT_ALIGN_LEFT); sub_y += line_h;
        fb->pen = dim; blit_surface_text(fb, "B:Back", &blit_minimal_font, blit_point_init(pad_x, h - 10), true, BLIT_ALIGN_LEFT);
        return;
    }

    // --- SUBPAGE: About ---
    if(page == PG_ABOUT) {
        fb->pen = txt; blit_surface_text(fb, "About 32Blit", &blit_minimal_font, blit_point_init(pad_x, head_y), true, BLIT_ALIGN_LEFT);
        char buf[64];
        snprintf(buf, sizeof(buf), "Firmware v%d.%d", BLIT_API_VERSION_MAJOR, BLIT_API_VERSION_MINOR); fb->pen = txt; blit_surface_text(fb, buf, &blit_minimal_font, blit_point_init(pad_x, sub_y), true, BLIT_ALIGN_LEFT); sub_y += line_h;
        fb->pen = dim; blit_surface_text(fb, __DATE__, &blit_minimal_font, blit_point_init(pad_x, sub_y), true, BLIT_ALIGN_LEFT); sub_y += line_h;
        fb->pen = dim; blit_surface_text(fb, "Device: STM32H750", &blit_minimal_font, blit_point_init(pad_x, sub_y), true, BLIT_ALIGN_LEFT); sub_y += line_h;
        FATFS *fs = NULL; DWORD fre = 0; char sdbuf[48];
        f_getfree("", &fre, &fs);
        if(fs) {
            uint32_t total = ((fs->n_fatent - 2) * fs->csize) / 2048;
            uint32_t free_mb = (fre * fs->csize) / 2048;
            snprintf(sdbuf, sizeof(sdbuf), "SD: %lu/%lu MB free", free_mb, total);
        } else snprintf(sdbuf, sizeof(sdbuf), "SD: No card");
        fb->pen = txt; blit_surface_text(fb, sdbuf, &blit_minimal_font, blit_point_init(pad_x, sub_y), true, BLIT_ALIGN_LEFT); sub_y += line_h;
        fb->pen = dim; blit_surface_text(fb, "B:Back", &blit_minimal_font, blit_point_init(pad_x, h - 10), true, BLIT_ALIGN_LEFT);
        return;
    }

    // --- MAIN PAGE ---
    fb->pen = txt; blit_surface_text(fb, "System Menu", &blit_minimal_font, blit_point_init(pad_x, head_y), true, BLIT_ALIGN_LEFT);
    char bat_buf[16];
    int mv = (int)(bsp_battery_get_voltage() * 1000.0f);
    snprintf(bat_buf, sizeof(bat_buf), "%d%% %dmV", bsp_battery_get_percentage(), mv);
    fb->pen = txt; blit_surface_text(fb, bat_buf, &blit_minimal_font, blit_point_init(w - pad_x, head_y), true, BLIT_ALIGN_RIGHT);

    const char *labels[9] = {"Volume", "Brightness", "Joy/DPAD Link", "Screenshot", "Battery Info", "About", "Power Off", "Exit to Launcher", "Stick Center"};
    int item_h = SCALE_Y(18);
    int item_spacing = item_h + SCALE_Y(2);
    int y = SCALE_Y(32);
    int text_y_offset = SCALE_Y(4);
    int bar_y_offset = SCALE_Y(4);
    int bar_h = SCALE_Y(10);
    int bar_gap = SCALE_X(28);

    for(int i = 0; i < 9; i++) {
        if(i == selected) { blit_pen_t sel = get_menu_pen(fb, 5); fb->pen = sel; blit_surface_fill_rect(fb, blit_rect_init(pad_x, y, w - pad_x * 2, item_h)); fb->pen = txt; }
        else { fb->pen = dim; }
        blit_surface_text(fb, labels[i], &blit_minimal_font, blit_point_init(pad_x + 4, y + text_y_offset), true, BLIT_ALIGN_LEFT);
        if(i == 0) { char p[16]; snprintf(p, sizeof(p), "%d%%", volume_val); draw_slider_bar(fb, w - pad_x - bw - bar_gap, y + bar_y_offset, bw, bar_h, (float)volume_val / 100.0f, p); }
        else if(i == 1) { char p[16]; snprintf(p, sizeof(p), "%d%%", brightness_val * 100 / 255); draw_slider_bar(fb, w - pad_x - bw - bar_gap, y + bar_y_offset, bw, bar_h, (float)brightness_val / 255.0f, p); }
        else if(i == 2) {
            fb->pen = txt;
            blit_surface_text(fb, blit_input_joystick_dpad_decoupled ? "OFF" : "ON", &blit_minimal_font, blit_point_init(w - pad_x, y + text_y_offset), true, BLIT_ALIGN_RIGHT);
        }
        else if(i >= 3) { fb->pen = txt; blit_surface_text(fb, "Press A", &blit_minimal_font, blit_point_init(w - pad_x, y + text_y_offset), true, BLIT_ALIGN_RIGHT); }
        y += item_spacing;
    }
    snprintf(bat_buf, sizeof(bat_buf), "v%d.%d  B:Back", BLIT_API_VERSION_MAJOR, BLIT_API_VERSION_MINOR);
    fb->pen = dim; blit_surface_text(fb, bat_buf, &blit_minimal_font, blit_point_init(w / 2, h - 10), true, BLIT_ALIGN_CENTER_H);
}
