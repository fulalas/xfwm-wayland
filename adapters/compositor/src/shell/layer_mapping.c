#include "layer_mapping.h"

#include <string.h>

#include "wlr-layer-shell-unstable-v1-protocol.h"

scene_layer layer_mapping_from_wm(wm_layer layer)
{
    switch (layer) {
    case WM_LAYER_DESKTOP:
        return SCENE_LAYER_DESKTOP;
    case WM_LAYER_BELOW:
        return SCENE_LAYER_BELOW;
    case WM_LAYER_ABOVE:
        return SCENE_LAYER_ABOVE;
    case WM_LAYER_DOCK:
        return SCENE_LAYER_DOCK;
    case WM_LAYER_FULLSCREEN:
        return SCENE_LAYER_FULLSCREEN;
    case WM_LAYER_NORMAL:
    case WM_LAYER_COUNT:
        break;
    }
    return SCENE_LAYER_NORMAL;
}

scene_layer layer_mapping_from_shell(uint32_t shell_layer)
{
    switch (shell_layer) {
    case ZWLR_LAYER_SHELL_V1_LAYER_BACKGROUND:
        return SCENE_LAYER_BACKGROUND;
    case ZWLR_LAYER_SHELL_V1_LAYER_BOTTOM:
        return SCENE_LAYER_BOTTOM;
    case ZWLR_LAYER_SHELL_V1_LAYER_OVERLAY:
        return SCENE_LAYER_OVERLAY;
    default:
        break;
    }
    return SCENE_LAYER_TOP;
}

bool layer_mapping_is_desktop(scene_layer layer, const char *name_space)
{
    if (layer == SCENE_LAYER_BACKGROUND) {
        return true;
    }
    return layer == SCENE_LAYER_BOTTOM && name_space != NULL
           && strcmp(name_space, "desktop-icons") == 0;
}

bool layer_mapping_focus_on_map(uint32_t shell_layer, uint32_t interactivity)
{
    return interactivity == ZWLR_LAYER_SURFACE_V1_KEYBOARD_INTERACTIVITY_ON_DEMAND &&
           (shell_layer == ZWLR_LAYER_SHELL_V1_LAYER_TOP ||
            shell_layer == ZWLR_LAYER_SHELL_V1_LAYER_OVERLAY);
}

bool layer_mapping_menu_drops_focus(const void *layer, const void *clicked_layer,
                                    const void *menu_parent)
{
    return layer != NULL && layer == clicked_layer && layer == menu_parent;
}

bool layer_mapping_typed_in_clicked(const void *focused, const void *clicked_layer,
                                    const void *menu_parent)
{
    return clicked_layer != NULL && focused == clicked_layer && menu_parent == NULL;
}
