project(
  'xfwm-wayland',
  'c',
  version: files('VERSION'),
  license: 'GPL-2.0-or-later',
  meson_version: '>=1.0',
  default_options: [
    'c_std=c11',
    'warning_level=2',
    'werror=false',
    'buildtype=release',
    'b_ndebug=if-release',
    'b_lto=true',
  ],
)

add_project_arguments('-D_GNU_SOURCE', language: 'c')

core_inc = include_directories('core/include')
compositor_api_inc = include_directories('adapters/compositor/include')

xdg_config_dir = get_option('prefix') / get_option('sysconfdir')
if get_option('prefix') == '/usr' and not get_option('sysconfdir').startswith('/')
  xdg_config_dir = '/' / get_option('sysconfdir')
endif
xdg_config_dir = xdg_config_dir / 'xdg'
xfwm_config_dir = xdg_config_dir / 'xfwm-wayland'

glib_dep = dependency('glib-2.0')
gio_unix_dep = dependency('gio-unix-2.0')
cairo_dep = dependency('cairo')
pixbuf_dep = dependency('gdk-pixbuf-2.0')
xkbcommon_dep = dependency('xkbcommon')
rsvg_dep = dependency('librsvg-2.0', version: '>= 2.52')

subdir('core')
subdir('adapters/appearance')
subdir('adapters/compositor')
subdir('adapters/xfce')
subdir('helper')
subdir('realtime')
subdir('screencast')
subdir('app')
i18n = import('i18n')
subdir('po')
subdir('data')
