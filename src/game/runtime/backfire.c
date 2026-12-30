/* Z-tune's exhaust flames (feature "backfires", docs/BACKFIRE.md).
 *
 * GT4 has one flame model, shown for 0.1 to 0.2 s at each exhaust pipe when an emitter (RaceEntryCar +0x2890) starts:
 * func_003D6D30 decides when, func_00452AC8 draws it and, in a second pass, its light on the road. The when and the sound stay
 * GT4's. With the feature on, each start becomes a burst of flames of the car's own kind: which pictures, how many, how long,
 * how far, in what colours, drawn here in GT4's place as quads that face the eye, with pictures from src/hal/backfire.cpp.
 * Nothing here touches the game's own random numbers or the car, so races and replays run as they did. */
#include "../include/vspec.h"
#include "../include/grid_ext.h"

typedef unsigned char u8;
typedef int s32;
typedef unsigned int u32;
typedef long long s64;
typedef unsigned long long u64;

void gt4_dbg(const char *, ...);
int gt4_envint(const char *name);
int gt4_backfire_kind(const char *label, const char *layout, int race, int turbo, int level, unsigned *seed); /* src/hal/backfire.cpp */

void gt4_backfire_prepare(void); /* the pictures, ahead of the first flame */

void func_0049CC48(void *);
void func_0049FAC8(void *, void *points, int, void *colours, void *uvs, int, u8);
void *func_004A5B70(int);
void func_004A1638(int);
void func_004A2808(int, float);
void func_004A2980(u32);
void func_004A29A8(int);
void func_004AB040(int);
void func_004A53F8(void);
void func_004A5400(void);
void func_004A7454(void);
void func_004A7844(float, float, float);
void func_004A79B0(float);
void func_004A7988(float);
void func_004A79D8(float);
void func_004A7AA8(float *, const float *);
void func_004595C8(void *state, float t);
void func_00459610(void *state, float t);
void func_00452418(float, float);
void func_00452480(void *);
const char *func_00443E60(void *database, s64 id);
const char *func_00446138(void *setup);
s32 func_00448820(s64 id, void *info);
int SPEC_DATABASE__DatabaseStorage__IsExistID(void *database, s64 id);
s32 SPEC_DATABASE__DatabaseStorage__getRow(void *database, s64 id, s32 to);
extern char g_bf_database[] __asm__("_D_006235A8");
extern char g_bf_state[] __asm__("_D_00682F98"); /* the race cars' state table: an emitter's first word */

static float root(float x) { return x > 0 ? __builtin_sqrtf(x) : 0; }

enum { kPop, kCrackle, kFireball, kSpear, kAntilag, kRotary, kFlash, kBlue, kSix, kKinds, kLick = kKinds };
enum { BALL, JET, FLASH, SMOKE, SPARK };
enum { WARM, COOL, LILAC };
enum { kAll = 255, kBursts = 72, kCars = GT4_GRID_MAX + 8, kPipes = 8, kHits = 12 };

typedef struct {
    float start, life, reach, r0, r1, bright, roll; /* seconds, metres; a jet's r0 and r1 are its half width and its length */
    u8 type, palette, cell, pipe;
} Burst;
typedef struct {
    char *emitter;
    s64 id;
    s32 source, kind, count;
    float size, age, dt, level;
    float pos[3], vel[3];
    int moved, turn, race;
    u32 trait, rng;
    float since;
    /* when it backfires beyond GT4's own times (react) */
    s32 gear, pending, light, why; /* pending: 1 with the sound, 2 without */
    float pedal, wait, rest, coast, next, held, lift, strength, often;
    s32 tuned; /* engine parts fitted */
    struct { float at, power; s32 kind; } hit[kHits]; /* the flashes, for their bangs */
    s32 hits, heard;
    Burst b[kBursts];
} Car;
static Car cars[kCars];
static int cursor;

static int on(void)
{
    static int v = -1;
    if (v < 0) v = gt4_vspec_feature("backfires") != 0;
    return v;
}

static Car *find(char *emitter, int make)
{
    int i;
    for (i = 0; i < kCars; i++)
        if (cars[i].emitter == emitter) return &cars[i];
    if (!make) return 0;
    i = cursor, cursor = (cursor + 1) % kCars;
    __builtin_memset(&cars[i], 0, sizeof cars[i]);
    cars[i].emitter = emitter;
    cars[i].kind = -1;
    cars[i].rng = (u32)(unsigned long)emitter | 1;
    return &cars[i];
}

static float rnd(Car *c, float a, float b)
{
    c->rng ^= c->rng << 13, c->rng ^= c->rng >> 17, c->rng ^= c->rng << 5;
    return a + (b - a) * ((float)(c->rng & 0xFFFF) / 65535.0f);
}
static int chance(Car *c, float p) { return rnd(c, 0, 1) < p; }

static void add(Car *c, int type, int palette, int pipe, float start, float life, float reach, float r0, float r1, float bright)
{
    Burst *b;
    if (c->count >= kBursts) return;
    b = &c->b[c->count++];
    b->type = (u8)type, b->palette = (u8)palette, b->pipe = (u8)pipe;
    b->start = start, b->life = life, b->reach = reach * c->size, b->r0 = r0 * c->size, b->r1 = r1 * c->size, b->bright = bright;
    b->roll = rnd(c, 0, 6.28f), b->cell = (u8)(rnd(c, 0, 3.99f));
}
static void sparks(Car *c, int pipe, float at, int n)
{
    while (n-- > 0) add(c, SPARK, WARM, pipe, at, rnd(c, 0.12f, 0.3f), rnd(c, 1.2f, 2.8f), 0.012f, 0.09f, 1.6f);
}

