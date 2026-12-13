#ifndef HELPER_APP_ID_TRIM_H
#define HELPER_APP_ID_TRIM_H

#include <stdbool.h>

static inline bool app_id_trim(char *app_id)
{
    char *cut = NULL;

    for (char *c = app_id; *c; c++) {
        if (*c == '-' || *c == '_') {
            cut = c;
        }
    }

    if (!cut || cut == app_id) {
        return false;
    }
    *cut = '\0';
    return true;
}

#endif
