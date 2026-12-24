#ifndef OMARCHY_SPLASH_H
#define OMARCHY_SPLASH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define SPLASH_RUN_DIR "/run/omarchy-splash"
#define SPLASH_ADOPT_PATH "/run/omarchy-splash-hold/adopt"
#define SPLASH_FONT_PATH "/usr/share/fonts/noto/NotoSansMono-Regular.ttf"
#define SPLASH_ANSWER_BIN "/usr/lib/omarchy-splash/answer"
#define SPLASH_POWER_BIN "/usr/lib/omarchy-splash/power-button"

#define MAX_LAYOUTS 8
#define MAX_PASSWORD_BYTES 1024
#define MAX_MESSAGE_BYTES 512

/* The wordmark's bars roll down its 19 rows, one a step */
#define ROLL_STEPS 19
#define ROLL_STEP_MS 70
#define ROLL_LEVEL_MAX 256

typedef enum {
  PHASE_SPLASH = 0,
  PHASE_PASSWORD = 1,
  PHASE_PROGRESS = 2,
} SplashPhase;

typedef struct {
  uint8_t r, g, b;
} Color;

typedef struct {
  Color background;
  Color foreground;
  Color accent;
  Color error;
} SplashColors;

/* A color the style may leave to the theme */
typedef struct {
  bool set;
  Color color;
} OptColor;

/* The style, and the pictures it names, in the image */
#define SPLASH_STYLE_DIR "/usr/lib/omarchy-splash/style"
#define SPLASH_STYLE_NAME_MAX 64
#define SPLASH_STYLE_MAX_BYTES 4096
/* The largest picture the splash decodes */
#define SPLASH_IMAGE_MAX_SIDE 8192
#define SPLASH_IMAGE_MAX_PIXELS (40u * 1000u * 1000u)
#define SPLASH_IMAGE_MAX_BYTES (32L * 1024L * 1024L)

typedef enum { LOGO_WORDMARK = 0, LOGO_IMAGE, LOGO_NONE } LogoKind;
typedef enum { FIT_COVER = 0, FIT_CONTAIN, FIT_STRETCH, FIT_CENTER } ImageFit;

/* Lengths are logical pixels. See README.md for the keys of style.conf. */
typedef struct {
  char background_image[SPLASH_STYLE_NAME_MAX];
  ImageFit background_fit;
  double background_dim; /* 0 to 1, toward the background color */

  LogoKind logo;
  char logo_image[SPLASH_STYLE_NAME_MAX];
  bool logo_flat;       /* one color: no bands, and a picture is only its alpha */
  OptColor logo_color;  /* in place of the accent */
  double logo_width;    /* 0 for the stock width */
  double logo_offset;   /* down from the center */
  bool logo_roll;

  double field_width, field_height, field_radius, field_border, field_gap;
  double field_fill_opacity;
  OptColor field_fill, field_border_color, field_text_color;
  bool lock_icon, eye_icon;

  OptColor message_color;
} SplashStyle;

typedef struct {
  double x, y, w, h;
} Rect;

/* Device pixels, end-exclusive */
typedef struct {
  int x0, y0, x1, y1;
} Box;

typedef struct {
  SplashPhase phase;
  SplashColors colors;
  SplashStyle style;

  /* Password field state */
  char password[MAX_PASSWORD_BYTES];
  size_t password_len;
  uint32_t password_serial; /* changes with the password, so damage needs no copy of it */
  bool password_failed;
  bool password_revealed;
  bool password_reveal_held;
  uint64_t reveal_deadline_ms;

  /* Layouts */
  int layout_count;
  int layout_index;
  char layout_labels[MAX_LAYOUTS][32];
  uint64_t layout_flash_start_ms; /* 0 if inactive */

  /* The wordmark's rolling bars, which play while the drive unlocks and boots */
  int roll_step;  /* 0 to ROLL_STEPS - 1 */
  int roll_level; /* 0 (the wordmark at rest) to ROLL_LEVEL_MAX */

  /* Boot hook message */
  char message[MAX_MESSAGE_BYTES];

  /* Pointer / cursor state (logical coords on primary output 0) */
  bool pointer_visible;
  bool pointer_centered;
  double pointer_x;
  double pointer_y;
  uint64_t pointer_hide_ms;

  /* Current time in monotonic ms */
  uint64_t now_ms;
} SplashState;

/* Monotonic time in milliseconds */
uint64_t now_ms(void);

/* Color helpers */
Color color_from_hex(const char *hex, Color fallback);
void splash_colors_defaults(SplashColors *c);
void splash_colors_load(SplashColors *c, const char *path);

/* Style: false, with the stock style in s and the reason in err, for a file it does not understand.
 * A missing file is the stock style. */
void splash_style_defaults(SplashStyle *s);
bool splash_style_load(SplashStyle *s, const char *dir, char *err, size_t err_len);

/* Renderer */
typedef struct Renderer Renderer;
Renderer *renderer_create(const char *font_path);
/* Decodes the pictures the style names from dir. One that cannot be used is dropped from the style,
 * which then draws that part as stock, and the result is false with the reason in err. */
bool renderer_load_style(Renderer *r, SplashStyle *style, const char *dir, char *err, size_t err_len);
void renderer_destroy(Renderer *r);
/* Draws what lies in clip, or everything without one */
void renderer_draw(Renderer *r, uint32_t *pixels, int width, int height,
                   int stride_px, int scale, const SplashState *state, const Box *clip,
                   bool draw_cursor, Rect *out_eye_rect, Rect *out_layout_rect);

/* What changes on an output between two states, as boxes in out: their count. At most the wordmark, the
 * field, the layout switcher before and after, the message, and the pointer before and after. */
#define RENDERER_MAX_DAMAGE 7
int renderer_damage(Renderer *r, int width, int height, int scale, bool draw_cursor,
                    const SplashState *before, const SplashState *after, Box out[RENDERER_MAX_DAMAGE]);
bool renderer_write_ppm(const char *path, const uint32_t *pixels, int width, int height);

#ifdef __cplusplus
}
#endif

#endif
