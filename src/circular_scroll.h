#pragma once
#include <stdbool.h>
#include <stdint.h>

struct circular_config {
    float radians_per_step;
    uint32_t timeout_ms;
    uint32_t report_interval_ms;
    unsigned max_steps; /* Zero retains the default limit of eight. */
};
struct circular_state {
    float x[3], y[3], pending_x, pending_y, angle, remainder;
    unsigned index, count;
    int64_t last_motion, last_report;
    bool tracking;
};
void circular_reset(struct circular_state *s);
int circular_sample(struct circular_state *s, const struct circular_config *cfg,
                    int32_t dx, int32_t dy, int64_t now);
