#include "splash.h"

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The style: how the splash and the unlock prompt look beyond the theme's four colors. It is a
 * root-owned file that the initcpio hook checks and copies into the image, with the pictures it
 * names beside it. Nothing here comes from the ESP credential. A file this does not understand
 * is refused whole, and the splash draws as stock. */

void splash_style_defaults(SplashStyle *s) {
  memset(s, 0, sizeof(*s));
  s->background_fit = FIT_COVER;
  s->logo = LOGO_WORDMARK;
  s->logo_roll = true;
  s->field_width = 286.0;
  s->field_height = 48.0;
  s->field_border = 2.0;
  s->field_gap = 40.0;
  s->field_fill_opacity = 1.0;
  s->lock_icon = true;
  s->eye_icon = true;
}

static char *trim(char *p) {
  while (*p == ' ' || *p == '\t') p++;
  char *end = p + strlen(p);
  while (end > p && (end[-1] == ' ' || end[-1] == '\t' || end[-1] == '\r' || end[-1] == '\n')) end--;
  *end = '\0';
  return p;
}

static bool parse_number(const char *val, double lo, double hi, double *out) {
  if (!*val || strlen(val) > 12) return false;
  for (const char *p = val; *p; p++) {
    if (!isdigit((unsigned char)*p) && *p != '.' && !(p == val && *p == '-')) return false;
  }
  char *end = NULL;
  errno = 0;
  double v = strtod(val, &end);
  if (errno || !end || *end || !(v >= lo && v <= hi)) return false;
  *out = v;
  return true;
}

static bool parse_color(const char *val, OptColor *out) {
  if (val[0] != '#' || strlen(val) != 7) return false;
  for (int i = 1; i < 7; i++) {
    if (!isxdigit((unsigned char)val[i])) return false;
  }
  out->color = color_from_hex(val, out->color);
  out->set = true;
  return true;
}

static bool parse_switch(const char *val, bool *out) {
  if (strcmp(val, "on") == 0) *out = true;
  else if (strcmp(val, "off") == 0) *out = false;
  else return false;
  return true;
}

/* A picture is named, never pathed: it lies beside the style file */
static bool parse_picture(const char *val, char out[SPLASH_STYLE_NAME_MAX]) {
  size_t len = strlen(val);
  if (len < 5 || len >= SPLASH_STYLE_NAME_MAX || val[0] == '.') return false;
  if (strcmp(val + len - 4, ".png") != 0) return false;
  for (const char *p = val; *p; p++) {
    if (!isalnum((unsigned char)*p) && *p != '.' && *p != '-' && *p != '_') return false;
  }
  memcpy(out, val, len + 1);
  return true;
}

