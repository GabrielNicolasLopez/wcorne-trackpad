"""Run portable C tests against the production algorithm and input adapter.
Requires Python 3 and GCC on PATH; generated Zephyr stubs live only in a temp dir.
"""
import pathlib
import subprocess
import tempfile

ROOT = pathlib.Path(__file__).resolve().parents[1]
STUB = r"""
#ifndef TEST_ZEPHYR_H
#define TEST_ZEPHYR_H
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#define ARG_UNUSED(x) (void)(x)
#define K_MUTEX_DEFINE(n) int n
#define K_FOREVER 0
static inline void k_mutex_lock(int *m,int t) {(void)m;(void)t;}
static inline void k_mutex_unlock(int *m) {(void)m;}
struct zmk_behavior_binding { int unused; };
struct zmk_behavior_binding_event { int unused; };
struct behavior_driver_api {
 int (*binding_pressed)(struct zmk_behavior_binding *, struct zmk_behavior_binding_event);
 int (*binding_released)(struct zmk_behavior_binding *, struct zmk_behavior_binding_event);
};
#define ZMK_BEHAVIOR_OPAQUE 0
#define LSHFT 0xe1
#define TAB 0x2b
int zmk_hid_mouse_button_press(int button);
int zmk_hid_mouse_button_release(int button);
int zmk_endpoints_send_mouse_report(void);
int zmk_keymap_highest_layer_active(void);
typedef long atomic_val_t;
typedef long atomic_t;
static inline long atomic_get(atomic_t *a) { return *a; }
static inline bool atomic_cas(atomic_t *a,long old,long next) {if(*a!=old)return false;*a=next;return true;}
int64_t k_uptime_get(void);
struct device { void *data; const void *config; };
struct input_event { int type, code, value; bool sync; };
struct zmk_input_processor_state { int unused; };
struct zmk_input_processor_driver_api {
 int (*handle_event)(const struct device *,struct input_event *,uint32_t,uint32_t,
                     struct zmk_input_processor_state *);
};
#define C_VOLUME_UP 0xe9
#define C_VOLUME_DOWN 0xea
int raise_zmk_keycode_state_changed_from_encoded(uint32_t key, bool pressed, int64_t time);
#define INPUT_EV_REL 2
#define INPUT_EV_KEY 1
#define INPUT_REL_X 0
#define INPUT_REL_Y 1
#define INPUT_REL_WHEEL 8
#define INPUT_REL_HWHEEL 6
#define INPUT_BTN_0 256
#define ZMK_INPUT_PROC_CONTINUE 0
#define ZMK_INPUT_PROC_STOP 1
struct zmk_layer_state_changed { uint8_t layer; bool state; };
typedef struct zmk_layer_state_changed zmk_event_t;
static inline const struct zmk_layer_state_changed *as_zmk_layer_state_changed(const zmk_event_t *e) {return e;}
#define ZMK_EV_EVENT_BUBBLE 0
#define ZMK_LISTENER(a,b)
#define ZMK_SUBSCRIPTION(a,b)
#define DT_INST_FOREACH_STATUS_OKAY(x)
#define DT_NODELABEL(x) 0
#define BEHAVIOR_DT_DEFINE(...)
#endif
"""
with tempfile.TemporaryDirectory(prefix="circular-tests-") as tmp:
    temp = pathlib.Path(tmp)
    for header in ["zephyr/kernel.h", "zephyr/sys/atomic.h", "drivers/input_processor.h",
                   "zmk/event_manager.h", "zmk/events/layer_state_changed.h",
                   "zmk/events/keycode_state_changed.h", "dt-bindings/zmk/keys.h", "zephyr/input/input.h", "drivers/behavior.h",
                   "zmk/behavior.h", "zmk/hid.h", "zmk/endpoints.h", "zmk/keymap.h"]:
        target = temp / header
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_text(STUB)
    for test in ["circular_scroll_test", "input_processor_test", "shift_drag_test"]:
        exe = temp / (test + ".exe")
        subprocess.run(["gcc", "-std=c99", "-Wall", "-Wextra", "-Werror", "-I", str(temp),
                        str(ROOT / "tests" / (test + ".c")), str(ROOT / "src/circular_scroll.c"),
                        "-lm", "-o", str(exe)], check=True)
        subprocess.run([str(exe)], check=True)
