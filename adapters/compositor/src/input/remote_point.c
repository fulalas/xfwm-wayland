#include "remote_point.h"

static double clamp(double value, double low, double high);

bool remote_point_normalize(const wm_rect *output, const wm_rect *layout, double x, double y,
                            double *nx, double *ny)
{
    if (wm_rect_is_empty(output) || wm_rect_is_empty(layout)) {
        return false;
    }
    double lx = output->x + clamp(x, 0, output->width - 1);
    double ly = output->y + clamp(y, 0, output->height - 1);
    *nx = (lx - layout->x) / (double) layout->width;
    *ny = (ly - layout->y) / (double) layout->height;
    return true;
}

static double clamp(double value, double low, double high)
{
    if (value < low) {
        return low;
    }
    return value > high ? high : value;
}
