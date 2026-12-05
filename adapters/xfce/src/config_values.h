#ifndef XFCE_CONFIG_VALUES_H
#define XFCE_CONFIG_VALUES_H

#include <stdbool.h>
#include <stdint.h>

#include "wm/config.h"
#include "wm/rules.h"

typedef struct value_table value_table;

extern const value_table config_activate_actions;
extern const value_table config_double_click_actions;
extern const value_table config_placement_modes;
extern const value_table config_alignments;
extern const value_table config_title_shadows;
extern const value_table config_vblank_modes;

bool config_bool(const char *text);
int config_int(const char *text);
int config_lookup(const value_table *table, const char *text);
wm_render_time config_render_time(const char *text);
uint32_t config_easy_click(const char *text);
wm_rule_anchor config_rule_anchor(const char *text);
wm_rule_match config_rule_match(const char *text);

#endif
