#ifndef COMPOSITOR_REMOTE_POINT_H
#define COMPOSITOR_REMOTE_POINT_H

#include <stdbool.h>

#include "wm/geometry.h"

bool remote_point_normalize(const wm_rect *output, const wm_rect *layout, double x, double y,
                            double *nx, double *ny);

#endif
