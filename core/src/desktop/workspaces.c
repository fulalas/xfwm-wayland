#include "workspaces.h"

#include "desktop_state.h"
#include "focus.h"
#include "monitors.h"
#include "present.h"
#include "stack.h"
#include "visibility.h"

#include <stdio.h>
#include <string.h>

static int resolve_target(const wm_desktop *desktop, int workspace);
static bool apply_switch(wm_desktop *desktop, int workspace, wm_window *carried);
static void show_new_workspace(wm_desktop *desktop);
static void hide_old_workspace(wm_desktop *desktop, wm_window *previous);
static wm_window *workspace_focus_candidate(wm_desktop *desktop, wm_window *previous);
static void focus_after_switch(wm_desktop *desktop, wm_window *new_focus, wm_window *carried);
typedef struct workspace_grid {
    int rows;
    int columns;
} workspace_grid;

static workspace_grid grid_of(const wm_desktop *desktop);
static int move_target(const wm_desktop *desktop, move_direction direction);
static int step_axis(const wm_desktop *desktop, int value, int limit);
static int wrapped(int value, int limit);
static void store_count(wm_desktop *desktop, int count);
static void assign_new_ids(workspace_state *state, int from, int to);
static void remove_id(workspace_state *state, int position);
static void shift_workspaces(wm_desktop *desktop, int from, int delta);
static void insert_id(workspace_state *state, int position);
static void store_shifted_names(wm_desktop *desktop, int position, int delta);

void workspaces_switch(wm_desktop *desktop, int workspace, wm_window *carried)
{
    wm_window *focused = desktop->focus.focused;
    wm_window *new_focus = focused != NULL && focused == carried ? carried : NULL;
    wm_window *previous = focused != NULL && window_is_regular_focusable(focused) ? focused : NULL;
    if (!apply_switch(desktop, workspace, carried)) {
        return;
    }
    hide_old_workspace(desktop, previous);
    wm_window *candidate = workspace_focus_candidate(desktop, previous);
    focus_after_switch(desktop, new_focus ? new_focus : candidate, carried);
}

void workspaces_switch_without_focus(wm_desktop *desktop, int workspace, wm_window *carried)
{
    wm_window *focused = desktop->focus.focused;
    wm_window *previous = focused != NULL && window_is_regular_focusable(focused) ? focused : NULL;
    if (apply_switch(desktop, workspace, carried)) {
        hide_old_workspace(desktop, previous);
        workspace_focus_candidate(desktop, previous);
    }
}

void workspaces_move(wm_desktop *desktop, move_direction direction, wm_window *carried)
{
    int target = move_target(desktop, direction);
    if (target != desktop->workspaces.current) {
        workspaces_switch(desktop, target, carried);
    }
}

bool workspaces_move_changed(wm_desktop *desktop, move_direction direction, wm_window *carried)
{
    int before = desktop->workspaces.current;
    workspaces_move(desktop, direction, carried);
    return desktop->workspaces.current != before;
}

void workspaces_set_count(wm_desktop *desktop, int count)
{
    int clamped = wm_clamp(count, 1, WM_WORKSPACE_MAX);
    workspace_state *state = &desktop->workspaces;
    if (clamped == state->count) {
        return;
    }
    assign_new_ids(state, state->count, clamped);
    state->count = clamped;
    window_list targets = {0};
    for (size_t i = 0; i < desktop->stack.count; i++) {
        if (desktop->stack.items[i]->workspace > clamped - 1) {
            window_list_append(&targets, desktop->stack.items[i]);
        }
    }
    for (size_t i = 0; i < targets.count; i++) {
        if (targets.items[i]->workspace > clamped - 1) {
            visibility_set_workspace(desktop, targets.items[i], clamped - 1);
        }
    }
    window_list_free(&targets);
    if (state->current > clamped - 1) {
        workspaces_switch(desktop, clamped - 1, NULL);
    }
    present_mark_workspaces(desktop);
}

void workspaces_change_count(wm_desktop *desktop, int count)
{
    int before = desktop->workspaces.count;
    workspaces_set_count(desktop, count);
    if (desktop->workspaces.count != before) {
        store_count(desktop, desktop->workspaces.count);
    }
}

void workspaces_insert(wm_desktop *desktop, int position)
{
    int count = desktop->workspaces.count;
    if (position < 0 || position > count) {
        return;
    }
    workspaces_change_count(desktop, count + 1);
    if (desktop->workspaces.count == count) {
        return;
    }
    insert_id(&desktop->workspaces, position);
    shift_workspaces(desktop, position, 1);
    store_shifted_names(desktop, position, 1);
}

