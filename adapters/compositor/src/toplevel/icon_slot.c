#include <stdlib.h>
#include <string.h>

#include "icon_slot.h"

enum {
    SIZED_ICON_MAX = 4,
};

typedef struct sized_icon {
    icon_slot *slot;
    int pixels;
    cairo_surface_t *surface;
    bool done;
} sized_icon;

struct icon_slot {
    compositor *server;
    icon_listener listener;
    cairo_surface_t *surface;
    bool app_pixels;
    bool panel_wanted;
    char *app_name;
    unsigned serial;
    char *lookup_app_id;
    char *lookup_name;
    sized_icon sized[SIZED_ICON_MAX];
    size_t next_sized;
};

static void request_icon(icon_slot *slot, const char *app_id, const char *icon_name);
static void request_main(icon_slot *slot);
static void request_sized(sized_icon *entry);
static sized_icon *sized_entry(icon_slot *slot, int pixels);
static void lookup(icon_slot *slot, icon_request request);
static void handle_icon_found(void *context, cairo_surface_t *icon);
static void handle_sized_found(void *context, cairo_surface_t *icon);
static bool store_found(cairo_surface_t **target, cairo_surface_t *icon);
static bool panel_gets_surface(const icon_slot *slot);
static void forget_lookup(icon_slot *slot);
static void forget_sized(icon_slot *slot);
static void replace_surface(cairo_surface_t **target, cairo_surface_t *surface);
static void store_name(icon_slot *slot, const char *name);
static void notify(icon_slot *slot);
static bool same_name(const char *a, const char *b);
static bool same_pixels(cairo_surface_t *a, cairo_surface_t *b);
static void cancel_lookups(icon_slot *slot);
static void cancel_lookup(icon_slot *slot, void *context);

icon_slot *icon_slot_create(compositor *server, const icon_listener *listener)
{
    icon_slot *slot = calloc(1, sizeof(*slot));
    if (slot == NULL) {
        return NULL;
    }
    slot->server = server;
    slot->listener = *listener;
    for (size_t i = 0; i < SIZED_ICON_MAX; i++) {
        slot->sized[i].slot = slot;
    }
    return slot;
}

void icon_slot_destroy(icon_slot *slot)
{
    cancel_lookups(slot);
    replace_surface(&slot->surface, NULL);
    forget_lookup(slot);
    free(slot->app_name);
    free(slot);
}

void icon_slot_set(icon_slot *slot, cairo_surface_t *surface)
{
    icon_slot_set_app(slot, &(app_icon){NULL, NULL, surface});
}

void icon_slot_set_app(icon_slot *slot, const app_icon *icon)
{
    if (slot->app_pixels && icon->pixels != NULL && same_name(slot->app_name, icon->name) &&
        same_pixels(slot->surface, icon->pixels)) {
        return;
    }
    store_name(slot, icon->name);
    slot->app_pixels = icon->pixels != NULL;
    slot->serial++;
    replace_surface(&slot->surface, icon->pixels);
    const char *app_id = icon->app_id != NULL ? icon->app_id : "";
    if (icon->pixels == NULL && icon->name != NULL) {
        request_icon(slot, app_id, icon->name);
    } else {
        cancel_lookups(slot);
        forget_lookup(slot);
        if (icon->app_id != NULL) {
            icon_slot_lookup_app(slot, app_id);
        }
    }
    notify(slot);
}

void icon_slot_lookup_app(icon_slot *slot, const char *app_id)
{
    if (!slot->app_pixels && slot->app_name == NULL) {
        request_icon(slot, app_id != NULL ? app_id : "", "");
    }
}

void icon_slot_reload(icon_slot *slot)
{
    if (slot->lookup_name == NULL) {
        return;
    }
    cancel_lookups(slot);
    forget_sized(slot);
    request_main(slot);
    notify(slot);
}

cairo_surface_t *icon_slot_surface(const icon_slot *slot)
{
    return slot != NULL ? slot->surface : NULL;
}

cairo_surface_t *icon_slot_surface_at(icon_slot *slot, int pixels)
{
    if (slot == NULL) {
        return NULL;
    }
    if (pixels <= 0 || pixels == ICON_SLOT_SIZE || slot->lookup_name == NULL) {
        return slot->surface;
    }
    sized_icon *entry = sized_entry(slot, pixels);
    return entry->surface != NULL ? entry->surface : slot->surface;
}

const char *icon_slot_app_name(const icon_slot *slot)
{
    return slot != NULL ? slot->app_name : NULL;
}

cairo_surface_t *icon_slot_panel_pixels(icon_slot *slot)
{
    if (slot == NULL || !panel_gets_surface(slot)) {
        return NULL;
    }
    if (slot->lookup_name == NULL) {
        return slot->surface;
    }
    slot->panel_wanted = true;
    const sized_icon *entry = sized_entry(slot, ICON_SLOT_PANEL_SIZE);
    if (!entry->done) {
        return NULL;
    }
    return entry->surface != NULL ? entry->surface : slot->surface;
}

unsigned icon_slot_serial(const icon_slot *slot)
{
    return slot != NULL ? slot->serial : 0;
}

static void request_icon(icon_slot *slot, const char *app_id, const char *icon_name)
{
    cancel_lookups(slot);
    char *app_id_copy = strdup(app_id);
    char *name_copy = strdup(icon_name);
    forget_lookup(slot);
    if (app_id_copy == NULL || name_copy == NULL) {
        free(app_id_copy);
        free(name_copy);
        return;
    }
    slot->lookup_app_id = app_id_copy;
    slot->lookup_name = name_copy;
    request_main(slot);
}

