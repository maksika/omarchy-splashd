/* The broad display face uses a flat pen on a 16 by 10 grid. Mask the
 * strokes together before painting so joins stay the same weight. */
static const char *const console_paths[26] = {
  "0a60a0fa 27d7", "000a 00d0f1f4d505 d5f6f9da0a",
  "f3f1d02001092adaf9f7", "0a00c0f2f8ca0a", "f0000afa 05c5", "0a00f0 05c5",
  "f2f1d02001092adaf9f696", "000a f0fa 05f5", "606a", "f0f9da2a0907",
  "000a 08f0 75fa", "000afa", "0a001079e0f0fa", "0a0010eafaf0",
  "20d0f1f9da2a090120", "0a00d0f1f5d606", "20d0f1f9da2a090120 96fa",
  "0a00d0f1f4d505 b5f7fa", "f2f1d020010425d5f6f9da2a0908",
  "00f0 808a", "00092adaf9f0", "006a9af0", "002a4a84badaf0",
  "00fa 0af0", "0076f0 767a", "00f00afa"
};

static void panel_raster(PanelGlyph *g, int ch, int w, int h) {
  double rx = w*.11, ry = h*(h > w ? .073 : .115);
  const char *path = console_paths[ch];
  double u = -1, v = 0;
  while (*path) {
    if (*path == ' ') {
      path++;
      u = -1;
      continue;
    }
    double a = rx+digit(*path++)*(w-2*rx)/15;
    double b = ry+digit(*path++)*(h-2*ry)/10;
    if (u >= 0) {
      double dx = (a-u)/rx, dy = (b-v)/ry, len = dx*dx+dy*dy;
      for (int j = 0; j < h; j++) {
        for (int i = 0; i < w; i++) {
          double q = (i+.5-u)/rx, r = (j+.5-v)/ry;
          double t = len ? clampd((dx*q+dy*r)/len,0,1) : 0;
          double l = fabs(q-t*dx), m = fabs(r-t*dy);
          double d = fmax(fmax(l,m),.55*(l+m));
          int alpha = clampd(128+780*(1-d),0,255);
          if (g->mask[j][i] < alpha) g->mask[j][i] = alpha;
        }
      }
    }
    u = a;
    v = b;
  }
  g->loaded = true;
}

static void panel_type(Page *p, int x, int y, const char *s, int pitch, int w, int h, Color c) {
  /* Fixed sizes for instrument labels and panel codes. */
  int size = h == 13 ? 0 : 1;
  for (; *s; s++, x += pitch) {
    if (*s < 'A' || *s > 'Z') continue;
    PanelGlyph *g = &p->t->glyph[size][*s-'A'];
    if (!g->loaded) panel_raster(g,*s-'A',w,h);
    for (int j = 0; j < h; j++)
      for (int i = 0; i < w; i++)
        mask_pixel(&p->rows[y+j][x+i],c,g->mask[j][i]);
  }
}

enum { SIDE = 330 };
static const Color panels[] = {
  {50,86,174},{22,107,158},{72,41,72},{28,99,94},
  {121,23,39},{9,36,46},{108,56,101},{23,54,124}
};

static void glass(Page *p, int x, int y, Color c) {
  for (int j = 0; j < SIDE; j++) {
    for (int i = 0; i < SIDE; i++) {
      int u = abs(i-165)-154, v = abs(j-165)-154;
      if (u > 0 && v > 0 && u*u+v*v > 121) continue;
      int l = 117+(j+i)/5 + (noise(j*SIDE+i)&7);
      p->rows[y+j][x+i] = light(c,l);
    }
  }
}

static void optics(Page *p, int ms) {
  double pulse = .5+.5*cos(ms*.00137);
  for (int j = -136; j <= 136; j++) {
    for (int i = -136; i <= 136; i++) {
      int d = i*i+j*j;
      if (d > 136*136 || 428+j < p->top) continue;
      double r = sqrt(d);
      uint32_t c = 0x090d14;
      if (r < 122) c = 0x020305;
      if (r < 115 && r > 109) {
        double reflection = .5+.5*sin((i+j)*.023);
        c = light((Color){176,195,209},42+175*reflection*reflection);
      }
      if (r < 105 && r > 102) c = 0x20262d;
      if (r < 97) {
        double arc = 1-fabs(sqrt(i*i+(j-19)*(j-19))-101)/9;
        c = light((Color){40,51,62},16+120*clampd(arc,0,1)*clampd(-j/75.,0,1));
        c = add(c,light((Color){192,16,5},(d < 676 ? 115+125*pulse : 170)*165/(165+d)));
        if (r < 3+2*pulse) c = 0xff491d;
        if (r < 2) c = 0xffc983;
        if ((i+12)*(i+12)+(j+23)*(j+23) < 9) c = 0xacb8bd;
      }
      p->rows[428+j][960+i] = c;
    }
  }
}

