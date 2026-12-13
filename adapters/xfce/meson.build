xfce_gio_dep = dependency('gio-2.0')
xfce_gobject_dep = dependency('gobject-2.0')
xfce_xfconf_dep = dependency('libxfconf-0')

xfce_inc = [include_directories('include'), core_inc, compositor_api_inc]

xfce_helper_install_path = get_option('prefix') / get_option('libexecdir') / 'xfwm-wayland-helper'

xfce_logic = static_library(
  'xfce_logic',
  files(
    'src/accelerator.c',
    'src/app_shortcuts.c',
    'src/accessibility_resolve.c',
    'src/changes.c',
    'src/config_table.c',
    'src/config_values.c',
    'src/display_choice.c',
    'src/display_off.c',
    'src/display_plan.c',
    'src/display_read.c',
    'src/display_table.c',
    'src/display_transform.c',
    'src/display_write.c',
    'src/helper_protocol.c',
    'src/input_resolve.c',
    'src/input_text.c',
    'src/keymap_store.c',
    'src/layout_sync.c',
    'src/logout_policy.c',
    'src/session_manager.c',
    'src/pointer_choices.c',
    'src/pointer_resolve.c',
    'src/remote_desktop_calls.c',
    'src/session_vars.c',
    'src/setting_source.c',
    'src/shortcut_defaults.c',
    'src/shortcut_property.c',
    'src/style_state.c',
    'src/system_keymap.c',
    'src/value_text.c',
    'src/window_rules.c',
    'src/workspace_rows.c',
    '../../helper/protocol_text.c',
  ),
  include_directories: [xfce_inc, include_directories('../../helper')],
  dependencies: [wm_core_dep, glib_dep, xfce_gobject_dep, xkbcommon_dep, cairo_dep,
                 display_hash_dep],
)

xfce_deps = [
  wm_core_dep,
  glib_dep,
  xfce_gio_dep,
  gio_unix_dep,
  xfce_xfconf_dep,
  xkbcommon_dep,
  cairo_dep,
  pixbuf_dep,
]

xfce_lib = static_library(
  'xfce',
  files(
    'src/accessibility.c',
    'src/active_layout.c',
    'src/channels.c',
    'src/dispatcher.c',
    'src/display_store.c',
    'src/environment.c',
    'src/gtk_bridge.c',
    'src/helper_client.c',
    'src/helper_path.c',
    'src/helper_session.c',
    'src/icon_cache.c',
    'src/icon_lookups.c',
    'src/icon_surface.c',
    'src/input_prefs.c',
    'src/logout.c',
    'src/name_watches.c',
    'src/portal_bus.c',
    'src/portal_session.c',
    'src/power_source.c',
    'src/remote_desktop_portal.c',
    'src/screensaver_service.c',
    'src/session_delegate.c',
    'src/session_export.c',
    'src/session_launch.c',
    'src/settings.c',
    'src/shortcuts.c',
    'src/shortcuts_portal.c',
    'src/spawn.c',
    'src/terminate.c',
    'src/x11_setting_values.c',
    'src/x11_settings.c',
    'src/xfconf_source.c',
  ),
  include_directories: [xfce_inc, include_directories('../../helper')],
  c_args: ['-DXFCE_HELPER_INSTALL_PATH="@0@"'.format(xfce_helper_install_path),
            '-DXFCE_AUTOSTART_PATH="@0@"'.format(xfwm_config_dir / 'autostart')],
  dependencies: xfce_deps,
)

xfce_dep = declare_dependency(
  link_with: [xfce_lib, xfce_logic],
  include_directories: xfce_inc,
  dependencies: xfce_deps,
)

if get_option('tests')
  xfce_tests = ['accelerator', 'app_shortcuts', 'accessibility', 'config', 'display_off', 'displays', 'input', 'layout_sync', 'pointer_prefs', 'protocol', 'remote_desktop', 'session', 'shortcuts', 'window_rules', 'workspace_rows']

  foreach name : xfce_tests
    test(
      'xfce_' + name,
      executable(
        'test_xfce_' + name,
        'tests/test_' + name + '.c',
        include_directories: [xfce_inc, include_directories('src')],
        link_with: xfce_logic,
        dependencies: [check_dep, glib_dep, xfce_gobject_dep, xkbcommon_dep, cairo_dep],
      ),
    )
  endforeach

  test(
    'xfce_wire',
    executable(
      'test_xfce_wire',
      'tests/test_wire.c',
      include_directories: [xfce_inc, include_directories('src', '../../helper')],
      link_with: xfce_logic,
      dependencies: [check_dep, glib_dep, cairo_dep],
    ),
  )

  test(
    'xfce_remote_desktop_portal',
    executable(
      'test_xfce_remote_desktop_portal',
      'tests/test_remote_desktop_portal.c',
      objects: xfce_lib.extract_objects('src/remote_desktop_portal.c', 'src/name_watches.c',
                                        'src/portal_session.c'),
      include_directories: [xfce_inc, include_directories('src')],
      link_with: xfce_logic,
      dependencies: [check_dep, glib_dep, xfce_gio_dep],
    ),
  )

  test(
    'xfce_x11_settings',
    executable(
      'test_xfce_x11_settings',
      'tests/test_x11_settings.c',
      'src/x11_setting_values.c',
      include_directories: [xfce_inc, include_directories('src')],
      dependencies: [check_dep, glib_dep, xfce_gobject_dep],
    ),
  )
endif
