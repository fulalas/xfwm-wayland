screencast_chooser_path = get_option('prefix') / get_option('libexecdir') / 'xfwm-wayland-screencast-chooser'
screencast_toplevel_xml = files('../adapters/compositor/protocols/wlr-foreign-toplevel-management-unstable-v1.xml')

screencast_protocol_files = []
foreach kind : [['client-header', '-client-protocol.h'], ['private-code', '-protocol.c']]
  screencast_protocol_files += custom_target(
    'screencast-wlr-foreign-toplevel' + kind[1],
    input: screencast_toplevel_xml,
    output: 'wlr-foreign-toplevel-management-unstable-v1' + kind[1],
    command: [wayland_scanner, kind[0], '@INPUT@', '@OUTPUT@'],
  )
endforeach

screencast_pick_lib = static_library('screencast_pick', 'pick.c')

executable(
  'xfwm-wayland-screencast-chooser',
  'main.c',
  screencast_protocol_files,
  link_with: screencast_pick_lib,
  dependencies: wayland_client_dep,
  install: true,
  install_dir: get_option('libexecdir'),
)

screencast_portal_config_name = 'xdg-desktop-portal-wlr.conf'
screencast_portal_config = configure_file(
  input: screencast_portal_config_name + '.in',
  output: screencast_portal_config_name,
  configuration: {'CHOOSER_PATH': screencast_chooser_path},
)

install_data(
  screencast_portal_config,
  install_dir: xdg_config_dir / 'xdg-desktop-portal-wlr',
  rename: 'XFCE',
)

if get_option('tests')
  test(
    'screencast_pick',
    executable(
      'test_screencast_pick',
      'tests/test_pick.c',
      include_directories: include_directories('.'),
      c_args: [
        '-DPORTAL_CONFIG="@0@"'.format(meson.current_build_dir() / screencast_portal_config_name),
        '-DCHOOSER_PATH="@0@"'.format(screencast_chooser_path),
      ],
      link_with: screencast_pick_lib,
      dependencies: [check_dep, glib_dep],
    ),
  )
endif
