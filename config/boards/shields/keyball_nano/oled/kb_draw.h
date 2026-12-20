/*
 * Keyball39 (wireless, ZMK) custom OLED: drawing on a 128x32 1-bit canvas buffer.
 * The panel is defined in keyball39.dtsi (SSD1306 128x32, inversion-on). With that setting the
 * LVGL color black is the lit pixel, the same as the ZMK built-in screen text.
 */
#pragma once

#include <lvgl.h>
#include <stdbool.h>
#include <stdint.h>

#define KB_W 128
#define KB_H 32

/* The canvas buffer: one lv_color_t per pixel (LV_COLOR_DEPTH 1). */
extern lv_color_t kb_buf[KB_W * KB_H];

void kb_clear(void);
void kb_px(int x, int y, bool on);
void kb_fill(int x0, int y0, int x1, int y1, bool on); /* inclusive corners */
void kb_frame(int x0, int y0, int x1, int y1, bool on);
void kb_hline(int x0, int x1, int y, bool on);

/* 3x5 tiny font. Returns the x after the last glyph. */
int kb_tiny(int x, int y, const char *s, bool on);
int kb_tiny_width(const char *s);
/* A 7px tall label in a box; filled = lit box with dark text. Returns the x after the box. */
int kb_pill(int x, int y, const char *s, bool filled);

/* One split-flap tile (KB_FLAP_W wide) with a character; the tile is lit and the glyph dark.
 * split = draw the dark split line across the middle (used while the tile is turning). */
void kb_flap_tile(int x, int y, int h, char ch, bool split);

lv_obj_t *kb_canvas_create(lv_obj_t *parent);
void kb_canvas_refresh(void);
/* Refresh only rows y0..y1 (inclusive), e.g. a moving band, so less goes over I2C. */
void kb_canvas_refresh_rows(int y0, int y1);
