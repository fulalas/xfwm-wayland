#include "pointer_warp.h"

bool pointer_warp_target(const pointer_warp *warp, double *x, double *y)
{
    if (warp->to_x < 0 || warp->to_y < 0 || warp->to_x >= warp->width ||
        warp->to_y >= warp->height) {
        return false;
    }
    *x = warp->cursor_x + (warp->to_x - warp->from_x) / warp->scale;
    *y = warp->cursor_y + (warp->to_y - warp->from_y) / warp->scale;
    return true;
}
