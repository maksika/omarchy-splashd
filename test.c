/* Include the private event callbacks to exercise the real state transitions
 * without ever starting the daemon, libinput or a DRM session. */
#define main daemon_entry
#include "main.c"
#undef main

#include <assert.h>
#include <dirent.h>
#include <linux/input.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <xf86drmMode.h>

/* Test evdev with only regular files in a private directory. No fallthrough
 * to any real device even if discovery changes. */
static int fixture_open(const char *path, int flags, ...) {
  if (!strcmp(path, SPLASH_RUN_DIR "/beeper")) return open("marker", flags, 0600);
  if (!strcmp(path, "/sys/class/input/event7/device/capabilities/snd")) return open("mask", flags);
  if (!strcmp(path, "/dev/input/event7")) {
    assert(flags & O_NONBLOCK);
    return open("events", flags | O_APPEND);
  }
  return -1;
}

static int fixture_ioctl(int fd, unsigned long cmd, unsigned long *bits) {
  (void)fd;
  if (cmd == EVIOCGBIT(0, sizeof(*bits))) *bits = 1UL << EV_SND;
  else if (cmd == EVIOCGBIT(EV_SND, sizeof(*bits))) *bits = 1UL << SND_TONE;
  else return -1;
  return 0;
}

#define open fixture_open
#define ioctl fixture_ioctl
#define opendir(path) opendir(".")
#define access(path, mode) access(!strcmp(path, SPLASH_RUN_DIR) ? "." : "quiet", mode)
#include "beeper.c"
#undef open
#undef ioctl
#undef opendir
#undef access

static void malformed(const char *theme) {
  bool sound;
  char name[33];
#define SELECT(s) theme_selected(s, sizeof(s)-1, name, &sound)
  assert(SELECT("theme=mother\n") && sound);
  assert(SELECT("accent=#ffaa66\ntheme=echo\nsound=off\n") && !sound);
  assert(!strcmp(name, "echo"));
  assert(!SELECT("theme=echo\ntheme=mother\n"));
  assert(SELECT("theme=dark-42\n") && sound && !strcmp(name,"dark-42"));
  assert(!SELECT("theme=\n"));
  assert(!SELECT("theme=TooBig\n"));
  assert(!SELECT("theme=echo\nsound=on\n"));
  assert(!SELECT("theme=echo\nsound=off\nsound=off\n"));
  assert(!SELECT("theme=123456789012345678901234567890123\n"));
  assert(SELECT("theme=12345678901234567890123456789012\n"));
  assert(!SELECT("theme=../mother\n"));
  assert(!SELECT("theme=mother\0\n"));
  assert(!SELECT("theme=mother"));
  char big[4096] = "theme=mother\n";
  assert(!theme_selected(big, sizeof(big), name, &sound));

  char path[64];
  snprintf(path,sizeof(path),"themes/%s.theme",theme);
  FILE *file = fopen(path, "r");
  char buf[600];
  assert(file);
  size_t n = fread(buf, 1, sizeof(buf)-1, file);
  fclose(file);
  buf[n] = 0;
  Theme t;
  assert(theme_load(&t, "echo", false));
  assert(!theme_load(&t, "../echo", false));
  assert(!theme_load(&t, "missing", false));
  assert(theme_parse(&t, buf, n));
  char saved[6];
  char *dim = strstr(buf,"dim=")+4;
  memcpy(saved,dim,6);
  memcpy(dim,"080808",6);
  assert(!theme_parse(&t,buf,n));
  memcpy(dim,saved,6);
  char *speed = strstr(buf,"speed=")+6;
  memcpy(saved,speed,3);
  memcpy(speed,"126",3);
  assert(!theme_parse(&t,buf,n));
  memcpy(speed,saved,3);
  char first = buf[6];
  buf[6] = 'X';
  assert(!theme_parse(&t,buf,n));
  buf[6] = first;
  unsigned random = 13;
  for (int i = 0; i < 8000; i++) {
    random = 1664525*random+1013904223;
    size_t at = random%n;
    char byte = buf[at];
    buf[at] = random>>24;
    if (theme_parse(&t,buf,n)) {
      assert(t.kind <= LOGIC && t.speed >= 80 && t.speed <= 125);
      for (int j = 0; j < CUE_COUNT; j++) assert(t.cues[j].count <= 6);
    }
    buf[at] = byte;
  }
  for (size_t i = 0; i < n; i++) {
    assert(!theme_parse(&t, buf, i));
    char c = buf[i];
    buf[i] = 0;
    assert(!theme_parse(&t, buf, n));
    buf[i] = c;
  }
  assert(!theme_parse(&t, buf, 513));
  const char *bad[] = {"0:10", "2001:1", "179:1", "300:0", "300:41", "330:01",
    "off,300:1", "off ", "330:1,", "330:1,0:2,330:2,0:2,330:2,0:2,330:2", "330:40,330:40,330:40,330:1",
    "440:10\ninclude=/tmp/foo", "330:-5", "330:1+2", NULL};
  char *last = strstr(buf, "handoff=") + 8;
  for (int i = 0; bad[i]; i++) {
    snprintf(last, sizeof(buf)-(last-buf), "%s\n", bad[i]);
    assert(!theme_parse(&t, buf, strlen(buf)));
  }
}

