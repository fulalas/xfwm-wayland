#ifndef XFCE_REMOTE_DESKTOP_CALLS_H
#define XFCE_REMOTE_DESKTOP_CALLS_H

#include <glib.h>
#include <stdbool.h>
#include <stdint.h>

#include "compositor/remote_input.h"

enum {
    REMOTE_DEVICE_KEYBOARD = 1,
    REMOTE_DEVICE_POINTER = 2,
    REMOTE_DEVICES_AVAILABLE = REMOTE_DEVICE_KEYBOARD | REMOTE_DEVICE_POINTER,
};

uint32_t remote_desktop_devices(GVariant *options);
GVariant *remote_desktop_streams(GVariant *results);
GVariant *remote_desktop_start_results(GVariant *streams, uint32_t devices);
bool remote_desktop_event(const char *method, GVariant *parameters, uint32_t devices,
                          GVariant *streams, remote_input_event *event);

#endif
