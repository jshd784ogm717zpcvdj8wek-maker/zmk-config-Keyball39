/*
 * Keyball39 (wireless, ZMK) custom OLED, design K "split-flap board", left half (peripheral).
 *
 *   [K][B][3][9]  DEPARTURE
 *                 LEFT
 *                 ON TIME 64%     <- linked to the right half / "DELAYED" when the link is lost
 *
 * The left half does not know the layer; it shows its own battery and the link to the right half.
 * The tiles roll again when the link comes back.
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
#include "kb_flap.h"

#define FLAP_TILES 4
#define TEXT_X 78

static struct {
    bool connected;
    bool known;
    uint8_t bat;
} st;

static void redraw(void) {
    char buf[16];

    kb_clear();
    kb_flap_draw();
    kb_tiny(TEXT_X, 4, "DEPARTURE", true);
    kb_tiny(TEXT_X, 14, "LEFT", true);
#if IS_ENABLED(CONFIG_ZMK_BATTERY_REPORTING)
    snprintf(buf, sizeof(buf), "%s %d%%", st.connected ? "ON TIME" : "DELAYED", st.bat);
#else
    snprintf(buf, sizeof(buf), "%s", st.connected ? "ON TIME" : "DELAYED");
#endif
    kb_tiny(TEXT_X, 24, buf, true);
    kb_canvas_refresh();
}

/* ---------------- link to the right half ---------------- */
struct kb_link_state {
    bool connected;
};

static void kb_link_update_cb(struct kb_link_state s) {
    bool back = s.connected && (!st.connected || !st.known);
    st.connected = s.connected;
    st.known = true;
    if (back) {
        kb_flap_set("    ", false);
        kb_flap_set("KB39", true);
    } else {
        redraw();
    }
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
    kb_flap_init(FLAP_TILES, 0, 3, 26, 19, redraw);
#if IS_ENABLED(CONFIG_ZMK_BATTERY_REPORTING)
    kb_bat_init();
#endif
    kb_link_init();
    if (!st.connected) {
        kb_flap_set("KB39", true); /* roll in at start-up even before the link is up */
    }

    return screen;
}