static void figures(Page *p, int x, int y, int ms) {
  Color c = {76,188,218};
  for (int row = 0; row < 19; row++) {
    unsigned z = noise(row+42);
    if (row == 5) {
      solid(p,x,y+96,SIDE,2,pack_xrgb(c));
      continue;
    }
    char line[44];
    snprintf(line,sizeof(line),"%06u   %02u  %04u   %02u  %03u",
             z%1000000,z%87,(z+ms/1200)%10000,z%52,z%993);
    legend(p,x+(row < 5 ? 96 : 22),y+11+16*row,row < 5 ? line+7 : line,10,10,1,c);
  }
}

static void perspective(Page *p, int x, int y, int ms) {
  Color c = {124,100,165};
  for (int i = -18; i <= 18; i++) {
    int a = i*9, b = i*29;
    double t = abs(b) > 160 ? (160.-abs(a))/(abs(b)-abs(a)) : 1;
    vector(p,x+165+a,y+6,x+165+a+(b-a)*t,y+6+264*t,c,1);
  }
  for (int i = 0; i < 24; i++) {
    double u = (i+ms%1100/1100.)/24;
    int h = 6+264*u/(3-2*u);
    solid(p,x+4,y+h,322,1,pack_xrgb(c));
  }
  legend(p,x+15,y+294,"X/Y    03     112",10,11,1,p->ink);
}

static void drafting(Page *p, int x, int y, int ms) {
  Color line = {110,190,247};
  for (int i = 15; i < 328; i += 20) {
    solid(p,x+i,y+4,1,322,0x294879);
    solid(p,x+4,y+i,322,1,0x294879);
  }
  /* Dimension lines and centre lines share the coordinates of icon.txt. */
  int progress = ms < 3000 ? ms : 3000;
  for (int i = 0; i < 4; i++) {
    int u = x+45+i*80;
    vector(p,u,y+24,u,y+304,line,1);
    vector(p,x+21,y+45+i*80,x+306,y+45+i*80,line,1);
  }
  for (unsigned i = 0; i < sizeof(routes)/sizeof(*routes); i++) {
    const int *a = routes[i];
    int u = x+165+a[0]*10/21, v = y+165+a[1]*10/21;
    double t = clampd((progress-i*110.)/900,0,1);
    if (t > 0) vector(p,u,v,u+t*(a[2]-a[0])*10/21,v+t*(a[3]-a[1])*10/21,line,9);
  }
}

static void scope(Page *p, int x, int y, int ms) {
  static const char *const label[] = {"HYP","KEY","NET","THM","PKG"};
  for (int j = 0; j < 5; j++) {
    int top = y+14+62*j;
    Color c = panels[(j*3+1)%8];
    solid(p,x+5,top,78,55,pack_xrgb(c));
    panel_type(p,x+12,top+20,label[j],22,18,13,p->ink);
    for (int k = 0; k < 6; k++) solid(p,x+84,top+k*11,242,1,0x183f4a);
    for (int k = 0; k < 22; k++) solid(p,x+84+k*11,top,1,55,0x183f4a);
    int prev = 0;
    for (int k = 0; k < 239; k++) {
      int t = k+ms/49;
      int a = t%(54+7*j);
      int level = j == 0 ? a/4 : j == 1 ? (a < 31 ? 16 : 0) :
                  j == 2 ? 8+7*sin(t*.14) : j == 3 ? a%25/2 : 4+(int)(noise(t)%12);
      int v = top+35-level+noise(t+3*j)%3;
      if (k && (k+480-ms/48%240)%240 < 206)
        vector(p,x+84+k,prev,x+85+k,v,p->ink,2);
      prev = v;
    }
  }
}

#include FT_OUTLINE_H

/* Rejection lettering has its own condensed outlines, in 150-unit caps.
 * A negative x marks a quadratic control point. Separate the counters
 * with a pen lift and let FreeType fill the contours with even-odd winding. */