/* the car's own kind most of the time, now and then a near one, as no car does the same thing twice */
static int choose(Car *c)
{
    static const u8 near[kKinds][3] = {
        { kPop, kPop, kCrackle }, { kPop, kCrackle, kBlue }, { kPop, kFlash, kCrackle }, { kBlue, kCrackle, kFireball },
        { kFlash, kFireball, kPop }, { kFireball, kFlash, kRotary }, { kFireball, kAntilag, kSpear }, { kSpear, kPop, kCrackle },
        { kFireball, kCrackle, kSix } };
    const int force = gt4_envint("GT4_BACKFIRE_KIND") - 1; /* (a test switch: 1 to 9, 10 each in turn) */
    if (force == kKinds) return c->turn++ % kKinds;
    if (force >= 0 && force < kKinds) return force;
    {
        const int kind = chance(c, 0.72f) ? c->kind : near[c->kind][(int)rnd(c, 0, 2.99f)];
        return kind == kFlash && !c->race ? kFireball : kind; /* (the great flash is a race car's, however tuned a road car is) */
    }
}

/* How many of all the backfires there could be are let through, GT4's own among them, by size (the user's wish: the small
 * ones often, the big loud ones rarely). */
static int let(Car *c, int kind)
{
    static const float share[kKinds + 1] = { /* pop */ 0.4f, /* crackle */ 0.4f, /* fireball */ 0.25f, /* spear */ 0.4f,
        /* anti-lag */ 0.25f, /* rotary */ 0.25f, /* flash */ 0.25f, /* blue */ 0.4f, /* six */ 0.25f, /* lick */ 0.6f };
    return gt4_envint("GT4_BACKFIRE_EVERY") > 0 || chance(c, share[kind]);
}

