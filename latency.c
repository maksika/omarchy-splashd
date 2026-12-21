/* No DRM or boot devices. Each trial starts with a new renderer and cold
 * anonymous pages, as opposed to --bench's reused destination and heap. */
#include "splash.h"

#undef NDEBUG
#include <assert.h>
#include <malloc.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

enum { N = 41 };
enum { STOCK, LOAD, PROMPT, EDIT, FORK, SUBMIT, TICK, END };
typedef struct {
  double us;
  long faults;
} Sample;

static Sample stamp(void) {
  struct timespec ts;
  struct rusage usage;
  getrusage(RUSAGE_SELF,&usage);
  clock_gettime(CLOCK_MONOTONIC,&ts);
  return (Sample){ts.tv_sec*1e6 + ts.tv_nsec/1e3, usage.ru_minflt};
}

static Sample since(Sample start) {
  Sample end = stamp();
  return (Sample){end.us-start.us, end.faults-start.faults};
}

static int compare(const void *a, const void *b) {
  double delta = ((const Sample *)a)->us - ((const Sample *)b)->us;
  return (delta > 0) - (delta < 0);
}

static void trial(Sample *result, int w, int h, bool themed) {
  int len = w*h*4;
  uint32_t *buf = mmap(NULL,len,PROT_READ|PROT_WRITE,MAP_SHARED|MAP_ANONYMOUS,-1,0);
  Renderer *r = renderer_create(SPLASH_FONT_PATH);
  assert(buf != MAP_FAILED && renderer_has_font(r));
  SplashState ui = {.phase=PHASE_PASSWORD};
  Frame frame = {0};
  Rect eye;
  CueId cue;
  splash_colors_defaults(&ui.colors);
  Sample start = stamp();
  if (themed) {
    char name[33];
    bool sound;
    const char *choice = getenv("PREVIEW_THEME");
    char selector[48];
    int count = snprintf(selector,sizeof(selector),"theme=%s\n",choice ? choice : "mother");
    assert(count > 0 && (size_t)count < sizeof(selector));
    assert(theme_selected(selector,count,name,&sound));
    assert(theme_load(&ui.theme,name,false));
    scene_update(&ui,&cue);
    result[LOAD] = since(start);
  }
  renderer_draw(r,buf,w,h,w,1,&ui,&frame,true,&eye,NULL);
  result[themed ? PROMPT : STOCK] = since(start);
  assert(eye.w && (!themed || frame.terminal));
  if (themed) {
    ui.password[0] = 'x';
    ui.password_len = 1;
    ui.typed = true;
    ui.now_ms = 150;
    scene_update(&ui,&cue);
    start = stamp();
    renderer_draw(r,buf,w,h,w,1,&ui,&frame,true,NULL,NULL);
    result[EDIT] = since(start);
    start = stamp();
    pid_t pid = fork();
    if (!pid) _exit(0);
    result[FORK] = since(start);
    assert(pid > 0 && waitpid(pid,NULL,0) == pid);
    ui.phase = PHASE_PROGRESS;
    ui.password[0] = 0;
    ui.password_len = 0;
    ui.unlocking = true;
    ui.changed = ui.now_ms = 400;
    for (int i = 0; i < 2; i++) {
      ui.animation_only = i;
      ui.now_ms = 400+i*25;
      scene_update(&ui,&cue);
      start = stamp();
      renderer_draw(r,buf,w,h,w,1,&ui,&frame,true,NULL,NULL);
      result[SUBMIT+i] = since(start);
    }
  }
  renderer_destroy(r);
  munmap(buf,len);
}

int main(void) {
  /* Do not let repeated trials train glibc to retain multi-MiB blocks. */
  mallopt(M_MMAP_THRESHOLD,128*1024);
  const char *label[] = {"stock", "select+load", "themed incl load", "first edit", "fork", "submit", "tick"};
  for (int w = 1024; w <= 1920; w += 896) {
    int h = w == 1024 ? 768 : 1080;
    Sample samples[END][N];
    for (int i = 0; i < N; i++) {
      Sample row[END];
      trial(row,w,h,i%2);
      trial(row,w,h,!(i%2));
      for (int k = STOCK; k < END; k++) samples[k][i] = row[k];
    }
    for (int k = STOCK; k < END; k++) {
      qsort(samples[k],N,sizeof(Sample),compare);
      Sample mid = samples[k][N/2];
      printf("%dx%d %-17s median %7.1f us p95 %7.1f us minor faults %ld\n",
             w,h,label[k-STOCK],mid.us,samples[k][N*95/100].us,mid.faults);
    }
    /* The extra fault budget permits a small tile and read-only tables,
     * never a cold 1080-line surface or a fork's worth of COW pages. */
    assert(samples[PROMPT][N/2].faults <= samples[STOCK][N/2].faults+64);
    assert(samples[SUBMIT][N/2].faults < 128);
    assert(samples[PROMPT][N/2].us < samples[STOCK][N/2].us);
  }
}
