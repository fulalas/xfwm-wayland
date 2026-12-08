#ifndef XFCE_ACTIVE_LAYOUT_H
#define XFCE_ACTIVE_LAYOUT_H

#include <stdbool.h>
#include <xfconf/xfconf.h>

#include "compositor/services.h"

typedef struct active_layout {
    keyboard_layout current;
    bool is_known;
} active_layout;

int active_layout_report(active_layout *state, XfconfChannel *channel,
                         const keyboard_layout *reported);
int active_layout_requested(const active_layout *state, XfconfChannel *channel);

#endif
