static int print_line(Page *p, int x, int y, const char *s, bool large, Color color) {
  for (; *s; s++) {
    unsigned c = (unsigned char)*s;
    if (c >= 96 || !lettering[c]) {
      x += large ? 35 : 24;
      continue;
    }
    const Letter *g = large ? baked(c) : NULL;
    if (!g) {
      Letter *slot = &p->t->type[large][c];
      if (!slot->advance) rasterize(slot, c, large);
      g = slot;
    }
    int left = x-PAD;
    if (left < 0 || left+GW > TW) break;
    for (int j = 0; j < GH; j++) {
      int row = j+y-PAD;
      if (row < p->top || row >= p->bottom) continue;
      uint32_t *dst = &p->rows[row-p->origin][left];
      for (int i = 0; i < g->advance+PAD+3 && i < GW; i++) {
        unsigned a = g->alpha[j][i];
        if (a) dst[i] = add(dst[i], light(color, a));
      }
    }
    x += g->advance;
  }
  return x;
}

static void sweep(Page *p, int y, int ms, unsigned seed) {
  Color white = {242,255,239};
  Color vapor = p->ink;
  if (vapor.g > vapor.r) vapor = (Color){97,237,51};
  for (int i = 0; i < 7; i++) {
    unsigned z = noise(seed+i+17);
    int len = 120+z%730;
    int row = y + (i-3)*35;
    int x = i%2 ? LEFT : TW-LEFT-len;
    int span = (ms*3+z)%(len*2);
    if (span > len) span = 2*len-span;
    if (!(i%2)) x += len-span;
    flare(p,x,row,span,2+i%3,12,i%3 ? p->ink : p->hot,p->dim);
    if (i == 1 || i == 5) flare(p,x+(i%3 ? span : 0),row-8,24,17,37,white,p->ink);
  }
  flare(p,LEFT,y-31,TW-2*LEFT,5,23,white,p->ink);
  flare(p,LEFT,y,TW-2*LEFT,7,63,white,vapor);
  flare(p,LEFT,y+16,TW-2*LEFT,2,16,p->hot,p->dim);
  int head = (ms*3+380)%1280;
  for (int i = 0; i < 3; i++)
    flare(p,LEFT+(head+169*i)%1280,y+65,25,18,51,white,vapor);
}

