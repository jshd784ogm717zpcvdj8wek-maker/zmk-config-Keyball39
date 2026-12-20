/*
 * Keyball39 (wireless, ZMK) custom OLED: split-flap tiles.
 */
#include <string.h>

#include <lvgl.h>

#include "kb_draw.h"
#include "kb_flap.h"
#include "oled_assets.h"

#define FLAP_TICK_MS 45
#define FLAP_MAX_STEPS 6 /* a tile shows at most this many letters before the new one */

static struct {
    int n, x0, y, h, step;
    char cur[KB_FLAP_MAX];
    char tgt[KB_FLAP_MAX];
    uint8_t wait[KB_FLAP_MAX];
    void (*redraw)(void);
    lv_timer_t *timer;
} fb;

static int flap_index(char c) {
    const char *p = strchr(kb_flap_chars, c);
    return (p == NULL || c == '\0') ? 0 : (int)(p - kb_flap_chars);
}

static void flap_tick(lv_timer_t *t) {
    bool moving = false;
    for (int i = 0; i < fb.n; i++) {
        if (fb.cur[i] == fb.tgt[i]) {
            continue;
        }
        moving = true;
        if (fb.wait[i] > 0) {
            fb.wait[i]--;
            continue;
        }
        fb.cur[i] = kb_flap_chars[(flap_index(fb.cur[i]) + 1) % KB_FLAP_COUNT];
    }
    if (fb.redraw != NULL) {
        fb.redraw();
    }
    if (!moving) {
        lv_timer_pause(t);
    }
}

void kb_flap_init(int n, int x0, int y, int h, int step, void (*redraw)(void)) {
    fb.n = n > KB_FLAP_MAX ? KB_FLAP_MAX : n;
    fb.x0 = x0;
    fb.y = y;
    fb.h = h;
    fb.step = step;
    fb.redraw = redraw;
    for (int i = 0; i < KB_FLAP_MAX; i++) {
        fb.cur[i] = ' ';
        fb.tgt[i] = ' ';
        fb.wait[i] = 0;
    }
    fb.timer = lv_timer_create(flap_tick, FLAP_TICK_MS, NULL);
    lv_timer_pause(fb.timer);
}

void kb_flap_set(const char *text, bool animate) {
    bool moving = false;
    for (int i = 0; i < fb.n; i++) {
        char c = (text != NULL && i < (int)strlen(text)) ? text[i] : ' ';
        if (c >= 'a' && c <= 'z') {
            c = c - 'a' + 'A';
        }
        if (strchr(kb_flap_chars, c) == NULL) {
            c = ' ';
        }
        fb.tgt[i] = c;
        if (!animate) {
            fb.cur[i] = c;
            continue;
        }
        if (fb.cur[i] == c) {
            continue;
        }
        int dist = (flap_index(c) - flap_index(fb.cur[i]) + KB_FLAP_COUNT) % KB_FLAP_COUNT;
        if (dist > FLAP_MAX_STEPS) {
            fb.cur[i] =
                kb_flap_chars[(flap_index(c) - FLAP_MAX_STEPS + KB_FLAP_COUNT) % KB_FLAP_COUNT];
        }
        fb.wait[i] = i; /* left tile first, then one by one */
        moving = true;
    }
    if (fb.redraw != NULL) {
        fb.redraw();
    }
    if (moving && fb.timer != NULL) {
        lv_timer_resume(fb.timer);
    }
}

void kb_flap_draw(void) {
    for (int i = 0; i < fb.n; i++) {
        kb_flap_tile(fb.x0 + i * fb.step, fb.y, fb.h, fb.cur[i], fb.cur[i] != fb.tgt[i]);
    }
}