static void fire(Car *c, int kind)
{
    const float own = 0.85f + 0.3f * (float)(c->trait & 255) / 255; /* this car's size */
    const int hue = c->trait >> 8 & 3;                                    /* and its leaning to a colour */
    float t = 0;
    int i, n, p;
    c->count = 0, c->age = 0, c->hits = c->heard = 0;
    c->size = own * rnd(c, 0.7f, 1.3f) * (0.75f + 0.45f * c->level);
    if (c->size > 1.2f) c->size = 1.2f;
    switch (kind) {
    case kPop:
        for (i = 0, n = chance(c, 0.4f) ? 2 : 1; i < n; i++, t += rnd(c, 0.08f, 0.17f)) {
            p = i ? (int)rnd(c, 0, 3.99f) : kAll;
            add(c, FLASH, hue ? COOL : LILAC, p, t, 0.055f, 0.06f, 0.10f, 0.17f, i ? 0.8f : 1.2f);
            add(c, BALL, WARM, p, t + 0.012f, rnd(c, 0.07f, 0.12f), 0.28f, 0.07f, 0.2f, i ? 0.6f : 0.9f);
        }
        if (chance(c, 0.4f)) add(c, SMOKE, 0, kAll, 0.05f, 0.45f, 0.35f, 0.1f, 0.34f, 0.16f);
        break;
    case kLick: /* a weak or a slowing engine's: small and faint */
        for (i = 0, n = (int)rnd(c, 1, 3.6f); i < n; i++, t += rnd(c, 0.05f, 0.12f)) {
            p = n > 1 ? (int)rnd(c, 0, 3.99f) : kAll;
            add(c, FLASH, WARM, p, t, 0.05f, 0.05f, 0.06f, 0.12f, 0.8f);
            if (chance(c, 0.5f)) add(c, JET, WARM, p, t, rnd(c, 0.05f, 0.07f), 0, 0.06f, rnd(c, 0.2f, 0.32f), 0.85f);
            else add(c, BALL, WARM, p, t, rnd(c, 0.05f, 0.08f), 0.15f, 0.05f, rnd(c, 0.11f, 0.16f), 0.8f);
        }
        break;
    case kCrackle:
        for (i = 0, n = (int)rnd(c, 3, 6.99f); i < n; i++, t += rnd(c, 0.04f, 0.1f)) {
            p = (int)rnd(c, 0, 3.99f);
            add(c, FLASH, i & 1 && hue == 0 ? LILAC : WARM, p, t, 0.05f, 0.05f, 0.09f, 0.18f, 1.2f);
            add(c, BALL, WARM, p, t, rnd(c, 0.06f, 0.11f), rnd(c, 0.2f, 0.45f), 0.06f, rnd(c, 0.14f, 0.26f), 1.0f);
            if (chance(c, 0.5f)) sparks(c, p, t, 2);
        }
        break;
    /* The rest keep to the crackle's measure (the user's pick, on the Z-tune 350Z): quick flashes of 0.05 to 0.1 s, one or a
     * string of them, none held: fire that stays is for a car standing on its revs. Colour, number, beat and shape differ. */
    case kFireball:
        for (i = 0, n = (int)rnd(c, 1, 3.99f); i < n; i++, t += rnd(c, 0.06f, 0.12f)) {
            add(c, FLASH, WARM, kAll, t, 0.05f, 0.05f, 0.09f, 0.18f, 1.2f);
            add(c, BALL, WARM, kAll, t, rnd(c, 0.07f, 0.11f), rnd(c, 0.2f, 0.4f), 0.07f, i ? rnd(c, 0.14f, 0.22f) : rnd(c, 0.2f, 0.28f), 1.0f);
        }
        if (chance(c, 0.4f)) add(c, SMOKE, 0, kAll, t, 0.4f, 0.35f, 0.1f, 0.34f, 0.15f);
        break;
    case kSpear:
        for (i = 0, n = (int)rnd(c, 1, 3.99f); i < n; i++, t += rnd(c, 0.06f, 0.12f)) {
            const int warm = chance(c, 0.4f);
            add(c, FLASH, warm ? WARM : LILAC, kAll, t, 0.05f, 0.05f, 0.08f, 0.16f, 1.2f);
            add(c, JET, warm ? WARM : hue & 1 ? COOL : LILAC, kAll, t, rnd(c, 0.06f, 0.09f), 0, warm ? 0.12f : 0.08f, rnd(c, 0.35f, 0.55f), 1.1f);
        }
        break;
    case kAntilag:
        for (i = 0, n = (int)rnd(c, 3, 6.99f); i < n; i++, t += rnd(c, 0.045f, 0.09f)) {
            const int warm = chance(c, 0.55f);
            add(c, FLASH, COOL, kAll, t, 0.045f, 0.05f, 0.08f, 0.17f, 1.2f);
            if (warm) add(c, BALL, WARM, kAll, t, rnd(c, 0.06f, 0.1f), rnd(c, 0.2f, 0.4f), 0.06f, rnd(c, 0.15f, 0.25f), 1.0f);
            else add(c, JET, hue & 1 ? LILAC : COOL, kAll, t, rnd(c, 0.05f, 0.07f), 0, 0.08f, rnd(c, 0.28f, 0.45f), 1.1f);
            if (chance(c, 0.3f)) sparks(c, kAll, t, 1);
        }
        break;
    case kRotary: /* one to three large flashes, each gone in a moment, the dark between them: as RX-7s on an anti-lag tune do */
        for (i = 0, n = (int)rnd(c, 1, 3.99f); i < n; i++, t += rnd(c, 0.13f, 0.21f)) {
            const float big = i ? rnd(c, 0.75f, 1.0f) : 1;
            add(c, FLASH, WARM, kAll, t, 0.05f, 0.12f, 0.16f * big, 0.27f * big, 1.1f);
            add(c, BALL, WARM, kAll, t, rnd(c, 0.05f, 0.07f), rnd(c, 0.3f, 0.45f), 0.22f * big, rnd(c, 0.34f, 0.44f) * big, 1.15f);
        }
        add(c, SMOKE, 0, kAll, 0.05f, 0.6f, 0.4f, 0.12f, 0.45f, 0.13f);
        break;
    case kSix: /* a turbo six, as an R34 GT-R: single hits, a fat white one or a thin pink tongue, at times a last orange lick */
        for (i = 0, n = chance(c, 0.55f) ? 1 : 2; i < n; i++, t += rnd(c, 0.11f, 0.2f)) {
            if (chance(c, 0.6f)) {
                add(c, BALL, WARM, kAll, t, 0.055f, 0.14f, 0.13f, rnd(c, 0.2f, 0.25f), 1.2f);
                add(c, BALL, chance(c, 0.5f) ? LILAC : WARM, kAll, t, 0.055f, 0.36f, 0.13f, rnd(c, 0.19f, 0.26f), 1.2f);
            } else
                add(c, JET, LILAC, kAll, t, rnd(c, 0.05f, 0.07f), 0, 0.08f, rnd(c, 0.45f, 0.6f), 1.2f);
        }
        if (chance(c, 0.45f)) add(c, BALL, WARM, kAll, t - 0.08f, 0.08f, 0.15f, 0.05f, 0.11f, 0.8f);
        break;
    case kFlash:
        for (i = 0, n = (int)rnd(c, 2, 4.99f); i < n; i++, t += rnd(c, 0.05f, 0.11f)) {
            const int cold = i && chance(c, 0.35f);
            add(c, FLASH, cold ? COOL : WARM, kAll, t, 0.05f, 0.05f, 0.1f, i ? 0.17f : 0.24f, 1.2f);
            if (cold) add(c, JET, COOL, kAll, t, 0.06f, 0, 0.08f, rnd(c, 0.28f, 0.4f), 1.1f);
            else add(c, BALL, WARM, kAll, t, rnd(c, 0.07f, 0.12f), rnd(c, 0.25f, 0.5f), 0.09f, i ? rnd(c, 0.16f, 0.25f) : rnd(c, 0.25f, 0.32f), 1.0f);
        }
        sparks(c, kAll, 0, 2);
        if (chance(c, 0.4f)) add(c, SMOKE, 0, kAll, t, 0.45f, 0.4f, 0.12f, 0.4f, 0.16f);
        break;
    default: /* kBlue */
        for (i = 0, n = (int)rnd(c, 1, 3.99f); i < n; i++, t += rnd(c, 0.06f, 0.13f)) {
            add(c, FLASH, COOL, kAll, t, 0.05f, 0.05f, 0.08f, 0.16f, 1.2f);
            add(c, JET, hue == 1 ? LILAC : COOL, kAll, t, rnd(c, 0.05f, 0.08f), 0, 0.08f, rnd(c, 0.28f, 0.5f), 1.15f);
        }
        break;
    }
    /* The colours, hit by hit: mostly yellow and red, some blue among them, a little more of it on a weak engine; blue stays
     * the rarer one on every car (the user's wish). A hit is all that starts together. */
    for (i = 0; i < c->count; i = n) {
        int warm = 0, cold = 0, k;
        for (n = i; n < c->count && c->b[n].start - c->b[i].start < 0.03f && c->b[n].start >= c->b[i].start; n++)
            if (c->b[n].type == BALL || c->b[n].type == JET) c->b[n].palette == WARM ? warm++ : cold++;
        if (!warm && !cold) continue;
        if (c->hits < kHits) { /* its bang: by the fire's size */
            float big = 0;
            for (k = i; k < n; k++) {
                const float r = c->b[k].type == BALL ? c->b[k].r1 : c->b[k].type == JET ? c->b[k].r1 * 0.5f : 0;
                if (r > big) big = r;
            }
            c->hit[c->hits].at = c->b[i].start, c->hit[c->hits].kind = kind;
            c->hit[c->hits++].power = (0.45f + 2.2f * big) * (0.7f + 0.35f * c->size);
        }
        if (!warm && !chance(c, 0.45f)) { /* a blue one, turned yellow */
            for (k = i; k < n; k++) if (c->b[k].type != SMOKE && c->b[k].type != SPARK) c->b[k].palette = WARM;
            warm = 1;
        } else if (warm && kind != kRotary && chance(c, kind == kLick ? 0.35f - 0.15f * c->strength : 0.13f)) {
            for (k = i; k < n; k++) {
                Burst *b = &c->b[k];
                if (b->type == SMOKE || b->type == SPARK || b->palette != WARM) continue;
                b->palette = b->type == FLASH && hue == 0 ? LILAC : COOL;
                b->r0 *= 0.8f, b->r1 *= 0.8f, b->bright *= 0.9f;
            }
            warm = 0;
        }
        if (gt4_envint("GT4_BACKFIRE_LOG") > 0) gt4_dbg("backfire hit: kind %d %s", kind, warm ? "yellow" : "blue");
    }
}

