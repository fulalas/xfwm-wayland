#include <stdbool.h>
#include <string.h>

#include "layout_names.h"

static const char fallback_layout[] = "us";

static bool is_empty(const char *text);
static void append_entries(char *target, const char *list, uint32_t count);

void layout_names_build(const layout_names_rules *rules, uint32_t count, keyboard_layout *out)
{
    const char *layouts = rules->layouts;
    const char *variants = rules->variants;
    if (is_empty(layouts)) {
        layouts = is_empty(rules->default_layouts) ? fallback_layout : rules->default_layouts;
        variants = rules->default_variants;
    }
    *out = (keyboard_layout){.count = count};
    append_entries(out->layouts, layouts, count);
    append_entries(out->variants, variants, count);
}

static bool is_empty(const char *text)
{
    return text == NULL || text[0] == '\0';
}

static void append_entries(char *target, const char *list, uint32_t count)
{
    size_t used = 0;
    for (uint32_t i = 0; i < count; i++) {
        size_t length = list != NULL ? strcspn(list, ",") : 0;
        size_t separator = i > 0 ? 1 : 0;
        if (used + separator + length >= PREFS_TEXT_MAX) {
            return;
        }
        if (separator) {
            target[used++] = ',';
        }
        if (length > 0) {
            memcpy(target + used, list, length);
            used += length;
        }
        list = list != NULL && list[length] == ',' ? list + length + 1 : NULL;
    }
}
