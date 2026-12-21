#ifndef OMARCHY_SPLASH_H
#define OMARCHY_SPLASH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>

#define SPLASH_RUN_DIR "/run/omarchy-splash"
#define SPLASH_ADOPT_PATH "/run/omarchy-splash-hold/adopt"
#define SPLASH_FONT_PATH "/usr/share/fonts/noto/NotoSansMono-Regular.ttf"
#define SPLASH_ANSWER_BIN "/usr/lib/omarchy-splash/answer"
#define SPLASH_POWER_BIN "/usr/lib/omarchy-splash/power-button"

#define MAX_OUTPUTS 16
#define MAX_CARDS 8
#define MAX_LAYOUTS 8
#define MAX_PASSWORD_BYTES 1024
#define MAX_MESSAGE_BYTES 512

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

typedef struct {
  double x, y, w, h;
} Rect;

typedef enum {
  POWER, STREAK, CHATTER, READY, KEY_TICK, REJECTED, ACCEPTED, HANDOFF, CUE_COUNT
} CueId;

typedef struct {
  unsigned hz, ms;
} Note;

typedef struct {
  Note notes[6];
  unsigned count;
} Cue;

typedef enum { TERMINAL, WARROOM, CIPHER, LOGIC } SceneKind;

typedef struct {
  SceneKind kind;
  Cue cues[CUE_COUNT];
  bool enabled;
  Color paper, ink, hot, dim;
  unsigned speed;
} Theme;

bool theme_parse(Theme *out, const char *data, size_t size);
bool theme_load(Theme *out, const char *name, bool installed);
bool theme_selected(const char *data, size_t n, char name[33], bool *sound);

typedef enum { WAKE, PURGE, MATRIX, HOLD, ERASE, ASK, WAIT, FLASH, WIPE, COVER, PRINT } Stage;
typedef struct {
  Stage stage;
  unsigned ms;
  bool blink, sleep;
} Scene;

typedef struct {
  Theme theme;
  Scene scene;
  unsigned seed;
  uint64_t started, activity, changed;
  bool typed, unlocking, animation_only;
  SplashPhase phase;
  SplashColors colors;

  /* Password field state */
  char password[MAX_PASSWORD_BYTES];
  size_t password_len;
  bool password_failed;
  bool password_revealed;
  bool password_reveal_held;
  uint64_t reveal_deadline_ms;

  /* Layouts */
  int layout_count;
  int layout_index;
  char layout_labels[MAX_LAYOUTS][32];
  uint64_t layout_flash_start_ms; /* 0 if inactive */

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

/* Renderer */
typedef struct Renderer Renderer;
typedef struct {
  bool terminal;
  Scene scene;
  int left, top, right, bottom;
  bool patch; /* Retain the current contents even on a non-timer update. */
} Frame;

/* Absolute deadline, or zero when the picture can stand indefinitely. */
uint64_t scene_update(SplashState *ui, CueId *cue);
bool renderer_failed(const Renderer *r);

Renderer *renderer_create(const char *font_path);
bool renderer_has_font(const Renderer *r);
void renderer_destroy(Renderer *r);
void renderer_draw(Renderer *r, uint32_t *pixels, int width, int height,
                   int stride_px, int scale, const SplashState *state,
                   Frame *previous, bool draw_cursor, Rect *out_eye_rect, Rect *out_layout_rect);
bool renderer_write_ppm(const char *path, const uint32_t *pixels, int width, int height);

/* DRM multi-GPU output manager */
typedef struct DrmOutput {
  int card_idx;
  int fd;
  uint32_t conn_id;
  uint32_t crtc_id;
  uint32_t mode_w;
  uint32_t mode_h;
  int scale;
  bool is_internal;
  uint32_t tile_group_id;
  bool tile_whole_panel;
  /* Opaque mode blob stored in drm.c */
  uint8_t mode_storage[128];
  struct {
    Frame frame;
    uint32_t fb_id;
    uint32_t handle;
    uint32_t pitch;
    uint64_t size;
    uint32_t *map;
  } bufs[2];
  int front;
  bool mode_set, wait_prepared, masked_entry;
  Rect eye_rect;
  Rect layout_rect;
} DrmOutput;

typedef struct DrmState {
  int card_fds[MAX_CARDS];
  dev_t card_rdevs[MAX_CARDS];
  char card_paths[MAX_CARDS][64];
  int card_count;
  int forced_scale;
  DrmOutput outputs[MAX_OUTPUTS];
  int output_count;
  int tty_fd;
  int saved_kd_mode;
  long saved_kb_mode;
  bool vt_taken;
  bool device_lost, slow_frame;
} DrmState;

bool drm_init(DrmState *drm, const char *devices_colon_list, int forced_scale);
DrmOutput *drm_idle_output(DrmState *drm, const SplashState *state);
void drm_prepare_wait(DrmOutput *out, Renderer *r, const SplashState *state);
bool drm_present(DrmState *drm, Renderer *r, const SplashState *state);
bool drm_owns_card(const DrmState *drm, dev_t devnum, const char *devnode);
bool drm_remove_card(DrmState *drm, dev_t devnum, const char *devnode);
bool drm_reprobe_card(DrmState *drm, dev_t devnum, const char *devnode);
void drm_drop_master_all(DrmState *drm);
void drm_shutdown(DrmState *drm, bool restore_vt);

/* Input manager (libinput + xkbcommon + compose) */
typedef struct InputState InputState;
typedef struct InputCallbacks {
  void (*on_append)(void *ctx, const char *utf8);
  void (*on_remove_last)(void *ctx);
  void (*on_clear)(void *ctx);
  void (*on_submit)(void *ctx);
  void (*on_dismiss)(void *ctx);
  void (*on_toggle_reveal)(void *ctx);
  void (*on_hold_reveal)(void *ctx, bool down);
  void (*on_next_layout)(void *ctx);
  void (*on_pointer_move)(void *ctx, double dx, double dy);
  void (*on_pointer_move_abs)(void *ctx, double norm_x, double norm_y);
  void (*on_pointer_click)(void *ctx);
  void (*on_touch_tap)(void *ctx, double norm_x, double norm_y);
  void (*on_power_button)(void *ctx);
} InputCallbacks;

InputState *input_create(const char *model, const char *layout,
                         const char *variant, const char *options,
                         const InputCallbacks *cbs, void *ctx);
void input_destroy(InputState *in);
int input_get_fd(InputState *in);
void input_set_layout_index(InputState *in, int index);
void input_reset_compose(InputState *in);
void input_dispatch(InputState *in, bool field_visible, int layout_count);
uint64_t input_next_repeat_ms(InputState *in);
void input_handle_repeat(InputState *in, uint64_t now, bool field_visible, int layout_count);

#endif
