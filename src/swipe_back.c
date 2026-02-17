#define DT_DRV_COMPAT zmk_input_processor_swipe_back

#include <zephyr/device.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/util.h>
#include <zephyr/input/input.h>

#include <drivers/input_processor.h>
#include <zmk/behavior.h>
#include <zmk/keymap.h>

struct swipe_back_config {
    struct zmk_behavior_binding binding;
    uint16_t timeout_ms;
    uint16_t cooldown_ms;
};

struct swipe_back_data {
    int32_t dx;
    int32_t dy;

    uint32_t threshold_dx;   // param1
    uint32_t max_ydrift;     // param2

    int64_t last_trigger_ms;
    struct k_work_delayable idle_work;
    const struct device *dev;
};

static void swipe_back_idle_work(struct k_work *work) {
    struct swipe_back_data *data =
        CONTAINER_OF(work, struct swipe_back_data, idle_work.work);

    const struct device *dev = data->dev;
    const struct swipe_back_config *cfg = dev->config;

    const int64_t now = k_uptime_get();

    int32_t dx = data->dx;
    int32_t dy = data->dy;

    data->dx = 0;
    data->dy = 0;

    if ((now - data->last_trigger_ms) < cfg->cooldown_ms) {
        return;
    }

    // swipe izquierda: dx negativo grande, dy chico
    if (dx <= -(int32_t)data->threshold_dx && ABS(dy) <= (int32_t)data->max_ydrift) {
        struct zmk_behavior_binding_event evt = {
            .layer = 0,
            .position = 0,
            .timestamp = now,
        };

        // “tap” del binding: press + release
        (void)zmk_behavior_invoke_binding(&cfg->binding, evt, true);
        (void)zmk_behavior_invoke_binding(&cfg->binding, evt, false);

        data->last_trigger_ms = now;
    }
}

static int swipe_back_handle_event(struct input_processor_state *state,
                                   struct input_event *event,
                                   uint32_t param1,
                                   uint32_t param2,
                                   struct input_processor_state *result_state) {
    ARG_UNUSED(result_state);

    struct swipe_back_data *data = (struct swipe_back_data *)state->dev->data;
    const struct swipe_back_config *cfg = state->dev->config;

    data->threshold_dx = param1;
    data->max_ydrift = param2;

    if (event->type == INPUT_EV_REL) {
        if (event->code == INPUT_REL_X) {
            data->dx += event->value;
            k_work_reschedule(&data->idle_work, K_MSEC(cfg->timeout_ms));
        } else if (event->code == INPUT_REL_Y) {
            data->dy += event->value;
            k_work_reschedule(&data->idle_work, K_MSEC(cfg->timeout_ms));
        }
    }

    return ZMK_INPUT_PROC_CONTINUE;
}

static int swipe_back_init(const struct device *dev) {
    struct swipe_back_data *data = dev->data;

    data->dev = dev;
    data->dx = 0;
    data->dy = 0;
    data->last_trigger_ms = 0;

    k_work_init_delayable(&data->idle_work, swipe_back_idle_work);
    return 0;
}

static const struct input_processor_driver_api swipe_back_api = {
    .handle_event = swipe_back_handle_event,
};

#define SWIPE_BACK_INST(n)                                                         \
    static struct swipe_back_data swipe_back_data_##n;                             \
    static const struct swipe_back_config swipe_back_config_##n = {                \
        .binding = ZMK_KEYMAP_EXTRACT_BINDING(DT_DRV_INST(n), bindings),           \
        .timeout_ms = DT_PROP_OR(DT_DRV_INST(n), timeout_ms, 120),                 \
        .cooldown_ms = DT_PROP_OR(DT_DRV_INST(n), cooldown_ms, 250),               \
    };                                                                             \
    DEVICE_DT_INST_DEFINE(n,                                                       \
                          swipe_back_init,                                         \
                          NULL,                                                    \
                          &swipe_back_data_##n,                                    \
                          &swipe_back_config_##n,                                  \
                          POST_KERNEL,                                             \
                          CONFIG_KERNEL_INIT_PRIORITY_DEFAULT,                     \
                          &swipe_back_api);

DT_INST_FOREACH_STATUS_OKAY(SWIPE_BACK_INST)
