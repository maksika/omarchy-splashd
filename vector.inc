static inline void mask_pixel(uint32_t *dst, Color color, unsigned a) {
  if (!a) return;
  if (a > 255) a = 255;
  Color paper = {*dst>>16,*dst>>8,*dst};
  *dst = light(color,a+1) + light(paper,255-a);
}

/* The same clip applies to the first scanout tiles and later frames. */
static void solid(Page *p, int x, int y, int w, int h, uint32_t rgb) {
  int end = y+h < p->bottom ? y+h : p->bottom;
  int right = x+w < TW ? x+w : TW;
  if (x < 0) x = 0;
  for (int j = y < p->top ? p->top : y; j < end; j++) {
    uint32_t *row = p->rows[j-p->origin];
    for (int i = x; i < right; i++) row[i] = rgb;
  }
}

/* Walk the major axis, interpolating the brightness across the minor. */
static void vector(Page *p, int x, int y, int u, int v, Color c, int width) {
  int dx = u-x, dy = v-y;
  bool steep = abs(dy) > abs(dx);
  int n = steep ? abs(dy) : abs(dx);
  int step = (steep ? dy : dx) < 0 ? -1 : 1;
  int a = steep ? y : x, b = (steep ? x : y)*256;
  int slope = (steep ? dx : dy)*256/(n ? n : 1);
  int r = width/2+3;
  for (int i = 0; i <= n; i++, a += step, b += slope) {
    for (int j = b/256-r; j <= b/256+r; j++) {
      int xx = steep ? j : a, yy = steep ? a : j;
      if ((unsigned)xx >= TW || yy < p->top || yy >= p->bottom) continue;
      int d = abs(j*256-b)-width*128;
      int alpha = d < -128 ? 255 : d < 96 ? 127-d : d < 640 ? (640-d)/16 : 0;
      uint32_t *pixel = &p->rows[yy-p->origin][xx];
      *pixel = add(*pixel,light(c,alpha));
    }
  }
}

/* Six by ten plotter alphabet. ':' is ordinate ten, a space lifts the pen. */
static const char *const plot[96] = {
  ['A']="0:022040626: 0565", ['B']="0:005061645505 5566695:0:",
  ['C']="62501001091:5:69", ['D']="0:004062684:0:",
  ['E']="60000:6: 0555", ['F']="600004 040: 0555", ['G']="62501001091:5:696535",
  ['H']="000: 606: 0565", ['I']="0060 303: 0:6:", ['J']="2060695:1:0907",
  ['K']="000: 6006 246:", ['L']="000:6:", ['M']="0:0035606:",
  ['N']="0:006:60", ['O']="105061695:1:090110", ['P']="0:005061645505",
  ['Q']="105061695:1:090110 376:", ['R']="0:005061645505 256:",
  ['S']="6250100104155566695:1:08", ['T']="0060 303:", ['U']="00091:5:6960",
  ['V']="003:60", ['W']="000:356:60", ['X']="006: 0:60", ['Y']="003560 353:",
  ['Z']="00600:6:", ['0']="105061695:1:090110 0961", ['1']="12303: 1:5:",
  ['2']="021050616435080:6:", ['3']="005061645535 5566695:0:",
  ['4']="505: 500767", ['5']="6000045466695:1:09", ['6']="501002091:5:69665505",
  ['7']="0060622:", ['8']="105061645515040110 1506091:5:696655",
  ['9']="1:5:69611001041565", ['-']="0565", ['+']="0565 3238",
  ['/']="0:60", ['.']="393:", [':']="3233 3738", ['>']="016509", ['?']="0201105061633637 393:"
};

static void legend(Page *p, int x, int y, const char *s, int pitch, int h, int pen, Color c) {
  for (; *s; x += pitch, s++) {
    const char *path = plot[(unsigned char)*s];
    int a = -1, b = 0;
    while (path && *path) {
      if (*path == ' ') {
        path++;
        a = -1;
        continue;
      }
      int u = x+(*path++-'0')*pitch/8, v = y+(*path++-'0')*h/10;
      if (a >= 0) vector(p,a,b,u,v,c,pen);
      a = u;
      b = v;
    }
  }
}