static void circuits(Page *p, int ms, unsigned seed) {
  for (unsigned r = 0; r < sizeof(routes)/sizeof(*routes); r++) {
    const int *line = routes[r];
    int dx = line[2]-line[0], dy = line[3]-line[1];
    int len = abs(dx)+abs(dy);
    int start = 2*(abs(line[0])+abs(line[1]))-125;
    for (int lane = -4; lane <= 4; lane++) {
      unsigned z = noise(seed+r*31+lane);
      int travel = (ms-start-(int)(z%202))*3/5;
      if (travel < 0) continue;
      int n = travel > len ? len : travel;
      Color c = blend_color(p->ink,p->hot,(z%70)/100.);
      if (p->ink.g > p->ink.r) c.b = c.g-16;
      int turn = 15+noise(r*3+1)%41+lane*2;
      for (int d = 0; d <= n; d++) {
        int offset = lane*4 + (int)clampd(d-turn,0,10) - (int)clampd(d-turn-38,0,10);
        int x = 960+line[0]+(dx ? d*dx/len : offset);
        int y = 457+line[1]+(dy ? d*dy/len : offset);
        bool pin = (d+z)%79 == 0 || (d == n && travel < len);
        if (pin) flare(p,x-1,y-1,3,3,travel == d ? 15 : 5,travel == d ? p->hot : p->dim,c);
        if ((d+z)%79 > 70) continue;
        int a = 103+z%105;
        uint32_t *row = p->t->px[y];
        if (y >= p->top && y < p->bottom) row[x] = add(row[x],light(c,a));
        uint32_t *side = &p->t->px[y+(dx != 0)][x+(dy != 0)];
        if (y+(dx != 0) >= p->top && y+(dx != 0) < p->bottom)
          *side = add(*side,light(c,a*2/3));
      }
    }
  }
  /* Fan out the center bus, then branch at 45 degrees to the vias.
   * Keep these thinner and darker so the original corridors read through. */
  for (int arm = 0; arm < 8; arm++) {
    int sx = arm&1 ? -1 : 1, sy = arm&2 ? -1 : 1;
    for (int lane = 0; lane < 18; lane++) {
      unsigned z = noise(seed+arm*31+lane);
      int length = (arm&4 ? 111 : 149) - z%24;
      int travel = (ms-(int)(z%290))/3;
      if (travel <= 0) continue;
      Color c = blend_color(p->dim,p->ink,.75);
      if (c.g > c.r) c.b = c.g;
      int bend = 19+lane*3;
      for (int i = 0; i <= travel && i < length; i++) {
        int a = 8+i, b = 5+lane*3+clampd(i-bend,0,8+(lane/3)*12);
        b -= clampd(i-85-lane,0,(lane%3)*6);
        if (i > length-20) b += i-length+20;
        int x = 960+sx*(arm&4 ? b : a);
        int y = 457+sy*(arm&4 ? a : b);
        uint32_t *src = &p->t->px[y][x];
        if (i == travel) flare(p,x-1,y-1,3,3,11,p->hot,c);
        if (i == length-1 || (i == bend && z%4 == 0))
          flare(p,x-1,y-1,2,2,4,c,p->dim);
        if (i > 30 && i < 41 && z%3 == 0) continue;
        if (y >= p->top && y < p->bottom) *src = add(*src,light(c,93+z%95));
        if (y+1 >= p->top && y+1 < p->bottom)
          p->t->px[y+1][x] = add(p->t->px[y+1][x],light(c,50));
      }
    }
  }
  for (int i = 0; i < 160; i++) {
    unsigned z = noise(seed+i+51);
    if ((z+ms/180)%11 > 3) continue;
    int x = (i/80 ? 1380 : 188) + (i%8)*49;
    int y = 211+(i%80)/8*54;
    flare(p,x,y,6,5,22,(Color){246,183,88},(Color){146,63,12});
  }
}

/* default/hypr/bindings/{utilities,applications}.lua and the theme accent colors */
static const char *const directory[14][4] = {
  {"MENU",      "SUPER+SPACE", "ETHEREAL",   "7D82D9"},
  {"TERMINAL",  "SUPER+RET",   "GRUVBOX",    "7DAEA3"},
  {"KEYBINDINGS","SUPER+K",    "KANAGAWA",   "DCD7BA"},
  {"DIALOGUE",  "SUPER+D",     "LUPINE",     "3264EB"},
  {"SYSTEM",    "SUPER+ESC",   "STARSHIP",   "FF9F0A"},
  {"FILES",     "SUPER+SH+F",  "NORD",       "81A1C1"},
  {"BROWSER",   "SUPER+SH+B",  "MIASMA",     "78824B"},
  {"EDITOR",    "SUPER+SH+N",  "EVERFOREST", "7FBBB3"},
  {"APPS",      "SUPER+ALT+SP","RETRO-82",   "FAA968"},
  {"CAPTURE",   "SUPER+CT+C",  "HACKERMAN",  "82FB9C"},
  {"HARDWARE",  "SUPER+CT+H",  "SOLITUDE",   "798186"},
  {"THEME",     "SUPER+CT+T",  "LUMON",      "8BC9EB"},
  {"EMOJIS",    "SUPER+CT+E",  "RISTRETTO",  "F38D70"},
  {"SCREENSHOT","PRINT",       "VANTABLACK", "8D8D8D"}
};

static void table(Page *p, int resolved, int filled, unsigned seed) {
  for (int row = 0; row < 16; row++) {
    int y = 145+row*39;
    if (y+40 < p->top || y-10 >= p->bottom || y > filled) continue;
    if (y <= resolved) {
      if (!row) print_line(p,LEFT,y,"OMARCHY KEY AND COLOR INDEX",false,p->ink);
      if (row >= 2) {
        for (int col = 0; col < 4; col++)
          print_line(p,LEFT+col*390,y,directory[row-2][col],false,p->ink);
      }
    } else {
      for (int i = 0; i < 10; i++) {
        unsigned z = noise(seed+row*137+i);
        if (z%3 == 0) continue;
        char group[6] = {0};
        for (unsigned j = 0; j <= z%4; j++)
          group[j] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ"[(z%3 ? z : noise(z+j))%36];
        print_line(p,LEFT+i*132+(z>>13)%26,y,group,false,p->ink);
      }
    }
  }
}