/* ---- when. GT4 lets a car backfire only on a gear change at full throttle, and only a strong one. The rest is here: on a
 * change down, on lifting off at high revs and while the car then slows on the engine, and on the revs at a standstill. How
 * often goes by the engine's power (c->strength: 0 at 90 PS, 1 at 500); weak engines and slowing make small faint licks. */
static struct { char *engine; float ps; } powers[kCars];

void gt4_backfire_power(char *engine, float ps) /* (src/game/override/race/unit_003F1660/func_003F3278.cpp) */
{
    static int next;
    int i;
    for (i = 0; i < kCars && powers[i].engine != engine; i++) {}
    if (i == kCars) i = next, next = (next + 1) % kCars;
    powers[i].engine = engine, powers[i].ps = ps;
}
static float strength_of(char *engine, int race)
{
    float ps = 150, s;
    int i;
    for (i = 0; i < kCars; i++)
        if (powers[i].engine == engine) { ps = powers[i].ps; break; }
    s = (ps - 90) / 410 + (*(float *)(engine + 0x230) > 0 ? 0.08f : 0) + (race ? 0.1f : 0);
    return s < 0 ? 0 : s > 1 ? 1 : s;
}
/* how many of a set-up's engine parts are not those the car was sold with (a race car's may be of a high stage from new);
 * the places are func_00444480's, which gives a car its own */
static int tuned_parts(char *setup)
{
    static const u8 at[8][2] = { { 17, 14 }, { 18, 15 }, { 19, 16 }, { 20, 17 }, { 21, 12 }, { 22, 13 }, { 26, 19 }, { 27, 18 } };
    const s64 *q = (const s64 *)setup;
    s64 row[32], own[64];
    int i, n = 0;
    if (!SPEC_DATABASE__DatabaseStorage__IsExistID(g_bf_database, q[0])) return 0;
    SPEC_DATABASE__DatabaseStorage__getRow(g_bf_database, q[0], (s32)(long)row);
    if (!SPEC_DATABASE__DatabaseStorage__IsExistID(g_bf_database, row[0])) return 0;
    SPEC_DATABASE__DatabaseStorage__getRow(g_bf_database, row[0], (s32)(long)own);
    for (i = 0; i < 8; i++) n += q[at[i][0]] != own[at[i][1]];
    return n + (q[33] != -1); /* a supercharger, which no car has from new */
}
static float light_share(Car *c) { return 0.9f - 0.6f * c->strength; } /* how many are light ones */

static int react(Car *c, char *source, char *engine, float dt)
{
    char *d = source + 0x104;                                       /* the drive's state: */
    const int gear = *(u8 *)(d + 0x520), was = c->gear;             /* 0: out of gear */
    const float pedal = *(float *)(d + 0x488), before = c->pedal;
    const float limit = *(unsigned short *)(engine + 0x200) * 0.10472f;
    const float revs = limit > 0 ? *(float *)(d + 0x4FC) / limit : 0; /* of the most it turns */
    const float speed = root(c->vel[0] * c->vel[0] + c->vel[1] * c->vel[1] + c->vel[2] * c->vel[2]), s = c->strength;
    const int still = speed < 2.5f;
    c->gear = gear, c->pedal = pedal;
    if (dt <= 0) return 0;
    if (c->rest > 0) c->rest -= dt;
    if (c->lift > 0) c->lift -= dt;
    if (was < 0) return 0;

    if (gear && was && gear < was && speed > 6 && revs > 0.4f && chance(c, (0.04f + 0.84f * s) * c->often)) /* down a gear */
        c->why = 1, c->pending = 1, c->light = chance(c, light_share(c)), c->wait = rnd(c, 0.03f, 0.12f);
    if (was && gear > was && pedal > 0.8f && revs > 0.6f && *(float *)(engine + 0x10DC) < 0.25f && chance(c, (0.02f + 0.9f * s) * c->often))
        c->why = 6, c->pending = 1, c->light = 1, c->wait = rnd(c, 0.02f, 0.06f); /* up a gear, too weak for GT4's own: a light one */
    if (before > 0.5f && pedal <= 0.5f && revs > (still ? 0.45f : 0.6f) && c->lift <= 0) { /* off the throttle */
        if (chance(c, (still ? 0.06f + 0.88f * s : 0.03f + 0.52f * s) * c->often))
            c->why = still ? 4 : 2, c->pending = 1, c->light = chance(c, still ? light_share(c) * 0.7f : light_share(c)), c->wait = rnd(c, 0.04f, 0.15f);
        c->lift = still ? 0.3f : 1.5f; /* (no more often: a computer driver dabs at the pedal) */
        c->coast = still ? 0.9f : 1.6f, c->next = rnd(c, 0.3f, 0.7f);
    }
    if (c->coast > 0) { /* and the pops as the revs fall */
        c->coast -= dt, c->next -= dt;
        if (pedal > 0.5f || revs < 0.35f) c->coast = 0;
        else if (c->next <= 0) {
            c->next = rnd(c, 0.25f, 0.65f);
            if (!c->pending && chance(c, (0.02f + 0.6f * s) * c->often)) c->why = still ? 4 : 3, c->pending = 2, c->light = 1, c->wait = 0;
        }
    }
    if (still && pedal > 0.8f && revs > 0.88f) { /* held on the revs at a standstill */
        c->held += dt;
        if (c->held > 0.35f) {
            c->held = 0.35f - rnd(c, 0.2f, 0.55f);
            if (!c->pending && chance(c, (0.04f + 0.8f * s) * c->often)) c->why = 5, c->pending = 1, c->light = chance(c, light_share(c) * 0.8f), c->wait = 0;
        }
    } else c->held = 0;

    if (!c->pending || (c->wait -= dt) > 0 || c->rest > 0) return 0;
    {
        const int loud = c->pending == 1, kind = c->light ? kLick : choose(c);
        if (!let(c, kind)) return c->pending = 0;
        if (gt4_envint("GT4_BACKFIRE_LOG") > 0) gt4_dbg("backfire: own car %d, light %d sound %d why %d gear %d revs %d%% speed %d strength %d%%", *(u8 *)(source + 0x544), c->light, loud, c->why, gear, (int)(revs * 100), (int)(speed * 3.6f), (int)(s * 100));
        c->pending = 0, c->rest = 0.22f;
        fire(c, kind);
        return loud;
    }
}

