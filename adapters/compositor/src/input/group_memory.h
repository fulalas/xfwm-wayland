#ifndef COMPOSITOR_GROUP_MEMORY_H
#define COMPOSITOR_GROUP_MEMORY_H

#include <stdbool.h>
#include <stdint.h>
#include <sys/types.h>

#include "compositor/services.h"

typedef struct group_window {
    const void *handle;
    pid_t pid;
    const char *app_class;
    const char *instance;
} group_window;

typedef struct group_memory group_memory;

group_memory *group_memory_create(void);
void group_memory_destroy(group_memory *memory);
void group_memory_configure(group_memory *memory, const keyboard_prefs *prefs,
                            bool layouts_changed);
bool group_memory_follows_windows(const group_memory *memory);
void group_memory_store(group_memory *memory, const group_window *window, uint32_t group);
uint32_t group_memory_choose(group_memory *memory, const group_window *window, uint32_t count);
void group_memory_forget(group_memory *memory, const void *handle);

#endif
