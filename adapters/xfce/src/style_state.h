#ifndef XFCE_STYLE_STATE_H
#define XFCE_STYLE_STATE_H

#include <stdbool.h>

#include "helper_protocol.h"
#include "xfce/environment.h"

typedef struct style_state {
    xfce_style current;
    xfce_style pending;
} style_state;

bool style_state_pending_differs(const style_state *state);
void style_state_apply(style_state *state, const helper_message *message);

#endif
