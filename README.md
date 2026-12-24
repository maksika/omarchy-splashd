# omarchy-splashd

Native DRM/KMS boot splash and LUKS unlock prompt daemon for Omarchy.

Renders the themed boot screen, centered five-band Omarchy wordmark, and password unlock prompt on the CPU with FreeType2. Displays, modesets, and input go through aquamarine, the backend Hyprland uses, which scans the frames out of dumb buffers—without needing Sway, Wayland, Qt, a Mesa driver, or seatd in the initramfs.

From the password's submission until the desktop takes over, the wordmark's five bars roll down over it. They settle before the handoff, so the last frame is the wordmark at rest, as the desktop's startup cover draws it. `--render-preview --phase progress --roll <ms>` renders a frame of it.

Supports multi-GPU outputs, HiDPI scaling, keyboard layout switching, password reveal toggle, relative and absolute pointer/touch input, live DRM hot-swap when a native GPU replaces `simpledrm`, and flicker-free `DRM_IOCTL_MODE_CLOSEFB` graphical handoff into Hyprland. The first frame shows before input devices open, and redraws cover only what changed.

## Style

Beyond the theme's four colors, the splash takes its look from `/usr/lib/omarchy-splash/style/style.conf` in the boot image, and the PNG pictures it names from that same directory. Without the file, the splash is the stock one, pixel for pixel. The style is not read from the ESP credential: it is in the image, put there by whoever built it.

```
# a picture behind everything
background_image=background.png   # a file name, not a path
background_fit=cover              # cover, contain, stretch, center
background_dim=0.2                # 0 to 1, toward the background color

# the logo
logo=image                        # wordmark, image, none
logo_image=logo.png
logo_shading=flat                 # bands, flat: one color, and a picture is only its alpha
logo_color=#e0af68                # in place of the accent
logo_width=128                    # logical pixels
logo_offset=-40                   # down from the center
logo_animation=none               # roll, none

# the password field
field_width=286
field_height=48
field_radius=6
field_border=0                    # 0 for no border
field_border_color=#e0af68
field_fill=#000000
field_fill_opacity=0.35
field_gap=32                      # below the logo
field_text_color=#c0caf5
field_lock_icon=on                # on, off
field_reveal_icon=on

message_color=#c0caf5
```

Lengths are logical pixels. A wrong password still draws the border and the lock in the theme's error color. A picture logo keeps its shape and does not roll.

The file is read strictly: an unknown key or a value out of range refuses the whole file, and a picture that is not a PNG within 8192 pixels a side, 40 megapixels and 32 MiB is left out, so that part draws as stock. `omarchy-splashd --validate-style DIR` exits non-zero and says why, for a hook to run before it builds an image. `--render-preview --style DIR` draws with a style, and `OMARCHY_SPLASH_PLAIN` in the environment skips it.

Build with `make` and install with `make install` (installs to `/usr/lib/omarchy-splash/omarchy-splashd`). It needs a C compiler, a C++23 compiler, `pkgconf`, `libdrm`, `freetype2`, `libpng` (which FreeType already loads), `libinput`, `libxkbcommon`, `pixman`, `hyprutils`, and Omarchy's `aquamarine` (0.16.0-2.3 or later), which carries the boot splash's additions: `SBackendOptionsV2` with dumb buffers and deferred input, `CBackend::handoff()`, `CBackend::startInput()`, and explicit GPU selection on hot-add.
