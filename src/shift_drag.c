/* MO0 Shift remains a normal key until the first deliberate pointer motion.
 * Use a separate mouse-button reference: native tap releases cannot drop drag. */
#define DT_DRV_COMPAT zmk_behavior_shift_drag
#include <zephyr/kernel.h>
#include <stdlib.h>
#include <zephyr/input/input.h>
#include <drivers/behavior.h>
#include <dt-bindings/zmk/keys.h>
#include <zmk/behavior.h>
#include <zmk/hid.h>
#include <zmk/endpoints.h>
#include <zmk/keymap.h>
#include <zmk/event_manager.h>
#include <zmk/events/keycode_state_changed.h>
#include <zmk/events/layer_state_changed.h>
#include "shift_drag.h"

#define MOTION_GAP_MS 180
#define MOTION_THRESHOLD 3
static K_MUTEX_DEFINE(drag_lock);
static bool held, shift_sent, dragging, ready;
static bool primary_down, middle_tap, right_tap;
static int32_t motion_x, motion_y;
static int64_t last_motion = -MOTION_GAP_MS;

static void send_shift(bool pressed) {
    if (shift_sent != pressed) {
        raise_zmk_keycode_state_changed_from_encoded(LSHFT, pressed, k_uptime_get());
        shift_sent = pressed;
    }
}

static void stop_drag(void) {
    if (dragging) {
        zmk_hid_mouse_button_release(0);
        zmk_endpoints_send_mouse_report();
        dragging = false;
    }
    motion_x = motion_y = 0;
    ready = false;
}

static int shift_pressed(struct zmk_behavior_binding *binding,
                         struct zmk_behavior_binding_event event) {
    ARG_UNUSED(binding); ARG_UNUSED(event);
    k_mutex_lock(&drag_lock, K_FOREVER);
    held = true;
    ready = k_uptime_get() - last_motion >= MOTION_GAP_MS;
    motion_x = motion_y = 0;
    send_shift(!middle_tap);
    k_mutex_unlock(&drag_lock);
    return ZMK_BEHAVIOR_OPAQUE;
}

static int shift_released(struct zmk_behavior_binding *binding,
                          struct zmk_behavior_binding_event event) {
    ARG_UNUSED(binding); ARG_UNUSED(event);
    k_mutex_lock(&drag_lock, K_FOREVER);
    held = false;
    stop_drag();
    send_shift(false);
    k_mutex_unlock(&drag_lock);
    return ZMK_BEHAVIOR_OPAQUE;
}

bool shift_drag_track(struct input_event *ev) {
    if (ev->type == INPUT_EV_KEY && ev->code == INPUT_BTN_0) {
        k_mutex_lock(&drag_lock, K_FOREVER);
        bool consumed = middle_tap || right_tap;
        if (ev->value) {
            if (!primary_down && held && !dragging &&
                zmk_keymap_highest_layer_active() == 0) {
                /* Latch the mapping until release, even across Shift/layer changes.
                 * The host must see an unmodified middle click. */
                send_shift(false);
                zmk_hid_mouse_button_press(2);
                zmk_endpoints_send_mouse_report();
                middle_tap = consumed = true;
                motion_x = motion_y = 0;
            } else if (!primary_down && zmk_keymap_highest_layer_active() == 2) {
                /* Layer 2 taps are right clicks; circular motion remains volume. */
                zmk_hid_mouse_button_press(1);
                zmk_endpoints_send_mouse_report();
                right_tap = consumed = true;
            }
            primary_down = true;
        } else {
            primary_down = false;
            if (middle_tap) {
                zmk_hid_mouse_button_release(2);
                zmk_endpoints_send_mouse_report();
                middle_tap = false;
                if (held && !dragging) { send_shift(true); }
            } else if (right_tap) {
                zmk_hid_mouse_button_release(1);
                zmk_endpoints_send_mouse_report();
                right_tap = false;
            }
        }
        k_mutex_unlock(&drag_lock);
        return consumed;
    }
    if (ev->type != INPUT_EV_REL || !ev->value ||
        (ev->code != INPUT_REL_X && ev->code != INPUT_REL_Y)) { return false; }
    k_mutex_lock(&drag_lock, K_FOREVER);
    int64_t now = k_uptime_get();
    bool new_gesture = now - last_motion >= MOTION_GAP_MS;
    last_motion = now;
    if (held && !dragging && !middle_tap && zmk_keymap_highest_layer_active() == 0) {
        if (new_gesture) {
            ready = true;
            motion_x = motion_y = 0;
        }
        if (ready) {
            if (ev->code == INPUT_REL_X) { motion_x += ev->value; }
            else { motion_y += ev->value; }
            if (abs(motion_x) + abs(motion_y) >= MOTION_THRESHOLD) {
                /* Release Shift before mouse-down, avoiding Shift+click selection.
                 * No global modifier mask: MO2 mod-morph remains independent. */
                send_shift(false);
                zmk_hid_mouse_button_press(0);
                zmk_endpoints_send_mouse_report();
                dragging = true;
            }
        }
    }
    k_mutex_unlock(&drag_lock);
    return false;
}

static int drag_layer_changed(const zmk_event_t *eh) {
    const struct zmk_layer_state_changed *ev = as_zmk_layer_state_changed(eh);
    if (ev->layer != 0 && ev->state) {
        k_mutex_lock(&drag_lock, K_FOREVER);
        stop_drag();
        if (held && !middle_tap) { send_shift(true); }
        k_mutex_unlock(&drag_lock);
    }
    return ZMK_EV_EVENT_BUBBLE;
}
ZMK_LISTENER(shift_drag_layer, drag_layer_changed);
ZMK_SUBSCRIPTION(shift_drag_layer, zmk_layer_state_changed);

static const struct behavior_driver_api shift_drag_api = {
    .binding_pressed = shift_pressed,
    .binding_released = shift_released,
};
#define SHIFT_DRAG_INST(n) \
    BEHAVIOR_DT_INST_DEFINE(n, NULL, NULL, NULL, NULL, POST_KERNEL, \
                           CONFIG_KERNEL_INIT_PRIORITY_DEFAULT, &shift_drag_api);
DT_INST_FOREACH_STATUS_OKAY(SHIFT_DRAG_INST)
