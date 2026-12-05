#ifndef COMPOSITOR_X11_EMULATED_MODE_H
#define COMPOSITOR_X11_EMULATED_MODE_H

#include <stdint.h>

#include "wm/geometry.h"

enum {
    X11_EMULATED_RECT_WORDS = 4,
    X11_EMULATED_MODE_WORDS = 16 * X11_EMULATED_RECT_WORDS,
};

wm_rect x11_emulated_mode_pick(const uint32_t *words, uint32_t count, wm_point monitor);

#endif
