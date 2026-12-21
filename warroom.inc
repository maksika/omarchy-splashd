#include "coast.inc"

typedef struct { int x, y; } Point;
static const int screens[][2] = {{52,488},{520,1400},{1432,1868}};
static const Color amber = {255,177,76}, blue = {50,128,255};

static Point project(int board, double lon, double lat) {
  if (board == 0) return (Point){270+(lon+100)*5.7,408-(lat-40)*8};
  if (board == 1) return (Point){960+lon*2.68,559-lat*4.9};
  double a = (lon-8)*M_PI/180, r = (90-lat)*6;
  return (Point){1650+r*sin(a),405+r*cos(a)};
}

static bool inside(int board, Point a) {
  return a.x > screens[board][0]+6 && a.x < screens[board][1]-6 &&
         a.y > 104 && a.y < 632;
}

static void wheel(Page *p) {
  for (int i = 0; i < 12; i++) {
    double a = i*M_PI/6;
    for (int r = 0; r < 400; r += 4) {
      int x = 1650+r*cos(a), y = 405+r*sin(a);
      if (!inside(2,(Point){x,y})) break;
      vector(p,x,y,1650+(r+4)*cos(a),405+(r+4)*sin(a),blue,1);
    }
  }
  for (int r = 90; r < 300; r += 90) {
    Point last = {1650+r,405};
    for (int i = 1; i <= 180; i++) {
      double a = i*M_PI/90;
      Point q = {1650+r*cos(a),405+r*sin(a)};
      if (inside(2,last) && inside(2,q)) vector(p,last.x,last.y,q.x,q.y,blue,1);
      last = q;
    }
  }
}

/* Tint the core and halo once per pen, not per pixel. The profile
 * samples every quarter pixel across a three-pixel vector stroke. */
typedef struct { uint32_t color[32]; } Pen;

static Pen pen(Color core, Color halo) {
  static const uint8_t profile[] = {
    255,255,255,255,252,204,145,94,66,53,45,38,33,29,25,22,
    19,16,14,12,10,8,7,6,5,4,3,3,2,2,1,1
  };
  Pen beam;
  for (int i = 0; i < 32; i++) beam.color[i] = light(i < 7 ? core : halo,profile[i]);
  return beam;
}

static void phosphor(Page *p, Point a, Point b, const Pen *beam, int scale) {
  int dx = b.x-a.x, dy = b.y-a.y;
  bool steep = abs(dy) > abs(dx);
  int n = steep ? abs(dy) : abs(dx);
  if (!n) return;
  int step = (steep ? dy : dx) < 0 ? -1 : 1;
  int slope = (steep ? dx : dy)*256/n;
  scale /= sqrt(1+slope*slope/65536.);
  int x = steep ? a.y : a.x, y = (steep ? a.x : a.y)*256;
  /* Endpoints are inside the map aperture. Even the widest skirt is
   * well inside the dirty rows and the edge of the design surface. */
  for (int i = 0; i < n; i++, x += step, y += slope) {
    int j = y/256, d = (j*256-y)*scale;
    for (int k = -9; k <= 9; k++) {
      unsigned index = (abs(d+k*scale*256)+8192)>>14;
      if (index >= 32) continue;
      uint32_t *pixel = steep ? &p->rows[x][j+k] : &p->rows[j+k][x];
      *pixel = add(*pixel,beam->color[index]);
    }
  }
}

static void atlas(Page *p, int board, int ms) {
  const Color hues[] = {{38,165,255},{255,70,34},{65,238,133}};
  Pen pens[3];
  for (int i = 0; i < 3; i++) pens[i] = pen(hues[i],hues[i]);
  Point prev = {0};
  int lon = 0, lat = 0;
  for (unsigned i = 0; i < sizeof(coast);) {
    bool join = true;
    if (coast[i] == 128) {
      unsigned head = coast[i+1];
      join = head & 32;
      lon = coast[i+2]+(head&7)*256-720;
      lat = coast[i+3]+((head>>3)&3)*256-360;
      i += 4;
    } else {
      lon += (int8_t)coast[i++];
      lat += (int8_t)coast[i++];
    }
    Point q = project(board,lon*.25,lat*.25);
    int age = ms-(int)(i*1530/sizeof(coast));
    if (age < 0) break;
    if (join && inside(board,prev) && inside(board,q)) {
      int hue = lon < -120 ? 0 : lat > 120 && lon > 120 ? 1 : 2;
      phosphor(p,prev,q,&pens[hue],278); /* 2.75 px */
      if (age < 8) flare(p,q.x,q.y,3,3,9,p->hot,hues[hue]);
    }
    prev = q;
  }
}

