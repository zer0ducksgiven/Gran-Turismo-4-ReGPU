/* The optional gauges of the chase view (gt4.ini race_gauge): in place of the bottom-right digital revs, gear
   and speed, one of four. RaceSimplePanel__render_main asks here first. The pictures come from the host
   (src/hal/dial_art.cpp) at its own resolution, through a TEX0 no GS format uses, and are drawn as the game's own HUD is:
   in the same place in the picture's order, with the panel's fade and the widescreen shift. */
typedef unsigned int u32;
typedef unsigned char u8;
typedef unsigned long long u64;
extern char RaceSimplePanel__vtable[];
extern struct DialName { float limit, top, low; const char *name; } D_006A3D38[]; /* 4000 to 10000 by 1000, 12000, 18000 */
extern int PDISTD__UNIT_MANAGER;
int gt4_dial_style(void);
float gt4_dial_px(void);
int func_003AFD78(int x, int w, int align);
void func_0049CC48(void *);
void func_0049FAC8(void *, void *points, int, void *colours, void *uvs, int, u8);
void *func_004A5B70(int);
void func_004A2808(int, float);
void func_004AA1D8(float, float, float, float);
void func_003AF6E0(float, float, float, float, float, float, float, float);

enum { FACE, LIT, SPRITES };
static struct Panel { char *panel; int scale, red, frame, speed, last; } panels[4];
static struct Panel *of(char *panel) {
    static int next;
    int i;
    for (i = 0; i < 4; i++)
        if (panels[i].panel == panel) return &panels[i];
    i = next++ & 3;
    panels[i].panel = panel, panels[i].scale = 4, panels[i].red = 0;
    return &panels[i];
}
/* whether the speed unit (Options, Units) is another than when this panel last asked: the panels pick their
   km/h or mph picture once, and kept it after a change while the numbers followed */
int gt4_unit_changed(void *panel) {
    static struct { void *panel; int unit; } seen[8];
    static int next;
    int i;
    for (i = 0; i < 8; i++)
        if (seen[i].panel == panel) {
            if (seen[i].unit == PDISTD__UNIT_MANAGER) return 0;
            seen[i].unit = PDISTD__UNIT_MANAGER;
            return 1;
        }
    i = next++ & 7;
    seen[i].panel = panel, seen[i].unit = PDISTD__UNIT_MANAGER;
    return 1;
}
void gt4_dial_scale(char *panel, float scale, float value) {
    struct Panel *p;
    if (!gt4_dial_style()) return;
    p = of(panel);
    for (p->scale = 0; p->scale < 8 && value > D_006A3D38[p->scale].limit; p->scale++) ;
}
void gt4_dial_redzone(char *panel, int rpm) {
    if (gt4_dial_style()) of(panel)->red = rpm;
}

/* sine and cosine of an angle in degrees, -360 to 720 */
static float sine(float d) {
    float x, q;
    while (d > 180) d -= 360;
    while (d < -180) d += 360;
    if (d > 90) d = 180 - d;
    if (d < -90) d = -180 - d;
    x = d * 0.017453293f, q = x * x;
    return x * (1 - q / 6 * (1 - q / 20 * (1 - q / 42 * (1 - q / 72))));
}
static u64 tex0(int what, int style, int scale, int red) {
    return (u64)(what | style << 3 | scale << 5 | (PDISTD__UNIT_MANAGER == 1) << 9 | 0x3F << 20) | (u64)(10 | 9 << 4 | 1 << 8) << 26 | (u64)(red / 50 & 0x3FFF) << 37;
}
static void bind(u64 t) {
    u64 r[5] = { t, 0x60, 0, 0, 5 }; /* TEX1: bilinear; CLAMP: clamped */
    func_0049CC48(r);
    func_004A2808(0x44, 0.0f);
}
/* a triangle strip of n points, n a multiple of 4: x, y, u, v each */
static void strip(const float (*p)[4], int n) {
    float *v = func_004A5B70((n * 20 + 15) / 16), *uv = v + n * 3;
    int i;
    for (i = 0; i < n; i++)
        v[i * 3] = p[i][0], v[i * 3 + 1] = p[i][1], v[i * 3 + 2] = 0, uv[i * 2] = p[i][2], uv[i * 2 + 1] = p[i][3];
    func_0049FAC8((void *)0x70002000, v, 0, 0, uv, n, 0);
}