/* a test switch, for GT4's own flame too: GT4_BACKFIRE_EVERY=ms, a backfire that often */
int gt4_backfire_due(char *emitter, float dt)
{
    static int every = -1;
    Car *c;
    if (every < 0) every = gt4_envint("GT4_BACKFIRE_EVERY");
    if (every <= 0 || !(c = find(emitter, 1)) || (c->since += dt) * 1000 < every) return 0;
    c->since = 0;
    return 1;
}

/* after GT4's own step of an emitter (src/game/override/race/unit_003D5FC0/func_003D6D30.cpp): 1 one GT4 has no sound for,
 * -1 GT4's own start is left out, flame and sound */
int gt4_backfire_step(char *emitter, float dt, int started, float level)
{
    char *car = emitter - 0x2890, *source = *(char **)(emitter + 4);
    float p[8];
    Car *c;
    int i;
    if (!on() || *(char **)emitter != g_bf_state || !(c = find(emitter, 1))) return 0;
    { static int asked; if (!asked) asked = 1, gt4_backfire_prepare(); }
    c->dt = dt, c->age += dt;
    { /* the car's speed through the world, from where it is */
        char *vt = *(char **)emitter;
        ((void (*)(float *, void *, s32, float))*(void **)(vt + 0x28 + 4))(p, emitter + *(short *)(vt + 0x28), 0, 0.0f);
        for (i = 0; i < 3; i++) {
            const float v = dt > 0 ? (p[i] - c->pos[i]) / dt : 0;
            if (dt > 0) c->vel[i] = c->moved && v < 150 && v > -150 ? v : 0, c->pos[i] = p[i];
        }
        c->moved = 1;
    }
    level = *(float *)(*(char **)(source + 0x10) + 0x10DC); /* (func_003F3278's, which GT4 hands over only on a gear change) */
    if (level < 0.25f) level = gt4_envint("GT4_BACKFIRE_EVERY") > 0 ? 0.75f : 0.25f; /* (a forced one: as strong as they get) */
    c->level = level;
    {
        const s64 id = *(s64 *)(car + 0x20); /* (the car's set-up in use, which starts with its row) */
        char *engine = *(char **)(source + 0x10);
        const int tuned = tuned_parts(car + 0x20);
        if (c->kind < 0 || c->id != id || c->source != (s32)(long)source || c->tuned != tuned) {
            s64 info[8];
            const int race = func_00448820(id, info) && ((u8 *)info)[0x11] == 1;
            c->race = race, c->tuned = tuned;
            c->often = tuned || gt4_envint("GT4_BACKFIRE_TUNED") > 0 ? 1 : 0.7f; /* a car as sold: a little less often */
            if (gt4_envint("GT4_BACKFIRE_LOG") > 0) gt4_dbg("backfire: car %d, %d engine parts, often %d%%", *(u8 *)(source + 0x544), tuned, (int)(c->often * 100));
            c->id = id, c->source = (s32)(long)source;
            c->kind = gt4_backfire_kind(func_00443E60(g_bf_database, id), func_00446138(car + 0x20), race,
                                        *(float *)(engine + 0x230) > 0, (int)(level * 100), &c->trait);
            c->gear = -1, c->pending = 0, c->rest = c->coast = c->held = 0;
        }
        c->strength = strength_of(engine, c->race);
        if (started) { /* GT4's own time, a gear change at full throttle: its flame, now and then a light one */
            const int kind = chance(c, light_share(c) * 0.6f) ? kLick : choose(c);
            if (!let(c, kind)) return -1;
            if (gt4_envint("GT4_BACKFIRE_LOG") > 0) gt4_dbg("backfire: GT4's car %d, strength %d%%", *(u8 *)(source + 0x544), (int)(c->strength * 100));
            fire(c, kind), c->rest = 0.25f, c->pending = 0;
            return 0;
        }
        return react(c, source, engine, dt);
    }
}

/* ---- the bangs: one for each flash. The race's car sound asks for a car's (func_003B6B78), works out how loud and to which
 * side its exhaust is heard (func_00392640) and has them played: the new ones (src/hal/backfire_sound.cpp), or GT4's two. */
int gt4_backfire_sound_mode(void);
void gt4_backfire_shot(int what, unsigned seed, int left, int right, int pitch, int near);
void func_00392EB8(void *self, s32 id, float level, float gain, float x, float y);
extern float gt4_se_pitch;
static Car *g_heard;

