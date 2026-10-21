#pragma once
#include <stdbool.h>
struct input_event;
/* True when a native primary-button edge was consumed as a middle tap. */
bool shift_drag_track(struct input_event *event);
