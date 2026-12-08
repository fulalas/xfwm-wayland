#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "group_memory.h"

enum {
    CLASS_MAX = 128,
};

typedef struct group_entry {
    const void *handle;
    pid_t pid;
    char app_class[CLASS_MAX];
    uint32_t group;
} group_entry;

struct group_memory {
    keyboard_group_policy policy;
    char defaults[KEYBOARD_GROUPS_MAX][PREFS_TEXT_MAX];
    size_t default_count;
    group_entry *entries;
    size_t count;
    size_t capacity;
};

static group_entry *window_entry(group_memory *memory, const void *handle);
static group_entry *add_entry(group_memory *memory, const group_window *window);
static const group_entry *remembered(const group_memory *memory, const group_window *window);
static bool same_app(const group_entry *entry, const group_window *window);
static uint32_t default_group(const group_memory *memory, const group_window *window,
                              uint32_t count);
static bool list_has_class(const char *list, const char *app_class);

group_memory *group_memory_create(void)
{
    return calloc(1, sizeof(group_memory));
}

void group_memory_destroy(group_memory *memory)
{
    if (memory != NULL) {
        free(memory->entries);
        free(memory);
    }
}

void group_memory_configure(group_memory *memory, const keyboard_prefs *prefs,
                            bool layouts_changed)
{
    if (layouts_changed || prefs->group_policy != memory->policy) {
        memory->count = 0;
    }
    memory->policy = prefs->group_policy;
    memory->default_count = prefs->group_default_count;
    memcpy(memory->defaults, prefs->group_defaults, sizeof(memory->defaults));
}

bool group_memory_follows_windows(const group_memory *memory)
{
    return memory->policy != KEYBOARD_GROUP_GLOBAL;
}

void group_memory_store(group_memory *memory, const group_window *window, uint32_t group)
{
    if (!group_memory_follows_windows(memory)) {
        return;
    }
    group_entry *entry = window_entry(memory, window->handle);
    if (entry == NULL) {
        entry = add_entry(memory, window);
    }
    if (entry != NULL) {
        entry->group = group;
    }
    if (memory->policy != KEYBOARD_GROUP_PER_APP) {
        return;
    }
    for (size_t i = 0; i < memory->count; i++) {
        if (same_app(&memory->entries[i], window)) {
            memory->entries[i].group = group;
        }
    }
}

uint32_t group_memory_choose(group_memory *memory, const group_window *window, uint32_t count)
{
    const group_entry *entry = remembered(memory, window);
    uint32_t group = entry != NULL && entry->group < count ? entry->group
                                                           : default_group(memory, window, count);
    group_memory_store(memory, window, group);
    return group;
}

void group_memory_forget(group_memory *memory, const void *handle)
{
    group_entry *entry = window_entry(memory, handle);
    if (entry != NULL) {
        *entry = memory->entries[--memory->count];
    }
}

static group_entry *window_entry(group_memory *memory, const void *handle)
{
    for (size_t i = 0; i < memory->count; i++) {
        if (memory->entries[i].handle == handle) {
            return &memory->entries[i];
        }
    }
    return NULL;
}

static group_entry *add_entry(group_memory *memory, const group_window *window)
{
    if (memory->count == memory->capacity) {
        size_t capacity = memory->capacity > 0 ? memory->capacity * 2 : 8;
        group_entry *entries = realloc(memory->entries, capacity * sizeof(*entries));
        if (entries == NULL) {
            return NULL;
        }
        memory->entries = entries;
        memory->capacity = capacity;
    }
    group_entry *entry = &memory->entries[memory->count++];
    *entry = (group_entry){.handle = window->handle, .pid = window->pid};
    snprintf(entry->app_class, sizeof(entry->app_class), "%s",
             window->app_class != NULL ? window->app_class : "");
    return entry;
}

static const group_entry *remembered(const group_memory *memory, const group_window *window)
{
    for (size_t i = 0; i < memory->count; i++) {
        const group_entry *entry = &memory->entries[i];
        bool matches = memory->policy == KEYBOARD_GROUP_PER_APP ? same_app(entry, window)
                                                                : entry->handle == window->handle;
        if (matches) {
            return entry;
        }
    }
    return NULL;
}

static bool same_app(const group_entry *entry, const group_window *window)
{
    if (entry->pid > 0 || window->pid > 0) {
        return entry->pid == window->pid;
    }
    return window->app_class != NULL && window->app_class[0] != '\0'
           && strncmp(entry->app_class, window->app_class, sizeof(entry->app_class) - 1) == 0;
}

static uint32_t default_group(const group_memory *memory, const group_window *window,
                              uint32_t count)
{
    for (uint32_t i = 1; i < count && i < memory->default_count; i++) {
        if (list_has_class(memory->defaults[i], window->app_class)
            || list_has_class(memory->defaults[i], window->instance)) {
            return i;
        }
    }
    return 0;
}

static bool list_has_class(const char *list, const char *app_class)
{
    if (app_class == NULL || app_class[0] == '\0') {
        return false;
    }
    size_t class_length = strlen(app_class);
    for (const char *item = list; *item != '\0';) {
        size_t length = strcspn(item, ",");
        if (length == class_length && strncasecmp(item, app_class, length) == 0) {
            return true;
        }
        item += length + (item[length] == ',' ? 1 : 0);
    }
    return false;
}