static void request_main(icon_slot *slot)
{
    icon_request request = {.size = ICON_SLOT_SIZE, .done = handle_icon_found, .context = slot};
    lookup(slot, request);
}

static void request_sized(sized_icon *entry)
{
    entry->done = false;
    if (entry->pixels <= 0 || entry->slot->lookup_name == NULL) {
        return;
    }
    icon_request request = {.size = entry->pixels, .done = handle_sized_found, .context = entry};
    lookup(entry->slot, request);
}

static sized_icon *sized_entry(icon_slot *slot, int pixels)
{
    for (size_t i = 0; i < SIZED_ICON_MAX; i++) {
        if (slot->sized[i].pixels == pixels) {
            return &slot->sized[i];
        }
    }
    size_t index = slot->next_sized;
    if (slot->sized[index].pixels == ICON_SLOT_PANEL_SIZE) {
        index = (index + 1) % SIZED_ICON_MAX;
    }
    slot->next_sized = (index + 1) % SIZED_ICON_MAX;
    sized_icon *entry = &slot->sized[index];
    cancel_lookup(slot, entry);
    replace_surface(&entry->surface, NULL);
    entry->pixels = pixels;
    request_sized(entry);
    return entry;
}

static void lookup(icon_slot *slot, icon_request request)
{
    const compositor_services *services = slot->server->services;
    request.app_id = slot->lookup_app_id;
    request.icon_name = slot->lookup_name;
    services->lookup_icon(services->self, &request);
}

static void handle_icon_found(void *context, cairo_surface_t *icon)
{
    icon_slot *slot = context;
    if (!store_found(&slot->surface, icon)) {
        return;
    }
    if (slot->panel_wanted && panel_gets_surface(slot)) {
        const sized_icon *entry = sized_entry(slot, ICON_SLOT_PANEL_SIZE);
        if (entry->done && entry->surface == NULL) {
            slot->serial++;
        }
    }
    notify(slot);
}

static void handle_sized_found(void *context, cairo_surface_t *icon)
{
    sized_icon *entry = context;
    icon_slot *slot = entry->slot;
    entry->done = true;
    bool stored = store_found(&entry->surface, icon);
    bool for_panel = entry->pixels == ICON_SLOT_PANEL_SIZE && panel_gets_surface(slot) &&
                     (stored || slot->surface != NULL);
    if (for_panel) {
        slot->serial++;
    }
    if (stored || for_panel) {
        notify(slot);
    }
}

static bool store_found(cairo_surface_t **target, cairo_surface_t *icon)
{
    if (icon == NULL || icon == *target) {
        return false;
    }
    replace_surface(target, icon);
    return true;
}

static bool panel_gets_surface(const icon_slot *slot)
{
    return slot->app_pixels || slot->app_name == NULL;
}

static void forget_lookup(icon_slot *slot)
{
    free(slot->lookup_app_id);
    free(slot->lookup_name);
    slot->lookup_app_id = NULL;
    slot->lookup_name = NULL;
    forget_sized(slot);
}

static void forget_sized(icon_slot *slot)
{
    for (size_t i = 0; i < SIZED_ICON_MAX; i++) {
        replace_surface(&slot->sized[i].surface, NULL);
        slot->sized[i].pixels = 0;
    }
}

static void replace_surface(cairo_surface_t **target, cairo_surface_t *surface)
{
    if (*target == surface) {
        return;
    }
    if (*target != NULL) {
        cairo_surface_destroy(*target);
    }
    *target = surface != NULL ? cairo_surface_reference(surface) : NULL;
}

static void store_name(icon_slot *slot, const char *name)
{
    free(slot->app_name);
    slot->app_name = name != NULL ? strdup(name) : NULL;
}

static void notify(icon_slot *slot)
{
    slot->listener.changed(slot->listener.self);
}

static bool same_name(const char *a, const char *b)
{
    return a == b || (a != NULL && b != NULL && strcmp(a, b) == 0);
}

static bool same_pixels(cairo_surface_t *a, cairo_surface_t *b)
{
    if (a == b) {
        return true;
    }
    if (a == NULL || cairo_surface_get_type(a) != CAIRO_SURFACE_TYPE_IMAGE ||
        cairo_surface_get_type(b) != CAIRO_SURFACE_TYPE_IMAGE) {
        return false;
    }
    int height = cairo_image_surface_get_height(a);
    int stride = cairo_image_surface_get_stride(a);
    if (cairo_image_surface_get_format(a) != cairo_image_surface_get_format(b) ||
        cairo_image_surface_get_width(a) != cairo_image_surface_get_width(b) ||
        height != cairo_image_surface_get_height(b) ||
        stride != cairo_image_surface_get_stride(b)) {
        return false;
    }
    cairo_surface_flush(a);
    cairo_surface_flush(b);
    const unsigned char *a_data = cairo_image_surface_get_data(a);
    const unsigned char *b_data = cairo_image_surface_get_data(b);
    return a_data != NULL && b_data != NULL &&
           memcmp(a_data, b_data, (size_t) stride * (size_t) height) == 0;
}

static void cancel_lookups(icon_slot *slot)
{
    cancel_lookup(slot, slot);
    for (size_t i = 0; i < SIZED_ICON_MAX; i++) {
        cancel_lookup(slot, &slot->sized[i]);
    }
}

static void cancel_lookup(icon_slot *slot, void *context)
{
    const compositor_services *services = slot->server->services;
    services->cancel_icon_lookups(services->self, context);
}
