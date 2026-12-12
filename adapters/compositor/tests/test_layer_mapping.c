#include "check.h"
#include "shell/layer_mapping.h"
#include "wlr-layer-shell-unstable-v1-protocol.h"

static void test_core_layers_keep_their_order(void)
{
    CHECK(layer_mapping_from_wm(WM_LAYER_DESKTOP) < layer_mapping_from_wm(WM_LAYER_BELOW));
    CHECK(layer_mapping_from_wm(WM_LAYER_BELOW) < layer_mapping_from_wm(WM_LAYER_NORMAL));
    CHECK(layer_mapping_from_wm(WM_LAYER_NORMAL) < layer_mapping_from_wm(WM_LAYER_ABOVE));
    CHECK(layer_mapping_from_wm(WM_LAYER_ABOVE) < layer_mapping_from_wm(WM_LAYER_DOCK));
    CHECK(layer_mapping_from_wm(WM_LAYER_DOCK) < layer_mapping_from_wm(WM_LAYER_FULLSCREEN));
}

static void test_shell_layers_surround_windows(void)
{
    CHECK(layer_mapping_from_shell(ZWLR_LAYER_SHELL_V1_LAYER_BACKGROUND) <
          layer_mapping_from_wm(WM_LAYER_DESKTOP));
    CHECK(layer_mapping_from_shell(ZWLR_LAYER_SHELL_V1_LAYER_BOTTOM) <
          layer_mapping_from_wm(WM_LAYER_DESKTOP));
    CHECK(layer_mapping_from_shell(ZWLR_LAYER_SHELL_V1_LAYER_TOP) >
          layer_mapping_from_wm(WM_LAYER_DOCK));
    CHECK(layer_mapping_from_shell(ZWLR_LAYER_SHELL_V1_LAYER_TOP) <
          layer_mapping_from_wm(WM_LAYER_FULLSCREEN));
}

static void test_overlay_is_above_fullscreen_and_unmanaged(void)
{
    scene_layer overlay = layer_mapping_from_shell(ZWLR_LAYER_SHELL_V1_LAYER_OVERLAY);
    CHECK(overlay > layer_mapping_from_wm(WM_LAYER_FULLSCREEN));
    CHECK(overlay > SCENE_LAYER_UNMANAGED);
    CHECK(overlay < SCENE_LAYER_OSD);
}

static void test_popups_are_above_windows_panels_and_unmanaged(void)
{
    for (int layer = WM_LAYER_DESKTOP; layer < WM_LAYER_COUNT; layer++) {
        CHECK(SCENE_LAYER_POPUPS > layer_mapping_from_wm((wm_layer) layer));
    }
    CHECK(SCENE_LAYER_POPUPS > layer_mapping_from_shell(ZWLR_LAYER_SHELL_V1_LAYER_TOP));
    CHECK(SCENE_LAYER_POPUPS > layer_mapping_from_shell(ZWLR_LAYER_SHELL_V1_LAYER_OVERLAY));
    CHECK(SCENE_LAYER_POPUPS > SCENE_LAYER_UNMANAGED);
    CHECK(SCENE_LAYER_POPUPS < SCENE_LAYER_OSD);
}

static void test_desktop_surfaces(void)
{
    CHECK(layer_mapping_is_desktop(SCENE_LAYER_BACKGROUND, NULL));
    CHECK(layer_mapping_is_desktop(SCENE_LAYER_BOTTOM, "desktop-icons"));
    CHECK(!layer_mapping_is_desktop(SCENE_LAYER_BOTTOM, "dock"));
    CHECK(!layer_mapping_is_desktop(SCENE_LAYER_TOP, NULL));
    CHECK(!layer_mapping_is_desktop(SCENE_LAYER_OVERLAY, "desktop-icons"));
}

static void test_new_menus_that_take_focus(void)
{
    uint32_t on_demand = ZWLR_LAYER_SURFACE_V1_KEYBOARD_INTERACTIVITY_ON_DEMAND;
    CHECK(layer_mapping_focus_on_map(ZWLR_LAYER_SHELL_V1_LAYER_OVERLAY, on_demand));
    CHECK(layer_mapping_focus_on_map(ZWLR_LAYER_SHELL_V1_LAYER_TOP, on_demand));
    CHECK(!layer_mapping_focus_on_map(ZWLR_LAYER_SHELL_V1_LAYER_BOTTOM, on_demand));
    CHECK(!layer_mapping_focus_on_map(ZWLR_LAYER_SHELL_V1_LAYER_BACKGROUND, on_demand));
    CHECK(!layer_mapping_focus_on_map(ZWLR_LAYER_SHELL_V1_LAYER_OVERLAY,
                                      ZWLR_LAYER_SURFACE_V1_KEYBOARD_INTERACTIVITY_NONE));
    CHECK(!layer_mapping_focus_on_map(ZWLR_LAYER_SHELL_V1_LAYER_OVERLAY,
                                      ZWLR_LAYER_SURFACE_V1_KEYBOARD_INTERACTIVITY_EXCLUSIVE));
}

static void test_closed_panel_menu_gives_keyboard_back(void)
{
    int panel = 0;
    int whisker = 0;
    CHECK(layer_mapping_menu_drops_focus(&panel, &panel, &panel));
    CHECK(!layer_mapping_menu_drops_focus(&whisker, NULL, &whisker));
    CHECK(!layer_mapping_menu_drops_focus(&whisker, &panel, &whisker));
    CHECK(!layer_mapping_menu_drops_focus(&panel, &panel, &whisker));
    CHECK(!layer_mapping_menu_drops_focus(NULL, NULL, NULL));
}

static void test_typing_in_clicked_panel_keeps_its_menus_focus(void)
{
    int panel = 0;
    int terminal = 0;
    CHECK(layer_mapping_typed_in_clicked(&panel, &panel, NULL));
    CHECK(!layer_mapping_typed_in_clicked(&panel, &panel, &panel));
    CHECK(!layer_mapping_typed_in_clicked(&terminal, &panel, NULL));
    CHECK(!layer_mapping_typed_in_clicked(NULL, NULL, NULL));
}

static void test_lock_is_the_top_layer(void)
{
    CHECK_INT_EQ(SCENE_LAYER_COUNT - 1, SCENE_LAYER_LOCK);
    CHECK(SCENE_LAYER_DRAG < SCENE_LAYER_LOCK);
}

int main(void)
{
    const check_case cases[] = {
        {"core_layers_keep_their_order", test_core_layers_keep_their_order},
        {"shell_layers_surround_windows", test_shell_layers_surround_windows},
        {"overlay_is_above_fullscreen_and_unmanaged",
         test_overlay_is_above_fullscreen_and_unmanaged},
        {"popups_are_above_windows_panels_and_unmanaged",
         test_popups_are_above_windows_panels_and_unmanaged},
        {"desktop_surfaces", test_desktop_surfaces},
        {"new_menus_that_take_focus", test_new_menus_that_take_focus},
        {"closed_panel_menu_gives_keyboard_back", test_closed_panel_menu_gives_keyboard_back},
        {"typing_in_clicked_panel_keeps_its_menus_focus",
         test_typing_in_clicked_panel_keeps_its_menus_focus},
        {"lock_is_the_top_layer", test_lock_is_the_top_layer},
    };
    return check_run(cases, sizeof(cases) / sizeof(cases[0]));
}
