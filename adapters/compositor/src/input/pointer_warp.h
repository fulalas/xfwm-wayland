#ifndef COMPOSITOR_POINTER_WARP_H
#define COMPOSITOR_POINTER_WARP_H

#include <stdbool.h>

typedef struct pointer_warp {
    double cursor_x;
    double cursor_y;
    double from_x;
    double from_y;
    double to_x;
    double to_y;
    int width;
    int height;
    double scale;
} pointer_warp;

bool pointer_warp_target(const pointer_warp *warp, double *x, double *y);

#endif
