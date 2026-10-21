#include "circular_scroll.h"
#include <math.h>
#include <string.h>
#define PI_F 3.14159265358979323846f

void circular_reset(struct circular_state *s) { memset(s, 0, sizeof(*s)); }

int circular_sample(struct circular_state *s, const struct circular_config *cfg,
                    int32_t dx, int32_t dy, int64_t now) {
    if (now - s->last_motion >= cfg->timeout_ms) {
        circular_reset(s);
    }
    if (!dx && !dy) { return 0; }
    s->last_motion = now;
    /* Integrate subpixel/quantized motion rather than throwing small deltas away. */
    s->pending_x += dx;
    s->pending_y += dy;
    if (fabsf(s->pending_x) + fabsf(s->pending_y) < 2.0f) { return 0; }
    s->x[s->index] = s->pending_x;
    s->y[s->index] = s->pending_y;
    s->pending_x = s->pending_y = 0;
    s->index = (s->index + 1) % 3;
    if (s->count < 3) { s->count++; }
    float x = 0, y = 0;
    for (unsigned i = 0; i < s->count; i++) { x += s->x[i]; y += s->y[i]; }
    if (x * x + y * y < 1.0f) { return 0; }
    float angle = atan2f(y, x);
    if (!s->tracking) {
        s->angle = angle;
        s->tracking = true;
        s->last_report = now;
        return 0;
    }
    float delta = angle - s->angle;
    if (delta > PI_F) { delta -= 2 * PI_F; }
    if (delta < -PI_F) { delta += 2 * PI_F; }
    s->angle = angle;
    /* A tangent U-turn is not half a circle. Re-seed after an abrupt reversal
     * or an undersampled jump; ordinary smooth changes retain signed residue. */
    if (fabsf(delta) > 2.0f * PI_F / 3.0f) {
        circular_reset(s);
        s->last_motion = now;
        return 0;
    }
    s->remainder += delta;
    if (now - s->last_report < cfg->report_interval_ms) { return 0; }
    int steps = (int)(s->remainder / cfg->radians_per_step);
    int limit = cfg->max_steps ? (int)cfg->max_steps : 8;
    if (steps > limit) { steps = limit; }
    if (steps < -limit) { steps = -limit; }
    s->remainder -= steps * cfg->radians_per_step;
    if (steps) { s->last_report = now; }
    /* Pointer coordinates: +Y down => positive tangent rotation is clockwise.
     * HID wheel: negative is down. A rigid 90-degree rotation preserves sign. */
    return -steps;
}