void workspaces_delete(wm_desktop *desktop, int position)
{
    int count = desktop->workspaces.count;
    if (count <= 1 || position < 0 || position >= count) {
        return;
    }
    shift_workspaces(desktop, position + 1, -1);
    show_new_workspace(desktop);
    remove_id(&desktop->workspaces, position);
    workspaces_change_count(desktop, count - 1);
    store_shifted_names(desktop, position, -1);
}

bool workspaces_is_valid(const wm_desktop *desktop, int workspace)
{
    return workspace >= 0 && workspace < desktop->workspaces.count;
}

void workspaces_store_names(wm_desktop *desktop, const char *const names[WM_WORKSPACE_MAX])
{
    const wm_workspace_config *config = &desktop->config.workspaces;
    size_t count = 0;
    bool changed = false;
    for (int i = 0; i < WM_WORKSPACE_MAX; i++) {
        if (*names[i] != '\0') {
            count = (size_t) i + 1;
        }
        changed |= strncmp(names[i], config->names[i], WM_WORKSPACE_NAME_MAX) != 0;
    }
    if (!changed) {
        return;
    }
    const wm_commands *commands = &desktop->ports.commands;
    commands->store_workspace_names(commands->self, names, count);
    char stored[WM_WORKSPACE_MAX][WM_WORKSPACE_NAME_MAX];
    for (int i = 0; i < WM_WORKSPACE_MAX; i++) {
        snprintf(stored[i], sizeof(stored[i]), "%s", names[i]);
    }
    memcpy(desktop->config.workspaces.names, stored, sizeof(stored));
}

wm_workspaces_view workspaces_view(const wm_desktop *desktop)
{
    wm_workspaces_view view = {0};
    view.count = desktop->workspaces.count;
    view.current = desktop->workspaces.current;
    view.columns = grid_of(desktop).columns;
    for (int i = 0; i < view.count; i++) {
        const char *name = desktop->config.workspaces.names[i];
        view.names[i] = name[0] != '\0' ? name : NULL;
        view.ids[i] = desktop->workspaces.ids[i];
    }
    return view;
}

static int resolve_target(const wm_desktop *desktop, int workspace)
{
    const workspace_state *state = &desktop->workspaces;
    if (workspace == state->current && desktop->config.workspaces.toggle) {
        workspace = state->previous;
    }
    if (!desktop->config.workspaces.wrap_cycle) {
        return workspace;
    }
    if (workspace > state->count - 1) {
        return 0;
    }
    return workspace < 0 ? state->count - 1 : workspace;
}

static bool apply_switch(wm_desktop *desktop, int workspace, wm_window *carried)
{
    workspace_state *state = &desktop->workspaces;
    int target = resolve_target(desktop, workspace);
    if (target == state->current || target < 0 || target > state->count - 1) {
        return false;
    }
    state->previous = state->current;
    state->current = target;
    if (carried != NULL) {
        visibility_assign_workspace(desktop, carried, target);
    }
    show_new_workspace(desktop);
    present_mark_workspaces(desktop);
    return true;
}

static void show_new_workspace(wm_desktop *desktop)
{
    window_list *stack = &desktop->stack;
    int current = desktop->workspaces.current;
    for (size_t i = stack->count; i > 0; i--) {
        wm_window *window = stack->items[i - 1];
        if (window_is_sticky(window)) {
            window->workspace = current;
            window_mark_dirty(window);
        }
        if (window->workspace == current && !window->visible && !window_is_minimized(window)) {
            visibility_show(desktop, window);
        }
    }
}

static void hide_old_workspace(wm_desktop *desktop, wm_window *previous)
{
    window_list *stack = &desktop->stack;
    int current = desktop->workspaces.current;
    window_list targets = {0};
    for (size_t i = 0; i < stack->count; i++) {
        if (stack->items[i]->workspace != current) {
            window_list_append(&targets, stack->items[i]);
        }
    }
    for (size_t i = 0; i < targets.count; i++) {
        wm_window *window = targets.items[i];
        if (window == previous) {
            previous->workspace_focus = true;
            focus_clear(desktop);
        }
        if (window->visible && !window_is_sticky(window)) {
            visibility_hide(desktop, window);
        }
    }
    window_list_free(&targets);
}

