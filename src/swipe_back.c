/*
 * Swipe-back input processor (relative motion)
 * compatible: "zmk,input-processor-swipe-back"
 *
 * param1 = threshold_dx (positive). Triggers when accumulated dx <= -threshold_dx
 * param2 = max_ydrift (positive). Requires |accumulated dy| <= max_ydrift
 */

#define DT_DRV_COMPAT zmk_input_processor_swipe_back
#include <stdlib.h>  // abs()
#include <zmk/virtual_key_position.h> // ZMK_VIRTUAL_KEY_POSITION_BEHAVIOR_INPUT_PROCESSOR()

#include <zephyr/device.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/input/input.h>

#include <drivers/input_processor.h>
#include <zmk/behavior.h>
#include <zmk/keymap.h>

LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

struct swipe_back_config {
    uint8_t index;
    uint16_t timeout_ms;
    uint16_t cooldown_ms;
    size_t size;
    const struct zmk_behavior_binding *bindings;
};

struct swipe_back_data {
    int32_t dx;
    int32_t dy;
    int64_t start_ms;
    int64_t cooldown_until_ms;
    bool tracking;
    int64_t last_log_ms;
};

static inline void reset_gesture(struct swipe_back_data *d) {
    d->dx = 0;
    d->dy = 0;
    d->start_ms = 0;
    d->tracking = false;
}

static int swipe_back_init(const struct device *dev) {
    struct swipe_back_data *data = dev->data;
    data->dx = 0;
    data->dy = 0;
    data->start_ms = 0;
    data->cooldown_until_ms = 0;
    data->tracking = false;
    data->last_log_ms = 0;
    return 0;
}

static int swipe_back_handle_event(const struct device *dev, struct input_event *event, uint32_t param1,
                                   uint32_t param2, struct zmk_input_processor_state *state) {
    const struct swipe_back_config *cfg = dev->config;
    struct swipe_back_data *data = dev->data;

    // Solo nos interesan movimientos relativos X/Y
    if (event->type != INPUT_EV_REL) {
        return 0;
    }
    if (event->code != INPUT_REL_X && event->code != INPUT_REL_Y) {
        return 0;
    }

    const int32_t threshold_dx = (int32_t)param1;
    const int32_t max_ydrift = (int32_t)param2;

    if (threshold_dx <= 0) {
        return 0; // sin threshold no tiene sentido
    }

    int64_t now = k_uptime_get();

    // Cooldown: no dispares de nuevo por un rato
    if (now < data->cooldown_until_ms) {
        return 0;
    }

    // Inicio / ventana de gesto
    if (!data->tracking) {
        data->tracking = true;
        data->start_ms = now;
        data->dx = 0;
        data->dy = 0;
    }

    // Si se pasó el timeout, reseteo la acumulación (nuevo gesto)
    if ((now - data->start_ms) > cfg->timeout_ms) {
        data->start_ms = now;
        data->dx = 0;
        data->dy = 0;
    }

    if (event->code == INPUT_REL_X) {
        data->dx += (int32_t)event->value;
    } else { // INPUT_REL_Y
        data->dy += (int32_t)event->value;
    }

    if (now - data->last_log_ms > 40) {
        LOG_DBG("swipe_back code=%s val=%d dx=%d dy=%d",
                (event->code == INPUT_REL_X) ? "X" : "Y",
                (int)event->value, (int)data->dx, (int)data->dy);
        data->last_log_ms = now;
    }

    if (data->dx <= -threshold_dx) {
        LOG_DBG("near-fire dx=%d thr=%d dy=%d drift=%d",
                (int)data->dx, (int)threshold_dx, (int)data->dy, (int)max_ydrift);
    }

    // Condición de swipe-back: hacia la izquierda fuerte, poco drift vertical
    if (data->dx <= -threshold_dx && abs(data->dy) <= max_ydrift) {
        struct zmk_behavior_binding_event behavior_event = {
            .position = ZMK_VIRTUAL_KEY_POSITION_BEHAVIOR_INPUT_PROCESSOR(state->input_device_index, cfg->index),
            .timestamp = now,
#if IS_ENABLED(CONFIG_ZMK_SPLIT)
            .source = ZMK_POSITION_STATE_CHANGE_SOURCE_LOCAL,
#endif
        };

        LOG_INF("SWIPE FIRE dx=%d dy=%d thr=%d drift=%d",
        data->dx, data->dy, threshold_dx, max_ydrift);

        // Tap: press + release
        for (size_t i = 0; i < cfg->size; i++) {
            int ret = zmk_behavior_invoke_binding(&cfg->bindings[i], behavior_event, 1);
            if (ret < 0) {
                return ret;
            }
            ret = zmk_behavior_invoke_binding(&cfg->bindings[i], behavior_event, 0);
            if (ret < 0) {
                return ret;
            }
        }

        data->cooldown_until_ms = now + cfg->cooldown_ms;
        reset_gesture(data);

        // Si querés que el movimiento que disparó el gesto no siga al cursor,
        // dejamos STOP. Si preferís que el cursor igual se mueva, cambiá a 0.
        return ZMK_INPUT_PROC_STOP;
    }

    return 0;
}

static const struct zmk_input_processor_driver_api swipe_back_driver_api = {
    .handle_event = swipe_back_handle_event,
};

static int swipe_back_init(const struct device *dev) {
    struct swipe_back_data *data = dev->data;
    data->dx = 0;
    data->dy = 0;
    data->start_ms = 0;
    data->cooldown_until_ms = 0;
    data->tracking = false;
    return 0;
}

#define SWIPE_BACK_INST(n)                                                                          \
    static const struct zmk_behavior_binding swipe_back_bindings_##n[] = {                          \
        LISTIFY(DT_INST_PROP_LEN(n, bindings), ZMK_KEYMAP_EXTRACT_BINDING, (, ), DT_DRV_INST(n))     \
    };                                                                                              \
    static struct swipe_back_data swipe_back_data_##n;                                               \
    static const struct swipe_back_config swipe_back_config_##n = {                                  \
        .index = n,                                                                                  \
        .timeout_ms = DT_INST_PROP_OR(n, timeout_ms, 120),                                           \
        .cooldown_ms = DT_INST_PROP_OR(n, cooldown_ms, 250),                                         \
        .size = ARRAY_SIZE(swipe_back_bindings_##n),                                                 \
        .bindings = swipe_back_bindings_##n,                                                         \
    };                                                                                               \
    DEVICE_DT_INST_DEFINE(n, swipe_back_init, NULL, &swipe_back_data_##n, &swipe_back_config_##n,    \
                          POST_KERNEL, CONFIG_KERNEL_INIT_PRIORITY_DEFAULT, &swipe_back_driver_api);

DT_INST_FOREACH_STATUS_OKAY(SWIPE_BACK_INST)