/* City pairs for the exhibition games. Longitudes and latitudes rounded. */
static const int16_t cities[][2] = {
  {-122,38},{-74,41},{-87,42},{-99,19},{-46,-23},{-58,-35},{-21,64},{-1,51},
  {12,56},{2,49},{31,30},{18,-34},{37,-1},{73,19},{104,1},{140,36},{151,-34},
  {127,38},{-123,49},{-105,40},{-96,33},{-80,26},{-112,33},{-71,42},{-3,40},{4,52}
};

static Point city(int board, unsigned i) {
  i %= sizeof(cities)/sizeof(*cities);
  return project(board,cities[i][0],cities[i][1]);
}

static void routes_between(Page *p, int board, int clock, int count, unsigned seed, int heat) {
  for (int i = 0; i < 26; i++) {
    Point a = city(board,i);
    if (inside(board,a)) flare(p,a.x-1,a.y-1,3,3,6,i%3 ? p->hot : amber,blue);
  }
  if (clock < 0) return;
  Pen track = pen(p->hot,blue);
  for (int i = 0; i < count; i++) {
    unsigned z = noise(seed+i);
    unsigned end = board == 1 && i%3 == 0 ? 13+z%5 : (z>>12)%26;
    Point a = city(board,z%26), b = city(board,end);
    if (board == 2 && i%5 == 0) {
      a = city(board,6+z%4);
      b = city(board,i%2 ? 15 : 18);
    }
    if (!inside(board,a) || !inside(board,b) || abs(a.x-b.x) < 42) continue;
    int t = (clock-(int)(z%850))%2200;
    if (t < 0) continue;
    int height = 70+z%221;
    int top = (a.y < b.y ? a.y : b.y)-116;
    if (height > top) height = top;
    /* Dash in screen pixels rather than fractions of a parabola.
     * Short chords follow the arc through its apex without closing
     * up the dark intervals there. */
    double dx = b.x-a.x, dy = b.y-a.y, u = 0;
    Point prev = a;
    for (int j = 0; u < 1; j++) {
      int age = t-(int)(950*u);
      if (age < 0) break;
      double slope = dy-4*height*(1-2*u);
      u = fmin(1,u+4.5/sqrt(dx*dx+slope*slope));
      Point q = {a.x+dx*u,a.y+dy*u-4*height*u*(1-u)};
      if (age <= 1250 && j%5 < 3) phosphor(p,prev,q,&track,256);
      if (950*u > t) flare(p,q.x-1,q.y-1,3,3,9,p->hot,blue);
      prev = q;
    }
    if (heat && t > 920 && t < 1800) {
      int r = heat*(1800-t)/880;
      for (int y = -r; y <= r; y++) {
        for (int x = -r; x <= r; x++) {
          int d = x*x+y*y;
          if (d >= r*r || !inside(board,(Point){b.x+x,b.y+y})) continue;
          uint32_t *px = &p->rows[b.y+y][b.x+x];
          *px = add(*px,light(p->hot,d < r*r/5 ? 255 : falloff[4095*(d-r*r/5)/(r*r)]));
        }
      }
    }
  }
}

static void match(Page *p, int moves, unsigned seed) {
  /* Rotate or reflect a drawn game. No prefix has a winning line. */
  static const int order[] = {0,4,8,1,7,6,2,5,3};
  solid(p,524,99,872,607,0x0b1939);
  for (int i = -1; i <= 1; i += 2) {
    int x = 960+i*87, y = 403+i*87;
    vector(p,x,144,x,662,p->ink,10);
    vector(p,701,y,1219,y,p->ink,10);
  }
  for (int i = 0; i < moves && i < 9; i++) {
    int dx = order[i]%3-1, dy = order[i]/3-1;
    int x = 960+(seed&1 ? -174 : 174)*(seed&2 ? dy : dx);
    int y = 403+(seed&4 ? -174 : 174)*(seed&2 ? dx : dy);
    if (i%2) {
      for (int j = -71; j <= 71; j++) {
        for (int k = -71; k <= 71; k++) {
          int d = j*j+k*k;
          if (d > 47*47 && d < 71*71) {
            double a = d < 48*48 || d > 70*70 ? 12-fabs(sqrt(d)-59) : 1;
            p->rows[y+j][x+k] = add(0x0b1939,light(p->ink,255*a));
          }
        }
      }
    } else {
      for (int j = -67; j <= 67; j++)
        for (int k = -67; k <= 67; k++)
          if (abs(abs(j)-abs(k)) <= 16 && abs(j)+abs(k) < 119)
            p->rows[y+j][x+k] = pack_xrgb(p->ink);
    }
  }
}

