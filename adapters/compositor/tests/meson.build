compositor_test_inc = [
  include_directories('.'),
  include_directories('../src'),
  compositor_api_inc,
  core_inc,
]

compositor_pure_tests = {
  'frame_bands': ['../src/decor/frame_bands.c'],
  'shadow_layout': ['../src/decor/shadow_layout.c'],
  'zoom_math': ['../src/output/zoom_math.c'],
  'usable_area': ['../src/output/usable_area.c'],
  'cursor_owner': ['../src/cursor/cursor_owner.c'],
  'brightness_curve': ['../src/output/brightness_curve.c'],
  'color_plan': ['../src/output/color_plan.c'],
  'display_policy': ['../src/output/display_policy.c'],
  'mode_choice': ['../src/output/mode_choice.c'],
  'device_setting': ['../src/input/device_setting.c'],
  'icon_pixels': ['../src/toplevel/icon_pixels.c'],
  'find_cursor_rings': ['../src/osd/find_cursor_rings.c'],
  'osd_geometry': ['../src/osd/osd_geometry.c'],
  'session_record': ['../src/session/session_record.c'],
  'session_book': ['../src/session/session_book.c', '../src/session/session_record.c'],
  'session_apply': ['../src/session/session_apply.c'],
  'present_rules': ['../src/render/present_rules.c'],
  'mapping_line': ['../src/server/mapping_line.c'],
  'mapping_set': ['../src/server/mapping_set.c'],
  'trim_rule': ['../src/server/trim_rule.c'],
  'page_runs': ['../src/server/page_runs.c'],
  'scalable_layout': ['../src/cursor/scalable_layout.c'],
  'xcursor_resize': ['../src/cursor/xcursor_resize.c'],
  'repaint_timing': ['../src/render/repaint_timing.c', '../src/render/present_rules.c'],
  'scale_guess': ['../src/output/scale_guess.c'],
  'primary_rule': ['../src/output/primary_rule.c'],
  'adaptive_sync_rule': ['../src/output/adaptive_sync_rule.c'],
  'x11_scale': ['../src/xwayland/x11_scale.c'],
  'x11_bus_name': ['../src/xwayland/x11_bus_name.c'],
  'x11_emulated_mode': ['../src/xwayland/x11_emulated_mode.c', '../src/xwayland/x11_scale.c'],
  'pointer_warp': ['../src/input/pointer_warp.c'],
  'remote_point': ['../src/input/remote_point.c'],
}

foreach name, sources : compositor_pure_tests
  test(
    'compositor_' + name,
    executable(
      'test_compositor_' + name,
      ['test_' + name + '.c'] + sources,
      include_directories: compositor_test_inc,
      dependencies: [check_dep, wm_core_dep, compositor_m_dep],
    ),
  )
endforeach

compositor_unit_tests = {
  'group_memory': {
    'sources': ['../src/input/group_memory.c'],
    'deps': [check_dep, wm_core_dep, cairo_dep],
  },
  'layout_names': {
    'sources': ['../src/input/layout_names.c'],
    'deps': [check_dep, wm_core_dep, cairo_dep],
  },
  'remote_keys': {
    'sources': ['../src/input/remote_keys.c'],
    'deps': [check_dep, xkbcommon_dep],
  },
  'input_mapping': {
    'sources': ['../src/input/input_mapping.c'],
    'deps': [check_dep, wm_core_dep, wlroots_dep, xkbcommon_dep],
    'c_args': compositor_c_args,
  },
  'cursor_names': {
    'sources': ['../src/cursor/cursor_names.c'],
    'deps': [check_dep, wm_core_dep, wayland_server_dep],
  },
  'drag_actions': {
    'sources': ['../src/input/drag_actions.c'],
    'deps': [check_dep, wayland_server_dep],
  },
  'layer_mapping': {
    'sources': ['../src/shell/layer_mapping.c', layer_shell_header],
    'deps': [check_dep, wayland_server_dep],
  },
  'input_transform': {
    'sources': ['../src/input/input_transform.c'],
    'deps': [check_dep, wlroots_dep, cairo_dep, compositor_m_dep],
    'c_args': compositor_c_args,
  },
  'pointer_prefs_compare': {
    'sources': ['../src/input/pointer_prefs_compare.c'],
    'deps': [check_dep, cairo_dep],
  },
  'xcursor_file': {
    'sources': ['../src/cursor/xcursor_file.c'],
    'deps': [check_dep, glib_dep],
  },
  'xwayland_startup': {
    'sources': ['../src/xwayland/xwayland_startup.c', '../src/util/clock.c'],
    'deps': [check_dep, wlroots_dep, wayland_server_dep, glib_dep],
  },
  'icon_slot': {
    'sources': ['../src/toplevel/icon_slot.c'],
    'deps': [check_dep, wm_core_dep, wayland_server_dep, cairo_dep],
  },
  'output_identity': {
    'sources': ['../src/output/output_identity.c'],
    'deps': [check_dep, display_hash_dep],
  },
}

