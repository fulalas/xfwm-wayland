#include <stdbool.h>

#include "usable_area.h"

static bool range_hits(const strut_range *range, int limit, int start, int length);
static void cut_start(int *start, int *length, int boundary);
static void cut_end(int start, int *length, int boundary);

wm_rect usable_area_apply_strut(wm_rect usable, const strut_context *context, const strut *s)
{
    const wm_rect *out = &context->output;
    const wm_rect *root = &context->root;
    if (range_hits(&s->left, root->width, out->y, out->height)) {
        cut_start(&usable.x, &usable.width, root->x + s->left.size);
    }
    if (range_hits(&s->right, root->width, out->y, out->height)) {
        cut_end(usable.x, &usable.width, root->x + root->width - s->right.size);
    }
    if (range_hits(&s->top, root->height, out->x, out->width)) {
        cut_start(&usable.y, &usable.height, root->y + s->top.size);
    }
    if (range_hits(&s->bottom, root->height, out->x, out->width)) {
        cut_end(usable.y, &usable.height, root->y + root->height - s->bottom.size);
    }
    return usable;
}

static bool range_hits(const strut_range *range, int limit, int start, int length)
{
    if (range->size <= 0 || range->size >= limit) {
        return false;
    }
    return range->start < start + length && range->end >= start;
}

static void cut_start(int *start, int *length, int boundary)
{
    int end = *start + *length;
    if (boundary > *start) {
        *start = boundary < end ? boundary : end;
        *length = end - *start;
    }
}

static void cut_end(int start, int *length, int boundary)
{
    if (boundary < start + *length) {
        *length = boundary > start ? boundary - start : 0;
    }
}
