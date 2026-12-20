/*
 * Keyball39 (wireless, ZMK) custom OLED: drawing primitives.
 */
#include <string.h>

#include <zephyr/kernel.h>

#include "kb_draw.h"
#include "oled_assets.h"

lv_color_t kb_buf[KB_W * KB_H];
static lv_obj_t *kb_canvas;

#if IS_ENABLED(CONFIG_KB39_OLED_INVERT)
#define KB_ON lv_color_white()
#define KB_OFF lv_color_black()
#else
#define KB_ON lv_color_black()
#define KB_OFF lv_color_white()
#endif

void kb_clear(void) {
    lv_color_t off = KB_OFF;
    for (int i = 0; i < KB_W * KB_H; i++) {
        kb_buf[i] = off;
    }
}

void kb_px(int x, int y, bool on) {
    if (x < 0 || y < 0 || x >= KB_W || y >= KB_H) {
        return;
    }
    kb_buf[y * KB_W + x] = on ? KB_ON : KB_OFF;
}

void kb_fill(int x0, int y0, int x1, int y1, bool on) {
    for (int y = y0; y <= y1; y++) {
        for (int x = x0; x <= x1; x++) {
            kb_px(x, y, on);
        }
    }
}

void kb_frame(int x0, int y0, int x1, int y1, bool on) {
    kb_hline(x0, x1, y0, on);
    kb_hline(x0, x1, y1, on);
    for (int y = y0; y <= y1; y++) {
        kb_px(x0, y, on);
        kb_px(x1, y, on);
    }
}

void kb_hline(int x0, int x1, int y, bool on) {
    for (int x = x0; x <= x1; x++) {
        kb_px(x, y, on);
    }
}

static const uint8_t *tiny_glyph(char c) {
    if (c >= 'a' && c <= 'z') {
        c = c - 'a' + 'A';
    }
    const char *p = strchr(kb_tiny_chars, c);
    if (p == NULL || c == '\0') {
        p = strchr(kb_tiny_chars, ' ');
    }
    return kb_tiny_rows[p - kb_tiny_chars];
}

int kb_tiny(int x, int y, const char *s, bool on) {
    for (; *s; s++) {
        const uint8_t *g = tiny_glyph(*s);
        for (int r = 0; r < 5; r++) {
            for (int k = 0; k < 3; k++) {
                if (g[r] & (1 << (2 - k))) {
                    kb_px(x + k, y + r, on);
                }
            }
        }
        x += 4;
    }
    return x;
}

int kb_tiny_width(const char *s) {
    int n = strlen(s);
    return n > 0 ? n * 4 - 1 : 0;
}

int kb_pill(int x, int y, const char *s, bool filled) {
    int w = kb_tiny_width(s) + 4;
    if (filled) {
        kb_fill(x, y, x + w - 1, y + 6, true);
        kb_tiny(x + 2, y + 1, s, false);
    } else {
        kb_frame(x, y, x + w - 1, y + 6, true);
        kb_tiny(x + 2, y + 1, s, true);
    }
    return x + w;
}

void kb_flap_tile(int x, int y, int h, char ch, bool split) {
    kb_fill(x, y, x + KB_FLAP_W - 1, y + h - 1, true);
    const char *p = strchr(kb_flap_chars, ch);
    if (p != NULL && ch != '\0') {
        const uint32_t *rows = kb_flap_rows[p - kb_flap_chars];
        int gy = y + (h - KB_FLAP_H) / 2 + 1;
        for (int r = 0; r < KB_FLAP_H; r++) {
            for (int c = 0; c < KB_FLAP_W; c++) {
                if (rows[r] & (1UL << (31 - c))) {
                    kb_px(x + c, gy + r, false);
                }
            }
        }
    }
    /* The split in the middle of the board, only while the tile is turning. A line left on still
     * tiles looked like a dead row of pixels on the real panel (2026-12-21). */
    if (split) {
        kb_hline(x, x + KB_FLAP_W - 1, y + h / 2, false);
    }
}

lv_obj_t *kb_canvas_create(lv_obj_t *parent) {
    kb_canvas = lv_canvas_create(parent);
    lv_canvas_set_buffer(kb_canvas, kb_buf, KB_W, KB_H, LV_IMG_CF_TRUE_COLOR);
    lv_obj_align(kb_canvas, LV_ALIGN_TOP_LEFT, 0, 0);
    kb_clear();
    return kb_canvas;
}

void kb_canvas_refresh(void) {
    if (kb_canvas != NULL) {
        lv_obj_invalidate(kb_canvas);
    }
}

void kb_canvas_refresh_rows(int y0, int y1) {
    if (kb_canvas == NULL) {
        return;
    }
    /* Only these rows go to the panel (the SSD1306 is written in 8-row pages). */
    lv_area_t a = {.x1 = 0, .y1 = y0, .x2 = KB_W - 1, .y2 = y1};
    lv_obj_invalidate_area(kb_canvas, &a);
}