xdg_activation_client_header = custom_target(
  'test-xdg-activation-v1-client-protocol.h',
  input: present_protocol_dir / 'xdg-activation' / 'xdg-activation-v1.xml',
  output: 'xdg-activation-v1-client-protocol.h',
  command: [wayland_scanner, 'client-header', '@INPUT@', '@OUTPUT@'],
)
compositor_unit_tests += {
  'activation_protocol': {
    'sources': ['../src/shell/activation_protocol.c', 'activation_test_client.c',
                '../src/util/clock.c', '../src/util/listener.c', '../src/util/resource.c',
                xdg_activation_server_files, xdg_activation_client_header],
    'deps': [check_dep, wlroots_dep, wayland_server_dep, wayland_client_dep],
    'c_args': compositor_c_args,
  },
}

capture_client_files = []
foreach protocol : [
  ['ext-foreign-toplevel-list', 'ext-foreign-toplevel-list-v1'],
  ['ext-image-capture-source', 'ext-image-capture-source-v1'],
  ['ext-image-copy-capture', 'ext-image-copy-capture-v1'],
]
  foreach kind : [['client-header', '-client-protocol.h'], ['private-code', '-client-protocol.c']]
    capture_client_files += custom_target(
      'test-' + protocol[1] + kind[1],
      input: present_protocol_dir / protocol[0] / protocol[1] + '.xml',
      output: protocol[1] + kind[1],
      command: [wayland_scanner, kind[0], '@INPUT@', '@OUTPUT@'],
    )
  endforeach
endforeach
compositor_unit_tests += {
  'window_capture_source': {
    'sources': ['../src/toplevel/window_capture_source.c', '../src/util/listener.c',
                capture_client_files],
    'deps': [check_dep, wm_core_dep, wlroots_dep, wayland_server_dep, wayland_client_dep,
             pixman_dep, glib_dep, cairo_dep],
    'c_args': compositor_c_args,
  },
}

toplevel_client_headers = []
foreach protocol : ['appmenu', 'xfwm-window-menu-v1', 'wlr-foreign-toplevel-management-unstable-v1',
                    'xfwm-window-geometry-v1']
  toplevel_client_headers += custom_target(
    'test-' + protocol + '-client-protocol.h',
    input: '../protocols/' + protocol + '.xml',
    output: protocol + '-client-protocol.h',
    command: [wayland_scanner, 'client-header', '@INPUT@', '@OUTPUT@'],
  )
endforeach
compositor_unit_tests += {
  'window_menu': {
    'sources': ['../src/toplevel/window_menu.c', 'window_menu_test_client.c',
                '../src/util/listener.c', '../src/util/resource.c',
                toplevel_protocol_files, toplevel_client_headers],
    'deps': [check_dep, wlroots_dep, wayland_server_dep, wayland_client_dep, glib_dep, cairo_dep],
    'c_args': compositor_c_args,
  },
}

compositor_unit_tests += {
  'window_geometry': {
    'sources': ['../src/toplevel/window_geometry.c', 'geometry_test_client.c',
                '../src/util/resource.c', toplevel_protocol_files, toplevel_client_headers],
    'deps': [check_dep, wm_core_dep, wlroots_dep, wayland_server_dep, wayland_client_dep, glib_dep,
             cairo_dep],
    'c_args': compositor_c_args,
  },
}

foreach name, unit : compositor_unit_tests
  test(
    'compositor_' + name,
    executable(
      'test_compositor_' + name,
      ['test_' + name + '.c'] + unit['sources'],
      include_directories: compositor_test_inc,
      c_args: unit.get('c_args', []),
      dependencies: unit['deps'],
    ),
  )
endforeach

compositor_x11_tests = {
  'x11_gravity': ['../src/xwayland/x11_gravity.c'],
  'x11_motif': ['../src/xwayland/x11_motif.c'],
  'x11_pixmap_icon': ['../src/xwayland/x11_pixmap_icon.c'],
  'ewmh_payload': ['../src/xwayland/ewmh_payload.c'],
  'xsettings': ['../src/xwayland/xsettings_table.c', '../src/xwayland/xsettings_wire.c', '../src/xwayland/xresources.c'],
  'restart_policy': ['../src/server/restart_policy.c'],
  'utf8_copy': ['../src/util/utf8_copy.c'],
}

foreach name, sources : compositor_x11_tests
  test(
    'compositor_' + name,
    executable(
      'test_compositor_' + name,
      ['test_' + name + '.c'] + sources,
      include_directories: compositor_test_inc,
      dependencies: [check_dep, wm_core_dep, xcb_dep, glib_dep, cairo_dep],
    ),
  )
endforeach
