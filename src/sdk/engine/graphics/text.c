#include "text.h"
#include <string.h>
#include <stddef.h>

static uint8_t get_char_width(const blit_font_t *font, char c, bool variable) {
    if (!variable)
        return font->char_w;

    uint8_t chr_idx = c & 0x7F;
    chr_idx = chr_idx < ' ' ? 0 : chr_idx - ' ';

    return font->char_w_variable[chr_idx];
}

blit_size_t blit_measure_text(const char *message, const blit_font_t *font, bool variable) {
    const int line_height = font->char_h + font->spacing_y;
    blit_size_t bounds = {0, 0};
    int line_len = 0;

    const char *p = message;
    while (*p) {
        if (*p == '\n') {
            if (line_len > bounds.w) bounds.w = line_len;
            bounds.h += line_height;
            line_len = 0;
        } else {
            line_len += get_char_width(font, *p, variable);
        }
        p++;
    }

    if (line_len > bounds.w) bounds.w = line_len;
    bounds.h += line_height;

    return bounds;
}

void blit_surface_text(blit_surface_t *s, const char *message, const blit_font_t *font, blit_point_t p, bool variable, blit_text_align_t align) {
    blit_surface_text_rect(s, message, font, blit_rect_init(p.x, p.y, 0, 0), variable, align);
}

static const char* find_next_newline(const char *s) {
    while (*s && *s != '\n') s++;
    return s;
}

static blit_size_t measure_line(const char *s, const char *end, const blit_font_t *font, bool variable) {
    int line_len = 0;
    while (s < end) {
        line_len += get_char_width(font, *s, variable);
        s++;
    }
    return blit_size_init(line_len, font->char_h);
}

void blit_surface_text_rect(blit_surface_t *s, const char *message, const blit_font_t *font, blit_rect_t r, bool variable, blit_text_align_t align) {
    blit_point_t c = {r.x, r.y};

    // Vertical alignment
    if ((align & 0x03) != BLIT_ALIGN_TOP) {
        blit_size_t bounds = blit_measure_text(message, font, variable);
        if ((align & 0x03) == BLIT_ALIGN_BOTTOM)
            c.y += r.h - bounds.h;
        else // center
            c.y += (r.h - bounds.h) / 2;
    }

    // Horizontal alignment
    if ((align & 0x0C) != BLIT_ALIGN_LEFT) {
        const char *next_nl = find_next_newline(message);
        blit_size_t bounds = measure_line(message, next_nl, font, variable);
        if ((align & 0x0C) == BLIT_ALIGN_RIGHT)
            c.x += r.w - bounds.w;
        else // center
            c.x += (r.w - bounds.w) / 2;
    }

    const int height_bytes = (font->char_h + 7) / 8;
    const int char_size = font->char_w * height_bytes;

    const char *p = message;
    while (*p) {
        char chr = *p;
        uint8_t chr_idx = chr & 0x7F;
        chr_idx = chr_idx < ' ' ? 0 : chr_idx - ' ';

        uint8_t char_width = 0;
        const uint8_t* font_chr = &font->data[chr_idx * char_size];

        int current_x = c.x;
        if (!variable) {
            uint8_t fix_width = (font->char_w - font->char_w_variable[chr_idx]) / 2;
            current_x += fix_width;
            char_width = font->char_w; // Fixed width step
        } else {
            char_width = font->char_w_variable[chr_idx];
        }

        // Render character
        for (uint8_t y = 0; y < font->char_h; y++) {
            int32_t screen_y = c.y + (int32_t)y;
            if (screen_y < 0 || screen_y >= s->bounds.h) continue;

            for (uint8_t x = 0; x < font->char_w; x++) {
                int32_t screen_x = current_x + (int32_t)x;
                if (screen_x < 0 || screen_x >= s->bounds.w) continue;

                int bit = 1 << (y & 7);
                if (font_chr[x * height_bytes + y / 8] & bit) {
                    if (blit_rect_contains_point(&s->clip, blit_point_init(screen_x, screen_y))) {
                        uint32_t po = blit_surface_offset(s, screen_x, screen_y);
                        s->pbf(&s->pen, s, po, 1);
                    }
                }
            }
        }

        c.x += char_width;
        if (chr == '\n') {
            c.x = r.x;
            c.y += font->char_h + font->spacing_y;

            // Recalculate horizontal alignment for next line
            if ((align & 0x0C) != BLIT_ALIGN_LEFT) {
                const char *next_nl = find_next_newline(p + 1);
                blit_size_t bounds = measure_line(p + 1, next_nl, font, variable);
                if ((align & 0x0C) == BLIT_ALIGN_RIGHT)
                    c.x += r.w - bounds.w;
                else // center
                    c.x += (r.w - bounds.w) / 2;
            }
        }
        p++;
    }
}

/**
 * @brief  Wraps a string of text to fit within a specific pixel width.
 * @return Number of characters processed.
 */
uint32_t blit_wrap_text(char *message, uint32_t width, const blit_font_t *font, bool variable) {
    uint32_t current_width = 0;
    char *word_start = message;
    char *p = message;
    uint32_t last_space_idx = 0;
    bool in_word = false;

    while (*p) {
        if (*p == '\n') {
            current_width = 0;
            word_start = p + 1;
            in_word = false;
        } else if (*p == ' ') {
            current_width += get_char_width(font, ' ', variable);
            last_space_idx = p - message;
            in_word = false;
        } else {
            if (!in_word) {
                word_start = p;
                in_word = true;
            }
            current_width += get_char_width(font, *p, variable);
            if (current_width > width) {
                if (word_start > message && message[last_space_idx] == ' ') {
                    message[last_space_idx] = '\n';
                    p = &message[last_space_idx];
                } else {
                    // Word is longer than line, just break it
                    // (Simple behavior for now)
                }
                current_width = 0;
            }
        }
        p++;
    }
    return p - message;
}