static void frames(Theme theme, int w, int h, int s) {
  SplashState ui = { .theme = theme, .layout_count = 2, .layout_labels = {"DK", "US"} };
  splash_colors_defaults(&ui.colors);
  Renderer *r = renderer_create(SPLASH_FONT_PATH);
  Frame frame = {0};
  size_t bytes = (size_t)w*h*4;
  uint32_t *full = malloc(bytes), *partial = malloc(bytes);
  assert(full && partial && r);
  for (int i = 0; i < 470; i++) {
    unsigned ms = i*25;
    if (theme.kind == CIPHER && i > 450) ms += (i-450)*310;
    ui.now_ms = ms;
    ui.phase = i < 4 ? PHASE_SPLASH : i < 326 || (i >= 359 && i < 420) ?
               PHASE_PASSWORD : PHASE_PROGRESS;
    ui.unlocking = (i >= 326 && i < 359) || (i >= 420 && i < 450);
    ui.password_failed = i >= 359 && i < 387;
    ui.pointer_visible = i == 315;
    ui.pointer_x = 4;
    ui.pointer_y = 10;
    ui.password_revealed = i >= 398 && i < 410;
    ui.typed = i >= 325;
    if (i == 325 || i == 387) strcpy(ui.password, "demo");
    if (ui.phase != PHASE_PASSWORD) ui.password[0] = 0;
    strcpy(ui.message, i >= 359 && i < 410 ? "Restoring snapshot" : "");
    ui.animation_only = i != 0 && i != 4 && i != 315 && i != 316 && i != 325 &&
                        i != 326 && i != 359 && i != 387 && i != 398 && i != 410 &&
                        i != 420 && i != 450;
    if (i == 326 || i == 359 || i == 420 || i == 450) ui.changed = ms;
    CueId cue;
    scene_update(&ui,&cue);
    Rect eye, layout;
    renderer_draw(r, partial, w, h, w, s, &ui, &frame, true, &eye, &layout);
    renderer_draw(r, full, w, h, w, s, &ui, NULL, true, NULL, NULL);
    if (memcmp(full,partial,bytes)) {
      for (int j = 0; j < w*h; j++) if (full[j] != partial[j]) {
        fprintf(stderr,"mismatch %d frame %d stage %d at %d,%d %x vs %x\n",
                w,i,ui.scene.stage,j%w,j/w,partial[j],full[j]);
        abort();
      }
    }
    if (ui.phase == PHASE_PASSWORD && !ui.animation_only && w >= 800) {
      assert(eye.w > 0 && eye.x + eye.w <= (double)w/s && eye.y + eye.h <= (double)h/s);
      assert(layout.w > 0 && layout.y > eye.y + eye.h);
    }
    if (i == 469) {
      ui.theme.enabled = false;
      renderer_draw(r, full, w, h, w, s, &ui, NULL, true, NULL, NULL);
      assert(!memcmp(full, partial, bytes));
    }
  }
  free(full);
  free(partial);
  renderer_destroy(r);
}

/* Stand in only for the two presentation ioctls on a configured output.
 * Protect the staged pixels read-only to catch ANY redraw on submission. */
int drmModeSetCrtc(int fd, uint32_t crtc, uint32_t fb, uint32_t x, uint32_t y,
                   uint32_t *connectors, int count, drmModeModeInfoPtr mode) {
  assert(fd == -1 && !crtc && !fb && !x && !y && connectors && count == 1 && mode);
  return 0;
}

int drmModeDirtyFB(int fd, uint32_t fb, drmModeClipPtr clips, uint32_t count) {
  assert(fd == -1 && !fb && clips && count == 1);
  return 0;
}

