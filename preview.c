#include "beeper.h"

#include <png.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static double milliseconds(clockid_t clock) {
  struct timespec ts;
  clock_gettime(clock, &ts);
  return ts.tv_sec * 1e3 + ts.tv_nsec / 1e6;
}

/* Fixed input recording. No link to evdev, DRM or the answer helper. */
static CueId timeline(SplashState *ui, unsigned ms) {
  SplashPhase phase = ui->phase;
  bool unlocking = ui->unlocking;
  size_t prev = ui->password_len;
  ui->now_ms = ms;
  /* Leave the last six seconds for Cipher's post-unlock reveal. */
  bool cipher = ui->theme.kind == CIPHER;
  unsigned type = cipher ? 6100 : 8300, enter = cipher ? 6800 : 9500;
  unsigned reject = cipher ? 7500 : 10500, retry = cipher ? 8250 : 11750;
  unsigned submit = cipher ? 9050 : 13250, unlocked = cipher ? 9750 : 14500;
  ui->phase = ms < 100 ? PHASE_SPLASH :
              ms < enter || (ms >= reject && ms < submit) ? PHASE_PASSWORD : PHASE_PROGRESS;
  ui->unlocking = ui->phase == PHASE_PROGRESS && ms < unlocked;
  ui->password_failed = ms >= reject && ms < retry;
  ui->typed = ms >= type;
  int n = 0;
  if (ms >= type && ms < enter) n = 1+(ms-type)/(cipher ? 100 : 150);
  if (ms >= retry && ms < submit) n = 1+(ms-retry)/(cipher ? 100 : 150);
  memset(ui->password,'x',n);
  ui->password[n] = 0;
  ui->password_len = n;
  if (unlocking != ui->unlocking) ui->changed = ms;
  ui->animation_only = ms && phase == ui->phase && unlocking == ui->unlocking && prev == ui->password_len;
  if (!ui->animation_only) ui->activity = ms;
  CueId cue;
  scene_update(ui,&cue);
  if (!ms) return POWER;
  if (ms == 100) return READY;
  if (ms == reject) return REJECTED;
  if (ms == unlocked) return ACCEPTED;
  if (getenv("PREVIEW_KEYS") && ui->password_len > prev) return KEY_TICK;
  return cue;
}

static void score(SplashState ui) {
  Beeper b = { .fd = -1, .pending = CUE_COUNT };
  for (unsigned ms = 0; ms < 16000; ms++) {
    if (ms%25 == 0) b.pending = timeline(&ui,ms);
    int hz = beeper_next(&b,&ui.theme,ms);
    if (hz >= 0) printf("%u %d\n",ms,hz);
  }
  puts("16000 0");
}

static void benchmark(Renderer *r, SplashState ui, unsigned scale) {
  int w = 1920*scale, h = 1080*scale;
  uint32_t *buf = calloc(w*h,sizeof(*buf));
  if (!buf) exit(1);
  Frame frame = {0};
  const char *names[] = {"wake","purge","matrix","hold","erase","ask","wait","flash","wipe","cover","print",
                         "idle (ms=0)","idle motion","dim","cold prompt","stock"};
  enum { N = 16 };
  double sum[N] = {0}, peak[N] = {0}, cpu[N] = {0};
  int count[N] = {0};
  for (int pass = 0; pass < 4; pass++) {
    uint64_t next = 0;
    ui.typed = false;
    ui.started = ui.activity = ui.changed = 0;
    ui.phase = PHASE_PASSWORD;
    ui.password[0] = 0;
    ui.password_len = 0;
    ui.scene = (Scene){0};
    for (int ms = 0; ms < (pass == 2 ? 70000 : pass == 1 ? 16000 : 2500); ms += 25) {
      int group;
      if (pass == 1) {
        timeline(&ui,ms);
        group = ui.scene.stage;
      } else if (pass == 2) {
        if (ms && (!next || (uint64_t)ms < next)) continue;
        CueId cue;
        ui.typed = true;
        ui.animation_only = ms > 0;
        ui.now_ms = ms;
        next = scene_update(&ui,&cue);
        group = !ms ? ASK : ui.scene.sleep ? 13 : ui.scene.ms ? 12 : 11;
      } else {
        ui.animation_only = false;
        ui.theme.enabled = pass == 0;
        group = pass ? 15 : 14;
        renderer_destroy(r);
        r = renderer_create(SPLASH_FONT_PATH);
      }
      double start = milliseconds(CLOCK_MONOTONIC);
      double before = milliseconds(CLOCK_PROCESS_CPUTIME_ID);
      renderer_draw(r,buf,w,h,w,scale,&ui,&frame,true,NULL,NULL);
      double elapsed = milliseconds(CLOCK_MONOTONIC)-start;
      cpu[group] += milliseconds(CLOCK_PROCESS_CPUTIME_ID)-before;
      if (peak[group] < elapsed) peak[group] = elapsed;
      sum[group] += elapsed;
      count[group]++;
    }
  }
  for (int i = 0; i < N; i++) if (count[i])
    printf("%dx%d %-12s %3d mean %6.3f max %6.3f cpu total %7.3f ms\n",
           w,h,names[i],count[i],sum[i]/count[i],peak[i],cpu[i]);
  renderer_destroy(r);
  free(buf);
}

int main(int argc, char **argv) {
  if (argc != 3) return 1;
  SplashState ui = { .seed = 0x37a81c, .layout_count = 2, .layout_labels = {"US","DK"} };
  const char *name = getenv("PREVIEW_THEME");
  if (!theme_load(&ui.theme,name ? name : "mother",false)) return 1;
  splash_colors_load(&ui.colors,argv[2]);
  Renderer *r = renderer_create(SPLASH_FONT_PATH);
  if (!renderer_has_font(r)) {
    fprintf(stderr,"Preview requires %s\n",SPLASH_FONT_PATH);
    renderer_destroy(r);
    return 1;
  }
  if (!strcmp(argv[1],"--bench")) {
    benchmark(r,ui,1);
    benchmark(renderer_create(SPLASH_FONT_PATH),ui,2);
    return 0;
  }
  score(ui);
  int w = 1920, h = 1080;
  uint32_t *buf = calloc(w*h,sizeof(*buf));
  if (!buf) return 1;
  Frame frame = {0};
  for (int i = 0; i < 640; i++) {
    timeline(&ui,i*25);
    if (getenv("STILLS")) {
      if (i != 70 && i != 128 && i != 170 && i != 290 && i != 365 && i != 435 && i != 579 && i != 620) continue;
      ui.animation_only = false;
    }
    renderer_draw(r,buf,w,h,w,1,&ui,&frame,true,NULL,NULL);
    char path[1024];
    if (snprintf(path,sizeof(path),"%s/%03d.png",argv[1],i) >= (int)sizeof(path)) return 1;
    png_image img = { .version = PNG_IMAGE_VERSION, .width = w, .height = h,
                      .format = PNG_FORMAT_BGRA };
    for (int j = 0; j < w*h; j++) buf[j] |= 0xff000000;
    img.flags = PNG_IMAGE_FLAG_FAST;
    if (!png_image_write_to_file(&img,path,0,buf,0,NULL)) return 1;
  }
  renderer_destroy(r);
  free(buf);
  return 0;
}
