#define DT_DRV_COMPAT zmk_input_processor_circular_scroll
#include <zephyr/kernel.h>
#include <zephyr/sys/atomic.h>
#include <drivers/input_processor.h>
#include <zmk/event_manager.h>
#include <zmk/events/layer_state_changed.h>
#include <zmk/events/keycode_state_changed.h>
#include <dt-bindings/zmk/keys.h>
#include "circular_scroll.h"
#include "shift_drag.h"

/* Low bits hold layer 1/2 activity; upper bits invalidate gesture state.
 * Layer 2 wins when both are held. Only the input thread owns gesture state. */
static atomic_t layer_generation;
static int layer_changed(const zmk_event_t *eh) {
    const struct zmk_layer_state_changed *ev = as_zmk_layer_state_changed(eh);
    if (ev->layer == 1 || ev->layer == 2) {
        atomic_val_t old, next;
        atomic_val_t bit = ev->layer == 1 ? 1 : 2;
        do {
            old = atomic_get(&layer_generation);
            next = ((old + 4) & ~3) | (old & 3);
            next = ev->state ? next | bit : next & ~bit;
        } while (!atomic_cas(&layer_generation, old, next));
    }
    return ZMK_EV_EVENT_BUBBLE;
}
ZMK_LISTENER(circular_layer, layer_changed);
ZMK_SUBSCRIPTION(circular_layer, zmk_layer_state_changed);

struct circular_device_config {
    struct circular_config scroll, volume;
};

struct circular_data {
    struct circular_state gesture;
    atomic_val_t generation;
    int32_t dx, dy;
    int32_t normal_x;
    bool partial, buttons_pending, discard_frame;
};
static int circular_handle(const struct device *dev, struct input_event *ev,
                           uint32_t p1, uint32_t p2,
                           struct zmk_input_processor_state *state) {
    ARG_UNUSED(p1); ARG_UNUSED(p2); ARG_UNUSED(state);
    if (shift_drag_track(ev)) { return ZMK_INPUT_PROC_STOP; }
    struct circular_data *d = dev->data;
    atomic_val_t generation = atomic_get(&layer_generation);
    bool volume = (generation & 3) == 1;
    bool active = generation & 3;
    const struct circular_device_config *cfg = dev->config;
    bool xy = ev->type == INPUT_EV_REL &&
              (ev->code == INPUT_REL_X || ev->code == INPUT_REL_Y);
    if (generation != d->generation) {
        circular_reset(&d->gesture);
        d->dx = d->dy = 0;
        d->discard_frame = d->partial;
        d->generation = generation;
    }
    /* Cirque sends X (not synced), then Y (synced). If a layer transition
     * splits that pair, cancel the X already held by ZMK's listener and discard
     * the trailing Y. This prevents stale cursor motion on the transition. */
    if (d->discard_frame && xy) {
        ev->code = INPUT_REL_X;
        ev->value = -d->normal_x;
        d->normal_x = 0;
        if (ev->sync) {
            d->discard_frame = d->partial = d->buttons_pending = false;
        }
        return ZMK_INPUT_PROC_CONTINUE;
    }
    if (!active) {
        if (xy && ev->code == INPUT_REL_X) { d->normal_x += ev->value; }
        d->partial = !ev->sync;
        if (ev->sync) { d->normal_x = 0; d->buttons_pending = false; }
        return ZMK_INPUT_PROC_CONTINUE;
    }
    if (ev->type == INPUT_EV_KEY) {
        d->buttons_pending = !ev->sync;
        return ZMK_INPUT_PROC_CONTINUE;
    }
    bool wheel = ev->type == INPUT_EV_REL &&
                 (ev->code == INPUT_REL_WHEEL || ev->code == INPUT_REL_HWHEEL);
    if (!xy && !wheel) { return ZMK_INPUT_PROC_CONTINUE; }
    d->partial = !ev->sync;
    if (xy) {
        if (ev->code == INPUT_REL_X) { d->dx += ev->value; }
        else { d->dy += ev->value; }
    }
    if (!ev->sync) { return ZMK_INPUT_PROC_STOP; }
    int scroll = circular_sample(&d->gesture, volume ? &cfg->volume : &cfg->scroll, d->dx, d->dy, k_uptime_get());
    d->dx = d->dy = 0;
    if (volume && scroll) {
        /* One complete consumer-key tap per step; never leave volume held.
         * The volume config limits emission to one step per interval. */
        uint32_t key = scroll < 0 ? C_VOLUME_UP : C_VOLUME_DOWN;
        int64_t now = k_uptime_get();
        raise_zmk_keycode_state_changed_from_encoded(key, true, now);
        raise_zmk_keycode_state_changed_from_encoded(key, false, now);
    }
    if (volume) { scroll = 0; } /* Volume must never emit wheel or cursor motion. */
    ev->type = INPUT_EV_REL;
    ev->code = INPUT_REL_WHEEL;
    ev->value = scroll; /* Native wheel is swallowed in gesture modes, never duplicated. */
    bool flush = scroll || d->buttons_pending;
    d->buttons_pending = false;
    return flush ? ZMK_INPUT_PROC_CONTINUE : ZMK_INPUT_PROC_STOP;
}
static const struct zmk_input_processor_driver_api circular_api = {
    .handle_event = circular_handle,
};
#define CIRCULAR_INST(n) \
    BUILD_ASSERT(DT_INST_PROP(n, degrees_per_step) > 0); \
    BUILD_ASSERT(DT_INST_PROP(n, volume_degrees_per_step) > 0); \
    BUILD_ASSERT(DT_INST_PROP(n, timeout_ms) > 0); \
    BUILD_ASSERT(DT_INST_PROP(n, report_interval_ms) > 0); \
    BUILD_ASSERT(DT_INST_PROP(n, volume_report_interval_ms) > 0); \
    static struct circular_data circular_data_##n; \
    static const struct circular_device_config circular_config_##n = { \
        .scroll = { \
            .radians_per_step = DT_INST_PROP(n, degrees_per_step) * 0.01745329252f, \
            .timeout_ms = DT_INST_PROP(n, timeout_ms), \
            .report_interval_ms = DT_INST_PROP(n, report_interval_ms), \
            .max_steps = 8, \
        }, \
        .volume = { \
            .radians_per_step = DT_INST_PROP(n, volume_degrees_per_step) * 0.01745329252f, \
            .timeout_ms = DT_INST_PROP(n, timeout_ms), \
            .report_interval_ms = DT_INST_PROP(n, volume_report_interval_ms), \
            .max_steps = 1, \
        }, \
    }; \
    DEVICE_DT_INST_DEFINE(n, NULL, NULL, &circular_data_##n, &circular_config_##n, \
                          POST_KERNEL, CONFIG_KERNEL_INIT_PRIORITY_DEFAULT, &circular_api);
DT_INST_FOREACH_STATUS_OKAY(CIRCULAR_INST)
