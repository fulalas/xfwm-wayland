#ifndef COMPOSITOR_CLICK_FOCUS_H
#define COMPOSITOR_CLICK_FOCUS_H

#include "pointer_target.h"
#include "seat.h"

void click_focus(seat *seat, const pointer_hit *hit, bool by_touch);

#endif
