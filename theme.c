#include "splash.h"

#include <fcntl.h>
#include <stdlib.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static bool color(char **src, const char *key, Color *out) {
  char *value = strsep(src, "\n");
  if (!value || strcmp(strsep(&value, "="), key) || !value || strlen(value) != 6 ||
      strspn(value, "0123456789ABCDEFabcdef") != 6) return false;
  unsigned n = strtoul(value, NULL, 16);
  *out = (Color){n >> 16, n >> 8, n};
  return true;
}

static double channel(double x) {
  x /= 255;
  return x <= .04045 ? x/12.92 : pow((x+.055)/1.055, 2.4);
}

static double brightness(Color c) {
  return .05 + .2126*channel(c.r) + .7152*channel(c.g) + .0722*channel(c.b);
}

static bool number(char *s, unsigned *out) {
  if (!s || !*s || strlen(s) > 4 || (*s == '0' && s[1])) return false;
  *out = 0;
  for (; *s; s++) {
    if (*s < '0' || *s > '9') return false;
    *out = *out * 10 + (*s - '0');
  }
  return true;
}

static bool parse_cue(char **src, Cue *cue, CueId id) {
  static const char *const keys[] = {
    "power", "streak", "chatter", "ready", "key", "rejected", "accepted", "handoff"
  };
  char *line = strsep(src, "\n");
  if (!line || strcmp(strsep(&line, "="), keys[id]) || !line) return false;
  if (!strcmp(line, "off")) return true;
  unsigned length = 0;
  while (line) {
    if (cue->count == 6) return false;
    char *pair = strsep(&line, ",");
    Note *n = &cue->notes[cue->count++];
    if (!number(strsep(&pair, ":"), &n->hz) || !number(pair, &n->ms)) return false;
    if (n->hz && (n->hz < 180 || n->hz > 2000)) return false;
    if (!n->ms || n->ms > 40 || (length += n->ms) > 120) return false;
  }
  if (!cue->notes[0].hz) return false;
  return (id != KEY_TICK && id != CHATTER) || (cue->count == 1 && length <= 8);
}

bool theme_parse(Theme *out, const char *data, size_t size) {
  if (!size || size > 512 || data[size - 1] != '\n' || memchr(data, 0, size)) return false;
  char buf[513];
  memcpy(buf, data, size);
  buf[size] = 0;
  char *src = buf;
  Theme t = {0};
  char *scene = strsep(&src, "\n");
  if (!strcmp(scene, "scene=warroom")) t.kind = WARROOM;
  else if (!strcmp(scene, "scene=cipher")) t.kind = CIPHER;
  else if (!strcmp(scene, "scene=logic")) t.kind = LOGIC;
  else if (strcmp(scene, "scene=terminal")) return false;
  if (!color(&src, "paper", &t.paper) || !color(&src, "ink", &t.ink) ||
      !color(&src, "hot", &t.hot) || !color(&src, "dim", &t.dim)) return false;
  double bg = brightness(t.paper);
  if (bg > .07 || brightness(t.dim) < 4.5*bg || brightness(t.ink) < 7*bg ||
      brightness(t.hot) < brightness(t.ink)) return false;
  char *speed = strsep(&src, "\n");
  if (!speed || strcmp(strsep(&speed, "="), "speed") ||
      !number(speed, &t.speed) || t.speed < 80 || t.speed > 125) return false;
  t.enabled = true;
  for (int i = 0; i < CUE_COUNT; i++) {
    if (!parse_cue(&src, &t.cues[i], i)) return false;
  }
  if (!src || *src) return false;
  *out = t;
  return true;
}

static bool valid_name(const char *name) {
  size_t n = strlen(name);
  return n && n <= 32 && strspn(name, "abcdefghijklmnopqrstuvwxyz0123456789-") == n;
}

/* Also used by mkinitcpio. Check every component, including directories. */
bool theme_load(Theme *out, const char *name, bool installed) {
  if (!valid_name(name)) return false;
  char file[48];
  snprintf(file, sizeof(file), "%s%s.theme", installed ? "" : "themes/", name);
  int dir = AT_FDCWD;
  if (installed) {
    const char *parts[] = { "/", "usr", "lib", "omarchy-splash", "themes", NULL };
    for (int i = 0; parts[i]; i++) {
      int fd = openat(dir, parts[i], O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
      if (dir != AT_FDCWD) close(dir);
      if (fd < 0) return false;
      struct stat st;
      if (fstat(fd, &st) || st.st_uid || (st.st_mode & 022)) {
        close(fd);
        return false;
      }
      dir = fd;
    }
  }
  int fd = openat(dir, file, O_RDONLY | O_NONBLOCK | O_NOFOLLOW | O_CLOEXEC);
  if (dir != AT_FDCWD) close(dir);
  if (fd < 0) return false;
  struct stat st;
  char buf[513];
  bool ok = !fstat(fd, &st) && S_ISREG(st.st_mode) &&
            (!installed || (!st.st_uid && !(st.st_mode & 022))) &&
            st.st_size > 0 && st.st_size <= 512 && read(fd, buf, sizeof(buf)) == st.st_size &&
            theme_parse(out, buf, st.st_size);
  close(fd);
  return ok;
}

/* Reject truncated, duplicate or ambiguous selectors before opening anything. */
bool theme_selected(const char *data, size_t n, char name[33], bool *sound) {
  *sound = false;
  if (!n || n >= 4096 || data[n-1] != '\n' || memchr(data, 0, n)) return false;
  bool found = false, silent = false;
  for (size_t i = 0; i < n;) {
    const char *line = data + i;
    const char *end = memchr(line, '\n', n-i);
    size_t len = end - line;
    if (len >= 6 && !memcmp(line, "theme=", 6)) {
      if (found || len > 38) return false;
      memcpy(name, line+6, len-6);
      name[len-6] = 0;
      if (!valid_name(name)) return false;
      found = true;
    } else if (len >= 6 && !memcmp(line, "sound=", 6)) {
      if (silent || len != 9 || memcmp(line, "sound=off", 9)) return false;
      silent = true;
    }
    i += len+1;
  }
  *sound = found && !silent;
  return found;
}
