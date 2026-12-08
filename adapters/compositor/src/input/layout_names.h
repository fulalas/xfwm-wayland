#ifndef COMPOSITOR_LAYOUT_NAMES_H
#define COMPOSITOR_LAYOUT_NAMES_H

#include <stdint.h>

#include "compositor/services.h"

typedef struct layout_names_rules {
    const char *layouts;
    const char *variants;
    const char *default_layouts;
    const char *default_variants;
} layout_names_rules;

void layout_names_build(const layout_names_rules *rules, uint32_t count, keyboard_layout *out);

#endif
