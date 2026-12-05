#include "output_repaint.h"

#include <wlr/render/swapchain.h>
#include <wlr/render/wlr_renderer.h>
#include <wlr/types/wlr_output.h>
#include <wlr/types/wlr_scene.h>

#include "util/clock.h"
#include "output_brightness.h"
#include "output_private.h"
#include "render/present_sync.h"

static int handle_timer(void *data);
static void collect_render_time(output_repaint *repaint);
static int planned_delay(output *output);
static int64_t render_budget(const output *output);
static bool wants_auto(const output *output);
static bool gpu_timed(const output *output);
static bool cpu_timed(const output *output);
static bool drew_frame(const output *output, const struct wlr_output_state *state,
                       const struct wlr_scene_output_state_options *options);
static void drop_render_timer(output_repaint *repaint);

bool output_repaint_init(output *o)
{
    output_repaint *r = &o->repaint;
    r->timer = wl_event_loop_add_timer(o->server->loop, handle_timer, o);
    return r->timer != NULL;
}

void output_repaint_finish(output *o)
{
    wl_event_source_remove(o->repaint.timer);
    wlr_scene_timer_finish(&o->repaint.render_timer);
}

void output_repaint_frame(output *o)
{
    output_repaint *r = &o->repaint;
    if (r->armed) {
        return;
    }
    collect_render_time(r);
    int delay = planned_delay(o);
    if (delay == 0) {
        output_render(o);
        return;
    }
    r->armed = true;
    r->wake_due_ns = clock_now_ns() + (int64_t) delay * CLOCK_NS_PER_MS;
    wl_event_source_timer_update(r->timer, delay);
    output_send_frame_done(o);
}

bool output_repaint_renderer_can_time(struct wlr_renderer *renderer)
{
    struct wlr_render_timer *probe = wlr_render_timer_create(renderer);
    if (probe == NULL) {
        return false;
    }
    wlr_render_timer_destroy(probe);
    return true;
}

void output_repaint_reset_timing(output *o)
{
    drop_render_timer(&o->repaint);
    o->repaint.history = (render_history) {0};
}

bool output_repaint_build_state(output *o, struct wlr_output_state *state,
                                struct wlr_scene_output_state_options *options)
{
    output_tell_scene_color(o, state);
    output_brightness_frame(o, state);
    int64_t start_ns = clock_now_ns() - o->repaint.wake_lateness_ns;
    options->timer = gpu_timed(o) ? &o->repaint.render_timer : NULL;
    if (!wlr_scene_output_build_state(o->scene_output, state, options)) {
        return false;
    }
    if (cpu_timed(o) && drew_frame(o, state, options)) {
        render_history_add(&o->repaint.history, clock_now_ns() - start_ns);
    }
    return true;
}

static int handle_timer(void *data)
{
    output *o = data;
    output_repaint *r = &o->repaint;
    int64_t lateness = clock_now_ns() - r->wake_due_ns;
    r->wake_lateness_ns = lateness > 0 ? lateness : 0;
    r->armed = false;
    output_render_frame(o);
    return 0;
}

static void collect_render_time(output_repaint *r)
{
    int64_t lateness = r->wake_lateness_ns;
    r->wake_lateness_ns = 0;
    if (r->render_timer.render_timer == NULL) {
        return;
    }
    int64_t duration = wlr_scene_timer_get_duration_ns(&r->render_timer);
    if (duration >= 0) {
        render_history_add(&r->history, duration + lateness);
    }
    drop_render_timer(r);
}

static int planned_delay(output *o)
{
    const vblank_clock *clock = present_sync_clock(o->server->present_sync, o->wlr_output);
    if (clock == NULL || output_wants_tearing(o)) {
        return 0;
    }
    repaint_plan plan = {clock_now_ns(), *clock, render_budget(o)};
    return repaint_delay_ms(&plan);
}

static int64_t render_budget(const output *o)
{
    wm_render_time setting = o->server->config.compositing.max_render_time;
    if (setting.mode == WM_RENDER_TIME_FIXED) {
        return (int64_t) setting.ms * CLOCK_NS_PER_MS;
    }
    if (wants_auto(o)) {
        return render_history_budget(&o->repaint.history);
    }
    return REPAINT_NO_BUDGET;
}

static bool wants_auto(const output *o)
{
    return o->server->config.compositing.max_render_time.mode == WM_RENDER_TIME_AUTO;
}

static bool gpu_timed(const output *o)
{
    return wants_auto(o) && o->server->outputs->can_time_renders;
}

static bool cpu_timed(const output *o)
{
    const outputs *outs = o->server->outputs;
    return wants_auto(o) && !outs->can_time_renders && !outs->renders_on_cpu;
}

static bool drew_frame(const output *o, const struct wlr_output_state *state,
                       const struct wlr_scene_output_state_options *options)
{
    struct wlr_swapchain *swapchain =
        options->swapchain != NULL ? options->swapchain : o->wlr_output->swapchain;
    return (state->committed & WLR_OUTPUT_STATE_BUFFER) != 0 && swapchain != NULL &&
           wlr_swapchain_has_buffer(swapchain, state->buffer);
}

static void drop_render_timer(output_repaint *r)
{
    wlr_scene_timer_finish(&r->render_timer);
    r->render_timer = (struct wlr_scene_timer) {0};
}