static int beam(Scene f) {
  switch (f.stage) {
    case PURGE: return 72+f.ms;
    case MATRIX: return 60+f.ms*2/3;
    case ERASE: return 46+f.ms*8/5;
    case WAIT: return 15+f.ms*4/3;
    case FLASH: return 150+f.ms*3;
    case WIPE: return 1140-(int)f.ms*4;
    default: return 0;
  }
}

static void transmission(Page *p, const SplashState *ui) {
  const char *lines[] = {"OMARCHY", "ENCRYPTED DRIVE.", "ENTER PASSWORD TO UNLOCK.",
                         "HOLD ALT+F8 TO REVEAL."};
  for (int i = 0; i < (ui->phase == PHASE_PASSWORD ? 4 : 1); i++) {
    char line[40];
    int n = ui->scene.stage == PRINT ? (int)ui->scene.ms/11-i*19 : 39;
    if (n <= 0) break;
    snprintf(line,sizeof(line),"%.*s",n,lines[i]);
    print_line(p,LEFT,320+76*i,line,true,p->dim);
  }
}

static void mother(Page *p, const SplashState *ui) {
  Scene f = ui->scene;
  int y = beam(f);
  int begin = p->top, end = p->bottom;
  if (p->bottom > 817) p->bottom = 817;
  switch (f.stage) {
    case WAKE:
      if (f.ms >= 25) circuits(p,f.ms,ui->seed);
      break;
    case PURGE:
      table(p,0,y,ui->seed);
      if (p->top < y) p->top = y;
      circuits(p,1900,ui->seed);
      p->top = begin;
      break;
    case MATRIX:
      table(p,y,TH,ui->seed);
      break;
    case HOLD:
      table(p,TH,TH,ui->seed);
      break;
    case ERASE:
      if (p->top < y) p->top = y;
      table(p,TH,TH,ui->seed);
      p->top = begin;
      break;
    case PRINT:
    case FLASH:
    case ASK:
      transmission(p,ui);
      if (ui->password_failed)
        print_line(p,LEFT,683,"PASSWORD REJECTED. TRY AGAIN.",true,p->hot);
      if (f.stage == ASK && f.ms) {
        int x = LEFT+f.ms*2;
        flare(p,x,631,115,3,21,p->ink,p->dim);
        flare(p,x+112,624,20,15,29,p->hot,p->ink);
      }
      break;
    case WAIT:
    case WIPE:
      print_line(p,LEFT,431,f.stage == WAIT ? "UNLOCKING DRIVE" : "DRIVE UNLOCKED",true,p->dim);
      break;
    case COVER: break;
  }
  if (f.stage == FLASH && p->bottom > 650) p->bottom = 650;
  if (y && !f.sleep && f.stage != WIPE) sweep(p,y,f.ms,ui->seed);
  p->bottom = end;
}

/* Visible changes during a pure timer tick. Event redraws use a different
 * buffer, so only apply these bounds to a retained animation frame. */
static void mother_damage(Page *p, Scene old, Scene f) {
  if (old.stage != f.stage || old.sleep != f.sleep) return;
  if (f.stage == PRINT) {
    p->top = 290;
    p->bottom = 610;
  } else if (f.stage == WAKE) {
    p->top = 145;
    p->bottom = 790;
  } else if (f.stage == HOLD || f.stage == ASK) {
    p->top = 825;
    p->bottom = 932;
    if (old.ms || f.ms) {
      p->top = 585;
      if (old.blink == f.blink) p->bottom = 680;
    }
  } else if (f.stage != WIPE) {
    int a = beam(old), b = beam(f);
    p->top = (a < b ? a : b)-161;
    p->bottom = (a > b ? a : b)+161;
    if (p->top < 0) p->top = 0;
    if (p->bottom > 818) p->bottom = 818;
  }
  if (old.blink != f.blink && p->bottom < 932) p->bottom = 932;
}

