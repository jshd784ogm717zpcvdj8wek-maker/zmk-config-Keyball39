/*
 * Keyball39 (wireless, ZMK) custom OLED, design K "split-flap board", right half (central).
 *
 *   [M][O][U][S][E]  GATE 4      <- layer name on flap tiles, layer number   (CAPS when Caps Lock is on)
 *                    BT  2       <- output: BT profile (1-4, "?" = not connected) or USB
 *                    R  82       <- right half battery %                      (CTRL / SHIFT / ALT / WIN
 *                    L  64       <- left half battery %                        pills while held)
 *
 * Changing layer rolls the tiles like an airport board.
 */
#include <stdio.h>

#include <zephyr/kernel.h>

#include <zmk/display.h>
#include <zmk/display/status_screen.h>
#include <zmk/event_manager.h>
#include <zmk/endpoints.h>
#include <zmk/keymap.h>
#include <zmk/events/endpoint_changed.h>
#include <zmk/events/keycode_state_changed.h>
#include <zmk/events/layer_state_changed.h>

#if IS_ENABLED(CONFIG_ZMK_BATTERY_REPORTING)
#include <zmk/battery.h>
#include <zmk/events/battery_state_changed.h>
#endif
#if IS_ENABLED(CONFIG_ZMK_BLE)
#include <zmk/ble.h>
#include <zmk/events/ble_active_profile_changed.h>
#endif
#if IS_ENABLED(CONFIG_USB_DEVICE_STACK)
#include <zmk/usb.h>
#include <zmk/events/usb_conn_state_changed.h>
#endif
#if IS_ENABLED(CONFIG_ZMK_HID_INDICATORS)
#include <zmk/hid_indicators.h>
#include <zmk/events/hid_indicators_changed.h>
#endif

#include "kb_draw.h"
#include "kb_flap.h"

#define FLAP_TILES 5
#define FLAP_X 0
#define FLAP_Y 3
#define FLAP_H 26
#define FLAP_STEP 19
#define COL_X 99

/* Layer names on the board, in keymap order (def num sym fun mouse scroll snipe). */
static const char *const layer_names[] = {"BASE", "NUM", "SYM", "FUNC", "MOUSE", "SCRL", "SNIPE"};

static struct {
    uint8_t layer;
    uint8_t mods; /* bit0 Ctrl, bit1 Shift, bit2 Alt, bit3 Win */
    bool caps;
    bool usb;
    uint8_t profile;
    bool connected;
    uint8_t bat_r;
    int16_t bat_l; /* -1 = not heard from the left half yet */
} st = {.bat_l = -1};

static void redraw(void) {
    char buf[16];

    kb_clear();
    kb_flap_draw();

    if (st.caps) {
        kb_pill(COL_X, 1, "CAPS", true);
    } else {
        snprintf(buf, sizeof(buf), "GATE %d", st.layer);
        kb_tiny(COL_X, 2, buf, true);
    }

    if (st.mods) {
        static const char *const names[4] = {"CTRL", "SHIFT", "ALT", "WIN"};
        int y = 9;
        int shown = 0;
        for (int i = 0; i < 4 && shown < 3; i++) {
            if (st.mods & BIT(i)) {
                kb_pill(COL_X, y, names[i], true);
                y += 8;
                shown++;
            }
        }
    } else {
        if (st.usb) {
            kb_tiny(COL_X, 12, "USB", true);
        } else if (st.connected) {
            snprintf(buf, sizeof(buf), "BT  %d", st.profile + 1);
            kb_tiny(COL_X, 12, buf, true);
        } else {
            snprintf(buf, sizeof(buf), "BT %d ?", st.profile + 1);
            kb_tiny(COL_X, 12, buf, true);
        }
        snprintf(buf, sizeof(buf), st.bat_r >= 100 ? "R %d" : "R  %d", st.bat_r);
        kb_tiny(COL_X, 19, buf, true);
        if (st.bat_l < 0) {
            kb_tiny(COL_X, 26, "L  --", true);
        } else {
            snprintf(buf, sizeof(buf), st.bat_l >= 100 ? "L %d" : "L  %d", st.bat_l);
            kb_tiny(COL_X, 26, buf, true);
        }
    }

    kb_canvas_refresh();
}

/* ---------------- layer ---------------- */
struct kb_layer_state {
    uint8_t index;
};

static void kb_layer_update_cb(struct kb_layer_state s) {
    char fallback[8];
    const char *name;
    st.layer = s.index;
    if (s.index < ARRAY_SIZE(layer_names)) {
        name = layer_names[s.index];
    } else {
        snprintf(fallback, sizeof(fallback), "L%d", s.index);
        name = fallback;
    }
    kb_flap_set(name, true);
}

static struct kb_layer_state kb_layer_get_state(const zmk_event_t *eh) {
    return (struct kb_layer_state){.index = zmk_keymap_highest_layer_active()};
}

ZMK_DISPLAY_WIDGET_LISTENER(kb_layer, struct kb_layer_state, kb_layer_update_cb, kb_layer_get_state)
ZMK_SUBSCRIPTION(kb_layer, zmk_layer_state_changed);

/* ---------------- modifiers held (Ctrl / Shift / Alt / Win, left or right) ---------------- */
struct kb_mods_state {
    uint8_t mods;
};

static uint8_t mod_counts[8];

static void kb_mods_update_cb(struct kb_mods_state s) {
    if (s.mods == st.mods) {
        return;
    }
    st.mods = s.mods;
    redraw();
}

