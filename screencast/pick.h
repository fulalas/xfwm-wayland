#ifndef SCREENCAST_PICK_H
#define SCREENCAST_PICK_H

#include <stdbool.h>
#include <stddef.h>

typedef struct screencast_output {
    const void *id;
    const char *name;
} screencast_output;

enum { SCREENCAST_WINDOW_OUTPUTS = 8 };

typedef struct screencast_window {
    bool focused;
    const void *outputs[SCREENCAST_WINDOW_OUTPUTS];
    size_t output_count;
} screencast_window;

const char *screencast_pick(const screencast_output *outputs, size_t output_count,
                            const screencast_window *windows, size_t window_count);

#endif
