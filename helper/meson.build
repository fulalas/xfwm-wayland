helper_gtk_dep = dependency('gtk+-3.0')

executable(
  'xfwm-wayland-helper',
  files(
    'icon_resolver.c',
    'main.c',
    'protocol_io.c',
    'protocol_text.c',
    'style_report.c',
    'style_service.c',
    'terminate_dialog.c',
    'ui_style.c',
  ),
  dependencies: [helper_gtk_dep, gio_unix_dep],
  install: true,
  install_dir: get_option('libexecdir'),
)

if get_option('tests')
  test(
    'helper_app_id_trim',
    executable(
      'test_helper_app_id_trim',
      files('tests/test_app_id_trim.c'),
      include_directories: include_directories('.'),
      dependencies: [check_dep],
    ),
  )
endif