static bool apply(SplashStyle *s, const char *key, const char *val) {
  if (strcmp(key, "background_image") == 0) return parse_picture(val, s->background_image);
  if (strcmp(key, "background_fit") == 0) {
    if (strcmp(val, "cover") == 0) s->background_fit = FIT_COVER;
    else if (strcmp(val, "contain") == 0) s->background_fit = FIT_CONTAIN;
    else if (strcmp(val, "stretch") == 0) s->background_fit = FIT_STRETCH;
    else if (strcmp(val, "center") == 0) s->background_fit = FIT_CENTER;
    else return false;
    return true;
  }
  if (strcmp(key, "background_dim") == 0) return parse_number(val, 0.0, 1.0, &s->background_dim);

  if (strcmp(key, "logo") == 0) {
    if (strcmp(val, "wordmark") == 0) s->logo = LOGO_WORDMARK;
    else if (strcmp(val, "image") == 0) s->logo = LOGO_IMAGE;
    else if (strcmp(val, "none") == 0) s->logo = LOGO_NONE;
    else return false;
    return true;
  }
  if (strcmp(key, "logo_image") == 0) return parse_picture(val, s->logo_image);
  if (strcmp(key, "logo_shading") == 0) {
    if (strcmp(val, "bands") == 0) s->logo_flat = false;
    else if (strcmp(val, "flat") == 0) s->logo_flat = true;
    else return false;
    return true;
  }
  if (strcmp(key, "logo_color") == 0) return parse_color(val, &s->logo_color);
  if (strcmp(key, "logo_width") == 0) return parse_number(val, 81.0, 4096.0, &s->logo_width);
  if (strcmp(key, "logo_offset") == 0) return parse_number(val, -2000.0, 2000.0, &s->logo_offset);
  if (strcmp(key, "logo_animation") == 0) {
    if (strcmp(val, "roll") == 0) s->logo_roll = true;
    else if (strcmp(val, "none") == 0) s->logo_roll = false;
    else return false;
    return true;
  }

  if (strcmp(key, "field_width") == 0) return parse_number(val, 160.0, 1200.0, &s->field_width);
  if (strcmp(key, "field_height") == 0) return parse_number(val, 32.0, 160.0, &s->field_height);
  if (strcmp(key, "field_radius") == 0) return parse_number(val, 0.0, 80.0, &s->field_radius);
  if (strcmp(key, "field_border") == 0) return parse_number(val, 0.0, 12.0, &s->field_border);
  if (strcmp(key, "field_gap") == 0) return parse_number(val, 0.0, 400.0, &s->field_gap);
  if (strcmp(key, "field_fill") == 0) return parse_color(val, &s->field_fill);
  if (strcmp(key, "field_fill_opacity") == 0) return parse_number(val, 0.0, 1.0, &s->field_fill_opacity);
  if (strcmp(key, "field_border_color") == 0) return parse_color(val, &s->field_border_color);
  if (strcmp(key, "field_text_color") == 0) return parse_color(val, &s->field_text_color);
  if (strcmp(key, "field_lock_icon") == 0) return parse_switch(val, &s->lock_icon);
  if (strcmp(key, "field_reveal_icon") == 0) return parse_switch(val, &s->eye_icon);

  if (strcmp(key, "message_color") == 0) return parse_color(val, &s->message_color);
  return false;
}

bool splash_style_load(SplashStyle *s, const char *dir, char *err, size_t err_len) {
  splash_style_defaults(s);
  if (err && err_len) err[0] = '\0';
  if (!dir) return true;

  char path[512];
  if (snprintf(path, sizeof(path), "%s/style.conf", dir) >= (int)sizeof(path)) return true;
  FILE *f = fopen(path, "r");
  if (!f) return true; /* no style: the stock look */

  SplashStyle parsed;
  splash_style_defaults(&parsed);
  bool ok = true;
  char line[160];
  int number = 0;
  size_t total = 0;
  while (ok && fgets(line, sizeof(line), f)) {
    number++;
    size_t len = strlen(line);
    total += len;
    if (total > SPLASH_STYLE_MAX_BYTES || (len == sizeof(line) - 1 && line[len - 1] != '\n')) {
      if (err) snprintf(err, err_len, "%s: line %d: too long", path, number);
      ok = false;
      break;
    }
    char *p = trim(line);
    if (!*p || *p == '#') continue;
    char *eq = strchr(p, '=');
    if (!eq) {
      if (err) snprintf(err, err_len, "%s: line %d: expected key=value", path, number);
      ok = false;
      break;
    }
    *eq = '\0';
    const char *key = trim(p);
    const char *val = trim(eq + 1);
    if (!apply(&parsed, key, val)) {
      if (err) snprintf(err, err_len, "%s: line %d: cannot use %s=%s", path, number, key, val);
      ok = false;
    }
  }
  if (ferror(f)) ok = false;
  fclose(f);

  if (ok && parsed.logo == LOGO_IMAGE && !parsed.logo_image[0]) {
    if (err) snprintf(err, err_len, "%s: logo=image needs logo_image", path);
    ok = false;
  }
  if (ok) *s = parsed;
  return ok;
}