static const float kTop[9] = { 4000, 5000, 6000, 7000, 8000, 9000, 10000, 12000, 18000 }; /* the dials' ends */
/* the gauges' places: src/hal/dial_art.cpp has the same */
static const struct Style { float cx, cy, x0, y0, x1, y1, a0, sweep; int segs; float r0, r1, tail, tip, gear_x, gear_y, gear_h, sug_x, sug_y, sug_h, spd_x, spd_y, spd_h; int right; float gap; /* 0: 1.8, and a narrow 1 */ float ink[3], gear[3]; }
styles[4] = {
    { 562, 404, -56, -56, 56, 50, 150, 240, 40, 45, 53.2f, 0, 0, 0, -2, 28, 20, 7, 10, 8.5f, 39, 15, 1, 0, { 0.651f, 0.722f, 0.925f }, { 0.651f, 0.722f, 0.925f } },
    { 530, 449, -86, -86, 86, 8, 183, 174, 48, 58, 72, 0, 0, -48.5f, -11.5f, 17, 0, -43, 11, 35, -18, 28, 1, 2.35f, { 0.95f, 0.63f, 0.23f }, { 0.914f, 0.882f, 0.796f } },
    { 552, 392, -90, -64, 64, 64, 140, 260, 0, 0, 0, -16, 51, -73, 45, 15, -73, 20, 11, 16, 26, 11, 1, 5.99f, { 0.914f, 0.882f, 0.796f }, { 0.914f, 0.882f, 0.796f } },
    { 580, 414, -74, -38, 38, 38, 135, 270, 999, 29.4f, 34.9f, 27, 37, 0, 0, 31, 21, 9, 10, -43, 11, 24, 1, 0, { 0.651f, 0.722f, 0.925f }, { 0.816f, 0.808f, 0.878f } },
};
/* a picture is 1024 x 512 texels, gt4_dial_px() of them a unit */
#define SW (1024 / px)
#define SH (512 / px)
static float px;
static void sprite(float cx, float cy, float half, float u, float v) { /* a sprite 2 * half square round (u, v) */
    func_003AF6E0(cx - half, cy - half, cx + half, cy + half, (u - half) / SW, (v - half) / SH, (u + half) / SW, (v + half) / SH);
}
static float mono; /* the space between characters all 12 wide, or 0 */
static float glyph_w(int g) { return g == 1 && !mono ? 6.0f : 12.0f; }
static int glyph_of(int c) { return c >= '0' && c <= '9' ? c - '0' : c == 'R' ? 10 : c == 'N' ? 11 : -1; }
/* text of the HUD's numerals, h high, its middle (or its right edge) at x */
static void text(const char *s, float x, float y, float h, int right) {
    const float gap = mono ? mono : 1.8f;
    float sy = h / 16, sx = sy * 0.97f, w = -gap;
    const char *c;
    int g;
    for (c = s; *c; c++)
        if ((g = glyph_of(*c)) >= 0) w += glyph_w(g) + gap;
    x -= right ? w * sx : w * sx / 2;
    for (c = s; *c; c++) {
        if ((g = glyph_of(*c)) < 0) continue;
        func_003AF6E0(x - 2 * sx, y - h / 2 - 2 * sy, x + (glyph_w(g) + 2) * sx, y + h / 2 + 2 * sy,
                      g * 17 / SW, 24 / SH, (g * 17 + glyph_w(g) + 4) / SW, 44 / SH);
        x += (glyph_w(g) + gap) * sx;
    }
}

