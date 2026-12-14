executable(
  'xfwm-wayland',
  'main.c',
  'app.c',
  'appearance_sync.c',
  'commands.c',
  'glib_bridge.c',
  'session_environment.c',
  'session_bus.c',
  'realtime.c',
  c_args: [
    '-DAPP_VERSION="@0@"'.format(meson.project_version()),
    '-DAPP_LOCALE_DIR="@0@"'.format(get_option('prefix') / get_option('localedir')),
    '-DAPP_TEXT_DOMAIN="@0@"'.format(meson.project_name()),
    '-DAPP_REALTIME_HELPER="@0@"'.format(realtime_helper_install_path),
  ],
  dependencies: [
    compositor_dep,
    appearance_dep,
    xfce_dep,
    wm_core_dep,
    glib_dep,
  ],
  install: true,
)

if get_option('tests')
  test(
    'app_session_bus',
    executable(
      'test_app_session_bus',
      files('session_bus.c', 'tests/test_session_bus.c'),
      dependencies: [check_dep, glib_dep],
    ),
  )
endif
