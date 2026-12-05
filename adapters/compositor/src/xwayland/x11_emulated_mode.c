#include "x11_emulated_mode.h"

wm_rect x11_emulated_mode_pick(const uint32_t *words, uint32_t count, wm_point monitor)
{
    for (uint32_t i = 0; i + X11_EMULATED_RECT_WORDS <= count; i += X11_EMULATED_RECT_WORDS) {
        wm_rect rect = {(int32_t) words[i], (int32_t) words[i + 1], (int32_t) words[i + 2],
                        (int32_t) words[i + 3]};
        if (rect.x == monitor.x && rect.y == monitor.y && !wm_rect_is_empty(&rect)) {
            return rect;
        }
    }
    return (wm_rect){0, 0, 0, 0};
}
