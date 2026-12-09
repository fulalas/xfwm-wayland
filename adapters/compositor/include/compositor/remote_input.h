#ifndef COMPOSITOR_REMOTE_INPUT_H
#define COMPOSITOR_REMOTE_INPUT_H

#include <stdbool.h>
#include <stdint.h>

typedef enum remote_input_kind {
    REMOTE_INPUT_MOTION,
    REMOTE_INPUT_MOTION_ABSOLUTE,
    REMOTE_INPUT_BUTTON,
    REMOTE_INPUT_AXIS,
    REMOTE_INPUT_AXIS_DISCRETE,
    REMOTE_INPUT_KEYCODE,
    REMOTE_INPUT_KEYSYM,
    REMOTE_INPUT_RELEASE,
} remote_input_kind;

typedef enum remote_input_axis {
    REMOTE_AXIS_VERTICAL,
    REMOTE_AXIS_HORIZONTAL,
} remote_input_axis;

typedef struct remote_input_event {
    remote_input_kind kind;
    double x;
    double y;
    const char *output;
    uint32_t code;
    int32_t steps;
    bool pressed;
    bool finish;
} remote_input_event;

#endif