int gt4_backfire_heard(char *emitter, int near)
{
    if (!on() || !gt4_backfire_sound_mode()) return g_heard = 0, 0;
    g_heard = find(emitter, 0);
    if (g_heard && !near) g_heard->heard = g_heard->hits, g_heard = 0;
    return 1;
}
void gt4_engine_bang(int size); /* src/hal/engine_synth.cpp */
void gt4_backfire_play(void *self, float gain, float x, float y, int simulated)
{
    Car *c = g_heard;
    g_heard = 0;
    if (!c) return;
    if (gain < 0) gain = -gain;
    if (x < 0) x = -x;
    if (y < 0) y = -y;
    for (; c->heard < c->hits && c->hit[c->heard].at <= c->age; c->heard++) {
        const float power = c->hit[c->heard].power, own = 0.93f + 0.14f * (float)(c->trait >> 12 & 255) / 255;
        const int kind = c->hit[c->heard].kind;
        float loud = 3 * gain, pitch;
        if (simulated) { /* the simulated engine bangs itself (engine_synth.c) */
            if (c->age - c->hit[c->heard].at <= 0.2f) gt4_engine_bang((int)(1000 * (kind == kLick ? 0.3f : 1) * power));
            continue;
        } /* (3: GT4's own bang against the engine) */
        if (c->age - c->hit[c->heard].at > 0.2f) continue; /* (missed: a pause) */
        if (loud > 1) loud = 1;
        loud *= power > 1.15f ? 1.15f : power;
        if (loud < 0.004f) continue;
        pitch = own * rnd(c, 0.92f, 1.09f);
        if (gt4_envint("GT4_BACKFIRE_LOG") > 0) gt4_dbg("backfire bang: car %d kind %d power %d%% loud %d%% late %d ms", *(u8 *)(*(char **)(c->emitter + 4) + 0x544), kind, (int)(power * 100), (int)(loud * 100), (int)((c->age - c->hit[c->heard].at) * 1000));
        if (gt4_backfire_sound_mode() == 2)
            gt4_backfire_shot(kind | (int)(power * 1000) << 8, (unsigned)rnd(c, 0, 9999), (int)(loud * x * 10000), (int)(loud * y * 10000), (int)(pitch * 1000), (int)(gain * 10000));
        else {
            static const u8 low[kKinds + 1] = { 118, 122, 95, 78, 108, 100, 80, 125, 98, 135 };
            gt4_se_pitch = pitch * low[kind] / 100;
            func_00392EB8(self, chance(c, 0.5f) ? 49 : 68, loud * (kind == kLick ? 0.35f : 1), 1, x, y);
            gt4_se_pitch = 1;
        }
    }
}

/* ---- drawing */
static void bind(int palette)
{
    u64 r[5];
    r[0] = (u64)(4 | palette << 3 | 0x3F << 20) | (u64)(10 | 10 << 4 | 1 << 8) << 26; /* 1024 x 1024 (src/hal/backfire.cpp) */
    r[1] = 0x60, r[2] = r[3] = 0, r[4] = 5;
    func_0049CC48(r);
}
static u32 tint(float r, float g, float b, float a)
{
    const float v[4] = { r, g, b, a };
    u32 c = 0;
    int i;
    for (i = 0; i < 4; i++) {
        int k = (int)(v[i] * 128);
        c |= (u32)(k < 0 ? 0 : k > 255 ? 255 : k) << i * 8;
    }
    return c;
}
/* a quad: its middle, half its two sides, the picture's box in the sheet */
static void quad(const float *m, const float *a, const float *b, float u0, float v0, float u1, float v1, u32 colour)
{
    float *v = func_004A5B70(6), *uv = v + 12;
    u32 *col = (u32 *)(v + 20);
    int i, j;
    for (i = 0; i < 4; i++) {
        const float s = i & 1 ? 1.0f : -1.0f, t = i & 2 ? 1.0f : -1.0f;
        for (j = 0; j < 3; j++) v[i * 3 + j] = m[j] + a[j] * s + b[j] * t;
        uv[i * 2] = i & 1 ? u1 : u0, uv[i * 2 + 1] = i & 2 ? v1 : v0;
        col[i] = colour;
    }
    func_0049FAC8((void *)0x70002000, v, 0, col, uv, 4, 0);
}
#define TEXEL (1.0f / 1024)
static void sprite(const float *m, float r, float roll, int cell, u32 colour)
{
    /* roll 0..6.28: a quarter turn and a slant, enough for no two to look alike */
    const float k = roll - (float)(int)roll, l = root(1 + k * k), x = r / l, y = r * k / l;
    const float a[3] = { x, y, 0 }, b[3] = { -y, x, 0 };
    float u0 = (float)(cell & 3) * 0.25f + TEXEL, u1 = u0 + 0.25f - 2 * TEXEL, v0 = (float)(cell >> 2) * 0.25f + TEXEL, v1 = v0 + 0.25f - 2 * TEXEL, s;
    if ((int)roll & 1) s = u0, u0 = u1, u1 = s;
    if ((int)roll & 2) s = v0, v0 = v1, v1 = s;
    quad(m, a, b, u0, v0, u1, v1, colour);
}

static void state(void)
{
    func_004A1638(2);        /* textured */
    func_004A29A8(0);        /* no depth written */
    func_004AB040(8);        /* no fog: it would be added too */
    func_004AB040(4);        /* no alpha test */
    func_004A1638(5);        /* depth tested */
    func_004A1638(6);        /* blended */
    func_004A2980(0xFFFFFF); /* colour only */
}
static void unstate(void)
{
    func_004A2980(0xFFFFFFFF);
    func_004A29A8(1);
    func_004A2808(0x48, 0.0f);
}

typedef struct { float x, y, z, dx, dy, dz; } Pipe;

static float light_of(const Burst *b, float k)
{
    return b->type == SMOKE || b->type == SPARK || k < 0 || k >= 1 ? 0 : (1 - k) * b->bright * (b->type == FLASH ? 1.5f : 0.7f) * (0.4f + 1.6f * b->r1);
}

/* func_00452AC8's place: 1 if this car's flames are drawn here. ground: the pass for their light on the road */
/* How much light its flames give at t, and how much of it is orange (Rygar Edition's night: rygar_scene.c); -1: GT4's are shown */
float gt4_backfire_light(char *emitter, float t, float *warm)
{
    float light = 0, orange = 0;
    Car *c;
    int i;
    if (!on() || *(char **)emitter != g_bf_state) return -1;
    if (!(c = find(emitter, 0))) return 0;
    for (i = 0; i < c->count; i++) {
        const Burst *b = &c->b[i];
        const float l = light_of(b, (c->age + t * c->dt - b->start) / b->life);
        light += l;
        if (b->palette == WARM) orange += l;
    }
    *warm = light > 0 ? orange / light : 1;
    return light > 1.4f ? 1.4f : light;
}
float gt4_rygar_scene_day(void); /* rygar_scene.c: the smoke is no brighter than the hour is */