static void critical_path(Theme theme, int w, int h, int scale) {
  size_t bytes = (size_t)w*h*4;
  Renderer *r = renderer_create(SPLASH_FONT_PATH);
  uint32_t *full = malloc(bytes);
  DrmState drm = {.output_count = 1};
  DrmOutput *out = &drm.outputs[0];
  *out = (DrmOutput){.fd=-1, .mode_w=w, .mode_h=h, .scale=scale, .mode_set=true};
  for (int i = 0; i < 2; i++) {
    out->bufs[i].pitch = w*4;
    out->bufs[i].map = mmap(NULL,bytes,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
    assert(out->bufs[i].map != MAP_FAILED);
  }
  SplashState ui = {.theme=theme, .phase=PHASE_PASSWORD, .scene.blink=true,
                    .layout_count=2, .layout_labels={"US","DK"}};
  assert(drm_present(&drm,r,&ui));
  assert(out->eye_rect.w && out->layout_rect.w && !drm_idle_output(&drm,&ui));
  /* First paint must include the same live controls as the full animation. */
  int first = out->front;
  ui.scene.ms = 25;
  renderer_draw(r,full,w,h,w,scale,&ui,NULL,true,NULL,NULL);
  size_t start = ((size_t)h*4/5)*w;
  assert(!memcmp(full+start,out->bufs[first].map+start,bytes-start*4));
  ui.typed = true;
  ui.scene = (Scene){.stage=ASK,.blink=true};
  strcpy(ui.password,"a");
  ui.password_len = 1;
  assert(drm_present(&drm,r,&ui));
  assert(drm_idle_output(&drm,&ui) == out);
  drm_prepare_wait(out,r,&ui);
  int next = out->front^1;
  assert(out->wait_prepared && !drm_idle_output(&drm,&ui));
  assert(!mprotect(out->bufs[next].map,bytes,PROT_READ));
  strcpy(ui.password,"ab");
  ui.password_len = 2;
  assert(drm_present(&drm,r,&ui));
  renderer_draw(r,full,w,h,w,scale,&ui,NULL,true,NULL,NULL);
  assert(!memcmp(full,out->bufs[out->front].map,bytes));
  assert(out->front != next && out->bufs[out->front].frame.top > 0);
  ui.phase = PHASE_PROGRESS;
  ui.scene = (Scene){.stage=WAIT};
  ui.unlocking = true;
  ui.password[0] = 0;
  ui.password_len = 0;
  assert(drm_present(&drm,r,&ui));
  assert(out->front == next && !out->wait_prepared && !out->eye_rect.w);
  renderer_draw(r,full,w,h,w,scale,&ui,NULL,true,NULL,NULL);
  assert(!memcmp(full,out->bufs[next].map,bytes));
  assert(!mprotect(out->bufs[next].map,bytes,PROT_READ|PROT_WRITE));
  /* A tick crossing the millisecond boundary during submit must still
   * display the exact requested time. A new message cancels reuse. */
  for (int i = 1; i <= 2; i++) {
    drm_prepare_wait(out,r,&ui);
    ui.scene.ms = i;
    if (i == 2) strcpy(ui.message,"Restoring snapshot");
    assert(drm_present(&drm,r,&ui));
    renderer_draw(r,full,w,h,w,scale,&ui,NULL,true,NULL,NULL);
    assert(!memcmp(full,out->bufs[out->front].map,bytes));
  }
  for (int i = 0; i < 2; i++) munmap(out->bufs[i].map,bytes);
  renderer_destroy(r);
  free(full);
}

static void result_priority(Theme theme) {
  int fds[2];
  assert(!pipe(fds));
  App app = {.unlock_pid=1, .ui.theme=theme, .inotify_fd=-1, .sig_fd=fds[0]};
  assert(!result_pending(&app));
  assert(write(fds[1],"x",1) == 1);
  assert(result_pending(&app));
  app.inotify_fd = fds[0];
  app.sig_fd = -1;
  assert(result_pending(&app));
  close(fds[0]);
  close(fds[1]);
}

static void sound_test(Theme *theme) {
  char tmp[] = "test-beeper-XXXXXX";
  assert(mkdtemp(tmp) && !chdir(tmp));
  Beeper b = { .enabled = true, .fd = -1, .pending = READY };
  beeper_probe(&b);
  assert(b.fd < 0);
  fclose(fopen("event7", "w"));
  FILE *mask = fopen("mask", "w");
  fputs("6\n", mask);
  fclose(mask);
  int log = open("events", O_CREAT | O_RDONLY, 0600);
  beeper_probe(&b);
  assert(b.fd >= 0);
  beeper_tick(&b, theme, 1);
  beeper_tick(&b, theme, 2);
  beeper_tick(&b, theme, 180);
  assert(!b.deadline);
  b.pending = REJECTED;
  beeper_tick(&b, theme, 200);
  close(b.fd); /* simulate process loss */
  beeper_silence();
  b.fd = -1;
  beeper_probe(&b);
  b.pending = KEY_TICK;
  beeper_tick(&b, theme, 300);
  beeper_stop(&b);
  beeper_probe(&b);
  assert(b.fd < 0);
  int expected[] = {880, 0, 440, 0, 0, 1100, 0};
  struct input_event e;
  for (size_t i = 0; i < sizeof(expected)/sizeof(int); i++) {
    assert(read(log, &e, sizeof(e)) == sizeof(e));
    assert(e.type == EV_SND && e.code == SND_TONE && e.value == expected[i]);
  }
  assert(!read(log, &e, sizeof(e)));
  /* A late device or stale cue cannot rearm after the late hook. */
  b.enabled = true;
  beeper_probe(&b);
  b.pending = READY;
  fclose(fopen("quiet", "w"));
  beeper_tick(&b, theme, 400);
  assert(!b.enabled && read(log, &e, sizeof(e)) == sizeof(e) && e.value == 0);
  assert(!read(log, &e, sizeof(e)));
  unlink("quiet");
  close(log);
  unlink("marker");
  unlink("event7");
  unlink("events");
  unlink("mask");
  assert(!chdir("..") && !rmdir(tmp));
}

/* Retained output must survive jumps across several animation deadlines,
 * the 60s cutoff, immediate re-entry and an interrupted success sequence. */
static void idle_frames(Theme theme) {
  enum { W = 1280, H = 800, BYTES = W*H*4 };
  uint32_t *full = malloc(BYTES), *patch = malloc(BYTES);
  Renderer *r = renderer_create(SPLASH_FONT_PATH);
  assert(r && full && patch);
  Frame frame = {0};
  SplashState ui = {.theme=theme,.seed=0xa5ae,.phase=PHASE_PASSWORD,.typed=true};
  CueId cue;
  unsigned times[] = {0,51,235,720,1480,2051,2743,6037,8172,10004,
                      15750,18003,23600,38004,59320,60000};
  for (size_t i = 0; i < sizeof(times)/sizeof(*times); i++) {
    ui.animation_only = i != 0;
    ui.now_ms = times[i];
    uint64_t next = scene_update(&ui,&cue);
    assert((next == 0) == (ui.now_ms >= 60000));
    assert(ui.scene.stage == ASK);
    renderer_draw(r,patch,W,H,W,1,&ui,&frame,true,NULL,NULL);
    renderer_draw(r,full,W,H,W,1,&ui,NULL,true,NULL,NULL);
    assert(!memcmp(patch,full,BYTES));
  }
  ui.activity = ui.now_ms = 67000;
  assert(scene_update(&ui,&cue) && !ui.scene.sleep);
  ui.phase = PHASE_PROGRESS;
  ui.unlocking = true;
  ui.changed = ui.now_ms;
  ui.now_ms += 7000;
  assert(scene_update(&ui,&cue) && ui.scene.stage == WAIT);
  ui.now_ms += 53000;
  assert(!scene_update(&ui,&cue) && ui.scene.sleep && ui.scene.stage == WAIT);
  ui.changed = ui.now_ms;
  ui.unlocking = false;
  assert(scene_update(&ui,&cue) && ui.scene.stage == WIPE);
  /* The quiet marker cancels even a long reveal immediately. */
  ui.changed = 0;
  assert(!scene_update(&ui,&cue) && ui.scene.stage == COVER);
  renderer_destroy(r);
  free(full);
  free(patch);
}

static void exercise(const char *theme, SceneKind kind) {
  fprintf(stderr,"Testing %s\n",theme);
  malformed(theme);
  App app = { .next_frame = 100, .beeper.fd = -1 };
  assert(theme_load(&app.ui.theme,theme,false) && app.ui.theme.kind == kind);
  app.ui.phase = PHASE_PASSWORD;
  cb_append(&app, "a");
  step_animations(&app, 101);
  assert(app.next_frame && app.ui.scene.stage == ASK && !strcmp(app.ui.password, "a") && app.dirty);
  app.dirty = false;
  app.ready_written = true;
  step_animations(&app, 60101);
  assert(app.ui.scene.sleep && !app.next_frame);
  app.dirty = false;
  step_animations(&app, 60500);
  assert(!app.dirty);
  idle_frames(app.ui.theme);
  frames(app.ui.theme, 1280, 800, 1);
  frames(app.ui.theme, 1561, 1121, 2);
  frames(app.ui.theme, 1024, 512, 1);
  frames(app.ui.theme, 640, 480, 1);
  critical_path(app.ui.theme,1024,768,1);
  critical_path(app.ui.theme,1920,1080,1);
  critical_path(app.ui.theme,3840,2160,2);
  result_priority(app.ui.theme);
  if (!strcmp(theme,"mother")) sound_test(&app.ui.theme);
}

int main(void) {
  exercise("mother",TERMINAL);
  exercise("echo",TERMINAL);
  exercise("warroom",WARROOM);
  exercise("cipher",CIPHER);
  exercise("logic",LOGIC);
  puts("PASS parser, credential, input, idle, damage, handoff, staged submit, result priority, beeper");
}
