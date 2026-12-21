/* Original pen paths on a 12 by 10 grid. Hex coordinate pairs, with
 * spaces for pen lifts. Wider W/M, narrow I, two weights of the pen. */
static const char *const lettering[96] = {
  ['A']="1a50 5080 70ba 0a3a 9aca 3696",
  ['B']="1a10 00a0b1b49515 95b6b9aa0a",
  ['C']="b3b1a02011192aaab9b7",
  ['D']="1a10 0090b2b89a0a",
  ['E']="b2b000 101a 0abab8 1585",
  ['F']="b2b000 101a 0a3a 1585",
  ['G']="b3b1a02011192aaab9b565",
  ['H']="0030 101a 0a3a 90c0 b0ba 9aca 15b5",
  ['I']="0060 303a 0a6a",
  ['J']="60c0 a0a99a2a1917",
  ['K']="0030 101a 0a3a 80c0 a017 559a 8aca",
  ['L']="0040 101a 0abab7",
  ['M']="0030 101a 2078d0 e0ea c0f0 cafa 0a3a",
  ['N']="0030 101a 20aa b0ba 90c0 0a3a",
  ['O']="20a0b1b9aa2a191120",
  ['P']="0030 101a 0a3a 10a0b1b4a515",
  ['Q']="2090a1a99a2a191120 66ca",
  ['R']="101a 0a3a 00a0b1b4a515 75ba 9aca",
  ['S']="b2b1a020111425a5b6b9aa2a1918",
  ['T']="0300c0c3 606a 3a9a",
  ['U']="0030 10192aaab9b0 90c0",
  ['V']="0030 106a 5a7a 6ab0 90c0",
  ['W']="0030 103a74 74caf0 c0f0",
  ['X']="0030 10ba 9aca 90c0 b01a 0a3a",
  ['Y']="0030 1066b0 90c0 666a 4a8a",
  ['Z']="0300b01abab7",
  ['0']="2090a1a99a2a191120",
  ['1']="1330505a 1a9a",
  ['2']="13112090a1a39526171aaa",
  ['3']="101090a1a39545 95a6a99a1a",
  ['4']="8a801717b7",
  ['5']="a010152495a6a99a2a19",
  ['6']="a2903012192a9aa9a6952516",
  ['7']="1210a03a",
  ['8']="2090a1a49525141120 2516192a9aa9a695",
  ['9']="182a8aa8a1902011142595a4",
  ['.']="191a", ['-']="1585", ['+']="0555a5 5159", ['/']="0aa0"
};

#define PROMPT_LABEL "DRIVE PASSWORD"

enum { GW = 64, GH = 48, PAD = 9 };
typedef struct {
  uint8_t alpha[GH][GW];
  int advance;
} Letter;

static int digit(char c) {
  return c <= '9' ? c-'0' : c-'a'+10;
}

/* Separable box filter on the small coverage mask, only on a cache miss. */
static void soften(uint8_t mask[GH][GW], int radius) {
  uint8_t tmp[GH][GW];
  int n = 2*radius+1;
  for (int y = 0; y < GH; y++) {
    int sum = 0;
    for (int x = -radius; x < GW; x++) {
      if (x+radius < GW) sum += mask[y][x+radius];
      if (x > radius) sum -= mask[y][x-radius-1];
      if (x >= 0) tmp[y][x] = sum/n;
    }
  }
  for (int x = 0; x < GW; x++) {
    int sum = 0;
    for (int y = -radius; y < GH; y++) {
      if (y+radius < GH) sum += tmp[y+radius][x];
      if (y > radius) sum -= tmp[y-radius-1][x];
      if (y >= 0) mask[y][x] = sum/n;
    }
  }
}

static void rasterize(Letter *g, int ch, bool large) {
  const int unit = large ? 27 : 18, height = large ? 26 : 15;
  int width = ch == 'I' ? 6 : ch == 'M' || ch == 'W' ? 15 :
              ch == '.' ? 2 : ch < 'A' || ch == 'J' ? 10 : 12;
  g->advance = (width*unit+5)/10 + (large ? 14 : 9);
  uint8_t mask[GH*4][GW*4] = {0};
  int rx = large ? 8 : 10, ry = large ? 4 : 6;
  int x = 0, y = 0;
  bool lift = true;
  for (const char *p = lettering[ch]; *p;) {
    if (*p == ' ') {
      p++;
      lift = true;
      continue;
    }
    int u = PAD*4 + (digit(*p++)*unit*4+5)/10;
    int v = PAD*4 + (digit(*p++)*height*4+5)/10;
    if (!lift) {
      int n = abs(u-x)+abs(v-y);
      for (int i = 0; i < n; i+=2) {
        int cx = x+(u-x)*i/n, cy = y+(v-y)*i/n;
        for (int j = -ry; j <= ry; j++) {
          int span = rx-abs(j)*abs(j)*rx/(ry*ry+5);
          memset(&mask[cy+j][cx-span], 1, 2*span+1);
        }
      }
    }
    x = u;
    y = v;
    lift = false;
  }
  for (int y = 0; y < GH; y++) {
    for (int x = 0; x < GW; x++) {
      unsigned sum = 0;
      for (int k = 0; k < 4; k++) {
        uint8_t *row = &mask[y*4+k][x*4];
        sum += row[0]+row[1]+row[2]+row[3];
      }
      g->alpha[y][x] = sum*15;
    }
  }
  uint8_t haze[GH][GW];
  memcpy(haze, g->alpha, sizeof(haze));
  soften(haze, 1);
  for (int y = 0; y < GH; y++)
    for (int x = 0; x < GW; x++)
      g->alpha[y][x] = (g->alpha[y][x]*2 + haze[y][x]*3)/5;
  soften(haze, 3);
  soften(haze, 3);
  for (int y = 0; y < GH; y++) {
    for (int x = 0; x < GW; x++) {
      unsigned value = g->alpha[y][x] + haze[y][x]* (large ? 7 : 2)/10;
      g->alpha[y][x] = value > 255 ? 255 : value;
    }
  }
}