static void place_name(Page *p, int x, int y, const char *name, Color c) {
  solid(p,x-5,y-5,11*strlen(name)+8,24,0x020615);
  legend(p,x,y,name,11,13,2,c);
}

static void warroom(Page *p, Scene f, unsigned seed) {
  int ms = f.ms;
  bool play = f.stage == ASK, busy = f.stage == WAIT;
  int t = f.stage == WAKE ? ms : 5000;
  for (int i = 0; i < 3; i++) {
    if (i == 1 && p->spans[1].right) continue;
    if (i != 1 && p->spans[0].left) continue;
    int x = screens[i][0], w = screens[i][1]-x;
    int age = t-155-abs(i-1)*190;
    if (age < 0) continue;
    solid(p,x,95,w,615,0x020615);
    for (int j = 0; j < 2; j++) {
      flare(p,x,94+j*615,w,3,14,p->hot,blue);
      flare(p,x-1+j*w,94,3,618,14,p->hot,blue);
    }
    if (f.stage == FLASH) continue;
    if (f.stage == WIPE) {
      solid(p,x,95,w,615,pack_xrgb(p->hot));
    } else if (play && i == 1) {
      match(p,f.sleep ? 9 : ms/480+1,seed);
    } else {
      if (i == 2) wheel(p);
      atlas(p,i,age-80);
      if (age > 1560) {
        int count = busy ? 16+ms/10 : play ? 12 : 43;
        if (count > 108) count = 108;
        int clock = busy ? ms+350 : play ? ms-6000 : t-2050;
        routes_between(p,i,clock,count,seed,busy ? (ms < 800 ? ms/16 : 50) : 0);
        if (i == 0) {
          /* Squares and triangles are the two sides of the tournament. */
          for (int j = 0; j < 26; j++) {
            Point q = city(0,j);
            if (!inside(0,q)) continue;
            int x = q.x, y = q.y;
            if (j%2) {
              vector(p,x-6,y+5,x,y-6,p->ink,2);
              vector(p,x+6,y+5,x,y-6,p->ink,2);
              vector(p,x-6,y+5,x+6,y+5,p->ink,2);
            } else {
              flare(p,x-4,y-4,9,9,9,blue,blue);
            }
          }
          place_name(p,163,314,"VANCOUVER",p->ink);
          place_name(p,377,469,"NEW YORK",p->ink);
          place_name(p,184,433,"DENVER",p->hot);
          place_name(p,310,364,"CHICAGO",p->hot);
          legend(p,84,658,"NORD / 01",17,22,2,p->ink);
        } else if (i == 1) {
          legend(p,busy ? 771 : 757,654,busy ? "OPENING DRIVE" : "SHALL WE BOOT?",29,34,2,p->hot);
        } else legend(p,1465,658,"POLAR / 02",17,22,2,p->ink);
      }
    }
    for (int j = 0; j < w/95; j++) {
      int u = x+38+j*95;
      char readout[5];
      snprintf(readout,sizeof(readout),"%04u",noise(seed+u)%10000);
      legend(p,u,759,readout,10,15,1,amber);
      for (int k = 0; k < 3; k++)
        flare(p,u+14*k,741,11,4,7,k == 1 ? amber : p->ink,blue);
    }
  }
  if (f.stage == FLASH) legend(p,657,382,"PASSWORD REJECTED",36,49,3,p->hot);
  if (busy && ms > 560) {
    double a = clampd((ms-560)/1000.,0,.5);
    for (int y = 98; y < 707; y++) {
      uint32_t glow = light((Color){54,141,254},365*a);
      for (int x = 523; x < 1398; x++) p->rows[y][x] = add(p->rows[y][x],glow);
    }
  }
}

static void warroom_damage(Page *p, Scene old, Scene f) {
  if (f.stage != ASK || old.ms == f.ms || old.blink != f.blink) return;
  p->top = 76;
  p->bottom = 730;
  if (old.ms < 6000 && f.ms < 6000) {
    /* A new move changes only the centre screen. */
    p->spans[0] = (Span){504,1416};
  } else if (old.ms >= 3840 && f.ms >= 3840) {
    /* Once the ninth mark lands only the two maps animate. */
    p->spans[0] = (Span){0,504};
    p->spans[1] = (Span){1416,TW};
  }
}