int gt4_backfire_draw(char *data, char *emitter, int ground, float t)
{
    const int count = *(s32 *)(data + 0x38);
    const Pipe *pipes = *(const Pipe **)(data + 0x3C);
    extern void gt4_engine_pipes(char *emitter, const float *pipes, int stride, int n); /* engine_synth.c */
    float age, light = 0, lr = 0, lb = 0, crowd;
    const float day = gt4_rygar_scene_day();
    Car *c;
    int i, j, n, pass, any = 0;
    if (!ground && pipes) gt4_engine_pipes(emitter, &pipes->x, 6, count);
    if (!on() || *(char **)emitter != g_bf_state) return 0;
    if (!(c = find(emitter, 0)) || !c->count) return 1;
    age = c->age + t * c->dt;
    n = count < kPipes ? count : kPipes;
    for (i = 0; i < c->count; i++) {
        const Burst *b = &c->b[i];
        const float k = (age - b->start) / b->life, l = light_of(b, k);
        any |= k < 1;
        light += l;
        if (b->palette == WARM) lr += l; else lb += l;
    }
    if (!any || n <= 0) return 1;
    if (light > 1.4f) light = 1.4f;
    lr = lr > 0 ? lr / (lr + lb) : 0;
    crowd = n > 2 ? root(2.0f / n) : 1; /* four pipes side by side: a smaller flame each */

    if (ground) {
        char *vt = *(char **)emitter;
        float v[8];
        const float a[3] = { 1.7f * c->size, 0, 0 }, b[3] = { 0, 0, -1.7f * c->size }; /* (facing up: the other way round it is culled) */
        if (light < 0.02f) return 1;
        state();
        func_004A53F8();
        ((void (*)(float *, void *, s32, float))*(void **)(vt + 0x40 + 4))(v, emitter + *(short *)(vt + 0x40), 0, t);
        func_004A7844(v[0], v[1], v[2]);
        ((void (*)(float *, void *, s32, float))*(void **)(vt + 0x38 + 4))(v, emitter + *(short *)(vt + 0x38), 0, t);
        func_004A79B0(v[1]);
        func_004A7988(v[0]);
        func_004A79D8(v[2]);
        func_00452418(0.005f, 0.02f);
        bind(lr > 0.5f ? WARM : COOL);
        func_004A2808(0x48, 0.0f);
        for (i = 0; i < n; i++) {
            const float m[3] = { pipes[i].x + pipes[i].dx * 0.5f, 0, pipes[i].z + pipes[i].dz * 0.5f };
            quad(m, a, b, TEXEL, 0.25f + TEXEL, 0.25f - TEXEL, 0.5f - TEXEL, tint(1, 1, 1, (lr > 0.5f ? 0.7f : 0.35f) * light / n));
        }
        func_00452480(0);
        func_004A5400();
        unstate();
        return 1;
    }

    {
        float at[kPipes][4], dir[kPipes][4], vel[4], up[4], speed;
        const float vw[4] = { c->vel[0], c->vel[1], c->vel[2], 0 }, uw[4] = { 0, 1, 0, 0 };
        func_004A7AA8(vel, vw);
        func_004A7AA8(up, uw);
        speed = root(vel[0] * vel[0] + vel[1] * vel[1] + vel[2] * vel[2]);
        func_004A53F8();
        func_004595C8(emitter, t);
        func_00459610(emitter, t);
        for (i = 0; i < n; i++) {
            const float p[4] = { pipes[i].x, pipes[i].y, pipes[i].z, 1 }, d[4] = { pipes[i].dx, pipes[i].dy, pipes[i].dz, 0 };
            func_004A7AA8(at[i], p);
            func_004A7AA8(dir[i], d);
        }
        func_004A7454();
        state();
        for (pass = 0; pass < 4; pass++) { /* smoke, then the flames by palette */
            const int palette = pass ? pass - 1 : 0;
            int bound = 0;
            for (i = 0; i < c->count; i++) {
                const Burst *b = &c->b[i];
                if ((b->type == SMOKE) != (pass == 0) || (pass && b->palette != palette)) continue;
                for (j = 0; j < n; j++) {
                    const float k = (age - b->start - 0.011f * j) / b->life, a = k * b->life;
                    const float vary = (0.86f + 0.09f * (float)((i * 5 + j * 3) & 3)) * crowd;
                    float drag, m[3], far, near, clear;
                    int q;
                    if (k < 0 || k >= 1 || (b->pipe != kAll && b->pipe % n != j)) continue;
                    if (!bound) bound = 1, bind(palette), func_004A2808(pass ? 0x48 : 0x44, 0.0f);
                    /* what has left the pipe is soon held by the air: the car drives away from it */
                    drag = a * a * (b->type == SMOKE ? 2.2f : 1.6f);
                    if (drag > a * 0.75f) drag = a * 0.75f;
                    if (b->type == JET) drag = 0;
                    far = b->type == JET ? 0 : b->reach * (1 - (1 - k) * (1 - k));
                    if (b->type != JET) { /* all the way from the pipe, by its own push and the car's speed: no further than this, at any speed */
                        const float free = b->type == SMOKE ? 0.8f : c->race ? 0.45f : 0.25f, more = b->type == SMOKE ? 1.2f : c->race ? 0.45f : 0.25f;
                        const float way = far + drag * speed, over = way - free;
                        if (over > 0) {
                            const float held = (free + more * over / (over + more)) / way;
                            far *= held, drag *= held;
                        }
                    }
                    for (q = 0; q < 3; q++) m[q] = at[j][q] + dir[j][q] * far - vel[q] * drag;
                    { /* what drifts right up to the eye thins out */
                        const float e = root(m[0] * m[0] + m[1] * m[1] + m[2] * m[2]);
                        clear = e < 1.2f ? 0 : e > 3.2f ? 1 : (e - 1.2f) / 2;
                    }
                    if (b->type == JET) {
                        const float len = b->r1 * (k < 0.15f ? 0.55f + 3 * k : 1.06f - 0.4f * k) * vary, *d = dir[j];
                        float s[3] = { d[1] * m[2] - d[2] * m[1], d[2] * m[0] - d[0] * m[2], d[0] * m[1] - d[1] * m[0] };
                        const float sl = root(s[0] * s[0] + s[1] * s[1] + s[2] * s[2]), ml = root(m[0] * m[0] + m[1] * m[1] + m[2] * m[2]);
                        const float slant = ml > 0 ? sl / ml : 0; /* 0: looked at from straight behind */
                        const float wide = b->r0 * (1.15f - 0.45f * k) * vary * 1.7f, most = 0.04f + 0.4f * len * slant; /* no taller than it looks long */
                        const float w = wide < most ? wide : most, bright = b->bright * (k < 0.4f ? 1 : (1 - k) / 0.6f);
                        const int cell = (b->palette == WARM ? 0 : 4) + (b->cell + j) % 4;
                        const float u0 = (float)(cell & 1) * 0.5f + TEXEL, v0 = 0.5f + (float)(cell >> 1) * 0.125f + TEXEL;
                        float side = slant < 0.12f ? 0 : slant > 0.42f ? 1 : (slant - 0.12f) / 0.3f;
                        if (side > 0) {
                            float ax[3], bx[3];
                            for (q = 0; q < 3; q++) ax[q] = d[q] * len * 0.5f, bx[q] = s[q] / sl * w, m[q] += ax[q];
                            quad(m, ax, bx, u0, v0, u0 + 0.5f - 2 * TEXEL, v0 + 0.125f - 2 * TEXEL, tint(bright, bright, bright, side));
                            for (q = 0; q < 3; q++) m[q] -= ax[q];
                        }
                        if (side < 1) { /* end on, a jet is a ball of light */
                            for (q = 0; q < 3; q++) m[q] += d[q] * len * 0.3f;
                            sprite(m, wide * 0.95f, b->roll + j, b->palette == WARM ? b->cell : 5, tint(bright, bright, bright, 1 - side));
                        }
                    } else if (b->type == SPARK) {
                        const float a1 = (float)((i * 7 + j * 3) & 15) * 0.4f, wob = 0.35f;
                        float d[3], s[3], sl, ax[3], bx[3];
                        for (q = 0; q < 3; q++) d[q] = dir[j][q] * b->reach;
                        d[0] += (b->roll - 3.14f) * wob, d[1] += (a1 - 3) * wob;
                        for (q = 0; q < 3; q++) d[q] -= up[q] * (4.9f * 2 * a), m[q] = at[j][q] + d[q] * a - vel[q] * drag;
                        s[0] = d[1] * m[2] - d[2] * m[1], s[1] = d[2] * m[0] - d[0] * m[2], s[2] = d[0] * m[1] - d[1] * m[0];
                        sl = root(s[0] * s[0] + s[1] * s[1] + s[2] * s[2]);
                        if (sl <= 0) continue;
                        for (q = 0; q < 3; q++) ax[q] = d[q] * 0.012f, bx[q] = s[q] / sl * 0.006f;
                        quad(m, ax, bx, 0.375f - 8 * TEXEL, 0.375f - 8 * TEXEL, 0.375f + 8 * TEXEL, 0.375f + 8 * TEXEL, tint(1.7f, 0.95f, 0.4f, (1 - k) * clear));
                    } else {
                        const float grow = root(k), r = (b->r0 + (b->r1 - b->r0) * grow) * vary;
                        const float dist = root(m[0] * m[0] + m[1] * m[1] + m[2] * m[2]);
                        if (b->type == SMOKE)
                            for (q = 0; q < 3; q++) m[q] += up[q] * a * 0.35f;
                        if (r * 0.85f > pipes[j].y) /* and clear of the road, which would cut it in a line */
                            for (q = 0; q < 3; q++) m[q] += up[q] * (r * 0.85f - pipes[j].y);
                        near = dist > 1 ? 1 - r * 0.5f / dist : 1; /* a little nearer the eye, so that the bumper does not cut it */
                        for (q = 0; q < 3; q++) m[q] *= near;
                        if (b->type == SMOKE)
                            sprite(m, r, b->roll + j, 6 + (b->cell & 1), tint(0.8f * day, 0.8f * day, 0.82f * day, b->bright * clear * (k < 0.2f ? k * 5 : (1 - k) / 0.8f)));
                        else if (b->type == FLASH)
                            sprite(m, r, b->roll + j, 5, tint(b->bright, b->bright, b->bright, 1 - k * k));
                        else { /* a ball cools as it goes */
                            const float l = b->bright * (1.25f - 0.35f * k);
                            sprite(m, r, b->roll + j, (b->cell + j) & 3, tint(l, l * (1 - 0.4f * k), l * (1 - 0.65f * k), clear * (k < 0.3f ? 1 : (1 - k) / 0.7f)));
                        }
                    }
                }
            }
        }
        if (light > 0.02f) { /* and a glow over it all */
            bind(lr > 0.5f ? WARM : COOL);
            func_004A2808(0x48, 0.0f);
            for (j = 0; j < n; j++) {
                float m[3], dist = root(at[j][0] * at[j][0] + at[j][1] * at[j][1] + at[j][2] * at[j][2]);
                int q;
                for (q = 0; q < 3; q++) m[q] = (at[j][q] + dir[j][q] * 0.25f) * (dist > 1 ? 1 - 0.4f / dist : 1);
                sprite(m, 0.5f * c->size, 0, 4, tint(1, 1, 1, (lr > 0.5f ? 0.5f : 0.35f) * light / n));
            }
        }
        unstate();
        func_004A5400();
    }
    return 1;
}