#define LIFT -999,0
static const struct {
  int width;
  const int16_t *path;
} capitals[96] = {
  ['P'] = {104,(const int16_t[]){
    0,150, 0,0, 54,0, -103,0, 103,49, -103,98, 54,98, 37,98, 37,150, LIFT,
    37,28, 37,70, 49,70, -66,70, 66,49, -66,28, 48,28, LIFT,LIFT}},
  ['A'] = {116,(const int16_t[]){
    0,150, 32,0, 84,0, 116,150, 77,150, 73,123, 42,123, 38,150, LIFT,
    46,95, 69,95, 58,29, LIFT,LIFT}},
  ['S'] = {104,(const int16_t[]){
    100,44, 65,44, -65,24, 51,24, -38,24, 38,38, -38,49, 58,58,
    -103,76, 103,106, -103,153, 51,153, -1,153, 1,110, 1,103,
    37,103, 37,110, -37,127, 52,127, -66,127, 66,112, -66,99, 46,91,
    -2,74, 2,42, -2,-3, 52,-3, -100,-3, 100,44, LIFT,LIFT}},
  ['W'] = {157,(const int16_t[]){
    0,0, 36,0, 47,105, 60,0, 97,0, 110,105, 121,0, 157,0, 132,150,
    91,150, 78,55, 66,150, 25,150, LIFT,LIFT}},
  ['O'] = {109,(const int16_t[]){
    1,66, -1,-3, 55,-3, -109,-3, 109,66, 109,84, -109,153, 55,153,
    -1,153, 1,84, LIFT, 39,58, 39,92, -39,126, 55,126, -71,126, 71,92,
    71,58, -71,24, 55,24, -39,24, 39,58, LIFT,LIFT}},
  ['R'] = {109,(const int16_t[]){
    0,150, 0,0, 58,0, -103,0, 103,39, -103,70, 80,74, -102,77, 102,102,
    103,132, -103,144, 109,150, 69,150, -65,145, 65,121, 65,109,
    -65,89, 49,89, 37,89, 37,150, LIFT, 37,28, 37,62, 50,62, -66,62,
    66,44, -66,28, 49,28, LIFT,LIFT}},
  ['D'] = {108,(const int16_t[]){
    0,0, 52,0, -108,0, 108,63, 108,87, -108,150, 52,150, 0,150, LIFT,
    38,28, 38,122, 49,122, -70,122, 70,86, 70,64, -70,28, 49,28, LIFT,LIFT}},
  ['E'] = {93,(const int16_t[]){
    0,0, 91,0, 91,30, 37,30, 37,57, 87,57, 87,87, 37,87, 37,120,
    93,120, 93,150, 0,150, LIFT,LIFT}},
  ['J'] = {93,(const int16_t[]){
    1,91, 35,91, 35,108, -35,126, 45,126, -56,126, 56,109, 56,0,
    93,0, 93,109, -93,153, 45,153, -1,153, 1,114, LIFT,LIFT}},
  ['C'] = {106,(const int16_t[]){
    105,55, 68,55, -68,24, 54,24, -39,24, 39,56, 39,93, -39,126, 54,126,
    -69,126, 69,90, 106,90, -106,153, 54,153, -1,153, 1,84,
    1,66, -1,-3, 54,-3, -105,-3, 105,55, LIFT,LIFT}},
  ['T'] = {104,(const int16_t[]){
    0,0, 104,0, 104,31, 71,31, 71,150, 33,150, 33,31, 0,31, LIFT,LIFT}}
};
#undef LIFT

static bool card_line(FT_Library ft, FT_Bitmap *bitmap, int y, const char *line) {
  FT_Vector points[256];
  unsigned char tags[256];
  unsigned short ends[16];
  FT_Outline outline = {.points=points,.tags=tags,.contours=ends,
                        .flags=FT_OUTLINE_EVEN_ODD_FILL};
  int width = -11;
  for (const char *s = line; *s; s++) width += capitals[(unsigned char)*s].width+11;
  /* Give both lines a common measure. */
  int x = 0;
  for (; *line; line++) {
    const int16_t *v = capitals[(unsigned char)*line].path;
    for (;; v += 2) {
      if (v[0] == -999) {
        ends[outline.n_contours++] = outline.n_points-1;
        if (v[2] == -999) break;
      } else {
        int i = outline.n_points++;
        tags[i] = v[0] < 0 ? FT_CURVE_TAG_CONIC : FT_CURVE_TAG_ON;
        points[i] = (FT_Vector){32*((int)bitmap->width-496)+(x+abs(v[0]))*992*32/width,32*(2*(int)bitmap->rows-y-v[1])};
      }
    }
    x += capitals[(unsigned char)*line].width+11;
  }
  return !FT_Outline_Get_Bitmap(ft,&outline,bitmap);
}

