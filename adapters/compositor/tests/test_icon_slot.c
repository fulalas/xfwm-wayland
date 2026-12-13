#include <stdbool.h>
#include <string.h>

#include "check.h"
#include "toplevel/icon_slot.h"

enum {
    REQUESTS_MAX = 16,
};

static icon_request requests[REQUESTS_MAX];
static int request_count;

static void fake_lookup_icon(void *self, const icon_request *request)
{
    (void) self;
    if (request_count < REQUESTS_MAX) {
        requests[request_count++] = *request;
    }
}

static void fake_cancel(void *self, void *context)
{
    (void) self;
    (void) context;
}

static void ignore_change(void *self)
{
    (void) self;
}

static const compositor_services services = {
    .lookup_icon = fake_lookup_icon,
    .cancel_icon_lookups = fake_cancel,
};

static compositor server = {.services = &services};

static icon_slot *new_slot(void)
{
    request_count = 0;
    return icon_slot_create(&server, &(icon_listener){NULL, ignore_change});
}

static cairo_surface_t *new_icon(int size)
{
    return cairo_image_surface_create(CAIRO_FORMAT_ARGB32, size, size);
}

static bool asked_for(int size)
{
    for (int i = 0; i < request_count; i++) {
        if (requests[i].size == size) {
            return true;
        }
    }
    return false;
}

static void answer(int size, cairo_surface_t *icon)
{
    for (int i = request_count - 1; i >= 0; i--) {
        if (requests[i].size == size) {
            requests[i].size = 0;
            requests[i].done(requests[i].context, icon);
            return;
        }
    }
    CHECK(false);
}

static void test_no_large_lookup_without_panel(void)
{
    icon_slot *slot = new_slot();
    icon_slot_lookup_app(slot, "thunderbird-default");
    unsigned before = icon_slot_serial(slot);
    cairo_surface_t *small = new_icon(ICON_SLOT_SIZE);
    answer(ICON_SLOT_SIZE, small);
    CHECK(!asked_for(ICON_SLOT_PANEL_SIZE));
    CHECK_INT_EQ(before, icon_slot_serial(slot));
    cairo_surface_destroy(small);
    icon_slot_destroy(slot);
}

static void test_panel_waits_for_large_icon(void)
{
    icon_slot *slot = new_slot();
    icon_slot_lookup_app(slot, "thunderbird-default");
    CHECK(icon_slot_panel_pixels(slot) == NULL);
    unsigned before = icon_slot_serial(slot);
    cairo_surface_t *small = new_icon(ICON_SLOT_SIZE);
    answer(ICON_SLOT_SIZE, small);
    CHECK_INT_EQ(before, icon_slot_serial(slot));
    CHECK(icon_slot_panel_pixels(slot) == NULL);
    cairo_surface_t *large = new_icon(ICON_SLOT_PANEL_SIZE);
    answer(ICON_SLOT_PANEL_SIZE, large);
    CHECK(icon_slot_serial(slot) != before);
    CHECK(icon_slot_panel_pixels(slot) == large);
    CHECK(icon_slot_surface(slot) == small);
    cairo_surface_destroy(small);
    cairo_surface_destroy(large);
    icon_slot_destroy(slot);
}

static void test_panel_falls_back_to_small_icon(void)
{
    icon_slot *slot = new_slot();
    icon_slot_lookup_app(slot, "thunderbird-default");
    icon_slot_panel_pixels(slot);
    unsigned before = icon_slot_serial(slot);
    cairo_surface_t *small = new_icon(ICON_SLOT_SIZE);
    answer(ICON_SLOT_SIZE, small);
    answer(ICON_SLOT_PANEL_SIZE, NULL);
    CHECK(icon_slot_serial(slot) != before);
    CHECK(icon_slot_panel_pixels(slot) == small);
    cairo_surface_destroy(small);
    icon_slot_destroy(slot);
}

static void test_small_icon_after_large_failed(void)
{
    icon_slot *slot = new_slot();
    icon_slot_lookup_app(slot, "thunderbird-default");
    icon_slot_panel_pixels(slot);
    answer(ICON_SLOT_PANEL_SIZE, NULL);
    CHECK(icon_slot_panel_pixels(slot) == NULL);
    unsigned before = icon_slot_serial(slot);
    cairo_surface_t *small = new_icon(ICON_SLOT_SIZE);
    answer(ICON_SLOT_SIZE, small);
    CHECK(icon_slot_serial(slot) != before);
    CHECK(icon_slot_panel_pixels(slot) == small);
    cairo_surface_destroy(small);
    icon_slot_destroy(slot);
}

