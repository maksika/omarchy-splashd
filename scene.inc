#include "type.inc"
#include "baked.inc"

/* The artwork lives on one 1080-line surface shared across outputs. Only
 * write dirty spans to scanout. Secret text is drawn directly on the output
 * after this pass and is never cached in the terminal or its sprites. */
enum { TW = 1920, TH = 1080, LEFT = 292, LINE = 870 };
enum { CELL_W = 23, CELL_H = 41, PAGE_Y = 42 };
typedef struct {
  uint8_t mask[CELL_H][CELL_W];
  bool loaded;
} Cell;

typedef struct {
  uint8_t mask[69][65];
  bool loaded;
} PanelGlyph;

typedef struct Terminal {
  union {
    Letter type[2][96];
    Cell cells[256];
    PanelGlyph glyph[3][26];
  };
  uint32_t px[TH][TW];
} Terminal;

typedef struct { int left, right; } Span;

typedef struct {
  Terminal *t;
  int top, bottom;
  Color ink, dim, hot;
  uint32_t (*rows)[TW];
  int origin;
  Span spans[2]; /* A pair of separated instruments can change together. */
} Page;

static unsigned noise(unsigned x) {
  x ^= x >> 16;
  x *= 0x7feb352du;
  x ^= x >> 15;
  return x * 0x846ca68bu;
}

static inline uint32_t light(Color c, unsigned a) {
  return (((c.r*a)>>8)<<16) | (((c.g*a)>>8)<<8) | ((c.b*a)>>8);
}

static inline uint32_t add(uint32_t a, uint32_t b) {
  uint32_t sum = a+b;
  uint32_t carry = (sum ^ a ^ b) & 0x1010100;
  return (sum-carry) | (carry-(carry>>8));
}

/* Distance outside the hot core indexes a precomputed two-scale halo.
 * Long bars share their vertical profile across the whole span. */
static void flare(Page *p, int x, int y, int w, int h, int radius, Color c, Color glow) {
  for (int j = -radius; j < h+radius; j++) {
    if (y+j < p->top || y+j >= p->bottom) continue;
    int dy = j < 0 ? -j : j >= h ? j-h+1 : 0;
    int k = 4095/(radius*radius);
    unsigned a = falloff[k*dy*dy];
    uint32_t middle = dy ? light(glow, a) : pack_xrgb(c);
    uint32_t *row = p->rows[y+j-p->origin];
    for (int i = -radius; i < w+radius; i++) {
      if ((unsigned)(x+i) >= TW) continue;
      int dx = i < 0 ? -i : i >= w ? i-w+1 : 0;
      uint32_t value = middle;
      if (dx) {
        unsigned d = k*(dx*dx+dy*dy);
        if (d >= 4096) continue;
        value = light(glow, falloff[d]);
      }
      row[x+i] = add(row[x+i], value);
    }
  }
}

/* Centerlines through the bands of icon.txt. Split long tracks at their
 * feeds. Tracks draw from the inner bus to the rim in staggered bundles. */
static const int routes[][4] = {
  {0,-108,0,-252}, {0,-126,-168,-126}, {-168,-126,-168,0},
  {-168,0,-252,0}, {-252,0,-252,-252}, {-252,0,-252,252},
  {0,-252,-252,-252}, {0,-252,252,-252}, {252,-252,252,0},
  {252,0,252,252}, {252,252,80,252}, {0,210,0,252},
  {0,252,-252,252}, {0,168,-168,168}, {-168,168,-168,0},
  {0,168,168,168}, {168,168,168,-126}, {168,-126,84,-126},
  {0,168,0,210}
};

#include "vector.inc"
#include "mother.inc"
#include "warroom.inc"
#include "cipher.inc"
#include "logic.inc"

static void controls(Page *p, const SplashState *ui) {
  if (ui->phase != PHASE_PASSWORD || p->bottom <= LINE-35) return;
  int x = 934;
  if (ui->theme.kind == TERMINAL)
    x = print_line(p,LEFT,LINE,PROMPT_LABEL,true,p->ink)+34;
  else if (ui->theme.kind == WARROOM)
    legend(p,LEFT,LINE-2,"LOGON / DRIVE PASSWORD >",25,30,3,p->ink);
  int cy = LINE+13-p->origin;
  Canvas eye = {&p->rows[0][0], TW, p->bottom-p->origin, TW, 0, 0, TW, p->bottom-p->origin};
  /* A pair of parabolas keeps the reveal mark readable even on a small
   * display. This pass, including the crossed pupil, stays in CPU memory. */
  for (int i = -18; i <= 18; i++) {
    double arc = 10.0*(1.0-i*i/324.);
    for (int j = -12; j <= 12; j++)
      blend_pixel(&eye,1606+i,cy+j,p->ink,clampd(1.7-fabs(abs(j)-arc),0,1));
  }
  fill_circle(&eye,1606,cy,5,p->ink);
  if (!ui->password_revealed) {
    stroke_segment_round(&eye,1592,cy+13,1620,cy-13,7,ui->theme.paper);
    stroke_segment_round(&eye,1592,cy+13,1620,cy-13,3,p->ink);
  }
  if (ui->password_revealed) return;
  int count = utf8_count(ui->password);
  if (count > 16) count = 16;
  if (ui->theme.kind == CIPHER || ui->theme.kind == LOGIC) {
    for (int i = 0; i < count; i++, x += 24)
      solid(p,x,LINE+3,17,22,pack_xrgb(p->ink));
    if (ui->scene.blink) solid(p,x,LINE-4,ui->theme.kind == LOGIC ? 3 : 20,34,pack_xrgb(p->hot));
    return;
  }
  for (int i = 0; i < count; i++, x += 34)
    flare(p,x,LINE+2,24,23,10,p->ink,p->dim);
  if (ui->scene.blink)
    flare(p,x,LINE-1,30,29,26,p->hot,p->ink);
}

