/* Plaintext is fixed artwork. Key chords from default/hypr/bindings. */
static const char *const menu[] = {
  "OMARCHY / DESK TELETYPE                                         EDITION  37 / 01",
  "Centre for Applied Laziness",
  "",
  "Office of Missing Keystrokes",
  "",
  "**************   The One-Handed Department   **************",
  "====================================================================",
  "",
  "[1] Give the mouse a holiday      Super + Space          Menu",
  "[2] Talk to the machine           Super + D              Dialogue",
  "[3] Open a little black box       Super + Return         Terminal",
  "[4] Change the scenery            Super + Ctrl + Space   Background",
  "[5] Try a different suit          Super + Ctrl + T       Theme",
  "[6] Forget all of the above       Super + K              Keybindings",
  "",
  "====================================================================",
  "",
  "Field notes for the desktop  /  No selection required",
};

/* Unicode equivalents of CP437 bytes 128 through 254. */
static const uint16_t high_chars[] = {
  0xc7,0xfc,0xe9,0xe2,0xe4,0xe0,0xe5,0xe7,0xea,0xeb,0xe8,0xef,
  0xee,0xec,0xc4,0xc5,0xc9,0xe6,0xc6,0xf4,0xf6,0xf2,0xfb,0xf9,
  0xff,0xd6,0xdc,0xa2,0xa3,0xa5,0x20a7,0x192,0xe1,0xed,0xf3,0xfa,
  0xf1,0xd1,0xaa,0xba,0xbf,0x2310,0xac,0xbd,0xbc,0xa1,0xab,0xbb,
  0x2591,0x2592,0x2593,0x2502,0x2524,0x2561,0x2562,0x2556,0x2555,0x2563,0x2551,0x2557,
  0x255d,0x255c,0x255b,0x2510,0x2514,0x2534,0x252c,0x251c,0x2500,0x253c,0x255e,0x255f,
  0x255a,0x2554,0x2569,0x2566,0x2560,0x2550,0x256c,0x2567,0x2568,0x2564,0x2565,0x2559,
  0x2558,0x2552,0x2553,0x256b,0x256a,0x2518,0x250c,0x2588,0x2584,0x258c,0x2590,0x2580,
  0x3b1,0xdf,0x393,0x3c0,0x3a3,0x3c3,0xb5,0x3c4,0x3a6,0x398,0x3a9,0x3b4,
  0x221e,0x3c6,0x3b5,0x2229,0x2261,0xb1,0x2265,0x2264,0x2320,0x2321,0xf7,0x2248,
  0xb0,0x2219,0xb7,0x221a,0x207f,0xb2,0x25a0,
};


/* Only public menu and jumble glyphs ever enter this cache. */
static void cell(Renderer *r, Page *p, int x, int y, unsigned ch, bool bold, Color c) {
  Cell *g = &p->t->cells[ch];
  if (!g->loaded) {
    unsigned cp = ch < 128 ? ch : high_chars[ch-128];
    if (!FT_Get_Char_Index(r->face,cp)) cp = '?';
    if (FT_Set_Pixel_Sizes(r->face,0,38) || FT_Load_Char(r->face,cp,FT_LOAD_RENDER)) {
      r->failed = true;
      return;
    }
    FT_GlyphSlot glyph = r->face->glyph;
    FT_Bitmap *bm = &glyph->bitmap;
    for (int j = 0; j < (int)bm->rows; j++) {
      int dy = 33-glyph->bitmap_top+j;
      if ((unsigned)dy >= CELL_H) continue;
      for (int i = 0; i < (int)bm->width; i++) {
        int dx = glyph->bitmap_left+i;
        if ((unsigned)dx < CELL_W) g->mask[dy][dx] = bm->buffer[j*bm->pitch+i];
      }
    }
    g->loaded = true;
  }
  for (int j = 0; j < CELL_H; j++) {
    uint32_t *dst = &p->rows[y+j][x];
    for (int i = 0; i < CELL_W; i++) {
      unsigned a = g->mask[j][i];
      if (bold && i) a += g->mask[j][i-1] + (i > 1 ? g->mask[j][i-2] : 0)
                         + (j ? g->mask[j-1][i] : 0);
      mask_pixel(dst+i,c,a);
    }
  }
}

static void cipher(Renderer *r, Page *p, Scene f, unsigned seed) {
  int cursor = 0;
  bool resolving = f.stage == WIPE;
  /* A faint desktop wordmark, under the type. */
  for (int j = 0; j < 19; j++)
    for (int i = 0; i < 81; i++)
      if (LOGO_GRID[j][i] == '#') solid(p,474+i*12,327+j*12,12,12,0x141a20);

  for (unsigned row = 0; row < sizeof(menu)/sizeof(*menu); row++) {
    int y = PAGE_Y+row*CELL_H;
    int n = strlen(menu[row]), x = (TW-CELL_W*n)/2;
    if (row >= 8 && row <= 13) x = 247;

    for (int col = 0; col < n; col++, cursor++, x += CELL_W) {
      unsigned ch = menu[row][col];
      if (ch == ' ' || y < p->top || y+CELL_H > p->bottom) continue;
      if (f.stage == WAKE && cursor*4 > (int)f.ms) return;
      unsigned z = noise(seed+cursor);
      unsigned tick = f.ms/(f.stage == WAKE ? 35 : f.stage == WAIT ? 25 : 50);
      bool locked = resolving && tick >= 1+z%100;
      if (f.stage == ASK) {
        /* A few blue fragments drift in and out. Never finish a line.
         * Leave most of the jumble stable between the small flickers. */
        tick = (tick+18-row)/18;
        unsigned drift = noise(seed+row*103+col/5);
        locked = (tick+drift)%11 < 3 && col%13 != 0;
        tick += drift;
      }
      unsigned bits = noise(z+tick);
      if (!locked) ch = 33+bits%222;
      Color c = locked ? p->dim : p->ink;
      if (!locked && (bits>>12)%100 < (resolving ? 2+tick/6 : 4))
        c = blend_color((Color){0},c,.39);
      cell(r,p,x,y,ch,locked,c);
    }
  }
  if (f.stage == FLASH) {
    const char *msg = "Password rejected. Try again.";
    for (int i = 0; msg[i]; i++) cell(r,p,247+CELL_W*i,782,msg[i],true,p->hot);
  }
}

static void cipher_damage(Page *p, Scene old, Scene f) {
  /* Idle changes a different row every 50ms. Include all crossed rows
   * on a missed deadline. A wrap needs the entire text area. */
  if (f.stage != ASK) return;
  unsigned a = old.ms/50, b = f.ms/50;
  if (a/18 == b/18 && a < b) {
    p->top = PAGE_Y+(a%18+1)*CELL_H;
    if (p->bottom < 932) p->bottom = PAGE_Y+(b%18+1)*CELL_H;
  }
}
