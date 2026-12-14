#ifndef APP_SESSION_BUS_H
#define APP_SESSION_BUS_H

#include <glib.h>

GPid app_session_bus_start(void);
void app_session_bus_stop(GPid bus);

#endif
