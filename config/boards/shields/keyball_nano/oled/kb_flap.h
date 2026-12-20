/*
 * Keyball39 (wireless, ZMK) custom OLED: a row of split-flap tiles that roll to a new word.
 * The roll runs on an LVGL timer only while tiles are moving, then the timer is paused.
 */
#pragma once

#include <stdbool.h>

#define KB_FLAP_MAX 6

/* n tiles from x0, step px apart, at y with height h. redraw() repaints the whole screen. */
void kb_flap_init(int n, int x0, int y, int h, int step, void (*redraw)(void));
/* Show text (upper case, padded with spaces). animate=false jumps at once. */
void kb_flap_set(const char *text, bool animate);
void kb_flap_draw(void);
