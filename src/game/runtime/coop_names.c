/* GT Mode co-op: the players' names over their cars in a shared race (gt4.ini coop_names). The race draw (race
   func_0033EAB8) hands over each picture's own camera, so a name sits as still over its car as the car itself is drawn,
   in the high frame rate's pictures between two steps too. The HUD then draws the names first (race func_0039F698), under
   everything else it has. The pictures of the names are the host's (src/hal/coop_names.cpp), through a TEX0 no GS format
   uses, as the race gauges' are (dial_hud.c). */
typedef unsigned char u8;
typedef unsigned long long u64;
extern int D_006184F0; /* GT4's widescreen option */
void func_0049CC48(void *);
void func_004A2808(int, float);
void func_004AA1D8(float, float, float, float);
void func_003AF6E0(float, float, float, float, float, float, float, float);
float func_00344798(char *, float); /* a car's place, t of a step back */
float func_003447F8(char *, float);
float func_00344828(char *, float);
extern char *gt4_coop_other(char *conductor, char *own, int i, int *id); /* coop.c */
extern u64 gt4_coop_name_tex0(int id, float *w, float *h, float *u, float *v); /* 0: not to be shown; its size in HUD units
    of height, and how much of the texture it is */
extern void gt4_wide_squeeze(float *v);
extern void gt4_dbg(const char *, ...);
extern int gt4_envflag(const char *);

#define MOST 8
#define ABOVE 1.55f /* metres over the car's own point, far away; just clear of a roof (the point is some 0.4 m off the */
#define CLOSE 1.15f /* road) close up, where half a metre more would be a good part of the screen; eased between these: */
#define EASE0 6.0f
#define EASE1 30.0f
#define NEAR 3.0f   /* metres from the eye: gone below this, all there at twice it */
#define FAR 260.0f  /* ... gone from here, fading from half of it */
#define F(p, o) (*(float *)((p) + (o)))

static struct Tag { int id; float x, y, w; } tags[MOST]; /* x, y: -1 to 1 over the picture, y up; w: metres away */
static int count;

/* the picture's projection and view (row vectors) and the car its camera rides, or 0: no names in this picture */
void gt4_coop_names_view(const float *p, const float *v, char *own, float t)
{
    static int said;
    char *car;
    int i, j, id;
    count = 0;
    if (!own) return;
    for (i = 1; (car = gt4_coop_other(*(char **)(own + 4), own, i, &id)) != 0; i++) {
        struct Tag a;
        float at[4], e[4], c[4], up;
        if (id < 0) continue;
        at[0] = func_00344798(car, t), at[1] = func_003447F8(car, t), at[2] = func_00344828(car, t);
        for (j = 0; j < 4; j++) e[j] = at[0] * v[j] + at[1] * v[4 + j] + at[2] * v[8 + j] + v[12 + j];
        for (j = 0; j < 4; j++) c[j] = e[0] * p[j] + e[1] * p[4 + j] + e[2] * p[8 + j] + e[3] * p[12 + j];
        up = (c[3] - EASE0) / (EASE1 - EASE0); /* (the view only turns and moves: up is its second row) */
        up = up < 0.0f ? 0.0f : up > 1.0f ? 1.0f : up;
        up = CLOSE + (ABOVE - CLOSE) * up * up * (3.0f - 2.0f * up);
        for (j = 0; j < 4; j++) e[j] += up * v[4 + j];
        for (j = 0; j < 4; j++) c[j] = e[0] * p[j] + e[1] * p[4 + j] + e[2] * p[8 + j] + e[3] * p[12 + j];
        a.id = id, a.w = c[3];
        if (!(a.w > NEAR && a.w < FAR)) continue;
        a.x = c[0] / a.w, a.y = c[1] / a.w;
        if (a.x < -1.1f || a.x > 1.1f || a.y < -1.1f || a.y > 1.1f || count == MOST) continue;
        for (j = count++; j > 0 && tags[j - 1].w > a.w; j--) tags[j] = tags[j - 1]; /* the nearest first */
        tags[j] = a;
    }
    if (count && gt4_envflag("GT4_COOP_LOG") && said++ % 600 == 0)
        gt4_dbg("co-op: %d names shown, the nearest car %d, %d m away at %d %d", count, tags[0].id, (int)tags[0].w,
                (int)(tags[0].x * 1000.0f), (int)(tags[0].y * 1000.0f));
}

static float least(float a, float b) { return a < b ? a : b; }

void gt4_coop_names_draw(char *display) /* RaceDisplay: its projection is at +0x70, scales then offsets */
{
    const float sx = F(display, 0x70), sy = F(display, 0x84), ox = F(display, 0xA0), oy = F(display, 0xA4);
    float box[MOST][4], k = 1.0f, wide;
    int i, j, n = count;
    count = 0;
    if (!n || sx == 0.0f || sy == 0.0f) return;
    gt4_wide_squeeze(&k); /* (ultrawide: the renderer puts the HUD into the middle by this) */
    wide = sy / sx * (D_006184F0 ? 9.0f / 16.0f : 3.0f / 4.0f); /* a unit of height in the HUD's units of width */
    if (wide < 0.0f) wide = -wide;
    for (i = 0; i < n; i++) {
        const struct Tag *a = &tags[i];
        float w, h, u, v, size, alpha, up = 0.0f;
        const u64 tex0 = gt4_coop_name_tex0(a->id, &w, &h, &u, &v);
        box[i][0] = box[i][1] = box[i][2] = box[i][3] = 0.0f;
        if (!tex0) continue;
        size = a->w < 20.0f ? 1.0f : 0.75f + 5.0f / a->w; /* a little smaller far away, and always to be read */
        w *= size * wide, h *= size;
        box[i][0] = (a->x / k - ox) / sx - w * 0.5f, box[i][1] = (a->y - oy) / sy - h;
        box[i][2] = box[i][0] + w, box[i][3] = box[i][1] + h;
        for (j = 0; j < i; j++) { /* over the nearer ones: lifted as far as it would cover them, and gently */
            const float in = least(box[i][2], box[j][2]) - (box[i][0] > box[j][0] ? box[i][0] : box[j][0]);
            const float lift = box[i][3] - up - box[j][1];
            if (in > 0.0f && lift > 0.0f && lift < 2.0f * h) up += lift * least(in / 12.0f, 1.0f);
        }
        box[i][1] -= up, box[i][3] -= up;
        alpha = least(1.0f, least((a->w - NEAR) / NEAR, (FAR - a->w) / (FAR * 0.5f)));
        {
            u64 r[5] = { tex0, 0x60, 0, 0, 5 }; /* TEX1: bilinear; CLAMP: clamped */
            func_0049CC48(r);
            func_004A2808(0x44, 0.0f);
        }
        func_004AA1D8(1.0f, 1.0f, 1.0f, alpha * 0.85f);
        func_003AF6E0(box[i][0], box[i][1], box[i][2], box[i][3], 0.0f, 0.0f, u, v);
    }
    func_004AA1D8(1.0f, 1.0f, 1.0f, 1.0f);
}