/* Keep the sampling phase of a full redraw even at noninteger scales.
 * No scanout reads. The dirty ioctl uses the union of these spans. */
static void transfer(Page *p, Canvas *cv, Frame f, int num, int den, int oy) {
  unsigned step = (65536u*den)/num;
  for (int i = 0; i < 2 && p->spans[i].right; i++) {
    Span s = p->spans[i];
    int left = (s.left*65536u+step-1)/step;
    int right = (s.right*65536u+step-1)/step;
    if (right > f.right-f.left) right = f.right-f.left;
    for (int y = f.top; y < f.bottom; y++) {
      uint32_t *dst = cv->px+y*cv->stride+f.left;
      uint32_t *src = p->rows[(y-oy)*den/num-p->origin];
      if (num == den) memcpy(dst+left,src+left,(right-left)*sizeof(*dst));
      else if (num == den*2) {
        for (int x = s.left; x < s.right; x++) dst[2*x] = dst[2*x+1] = src[x];
      } else {
        unsigned u = left*step;
        for (int x = left; x < right; x++, u += step) dst[x] = src[u>>16];
      }
    }
  }
}

static bool terminal(Renderer *r, Canvas *cv, const SplashState *ui, int scale,
                     Frame *prev, bool primary, Rect *eye, Rect *layout) {
  Scene f = ui->scene;
  bool initial = f.stage == WAKE && f.ms < 25;
  if (!initial && !r->terminal) {
    /* Only the renderer uses these pages. Do not copy their page tables
     * or write-protect them on fork of the answer or power helper. */
    void *mem = mmap(NULL,sizeof(Terminal),PROT_READ|PROT_WRITE,
                     MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
    if (mem == MAP_FAILED) {
      r->failed = true;
      return false;
    }
    madvise(mem,sizeof(Terminal),MADV_DONTFORK);
    r->terminal = mem;
  }
  Theme const *theme = &ui->theme;
  Page page = {.t=r->terminal,.bottom=TH,.ink=theme->ink,.dim=theme->dim,
               .hot=theme->hot,.spans={{0,TW}}};
  bool retained = prev && prev->terminal && (ui->animation_only || prev->patch) &&
                  !ui->pointer_visible;
  if (retained) {
    if (theme->kind == TERMINAL) mother_damage(&page,prev->scene,f);
    else if (prev->scene.stage == f.stage && prev->scene.sleep == f.sleep) {
      Scene old = prev->scene;
      page.top = old.ms == f.ms ? 825 : 40;
      page.bottom = old.blink == f.blink && page.top < 825 ? 825 : 932;
      if (theme->kind == WARROOM && !prev->patch) warroom_damage(&page,old,f);
      if (theme->kind == LOGIC) logic_damage(&page,old,f);
      if (theme->kind == CIPHER) cipher_damage(&page,old,f);
    }
    /* A key can interrupt a streak without changing the blink phase. */
    if (prev->patch && f.stage == ASK && page.bottom < 932) page.bottom = 932;
  }
  if (f.sleep) {
    page.ink = blend_color(theme->paper,page.ink,.85);
    page.dim = blend_color(theme->paper,page.dim,.65);
    page.hot = theme->ink;
  }
  bool wide = cv->w*TH > cv->h*TW;
  int num = wide ? cv->h : cv->w, den = wide ? TH : TW;
  double k = (double)num/den;
  int w = TW*num/den, h = (TH*num+den-1)/den;
  int ox = (cv->w-w)/2, oy = (cv->h-h)/2;
  bool wipe = f.stage == WIPE && theme->kind == TERMINAL;
  if (wipe) {
    /* Stock is already underneath. Wipe across the full physical output. */
    int y = cv->h-(int)(f.ms*cv->h/350);
    page.bottom = (int)clampd((y-oy)/k,0,TH);
    if (cv->clip_y1 < cv->h || cv->clip_y0)
      page.top = page.bottom > 64 ? page.bottom-64 : 0;
    clear_area(cv,0,cv->clip_y0,cv->w,y-cv->clip_y0,theme->paper);
  } else if (!retained && (cv->w != w || cv->h != h) && !initial) {
    clear_area(cv,0,0,cv->w,cv->h,theme->paper);
  }
  Frame target = {.terminal=true, .scene=f, .left=ox, .right=ox+w};
  uint32_t bg = pack_xrgb(theme->paper);
  if (initial) {
    /* The first frame is black paper and live controls. Stream short tiles
     * into scanout in order without touching the animation surface. */
    enum { TILE = 8 };
    uint32_t strip[TILE][TW];
    page.rows = strip;
    int next = 0;
    if (ui->phase == PHASE_PASSWORD) {
      for (int y = LINE-28; y < LINE+55; y += TILE) {
        page.top = page.origin = y;
        page.bottom = y+TILE;
        target.top = oy+(y*num+den-1)/den;
        target.bottom = oy+((y+TILE)*num+den-1)/den;
        if (!next) clear_area(cv,0,0,cv->w,target.top,theme->paper);
        if (ox) clear_area(cv,0,target.top,ox,target.bottom-target.top,theme->paper);
        if (ox+w < cv->w)
          clear_area(cv,ox+w,target.top,cv->w-ox-w,target.bottom-target.top,theme->paper);
        for (int j = 0; j < TILE; j++)
          for (int i = 0; i < TW; i++) strip[j][i] = bg;
        controls(&page,ui);
        transfer(&page,cv,target,num,den,oy);
        next = target.bottom;
      }
    }
    clear_area(cv,0,next,cv->w,cv->h-next,theme->paper);
    page.bottom = TH;
  } else {
    page.rows = page.t->px;
    for (int i = 0; i < 2 && page.spans[i].right; i++) {
      Span s = page.spans[i];
      for (int y = page.top; y < page.bottom; y++)
        for (int x = s.left; x < s.right; x++) page.rows[y][x] = bg;
    }
    if (theme->kind == TERMINAL) mother(&page,ui);
    else if (page.top < 825) {
      switch (theme->kind) {
        case WARROOM: warroom(&page,f,ui->seed); break;
        case CIPHER: cipher(r,&page,f,ui->seed); break;
        case LOGIC: logic(r,&page,f); break;
        default: break;
      }
    }
    if (f.sleep && theme->kind != TERMINAL)
      for (int y = 40; y < 820; y++)
        for (int x = 0; x < TW; x++) page.rows[y][x] = (page.rows[y][x] >> 1) & 0x7f7f7f;
    controls(&page,ui);
    if (wipe) flare(&page,0,page.bottom-4,TW,4,55,page.hot,page.ink);
    target.top = oy+(page.top*num+den-1)/den;
    target.bottom = oy+(page.bottom*num+den-1)/den;
    transfer(&page,cv,target,num,den,oy);
  }
  if (!retained || !prev || prev->scene.stage != f.stage || f.stage == WIPE) {
    target.left = 0;
    target.top = cv->clip_y0;
    target.right = cv->w;
    target.bottom = cv->clip_y1;
  }
  if (prev) *prev = target;
  if (eye) *eye = (Rect){0};
  if (layout) *layout = (Rect){0};
  if (ui->phase == PHASE_PASSWORD) {
    int cy = oy+(LINE+13)*k;
    double ex = ox+1588*k, h = fmax(16,24*k);
    if (eye) *eye = (Rect){(ex-h/2)/scale,(cy-h)/scale,2.5*h/scale,2*h/scale};
    if (page.bottom > 825 && theme->kind == CIPHER)
      draw_text_px(r,cv,"[omarchy] Drive password:",37*k,ox+350*k,cy,page.ink);
    if (page.bottom > 825 && theme->kind == LOGIC)
      draw_text_px(r,cv,"Drive password",fmax(16,36*k),ox+580*k,cy,page.ink);
    if (page.bottom > 825 && ui->password_revealed) {
      Canvas slice = *cv;
      slice.clip_x0 = ox+934*k;
      slice.clip_x1 = ox+1530*k;
      int px = fmax(17,30*k);
      double width = measure_text_px(r,ui->password,px);
      draw_text_px(r,&slice,ui->password,px,
                   fmin(slice.clip_x0,slice.clip_x1-width),cy,page.hot);
    }
    if (ui->layout_count > 1) {
      const char *label = ui->layout_labels[ui->layout_index];
      double a = ui->layout_flash_start_ms ? (ui->now_ms-ui->layout_flash_start_ms)/450. : 1;
      Color color = blend_color(page.hot,page.ink,a);
      int px = fmax(15,23*k);
      double w = measure_text_px(r,label,px);
      int x = cv->w-w-1.7*px, y = cv->h-1.7*px;
      if (layout) *layout = (Rect){(x-px*.5)/scale,(y-px)/scale,(w+px)/scale,2.*px/scale};
      if (!retained || page.bottom == TH) {
        clear_area(cv,x-px,y-px,w+2*px,2*px,theme->paper);
        draw_text_px(r,cv,label,px,x,y,color);
      }
    }
    if (primary && ui->pointer_visible)
      draw_cursor_arrow(cv,ui->pointer_x*scale,ui->pointer_y*scale,scale);
  }
  if (ui->message[0] && (!retained || page.bottom == TH) && !wipe)
    message(r,cv,ui,fmax(16,23*k),oy+975*k,page.hot);
  return true;
}