static void test_other_sizes_keep_large_icon(void)
{
    static const int sizes[] = {16, 24, 32, 48, 96};
    icon_slot *slot = new_slot();
    icon_slot_lookup_app(slot, "thunderbird-default");
    icon_slot_panel_pixels(slot);
    cairo_surface_t *large = new_icon(ICON_SLOT_PANEL_SIZE);
    answer(ICON_SLOT_PANEL_SIZE, large);
    unsigned before = icon_slot_serial(slot);
    for (size_t i = 0; i < sizeof(sizes) / sizeof(sizes[0]); i++) {
        icon_slot_surface_at(slot, sizes[i]);
        cairo_surface_t *icon = new_icon(sizes[i]);
        answer(sizes[i], icon);
        cairo_surface_destroy(icon);
    }
    CHECK_INT_EQ(before, icon_slot_serial(slot));
    CHECK(icon_slot_panel_pixels(slot) == large);
    cairo_surface_destroy(large);
    icon_slot_destroy(slot);
}

static void test_new_app_id_fetches_new_large_icon(void)
{
    icon_slot *slot = new_slot();
    icon_slot_lookup_app(slot, "thunderbird-default");
    icon_slot_panel_pixels(slot);
    icon_slot_set_app(slot, &(app_icon){"betterbird-default", NULL, NULL});
    unsigned before = icon_slot_serial(slot);
    cairo_surface_t *small = new_icon(ICON_SLOT_SIZE);
    answer(ICON_SLOT_SIZE, small);
    CHECK(asked_for(ICON_SLOT_PANEL_SIZE));
    CHECK_INT_EQ(before, icon_slot_serial(slot));
    cairo_surface_t *large = new_icon(ICON_SLOT_PANEL_SIZE);
    answer(ICON_SLOT_PANEL_SIZE, large);
    CHECK(icon_slot_serial(slot) != before);
    CHECK(icon_slot_panel_pixels(slot) == large);
    cairo_surface_destroy(small);
    cairo_surface_destroy(large);
    icon_slot_destroy(slot);
}

static void test_named_icon_leaves_lookup_to_panel(void)
{
    icon_slot *slot = new_slot();
    icon_slot_set_app(slot, &(app_icon){"org.example.App", "example", NULL});
    CHECK(strcmp("example", requests[0].icon_name) == 0);
    cairo_surface_t *icon = new_icon(ICON_SLOT_SIZE);
    answer(ICON_SLOT_SIZE, icon);
    CHECK(icon_slot_surface(slot) == icon);
    CHECK(icon_slot_panel_pixels(slot) == NULL);
    CHECK(!asked_for(ICON_SLOT_PANEL_SIZE));
    cairo_surface_destroy(icon);
    icon_slot_destroy(slot);
}

static void test_app_pixels_go_to_panel(void)
{
    icon_slot *slot = new_slot();
    cairo_surface_t *icon = new_icon(ICON_SLOT_SIZE);
    icon_slot_set_app(slot, &(app_icon){NULL, "example", icon});
    CHECK(icon_slot_panel_pixels(slot) == icon);
    cairo_surface_destroy(icon);
    icon_slot_destroy(slot);
}

int main(void)
{
    const check_case cases[] = {
        {"no_large_lookup_without_panel", test_no_large_lookup_without_panel},
        {"panel_waits_for_large_icon", test_panel_waits_for_large_icon},
        {"panel_falls_back_to_small_icon", test_panel_falls_back_to_small_icon},
        {"small_icon_after_large_failed", test_small_icon_after_large_failed},
        {"other_sizes_keep_large_icon", test_other_sizes_keep_large_icon},
        {"new_app_id_fetches_new_large_icon", test_new_app_id_fetches_new_large_icon},
        {"named_icon_leaves_lookup_to_panel", test_named_icon_leaves_lookup_to_panel},
        {"app_pixels_go_to_panel", test_app_pixels_go_to_panel},
    };
    return check_run(cases, sizeof(cases) / sizeof(cases[0]));
}