static struct kb_mods_state kb_mods_get_state(const zmk_event_t *eh) {
    const struct zmk_keycode_state_changed *ev =
        (eh != NULL) ? as_zmk_keycode_state_changed(eh) : NULL;
    /* keyboard page, 0xE0..0xE7 = LCtrl LShift LAlt LGui RCtrl RShift RAlt RGui */
    if (ev != NULL && ev->usage_page == HID_USAGE_KEY && ev->keycode >= 0xE0 &&
        ev->keycode <= 0xE7) {
        int i = ev->keycode - 0xE0;
        if (ev->state) {
            if (mod_counts[i] < 255) {
                mod_counts[i]++;
            }
        } else if (mod_counts[i] > 0) {
            mod_counts[i]--;
        }
    }
    uint8_t m = 0;
    for (int i = 0; i < 8; i++) {
        if (mod_counts[i] > 0) {
            m |= BIT(i % 4);
        }
    }
    return (struct kb_mods_state){.mods = m};
}

ZMK_DISPLAY_WIDGET_LISTENER(kb_mods, struct kb_mods_state, kb_mods_update_cb, kb_mods_get_state)
ZMK_SUBSCRIPTION(kb_mods, zmk_keycode_state_changed);

/* ---------------- output (BT profile / USB) ---------------- */
struct kb_out_state {
    bool usb;
    uint8_t profile;
    bool connected;
};

static void kb_out_update_cb(struct kb_out_state s) {
    st.usb = s.usb;
    st.profile = s.profile;
    st.connected = s.connected;
    redraw();
}

static struct kb_out_state kb_out_get_state(const zmk_event_t *eh) {
    struct zmk_endpoint_instance ep = zmk_endpoints_selected();
    struct kb_out_state s = {.usb = (ep.transport == ZMK_TRANSPORT_USB)};
#if IS_ENABLED(CONFIG_ZMK_BLE)
    s.profile = zmk_ble_active_profile_index();
    s.connected = zmk_ble_active_profile_is_connected();
#endif
    return s;
}

ZMK_DISPLAY_WIDGET_LISTENER(kb_out, struct kb_out_state, kb_out_update_cb, kb_out_get_state)
ZMK_SUBSCRIPTION(kb_out, zmk_endpoint_changed);
#if IS_ENABLED(CONFIG_ZMK_BLE)
ZMK_SUBSCRIPTION(kb_out, zmk_ble_active_profile_changed);
#endif
#if IS_ENABLED(CONFIG_USB_DEVICE_STACK)
ZMK_SUBSCRIPTION(kb_out, zmk_usb_conn_state_changed);
#endif

/* ---------------- right half battery ---------------- */
#if IS_ENABLED(CONFIG_ZMK_BATTERY_REPORTING)
struct kb_bat_state {
    uint8_t level;
};

static void kb_bat_update_cb(struct kb_bat_state s) {
    st.bat_r = s.level;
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

/* ---------------- left half battery (sent over the split link) ---------------- */
#if IS_ENABLED(CONFIG_ZMK_SPLIT_BLE_CENTRAL_BATTERY_LEVEL_FETCHING)
struct kb_pbat_state {
    int16_t level;
};

static int16_t last_left = -1;

static void kb_pbat_update_cb(struct kb_pbat_state s) {
    st.bat_l = s.level;
    redraw();
}

static struct kb_pbat_state kb_pbat_get_state(const zmk_event_t *eh) {
    const struct zmk_peripheral_battery_state_changed *ev =
        (eh != NULL) ? as_zmk_peripheral_battery_state_changed(eh) : NULL;
    if (ev != NULL && ev->source == 0) {
        last_left = ev->state_of_charge;
    }
    return (struct kb_pbat_state){.level = last_left};
}

ZMK_DISPLAY_WIDGET_LISTENER(kb_pbat, struct kb_pbat_state, kb_pbat_update_cb, kb_pbat_get_state)
ZMK_SUBSCRIPTION(kb_pbat, zmk_peripheral_battery_state_changed);
#endif
#endif /* CONFIG_ZMK_BATTERY_REPORTING */

/* ---------------- Caps Lock (needs CONFIG_ZMK_HID_INDICATORS=y) ---------------- */
#if IS_ENABLED(CONFIG_ZMK_HID_INDICATORS)
struct kb_caps_state {
    bool caps;
};

static void kb_caps_update_cb(struct kb_caps_state s) {
    st.caps = s.caps;
    redraw();
}

static struct kb_caps_state kb_caps_get_state(const zmk_event_t *eh) {
    /* HID LED report: bit 1 = Caps Lock */
    return (struct kb_caps_state){.caps = (zmk_hid_indicators_get_current_profile() & BIT(1)) != 0};
}

ZMK_DISPLAY_WIDGET_LISTENER(kb_caps, struct kb_caps_state, kb_caps_update_cb, kb_caps_get_state)
ZMK_SUBSCRIPTION(kb_caps, zmk_hid_indicators_changed);
#endif

lv_obj_t *zmk_display_status_screen(void) {
    lv_obj_t *screen = lv_obj_create(NULL);

    kb_canvas_create(screen);
    kb_flap_init(FLAP_TILES, FLAP_X, FLAP_Y, FLAP_H, FLAP_STEP, redraw);

    kb_out_init();
#if IS_ENABLED(CONFIG_ZMK_BATTERY_REPORTING)
    kb_bat_init();
#if IS_ENABLED(CONFIG_ZMK_SPLIT_BLE_CENTRAL_BATTERY_LEVEL_FETCHING)
    kb_pbat_init();
#endif
#endif
#if IS_ENABLED(CONFIG_ZMK_HID_INDICATORS)
    kb_caps_init();
#endif
    kb_mods_init();
    kb_layer_init(); /* last: the tiles roll in from blank at start-up */

    return screen;
}
