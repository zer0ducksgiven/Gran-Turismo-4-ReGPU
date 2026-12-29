/* compiler: ee-gcc2.96-no-strict-aliasing */
#include "grid_ext.h"
#include "damage.h"
#include "ai_race.h"
#define F(p,o) (*(float *)((p)+(o)))
#define I(p,o) (*(int *)((p)+(o)))
#define P(p,o) (*(char **)((p)+(o)))
struct Vec { float x,y; float spare[2]; };
extern "C" float func_0057D1F0(float);
extern "C" float func_0057D2B8(float) throw();
extern "C" float func_0045F5F8(char *, Vec *, float *, float *);
extern "C" void func_0045F928(char *, float *, float *);
extern "C" void func_00350530(char *, int, int, float);
static inline float cross(char *pos, Vec *v) { return F(pos,0) * v->y - F(pos,4) * v->x; }
extern "C" void func_0045F340(char *p) {
    struct { Vec v; char pad[144]; } impulse__gt4buf; /* GT4 port: the callee fills the caller's stack buffer, which may be longer than this struct */
    Vec &impulse = impulse__gt4buf.v;
    float m1[4];
    float m2[4];
    Vec local1;
    Vec local2;
    int ix = I(p,0x40c);
    int iy = I(p,0x410);
    /* GT4 port: grid > 6 cars: item ix >= 6 lives in overflow storage */
    char *q = ix < GT4_GRID_GAME ? P(p,0x4a8) + ix * 0x4f0 : (char *)gt4_grid_slot(P(p,0x4a8) - 0xDA78, 0xDA78, 0x4F0, ix);
    char *r = q + iy * 0x44 + 8;
    m1[0] = func_0057D1F0(F(p,0x39c));
    float c1 = func_0057D2B8(F(p,0x39c));
    m1[2] = c1;
    m1[3] = m1[0];
    m1[1] = -c1;
    m2[0] = func_0057D1F0(F(q,0x39c));
    float c2 = func_0057D2B8(F(q,0x39c));
    float n2 = -c2;
    float d2 = m2[0];
    m2[2] = c2;
    m2[1] = n2;
    m2[3] = d2;
    float *a = m1, *b = m2;
    /* GT4_DAMAGE_PHYSICS=1: the cars' restitution (the game's global at 0x846630, 0.5) falls as their panels crush, so a crumpled
       pair stops dead instead of bouncing apart; set for this one solve and put back */
    float *const restitution = (float *)0x846630;
    const float e0 = *restitution;
    if (gt4_damage_physics() && gt4_damage_sel() >= 0) {
        float cr = 0.5f * (gt4_damage_crush(gt4_damage_sel()) + gt4_damage_crush(ix));
        /* even a first hit must not spring the cars apart: 0.12 of the stock 0.5 (rebound = e * closing speed), down to 0.04 fully crushed */
        *restitution = e0 * 0.06f * (1.0f - 0.5f * cr); /* 0.03: the cars stop dead against each other, the heavier / faster one wins */
        gt4_damage_note_restitution(e0, *restitution, cr);
    }
    const float va[2] = { F(p,0x3c4), F(p,0x3c8) }, vb[2] = { F(q,0x3c4), F(q,0x3c8) }; /* GT4 port: before it */
    const float sp = m1[0], cp = m1[2], sq = m2[0], cq = m2[2];
    float t = func_0045F5F8(p, &impulse, a, b);
    *restitution = e0;
    float amount = (t < 0.0f ? -t : t) / 15000.0f;
    F(p,0x448) += amount;
    F(q,0x448) += amount;
    func_0045F928(p,a,b);
    I(r,0x20) |= 2;
    I(r,0x3c) = I(p,0x44c);
    I(r,0x40) = I(p,0x408);
    char *pos = p + 0x414;
    Vec *la = &local1, *lb = &local2;
    float mass1 = F(p,0);
    F(p,0x3c4) += impulse.x * mass1;
    F(p,0x3c8) += impulse.y * mass1;
    la->x = a[0] * impulse.x + m1[2] * impulse.y;
    la->y = m1[1] * impulse.x + m1[3] * impulse.y;
    F(p,0x3d0) += cross(pos,la) * F(p,4);
    float mass2 = F(q,0);
    F(q,0x3c4) -= impulse.x * mass2;
    F(q,0x3c8) -= impulse.y * mass2;
    lb->x = b[0] * impulse.x + m2[2] * impulse.y;
    lb->y = m2[1] * impulse.x + m2[3] * impulse.y;
    F(q,0x3d0) -= (F(r,0) * lb->y - F(r,4) * lb->x) * F(q,4);
    /* GT4_DAMAGE_PHYSICS=1: contact friction ("jam"). The game's solve is purely along the contact normal, so cars bounce clean off each
       other. Here the sliding speed along the contact tangent is cut by a Coulomb impulse (mu * |normal impulse|, never more than needed to
       stop the slide), so crumpled cars grind and drag along each other like in Forza. mu grows with the crush. Applied at the centres. */
    if (gt4_damage_physics() && gt4_damage_sel() >= 0) {
        float jl = __builtin_sqrtf(impulse.x * impulse.x + impulse.y * impulse.y);
        if (jl > 1e-6f) {
            float nx = impulse.x / jl, ny = impulse.y / jl, tx = -ny, ty = nx;
            float rvx = F(p,0x3c4) - F(q,0x3c4), rvy = F(p,0x3c8) - F(q,0x3c8);
            float vt = rvx * tx + rvy * ty;
            float im = mass1 + mass2;
            if (im > 1e-9f) {
                float cr = 0.5f * (gt4_damage_crush(gt4_damage_sel()) + gt4_damage_crush(ix));
                float mu = (0.35f + 0.65f * cr) * gt4_damage_friction();
                float jt = vt / im, lim = mu * jl / (mass1 > mass2 ? 1.0f : 1.0f);
                if (jt > lim) jt = lim; else if (jt < -lim) jt = -lim;
                F(p,0x3c4) -= jt * tx * mass1; F(p,0x3c8) -= jt * ty * mass1;
                F(q,0x3c4) += jt * tx * mass2; F(q,0x3c8) += jt * ty * mass2;
                /* the same impulse at the contact points: the cars twist round where they grind (p got -T, q got +T; the frames as for the
                   normal impulse above), softened 0.5 so a glancing scrape turns the car without spinning it out */
                float Tx = jt * tx, Ty = jt * ty;
                Vec ta, tb;
                ta.x = a[0] * Tx + m1[2] * Ty; ta.y = m1[1] * Tx + m1[3] * Ty;
                tb.x = b[0] * Tx + m2[2] * Ty; tb.y = m2[1] * Tx + m2[3] * Ty;
                F(p,0x3d0) -= 0.5f * cross(pos,&ta) * F(p,4);
                F(q,0x3d0) += 0.5f * (F(r,0) * tb.y - F(r,4) * tb.x) * F(q,4);
            }
        }
    }
    gt4_ai_contact(P(p,0x450), P(q,0x450), impulse.x, impulse.y, va[0], va[1], vb[0], vb[1], amount); /* GT4 port: whose fault it was */
    gt4_damage_lift(p, amount, F(p,0x414), F(p,0x418));
    gt4_damage_lift(q, amount, F(r,0), F(r,4));
    func_00350530(P(p,0x450),1,I(p,0x408)+8,amount);
    func_00350530(P(q,0x450),1,I(p,0x410),amount);
    /* damage capture (gt4_damage_on, off by default): the game's own sectors; each car's contact in its own collision frame and the
       direction the other car pushed it (p got +impulse, q got -impulse; la/lb are those in each frame) */
    if (gt4_damage_on() && gt4_damage_sel() >= 0) {
        float lp = la->x * la->x + la->y * la->y, lq = lb->x * lb->x + lb->y * lb->y;
        float ip = lp > 1e-12f ? 1.0f / __builtin_sqrtf(lp) : 0.0f, iq = lq > 1e-12f ? 1.0f / __builtin_sqrtf(lq) : 0.0f;
        gt4_damage_hit(gt4_damage_sel(), I(p,0x408)+8, amount, F(p,0x414), F(p,0x418), la->x * ip, la->y * ip);
        gt4_damage_hit(ix, iy, amount, F(r,0), F(r,4), -lb->x * iq, -lb->y * iq);
        /* how they slide along each other: scratches on both */
        const float vx = va[0] - vb[0], vy = va[1] - vb[1];
        gt4_damage_slide(gt4_damage_sel(), ix, amount, F(p,0x414), F(p,0x418), la->x * ip, la->y * ip, sp * vx + cp * vy, -cp * vx + sp * vy);
        gt4_damage_slide(ix, gt4_damage_sel(), amount, F(r,0), F(r,4), -lb->x * iq, -lb->y * iq, -(sq * vx + cq * vy), cq * vx - sq * vy);
    }
}