/* The card is first needed on rejection. Two box passes give the
 * lettering a soft edge. A much wider pair supplies the pink halo. */
enum { CARD_W = 560, CARD_H = 232 };
static void card_blur(uint8_t mask[][CARD_W], int radius) {
  uint8_t row[CARD_W];
  int n = 2*radius+1;
  for (int axis = 0; axis < 2; axis++) {
    int length = axis ? CARD_H : CARD_W;
    int lines = axis ? CARD_W : CARD_H;
    for (int j = 0; j < lines; j++) {
      int sum = 0;
      for (int i = 0; i < length+radius; i++) {
        if (i < length) {
          row[i] = axis ? mask[i][j] : mask[j][i];
          sum += row[i];
        }
        if (i >= n) sum -= row[i-n];
        if (i < radius) continue;
        if (axis) mask[i-radius][j] = sum/n;
        else mask[j][i-radius] = sum/n;
      }
    }
  }
}

static void reject_card(Renderer *r, Page *p) {
  uint8_t mask[CARD_H][CARD_W] = {0};
  FT_Bitmap bitmap = {.width=CARD_W,.rows=CARD_H,.pitch=CARD_W,.buffer=mask[0],
                      .pixel_mode=FT_PIXEL_MODE_GRAY,.num_grays=256};
  if (!card_line(r->ft,&bitmap,49,"PASSWORD") || !card_line(r->ft,&bitmap,265,"REJECTED")) {
    r->failed = true;
    return;
  }
  flare(p,288,144,1344,560,46,(Color){158,3,5},(Color){32,0,0});
  for (int pass = 0; pass < 2; pass++) {
    card_blur(mask,pass ? 10 : 1);
    if (pass) card_blur(mask,9);
    Color tint = pass ? (Color){34,75,78} : (Color){22,137,137};
    for (int j = 0; j < CARD_H-1; j++) {
      for (int i = 0; i < CARD_W-1; i++) {
        int a = mask[j][i], b = mask[j][i+1], c = mask[j+1][i], d = mask[j+1][i+1];
        if (!(a|b|c|d)) continue;
        uint32_t *u = &p->rows[192+j*2][400+i*2];
        uint32_t *v = &p->rows[193+j*2][400+i*2];
        u[0] = add(u[0],light(tint,a));
        u[1] = add(u[1],light(tint,(a+b)/2));
        v[0] = add(v[0],light(tint,(a+c)/2));
        v[1] = add(v[1],light(tint,(a+b+c+d)/4));
      }
    }
  }
}

static void logic(Renderer *r, Page *p, Scene f) {
  static const int pos[] = {74,467,1123,1516};
  static const char *const codes[] = {"HYP","NET","THM","KEY","PKG","SHL","TTY","APP"};
  static const char *const ref[] = {"WM-37-HY","NW-01-E","UI-82-T","IO-08-K","PM-64-A",
                                    "SH-03-B","IO-02-V","AP-86-X"};
  int ms = f.ms;
  if (f.stage == FLASH) {
    reject_card(r,p);
    return;
  }
  for (int i = 0; i < 8; i++) {
    int x = pos[i%4], y = i < 4 ? 72 : 464;
    if (y+SIDE <= p->top) continue;
    if (f.stage == WAKE && ms < 110+(i*3%8)*165) continue;
    if (f.stage == WIPE && ms >= (i*3%8)*42) continue;
    bool settled = f.stage == WIPE || (f.stage == WAIT && ms >= (i*3%8)*130);
    glass(p,x,y,panels[settled ? 0 : i]);
    if (settled) continue;
    /* Only one panel cuts on a beat. The numbers migrate around
     * the wall while the three instruments keep running. */
    static const int table[] = {1,-1,3,-1,0,-1,4,-1,2,-1};
    if (i < 5 && i != table[ms/2400%10]) {
      panel_type(p,x+36,y+156,codes[i],87,65,43,p->ink);
      legend(p,x+29,y+120,ref[i],12,11,1,p->ink);
    } else if (i == 5) scope(p,x,y,ms);
    else if (i == 6) perspective(p,x,y,ms);
    else if (i == 7) drafting(p,x,y,ms);
    else figures(p,x,y,ms);
  }
  if (f.stage != WIPE || ms < 308) optics(p,ms);
}

static void logic_damage(Page *p, Scene old, Scene f) {
  /* Only the lower instruments and the small red reflection move
   * between changes to the upper readouts. */
  if (f.stage == ASK && old.ms/1200 == f.ms/1200 && old.ms != f.ms)
    p->top = 402;
}
