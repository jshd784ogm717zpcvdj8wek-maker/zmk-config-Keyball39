/*
 * Keyball39 (wireless, ZMK) custom OLED, design K "split-flap board", left half (peripheral).
 *
 *   Keyball39 nocturne  <>  Keyball39 noc...   <- rows 0-15, flows to the left (kb_marquee_cols)
 *   . . . . . . . . . . . . . . . . . . . .
 *   LEFT  ON TIME               [####  ] 64%  <- "DELAYED" when the link to the right half is lost
 *
 * The left half does not know the layer; it shows its own battery and the link to the right half.
 * Only the 16 marquee rows (2 SSD1306 pages) are sent on each step. ZMK stops the display timer
 * when the screen blanks on idle, so the marquee stops with it.
 */
#include <stdio.h>

#include <zephyr/kernel.h>

#include <zmk/display.h>
#include <zmk/display/status_screen.h>
#include <zmk/event_manager.h>
#include <zmk/split/bluetooth/peripheral.h>
#include <zmk/events/split_peripheral_status_changed.h>

#if IS_ENABLED(CONFIG_ZMK_BATTERY_REPORTING)
#include <zmk/battery.h>
#include <zmk/events/battery_state_changed.h>
#endif

#include "kb_draw.h"
#include "oled_assets.h"

#define MQ_STEP_MS 60 /* 1 px per step, about 16 px/s */
#define STATUS_Y 24
#define DOTS_Y 19

static struct {
    bool connected;
    uint8_t bat;
    int mq_off; /* strip column shown at x = 0; negative = text still coming in from the right */
} st = {.mq_off = -KB_W};

static void draw_marquee(void) {
    kb_fill(0, 0, KB_W - 1, KB_MARQUEE_H - 1, false);
    for (int x = 0; x < KB_W; x++) {
        int c = st.mq_off + x;
        if (c < 0) {
            continue;
        }
        uint16_t v = kb_marquee_cols[c % KB_MARQUEE_W];
        for (int r = 0; v != 0 && r < KB_MARQUEE_H; r++, v >>= 1) {
            if (v & 1) {
                kb_px(x, r, true);
            }
        }
    }
}

static void draw_battery(int x, int y, uint8_t level) {
    /* 13x7 body with a nub; the bar inside is 9 px wide */
    kb_frame(x, y, x + 12, y + 6, true);
    kb_fill(x + 13, y + 2, x + 13, y + 4, true);
    int w = (level * 9 + 50) / 100;
    if (w > 0) {
        kb_fill(x + 2, y + 2, x + 1 + w, y + 4, true);
    }
}

static void redraw(void) {
    kb_clear();
    draw_marquee();

    for (int x = 0; x < KB_W; x += 2) {
        kb_px(x, DOTS_Y, true);
    }

    int nx = kb_tiny(0, STATUS_Y, "LEFT", true);
    kb_tiny(nx + 5, STATUS_Y, st.connected ? "ON TIME" : "DELAYED", true);

#if IS_ENABLED(CONFIG_ZMK_BATTERY_REPORTING)
    char buf[8];
    snprintf(buf, sizeof(buf), "%d%%", st.bat);
    int tx = KB_W - kb_tiny_width(buf);
    kb_tiny(tx, STATUS_Y, buf, true);
    draw_battery(tx - 18, STATUS_Y - 1, st.bat);
#endif

    kb_canvas_refresh();
}

static void mq_tick(lv_timer_t *t) {
    st.mq_off++;
    if (st.mq_off >= KB_MARQUEE_W) {
        st.mq_off -= KB_MARQUEE_W;
    }
    draw_marquee();
    kb_canvas_refresh_rows(0, KB_MARQUEE_H - 1);
}

/* ---------------- link to the right half ---------------- */
struct kb_link_state {
    bool connected;
};

static void kb_link_update_cb(struct kb_link_state s) {
    st.connected = s.connected;
    redraw();
}

static struct kb_link_state kb_link_get_state(const zmk_event_t *eh) {
    return (struct kb_link_state){.connected = zmk_split_bt_peripheral_is_connected()};
}

ZMK_DISPLAY_WIDGET_LISTENER(kb_link, struct kb_link_state, kb_link_update_cb, kb_link_get_state)
ZMK_SUBSCRIPTION(kb_link, zmk_split_peripheral_status_changed);

/* ---------------- own battery ---------------- */
#if IS_ENABLED(CONFIG_ZMK_BATTERY_REPORTING)
struct kb_bat_state {
    uint8_t level;
};

static void kb_bat_update_cb(struct kb_bat_state s) {
    st.bat = s.level;
    redraw();
}

static struct kb_bat_state kb_bat_get_state(const zmk_event_t *eh) {
    const struct zmk_battery_state_changed *ev =
        (eh != NULL) ? as_zmk_battery_state_changed(eh) : NULL;
    return (struct kb_bat_state){.level = (ev != NULL) ? ev->state_of_charge
                                                       : zmk_battery_state_of_charge()};
}

ZMK_DISPLAY_WIDGET_LISTENER(kb_bat, struct kb_bat_state, kb_bat_update_cb, kb_bat_get_state)
ZMK_SUBSCRIPTION(kb_bat, zmk_battery_state_changed);
#endif

lv_obj_t *zmk_display_status_screen(void) {
    lv_obj_t *screen = lv_obj_create(NULL);

    kb_canvas_create(screen);
#if IS_ENABLED(CONFIG_ZMK_BATTERY_REPORTING)
    kb_bat_init();
#endif
    kb_link_init();
    redraw();
    lv_timer_create(mq_tick, MQ_STEP_MS, NULL);

    return screen;
}
