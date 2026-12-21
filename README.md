# omarchy-splashd

Native DRM/KMS boot splash and LUKS unlock prompt daemon for Omarchy.

Draws into dumb DRM buffers with FreeType, libinput and xkbcommon. Supports multiple GPUs, HiDPI, hot-plug and the transition from simpledrm to a native driver. The existing password editor handles layouts, reveal, pointer and touch events. The final centered wordmark matches the startup cover and passes through DRM_IOCTL_MODE_CLOSEFB.

Build with `make` using libdrm, freetype2, libinput, xkbcommon, libudev, pkgconf and a C compiler. The build uses `HOSTCC` (default `cc`) to bake the fixed prompt glyph coverage and glow profile from the same pen as the rest of the alphabet. The generated `baked.inc` is a build artifact. The package's `make install` target puts the daemon in `/usr/lib/omarchy-splash/` and the data files in its `themes/` subdirectory.

## Host preview and tests

From this checkout, run `./preview.sh` to use Hackerman for the cover. The default destination is `preview-out/`. To test a different boot sequence and desktop cover, run `PREVIEW_THEME=echo ./preview.sh ../echo ../omarchy/themes/flexoki-light/colors.toml`. Paths are relative to this directory.

The preview uses the production renderer, animation clock, parser and note scheduler. It links no DRM, keyboard or beeper backend. It requires Python 3.11+, FreeType, libpng, a C compiler, pkg-config and the existing Noto Sans Mono at `SPLASH_FONT_PATH`. It generates 640 PNGs at 1920×1080, a timed score and a 48 kHz square-wave WAV. FFmpeg with libx264 adds a 40 fps MP4. Set `PREVIEW_KEYS=1` for optional key ticks with synthetic typing.

Run `make check` for malformed inputs, credential handling, interruptible input, damage, handoff and simulated evdev tests. After generating a preview, `./preview --bench preview-out/colors` measures rendering on memory buffers. It reports count, mean and peak wall time and total process CPU time per state. Cold prompt comparisons use a fresh renderer for each draw. The idle pass advances a simulated clock for 70 seconds and draws only at deadlines. The daemon's single-frame `--render-preview --out file.ppm` remains available for stock comparisons.

For the latency regression check on Linux with glibc, run `make latency && ./latency` from this checkout on an idle machine. It compares 41 alternating trials on fresh, shared memory buffers, including local theme selection and validation. It checks median prompt time against stock, prompt page faults and post-fork write faults. Its submit measurement is the uncached case. `make check` separately verifies that the ordinary staged submit performs no rendering, with the back buffer protected read-only. These tests exclude real KMS, device discovery and boot time.

The daemon publishes readiness after input setup and successful presentation. The first frame streams the prompt from a small tile buffer, with the large animation mapping deferred and excluded from child forks. When masked input is visible and no events are pending, the inactive buffer can hold the first unlock frame. Completion and stop events take priority over further draws. The answer helper always delivers its result directly to the waiting client.

## Scenes

The selector names a data file. The file chooses one of four compiled scenes.
All of them share the password controls, message area, input and handoff paths.
Only the selected artwork runs. Its private, non-inherited scratch mapping and
glyph caches are allocated on demand after the first presentation.

| File | Scene | While waiting | After unlock, if time permits |
| --- | --- | --- | --- |
| [mother](themes/mother.theme), [echo](themes/echo.theme) | `terminal` | Circuitry, shortcut index, intermittent sweeps | 350 ms wipe to the cover |
| [warroom](themes/warroom.theme) | `warroom` | Three vector screens, city arcs and drawn games of noughts and crosses | White screens, then cover |
| [cipher](themes/cipher.theme) | `cipher` | A scrambled desktop shortcut menu, with a few transient fragments | Characters settle independently for five seconds, then one second to read |
| [logic](themes/logic.theme) | `logic` | Eight instrument panels, a breathing lens and occasional panel changes | Panels go dark in sequence |

The first key skips the intro. A minute without activity dims and stops the
prompt animation. The unlock helper, quiet marker and stop signals run on the
same schedule regardless of the scene. Stop can cut any of these sequences
directly to the stock logo. The Cipher preview uses earlier synthetic input
to show the full reveal inside the same 16 seconds.

To test another scene, set `PREVIEW_THEME` for each command, for example
`PREVIEW_THEME=logic ./preview.sh ../logic`, `PREVIEW_THEME=logic ./preview --bench ../logic/colors`
or `PREVIEW_THEME=logic ./latency`. Run from the daemon checkout.
`make check` runs the parser mutation, early input, damage, idle, cover and
staged-submit checks on all five files.

Warroom's checked-in `coast.inc` is generated from the public-domain Natural
Earth 1:110m coastline. To regenerate, run
`python3 coast.py ../mapdata/ne_110m_coastline.geojson`. The build and daemon
need neither Python nor the GeoJSON to draw the maps. The other geometry,
lettering and screen layouts live in the renderer. Cipher uses the existing
Noto Sans Mono font and a CP437 mapping for decorative glyphs.

## Theme data format

See [MOTHER](themes/mother.theme) and [Echo](themes/echo.theme). These use the same scene with different phosphors, tempos and scores. Install another file to reuse the scene. Names match `[a-z0-9-]{1,32}` before the literal `.theme` extension. The build hook invokes `omarchy-splashd --render-preview --validate-theme NAME`. The same parser and ownership checks run in the image. Every installed component must be root-owned, with no group or other write permission or symbolic links. Only a regular file is accepted.

Use ASCII, one LF-terminated record per line, in the order below. The limit is 512 bytes including the final LF. Unknown, repeated, missing or reordered keys, whitespace, blank lines, comments, markup and includes are invalid. A bad record rejects the whole file.

| Key | Value |
| --- | --- |
| `scene` | `terminal`, `warroom`, `cipher` or `logic` |
| `paper` | Six RGB hex digits without a prefix. Relative sRGB luminance at most 0.02 |
| `ink` | Six hex digits. Contrast against paper at least 7 to 1 |
| `hot` | Six hex digits. Luminance at least that of ink |
| `dim` | Six hex digits. Contrast against paper at least 4.5 to 1 |
| `speed` | Integer 80–125, in percent of the intro clock |
| `power`, `streak`, `chatter`, `ready`, `key`, `rejected`, `accepted`, `handoff` | One record each in this order. Comma-separated `Hz:ms` pairs or the literal `off` for a silent cue |

An audible cue contains 1–6 steps totaling at most 120 ms. A step lasts 1–40 ms at 180–2000 Hz or 0 for a rest after the first step. Use unsigned decimal without leading zeroes. Chatter and key each take one step of at most 8 ms. The engine triggers these cues. Key clicks can disclose typing rhythm and length. They require a build with `CPPFLAGS=-DSPLASH_KEY_CLICKS`. A credential cannot enable them in a normal build.

The four roles control the prompt and readable type. Additional decorative colors such as map coastlines and instrument glass are fixed in each scene.

The optional ESP records are `theme=NAME` and a separate `sound=off`. A missing, invalid or ambiguous selector leaves the stock splash in place. The engine owns the text, geometry, prompt, eye, layout, messages and pointer. The themed prompt stays at a fixed location from the moment a request arrives. Outputs below 800×480 physical pixels use stock drawing. The final frame always uses the stock renderer and the desktop splash palette.
