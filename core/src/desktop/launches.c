#include "launches.h"

#include <stdio.h>
#include <string.h>

#include "desktop_state.h"
#include "window_ops.h"

enum {
    LAUNCH_TIMEOUT_MS = 10000,
    LAUNCH_LATE_MS = 1000,
};

static int find(wm_desktop *desktop, const char *id);
static void drop_expired(wm_desktop *desktop);
static void remove_at(launch_set *launches, size_t index);
static uint32_t time_left(const wm_desktop *desktop, const launch_entry *entry);

void wm_launch_started(wm_desktop *desktop, const char *id)
{
    launch_set *launches = &desktop->launches;
    if (id == NULL || *id == '\0' || find(desktop, id) >= 0) {
        return;
    }
    if (launches->count == LAUNCHES_MAX) {
        remove_at(launches, 0);
    }
    launch_entry *entry = &launches->entries[launches->count++];
    *entry = (launch_entry) {.workspace = desktop->workspaces.current,
                             .expires_ms = timers_now(desktop) + LAUNCH_TIMEOUT_MS};
    snprintf(entry->id, sizeof(entry->id), "%s", id);
}

void wm_launch_finished(wm_desktop *desktop, const char *id)
{
    int index = find(desktop, id);
    if (index < 0) {
        return;
    }
    launch_entry *entry = &desktop->launches.entries[index];
    if (time_left(desktop, entry) > LAUNCH_LATE_MS) {
        entry->expires_ms = timers_now(desktop) + LAUNCH_LATE_MS;
    }
}

bool wm_window_launched(wm_desktop *desktop, wm_window *window, const char *id)
{
    int workspace;
    if (!launches_take(desktop, id, &workspace)) {
        return false;
    }
    bool fresh = timers_now(desktop) - window->mapped_ms < LAUNCH_LATE_MS;
    bool moved = fresh && window->parent == NULL && !window_is_sticky(window) &&
                 window->workspace != workspace;
    if (moved) {
        window_ops_send_to_workspace(desktop, window, workspace);
        present_flush(desktop);
    }
    return moved;
}

void launches_shift_workspaces(wm_desktop *desktop, int from, int delta)
{
    launch_set *launches = &desktop->launches;
    for (size_t i = 0; i < launches->count; i++) {
        if (launches->entries[i].workspace >= from) {
            launches->entries[i].workspace += delta;
        }
    }
}

bool launches_take(wm_desktop *desktop, const char *id, int *workspace)
{
    int index = find(desktop, id);
    if (index < 0) {
        return false;
    }
    *workspace = desktop->launches.entries[index].workspace;
    remove_at(&desktop->launches, (size_t) index);
    return true;
}

static int find(wm_desktop *desktop, const char *id)
{
    drop_expired(desktop);
    const launch_set *launches = &desktop->launches;
    for (size_t i = 0; id != NULL && i < launches->count; i++) {
        if (strcmp(launches->entries[i].id, id) == 0) {
            return (int) i;
        }
    }
    return -1;
}

static void drop_expired(wm_desktop *desktop)
{
    launch_set *launches = &desktop->launches;
    for (size_t i = launches->count; i > 0; i--) {
        if (time_left(desktop, &launches->entries[i - 1]) == 0) {
            remove_at(launches, i - 1);
        }
    }
}

static void remove_at(launch_set *launches, size_t index)
{
    memmove(&launches->entries[index], &launches->entries[index + 1],
            (launches->count - index - 1) * sizeof(launches->entries[0]));
    launches->count--;
}

static uint32_t time_left(const wm_desktop *desktop, const launch_entry *entry)
{
    int32_t left = (int32_t) (entry->expires_ms - timers_now(desktop));
    return left > 0 && left <= LAUNCH_TIMEOUT_MS ? (uint32_t) left : 0;
}