static wm_window *workspace_focus_candidate(wm_desktop *desktop, wm_window *previous)
{
    wm_window *candidate = NULL;
    window_list *stack = &desktop->stack;
    for (size_t i = stack->count; i > 0; i--) {
        wm_window *window = stack->items[i - 1];
        bool remembered = window_is_sticky(window) ? window == previous : window->workspace_focus;
        if (candidate == NULL && remembered && window->workspace == desktop->workspaces.current
            && !window_is_minimized(window)) {
            candidate = window;
        }
        if (visibility_on_current_workspace(desktop, window)) {
            window->workspace_focus = false;
        }
    }
    return candidate;
}

static void focus_after_switch(wm_desktop *desktop, wm_window *new_focus, wm_window *carried)
{
    if (!desktop->config.focus.click_to_focus && carried == NULL) {
        wm_window *under = focus_window_at(desktop, monitors_pointer(desktop), NULL);
        new_focus = under ? under : new_focus;
    }
    if (new_focus == NULL) {
        focus_top(desktop, WM_LAYER_FULLSCREEN);
        return;
    }
    const wm_focus_config *config = &desktop->config.focus;
    if (config->click_to_focus && config->raise_on_click && !config->raise_on_focus
        && !stack_is_top_most(desktop, new_focus)) {
        stack_raise(desktop, new_focus);
    }
    focus_set(desktop, new_focus);
}

static workspace_grid grid_of(const wm_desktop *desktop)
{
    int count = desktop->workspaces.count;
    int columns = (count - 1) / wm_clamp(desktop->config.workspaces.rows, 1, count) + 1;
    return (workspace_grid) {(count - 1) / columns + 1, columns};
}

static int move_target(const wm_desktop *desktop, move_direction direction)
{
    workspace_grid grid = grid_of(desktop);
    wm_point step = direction_offset(direction);
    int current = desktop->workspaces.current;
    int count = desktop->workspaces.count;
    int row = current / grid.columns;
    int column = current % grid.columns;
    do {
        row = step_axis(desktop, row + step.y, grid.rows);
        column = step_axis(desktop, column + step.x, grid.columns);
    } while (desktop->config.workspaces.wrap_layout && row * grid.columns + column >= count);
    int target = row * grid.columns + column;
    return target < count ? target : current;
}

static int step_axis(const wm_desktop *desktop, int value, int limit)
{
    if (desktop->config.workspaces.wrap_layout) {
        return wrapped(value, limit);
    }
    return wm_clamp(value, 0, limit - 1);
}

static int wrapped(int value, int limit)
{
    return (value % limit + limit) % limit;
}

static void store_count(wm_desktop *desktop, int count)
{
    desktop->ports.commands.store_workspace_count(desktop->ports.commands.self, count);
}

static void assign_new_ids(workspace_state *state, int from, int to)
{
    for (int i = from; i < to; i++) {
        state->ids[i] = state->next_id++;
    }
}

static void remove_id(workspace_state *state, int position)
{
    for (int i = position; i < state->count - 1; i++) {
        state->ids[i] = state->ids[i + 1];
    }
}

static void shift_workspaces(wm_desktop *desktop, int from, int delta)
{
    workspace_state *state = &desktop->workspaces;
    for (size_t i = 0; i < desktop->stack.count; i++) {
        wm_window *window = desktop->stack.items[i];
        if (window->workspace >= from) {
            window->workspace += delta;
            window_mark_dirty(window);
        }
    }
    if (state->current >= from) {
        state->current += delta;
    }
    if (state->previous >= from) {
        state->previous += delta;
    }
    launches_shift_workspaces(desktop, from, delta);
}

static void insert_id(workspace_state *state, int position)
{
    unsigned appended = state->ids[state->count - 1];
    for (int i = state->count - 1; i > position; i--) {
        state->ids[i] = state->ids[i - 1];
    }
    state->ids[position] = appended;
}

static void store_shifted_names(wm_desktop *desktop, int position, int delta)
{
    const wm_workspace_config *config = &desktop->config.workspaces;
    const char *names[WM_WORKSPACE_MAX];
    for (int i = 0; i < WM_WORKSPACE_MAX; i++) {
        int source = i < position ? i : i - delta;
        bool inserted = delta > 0 && i == position;
        names[i] = inserted || source >= WM_WORKSPACE_MAX ? "" : config->names[source];
    }
    workspaces_store_names(desktop, names);
}
