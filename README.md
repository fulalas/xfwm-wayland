# xfwm-wayland

A very fast and efficient Wayland compositor for Xfce built on `wlroots`
that behaves like [xfwm4](https://gitlab.xfce.org/xfce/xfwm4): same themes, settings,
shortcuts and window management. X11 programs run through `Xwayland`.

It supports:

* `xfwm4` themes, the Window Manager, Tweaks and Workspaces settings and
  Xfce keyboard shortcuts
* HDR10, switched on and off without logging out, with a brightness slider
* 10-bit color, variable refresh rate, and tearing (frames shown without
  waiting for the screen refresh, for lower input lag) in fullscreen
  programs that ask for it
* Xfce display profiles, fractional scaling and multiple monitors
* Alt+Tab with window previews, the window menu, snapping, tiling, zoom,
  shadows and opacity
* screenshots, screen sharing (through `xdg-desktop-portal-wlr`) and remote
  control (AnyDesk, RustDesk, TeamViewer), touchscreens, drawing tablets and
  VR headsets
* restoring window size and position for programs that support it
* window rules, set from scripts through `xfconf`
* 69 languages

## Why this exists

[Xfwl4](https://gitlab.xfce.org/xfce/xfwl4/), the official Xfce Wayland compositor, only started
development in January 2026 and is still not ready for daily use. Also,
some differences seem intrinsic to the project, so they're unlikely to
change.

Here's a quick comparison showing `xfwm-wayland` faster and more efficient
than `xfwl4`, while delivering more features in a more reliable way:

|                                      |  xfwl4             |  xfwm-wayland            |
|--------------------------------------|--------------------|--------------------------|
| Language                             | Rust, on `Smithay` | C, on `wlroots`          |
| Dependencies                         | 248                | 24                       |
| Build time (release)                 | 70 s               | 5 s                      |
| Program size                         | 26.4 MB            | 0.7 MB                   |
| Memory consumption                   | 196.2 MB           | 33.4 MB                  |
| Average power                        | 9.7 W              | 8.5 W                    |
| Power with a fullscreen window       | 9.0 W              | 6.2 W                    |
| Compositor CPU time                  | 11.0 s             | 5.9 s                    |
| Frame to screen delay                | 19.5 ms            | 16.8 ms                  |
| Unit tests                           | 49                 | 930                      |
| Official Wayland protocols           | 73%                | 87%                      |
| HDR                                  | no                 | yes                      |
| Variable refresh rate                | no                 | yes                      |
| Tearing (optional)                   | no                 | yes                      |
| Busy cursor while apps start         | no                 | yes                      |
| xfwm4 compositing settings           | some               | all                      |
| Renderers                            | OpenGL             | OpenGL, Vulkan, CPU      |
| Sharp X11 programs when scaling      | yes, uneven sizes  | yes                      |

Power, CPU time and delay come from [wmbench](https://github.com/fulalas/wmbench) on an AMD Ryzen 7 7840HS at
3840x2160, 60 Hz. Memory is the compositor's total resident memory at scale 1,
right after login. Wayland protocols are the official ones, not counting experimental
ones, listed by [wayland-protocols-table](https://absurdlysuspicious.github.io/wayland-protocols-table/).

## Build

    meson setup build --prefix=/usr
    ninja -C build
    sudo ninja -C build install

Installing as root lets `xfwm-wayland-realtime` raise the compositor's
priority, so the screen stays smooth when the system is busy. To skip
this, add `-Dsetcap=false` to `meson setup`. The helper only checks which
program asks, so any local user can use it to run their own code at
realtime priority (for example with `LD_PRELOAD`). Skip it on shared
machines.

Needs:    
- meson >= 1.0
- xfconf
- wlroots >= 0.20, built with Xwayland
- wayland
- wayland-protocols >= 1.48
- Xwayland
- librsvg >= 2.52
- json-glib
- GTK 3
- cairo, pango, gdk-pixbuf
- libinput, libxkbcommon, pixman, libdrm, EGL
- libxcb, xcb-util-wm

## Usage

Pick "Xfce Session (xfwm-wayland)" at login, or start Xfce manually:

    startxfce4 --wayland xfwm-wayland

The login manager can also be set to default to `xfwm-wayland`. In
LightDM, for instance, this can be done in `/etc/lightdm/lightdm.conf`:

    [Seat:*]
    user-session=xfwm-wayland

Settings are read from the same `xfconf` channels as `xfwm4`. Keyboard, mouse
and cursor settings are applied by the compositor instead of `xfsettingsd`.

Although it works with `xfwm4`, [xfwm4-gl](https://github.com/fulalas/xfwm4-gl) is highly recommended because:

* its settings dialogs open on Wayland, while the original refuses to start
* it hides the options that do nothing on Wayland and renames the ones that
  work differently
* its bundled themes are SVG, so window borders stay sharp at any scale
* its Tweaks dialog has the HDR and HDR brightness options:

<img width="926" height="785" alt="Tweaks dialog" src="https://github.com/user-attachments/assets/d054024e-a77c-4581-8961-37164a02b04f" />

## Differences from X11

Screen

* **Enable HDR** (new): HDR10 on monitors that support it. Switches to Vulkan
  or stays off if Vulkan can't drive the screens. Running programs may need
  a restart.
  **HDR brightness** (50% to 200%) scales everything. Night-light programs
  override it while running.
* **Use the GPU for compositing** applies at the next login. Compositing can't
  be fully off: turning it off only removes shadows, transparency, zoom and
  Alt+Tab previews.
* `vblank_mode`: `auto`, `adaptive` (variable refresh rate) or `off` (no wait
  for the refresh: lowest input lag, but may tear). Fullscreen programs that
  ask for tearing get it even with `auto`. `glx` and `xpresent` act as `auto`.
* `max_render_time` (new): draws as late as possible before each refresh to
  lower input lag. `auto` (default) measures it, a number sets the
  milliseconds, `off` draws right away.
* `ten_bit_color` (new): 10-bit color, falling back to 8-bit.
* New monitors get a scale guessed from their size (1 to 3); TVs get 1.

Input

* The cursor is drawn at the exact size set. SVG cursor themes stay smooth;
  others scale their nearest size without smoothing, like X11.
* Touchscreen and tablet calibration uses `libinput_Calibration_Matrix`
  instead of `Coordinate_Transformation_Matrix`.
* Programs get global shortcuts through the GlobalShortcuts portal. Only
  special keys (function, media, etc.) or keys with Ctrl, Alt or Super can be
  global. Xfce shortcuts win over them.
* A shortcut on a modifier key alone (e.g. `Super_L` to open the
  applications menu) runs when the key is released, only if no other key or
  mouse button was pressed meanwhile, like `xcape` on X11.
* Displays turn off when idle. The timeout is taken from
  `~/.config/xfce4/xfconf/xfce-perchannel-xml/xfce4-power-manager.xml`
  (if the file is not found, 10 minutes on AC or 5 on battery).
* Programs keep the screen on through Wayland's idle inhibit or
  `org.freedesktop.ScreenSaver` (xfwm-wayland provides it when no screensaver
  does). X11's own screensaver calls don't work through `Xwayland`.
* X11 programs with global hotkeys (e.g. Audacious) still get those keys when
  a Wayland window has focus. Typed text isn't shared.
* `Xwayland` starts when an X11 program needs it and exits when idle. Each
  start lets root X11 programs in and runs the executable files in
  `/etc/xdg/xfwm-wayland/xwayland-startup.d/` with `DISPLAY` set (for
  `xrdb`, `xset`, etc.). With a prefix other than `/usr`, the folder is
  `<sysconfdir>/xdg/xfwm-wayland/xwayland-startup.d/`. Scripts get no input
  (`/dev/null`). If wlroots has the PorteuX patch that adds
  `wlr_xwayland_hold_clients`, X11 programs wait up to 2 seconds for them to
  finish. Without it, the program that starts `Xwayland` may connect before
  that, so a root X11 program can fail on its first try.

Windows

* Sessions use the Wayland protocol instead of the X11 session manager:
  programs that support it get their size, position, state and workspace
  back. They're kept 90 days in `~/.local/state/xfwm-wayland/sessions`.
* Programs are registered with xfce4-session, so it starts autostart
  programs without an 8 second wait. This needs xfce4-session started directly
  by `xfwm-wayland` (the default), not through a script.
* Before the session starts, `sh` runs `~/.config/xfwm-wayland/autostart`, or
  `/etc/xdg/xfwm-wayland/autostart` if the user has none. `xfwm-wayland` doesn't
  wait for it, so put `&` after long commands.
* SVG theme images scale sharply, like `xfwm4-gl`, and win over a bitmap of
  the same name. Other themes are drawn pixel for pixel, like X11.

Other

* `xfwm-wayland-realtime` gives the compositor realtime priority so the screen
  keeps up under load. It needs `cap_sys_nice`, which `ninja install` sets when
  run as root (`-Dsetcap=false` skips it).
* `--compositor on|off|auto` and `--vblank` override the settings until they
  change or the next login, like `xfwm4`. `--replace` is ignored.
* Screen sharing shares the monitor of the focused window, without asking. To
  share another monitor, create or edit `~/.config/xdg-desktop-portal-wlr/config`:
  ```ini
  [screencast]
  chooser_type=none
  output_name=<monitor>
  ```
  With a prefix other than `/usr`, copy
  `<sysconfdir>/xdg/xdg-desktop-portal-wlr/XFCE` to
  `/etc/xdg/xdg-desktop-portal-wlr/`, since `xdg-desktop-portal-wlr` only
  looks there and in `~/.config`.
* Remote control programs get the mouse and keyboard through the
  RemoteDesktop portal, without asking, like screen sharing. The screen still
  comes from `xdg-desktop-portal-wlr`, passed through `xfwm-wayland`, so both
  portals must be sent to it. Copy
  `/usr/share/xdg-desktop-portal/xfce-portals.conf` to
  `/etc/xdg-desktop-portal/` (or `~/.config/xdg-desktop-portal/` for one
  user), so updates don't overwrite it, and add:
  ```ini
  org.freedesktop.impl.portal.ScreenCast=xfwm-wayland;
  org.freedesktop.impl.portal.RemoteDesktop=xfwm-wayland;
  ```
  Xfce on X11 reads the same file, but loses nothing: its screen sharing
  doesn't go through these portals.

## Scaling

Wayland programs stay sharp when scaled. There's no font DPI setting, so
everything is scaled with the Scale value in the Display settings:

<img width="1083" height="740" alt="Display settings" src="https://github.com/user-attachments/assets/97011ed2-e015-44c0-b75c-b181512a3a59" />

X11 programs draw at full resolution and scale themselves, so they also stay
sharp. `Xft.dpi` and the X11 DPI setting become 96 × the largest output scale,
which GTK and Qt programs follow. On outputs with a lower scale, X11 programs
are shrunk. Running programs may need a restart after the scale changes.

Icons and the mouse cursor may have different sizes compared to X11 with a
similar font DPI. That's expected.

## Issues and possible solutions

* Many programs that support Wayland still use `Xwayland` by default, which
  means more CPU and input lag, possible issues with multiple displays and no
  HDR. Set these to make them use Wayland when they can:
  ```sh
  QT_QPA_PLATFORM="wayland;xcb"
  GDK_BACKEND=wayland,x11
  ELECTRON_OZONE_PLATFORM_HINT=auto
  SDL_VIDEODRIVER=wayland,x11
  ```
* Old Chromium-based browsers and Electron programs may need the parameter
  `--ozone-platform-hint=auto`.
* X11 programs that ignore the DPI (Java, old toolkits) look small when
  scaled. Turning off `xwayland_zero_scaling` makes the compositor scale
  them instead, but blurry:
  ```sh
  xfconf-query -c xfwm4 -p /general/xwayland_zero_scaling -n -t bool -s false
  ```
* Window positions come back only for Wayland programs that support
  `xdg-session-management`; X11 programs never get them back.
* Ctrl+Shift drag doesn't create symlinks (Wayland limitation).
* Some things need patches to other projects:
  * [libxfce4windowing](https://github.com/porteux/porteux/tree/3.0/003-xfce/xfce/libxfce4windowing):
    Xfce programs notice when no display is primary anymore, and no warning
    at login.
  * [xfce4-settings](https://github.com/porteux/porteux/tree/3.0/003-xfce/xfce/xfce4-settings):
    no display dialog when a screen comes back after a VT switch, and no 8 s
    wait before autostart.
  * [xfce4-panel](https://github.com/porteux/porteux/tree/3.0/003-xfce/xfce/xfce4-panel):
    auto-hide clicks that get lost, an auto-hidden panel that never comes back
    after a fullscreen window covered it, an auto-hide strip with the wrong
    size after a scale change, plugin menus at the click point, and menus
    opened by shortcuts while the panel is hidden.
  * [xfce4-session](https://github.com/porteux/porteux/tree/3.0/003-xfce/xfce/xfce4-session):
    fade behind the logout dialog, and global shortcuts sent to xfwm-wayland.
  * [thunar](https://github.com/porteux/porteux/tree/3.0/003-xfce/xfce/thunar)
    and [xfdesktop](https://github.com/porteux/porteux/tree/3.0/003-xfce/xfce/xfdesktop):
    dropping images from browsers, and drops on the desktop.
  * [xfce4-screenshooter](https://github.com/porteux/porteux/tree/3.0/003-xfce/xfce/xfce4-screenshooter):
    window screenshots (Alt+Print).
  * [xfce4-pulseaudio-plugin](https://github.com/porteux/porteux/tree/3.0/003-xfce/xfce/xfce4-pulseaudio-plugin):
    multimedia keys, also after xdg-desktop-portal restarts.
  * [xfce4-power-manager](https://github.com/porteux/porteux/tree/3.0/003-xfce/xfce/xfce4-power-manager):
    power manager shortcuts, also after xdg-desktop-portal restarts.
  * [xfce4-xkb-plugin](https://github.com/porteux/porteux/tree/3.0/003-xfce/xfce/xfce4-xkb-plugin):
    keyboard layout plugin.
  * [wlroots](https://github.com/porteux/porteux/tree/3.0/002-gui/deps/wlroots):
    X11 windows that show up late, X11 programs held until the startup
    scripts finish, right colors after turning HDR off, and workspaces that
    don't rely on wlroots internals.

## Window rules

Rules live in the `xfwm4` channel under `/window-rules/<n>/` and apply when a
window opens or a rule changes. Higher `<n>` wins. A rule needs `title` or
`app_id` (X11: class from `xprop WM_CLASS`), matched `exact` (default) or by
`glob` with `match`.

Properties: `position` (`top-left` … `bottom-right`, `center`), `margin` (px),
`output` (e.g. `DP-1`), `workspace` (from 1), `above`, `skip_taskbar`,
`no_focus` (bools). Edge and corner positions tile the window like the tile
shortcuts; with a `margin` they only move it.

    xfconf-query -c xfwm4 -p /window-rules/0/app_id -n -t string -s org.xfce.mousepad
    xfconf-query -c xfwm4 -p /window-rules/0/position -n -t string -s top-left

Remove with `xfconf-query -c xfwm4 -p /window-rules/0 -r -R`.

## Wayland protocols supported

<details>
<summary>All supported Wayland protocols</summary>

* wayland (core)
* alpha-modifier-v1
* color-management-v1 (only with renderers that support it, such as Vulkan)
* commit-timing-v1
* content-type-v1
* cursor-shape-v1
* drm-lease-v1 (only on the DRM backend)
* ext-data-control-v1
* ext-foreign-toplevel-list-v1
* ext-idle-notify-v1
* ext-image-capture-source-v1
* ext-image-copy-capture-v1
* ext-session-lock-v1
* ext-workspace-v1
* fifo-v1
* fractional-scale-v1
* idle-inhibit-unstable-v1
* input-method-unstable-v2
* kde-server-decoration
* keyboard-shortcuts-inhibit-unstable-v1
* linux-dmabuf-v1 (only with renderers that support dmabuf)
* linux-drm-syncobj-v1 (only when renderer and backend support explicit sync)
* pointer-constraints-unstable-v1
* pointer-gestures-unstable-v1
* pointer-warp-v1
* presentation-time
* primary-selection-unstable-v1
* relative-pointer-unstable-v1
* security-context-v1
* single-pixel-buffer-v1
* tablet-v2
* tearing-control-v1
* text-input-unstable-v3
* viewporter
* virtual-keyboard-unstable-v1
* wlr-data-control-unstable-v1
* wlr-export-dmabuf-unstable-v1
* wlr-foreign-toplevel-management-unstable-v1
* wlr-gamma-control-unstable-v1
* wlr-layer-shell-unstable-v1
* wlr-output-management-unstable-v1
* wlr-output-power-management-unstable-v1
* wlr-screencopy-unstable-v1
* wlr-virtual-pointer-unstable-v1
* xdg-activation-v1
* xdg-decoration-unstable-v1
* xdg-dialog-v1
* xdg-foreign-unstable-v1
* xdg-foreign-unstable-v2
* xdg-output-unstable-v1
* xdg-session-management-v1
* xdg-shell
* xdg-system-bell-v1
* xdg-toplevel-drag-v1
* xdg-toplevel-icon-v1
* xdg-toplevel-tag-v1
* xfce-accessibility-private-v1
* xfce-foreign-toplevel-management-private-v1
* xfce-input-device-list-private-v1
* xfce-output-management-private-v1
* xfce-output-private-v1
* xwayland-keyboard-grab-unstable-v1
* xwayland-shell-v1

</details>

## License

Same as `xfwm4`: GNU General Public License, version 2 or later. See
[COPYING](COPYING) for the full text.
