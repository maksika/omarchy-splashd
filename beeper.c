#include "beeper.h"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <linux/input.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

#define MARKER SPLASH_RUN_DIR "/beeper"

static bool tone(int fd, unsigned hz) {
  struct input_event ev = { .type = EV_SND, .code = SND_TONE, .value = (int)hz };
  ssize_t n;
  do {
    n = write(fd, &ev, sizeof(ev));
  } while (n < 0 && errno == EINTR);
  return n == sizeof(ev);
}

static int open_speaker(const char *name) {
  if (strncmp(name, "event", 5) || !name[5] || strlen(name) > 10 ||
      strspn(name + 5, "0123456789") != strlen(name + 5)) return -1;
  char path[96];
  /* Avoid opening unrelated keyboards, touchpads and other input devices. */
  snprintf(path, sizeof(path), "/sys/class/input/%s/device/capabilities/snd", name);
  int attr = open(path, O_RDONLY | O_CLOEXEC);
  if (attr < 0) return -1;
  char buf[32] = {0};
  ssize_t n = read(attr, buf, sizeof(buf)-1);
  close(attr);
  if (n <= 0 || !(strtoul(buf, NULL, 16) & (1UL << SND_TONE))) return -1;
  snprintf(path, sizeof(path), "/dev/input/%s", name);
  int fd = open(path, O_WRONLY | O_NONBLOCK | O_CLOEXEC | O_NOFOLLOW);
  if (fd < 0) return -1;
  unsigned long types = 0, sounds = 0;
  if (ioctl(fd, EVIOCGBIT(0, sizeof(types)), &types) >= 0 && (types & (1UL << EV_SND)) &&
      ioctl(fd, EVIOCGBIT(EV_SND, sizeof(sounds)), &sounds) >= 0 && (sounds & (1UL << SND_TONE))) return fd;
  close(fd);
  return -1;
}

void beeper_silence(void) {
  int marker = open(MARKER, O_RDONLY | O_CLOEXEC | O_NOFOLLOW);
  if (marker < 0) return;
  char name[12] = {0};
  ssize_t n = read(marker, name, sizeof(name)-1);
  close(marker);
  if (n <= 0) return;
  int fd = open_speaker(name);
  if (fd >= 0) {
    tone(fd, 0);
    close(fd);
  }
}

void beeper_probe(Beeper *b) {
  if (!b->enabled || b->fd >= 0) return;
  DIR *dir = opendir("/dev/input");
  if (!dir) return;
  struct dirent *e;
  while ((e = readdir(dir))) {
    int fd = open_speaker(e->d_name);
    if (fd < 0) continue;
    /* Recovery must be armed before the first nonzero write. */
    int marker = open(MARKER, O_CREAT | O_TRUNC | O_WRONLY | O_CLOEXEC | O_NOFOLLOW, 0600);
    size_t len = strlen(e->d_name);
    if (marker >= 0 && write(marker, e->d_name, len) == (ssize_t)len) b->fd = fd;
    else close(fd);
    if (marker >= 0) close(marker);
    break;
  }
  closedir(dir);
}

void beeper_start(Beeper *b) {
  if (!b->enabled) return;
  if (fork() == 0) {
    execl("/usr/bin/modprobe", "modprobe", "-qa", "pcspkr", "pwm-beeper", (char *)NULL);
    _exit(1);
  }
  beeper_probe(b);
}

void beeper_stop_cue(Beeper *b) {
  if (b->fd >= 0) tone(b->fd, 0);
  b->cue = NULL;
  b->deadline = b->handoff = 0;
  b->pending = CUE_COUNT;
}

void beeper_stop(Beeper *b) {
  if (b->fd >= 0) {
    tone(b->fd, 0);
    close(b->fd);
  }
  *b = (Beeper){ .fd = -1, .pending = CUE_COUNT };
}

static bool disarmed(void) {
  return access(SPLASH_RUN_DIR, F_OK) || !access(SPLASH_RUN_DIR "/quiet", F_OK) || errno != ENOENT;
}

void beeper_tick(Beeper *b, const Theme *theme, uint64_t now) {
  if (!b->enabled || b->fd < 0) return;
  if (b->pending != CUE_COUNT && b->cue) tone(b->fd, 0);
  int hz = beeper_next(b, theme, now);
  if (hz < 0) return;
  /* Close the race with an independent late-hook silence. */
  if ((hz && disarmed()) || !tone(b->fd, hz) || (hz && disarmed())) beeper_stop(b);
}