int gt4_dial_draw(char *p, int frame) {
    const struct Style *s;
    struct Panel *st;
    const int k = gt4_dial_style() - 1;
    int i, n, gear;
    float alpha, cx, cy, revs, a, sn, cs, pts[64][4];
    char buf[4];
    if (k < 0 || *(void **)(p + 0x14) != (void *)RaceSimplePanel__vtable || *(u8 *)(p + 0x388) || *(u8 *)(p + 0x18)) return 0;
    s = &styles[k];
    st = of(p);
    st->frame++;
    px = gt4_dial_px(), mono = s->gap;
    alpha = *(float *)(p + 0xC);
    /* (the designs are laid out on the game's own 320, 464 panel, 640 wide) */
    cx = s->cx - 640 + func_003AFD78(func_003AFD78(*(short *)(p + 4), *(short *)(p + 8), *(u8 *)(p + 1)) + *(short *)(p + 8), 0, 0xD);
    cy = s->cy - 464 + func_003AFD78(*(short *)(p + 6), *(short *)(p + 10), *(u8 *)(p + 2)) + *(short *)(p + 10);
    revs = *(float *)(p + 0x118) / kTop[st->scale];
    revs = revs < 0 ? 0 : revs > 1 ? 1 : revs;

    func_004AA1D8(1.0f, 1.0f, 1.0f, alpha);
    bind(tex0(FACE, k, st->scale, st->red));
    func_003AF6E0(cx + s->x0, cy + s->y0, cx + s->x1, cy + s->y1, 0, 0, (s->x1 - s->x0) / SW, (s->y1 - s->y0) / SH);
    /* the ribbon's lit segments: its lit picture, cut off in the gap after the last of them */
    n = (int)(revs * s->segs + 0.5f);
    if (n > 0) {
        bind(tex0(LIT, k, st->scale, st->red));
        for (i = 0; i < 32; i++) {
            a = s->a0 + s->sweep * n / s->segs * i / 31;
            sn = sine(a), cs = sine(a + 90);
            pts[i * 2][0] = cs * s->r0, pts[i * 2][1] = sn * s->r0;
            pts[i * 2 + 1][0] = cs * s->r1, pts[i * 2 + 1][1] = sn * s->r1;
        }
        for (i = 0; i < 64; i++) {
            pts[i][2] = (pts[i][0] - s->x0) / SW, pts[i][3] = (pts[i][1] - s->y0) / SH;
            pts[i][0] += cx, pts[i][1] += cy;
        }
        strip(pts, 64);
    }

    bind(tex0(SPRITES, k, 0, 0));
    if ((k == 0 || k == 3) && *(float *)(p + 0x1F0) > 0) { /* the shift lamp */
        a = *(float *)(p + 0x1F0);
        func_004AA1D8(1.0f, 1.0f, 1.0f, alpha * (a > 1 ? 1 : a));
        sprite(cx, cy - 23, 5, 128, 11);
    }
    if (st->frame & 1) { /* (the digital meter's own steadying: the greater of the last two readings, every other frame) */
        i = *(short *)(p + 0x7A);
        st->last = st->speed, st->speed = i < 0 ? -i : i;
    }
    i = st->last > st->speed ? st->last : st->speed;
    buf[0] = (char)('0' + i / 100 % 10), buf[1] = (char)('0' + i / 10 % 10), buf[2] = (char)('0' + i % 10), buf[3] = 0;
    func_004AA1D8(s->ink[0], s->ink[1], s->ink[2], alpha);
    text(i >= 100 ? buf : i >= 10 ? buf + 1 : buf + 2, cx + s->spd_x, cy + s->spd_y, s->spd_h, s->right);

    gear = *(signed char *)(p + 0x178);
    buf[0] = (char)(gear ? gear + '0' : 'R'), buf[1] = 0;
    /* half as bright while no gear is engaged (a shift, the handbrake), as RaceShiftPositionDisplay draws it (its +0x57) */
    func_004AA1D8(s->gear[0], s->gear[1], s->gear[2], *(u8 *)(p + 0x17B) ? alpha : alpha * 0.5f);
    text(buf, cx + s->gear_x, cy + s->gear_y, s->gear_h, 0);
    if (*(u8 *)(p + 0x17C)) { /* the suggested gear, blinking and fading as the game has it */
        a = alpha * *(float *)(p + 0x17C + 0x38);
        if (*(u8 *)(p + 0x17C + 0x57)) a *= *(float *)(p + 0x17C + 0x18);
        buf[0] = (char)(*(signed char *)(p + 0x17C + 0x55) + '0');
        func_004AA1D8(0.941f, 0.165f, 0.133f, a);
        if (a > 0) text(buf, cx + s->sug_x, cy + s->sug_y, s->sug_h, 0);
    }

    if (!s->tip) return 1; /* (no needle: the bar is the reading) */
    func_004AA1D8(1.0f, 1.0f, 1.0f, alpha);
    a = s->a0 + s->sweep * revs;
    sn = sine(a), cs = sine(a + 90);
    for (i = 0; i < 4; i++) {
        const float x = i & 1 ? s->tip + 4 : s->tail - 4, y = i & 2 ? 6 : -6;
        pts[i][0] = cx + cs * x - sn * y, pts[i][1] = cy + sn * x + cs * y;
        pts[i][2] = (x - s->tail + 4) / SW, pts[i][3] = (y + 6) / SH;
    }
    strip(pts, 4);
    if (k == 2) sprite(cx, cy, 10, 104, 11);
    return 1;
}
