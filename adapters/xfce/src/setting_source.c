#include "setting_source.h"

#include <stddef.h>

#include "input_text.h"

const char *setting_source_lookup(const setting_source *source, const char *key)
{
    if (!source || !source->lookup) {
        return NULL;
    }
    return source->lookup(source->self, key);
}

bool setting_source_bool(const setting_source *source, const char *key, bool fallback)
{
    optional_bool value = input_bool_from_text(setting_source_lookup(source, key));

    return value.is_set ? value.value : fallback;
}

int setting_source_int(const setting_source *source, const char *key, int fallback)
{
    optional_int value = input_int_from_text(setting_source_lookup(source, key));

    return value.is_set ? value.value : fallback;
}
