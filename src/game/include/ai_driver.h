/* How a computer driver of ours thinks (gt4.ini ai_drivers, docs/AI-DRIVERS.md): plain arithmetic, no game in it, so that
 * tests/ai/test_driver_unit.cpp can race a field of them without one. src/game/runtime/ai_driver.c gives it the course, the cars
 * and the pedals.
 *
 * GT4's own driver follows a line of the course and looks at the next corner alone. Ours keeps to the same line (the racing
 * line) and to GT4's own idea of a corner's speed, but it knows how wide the road is, where every car near it is and where it
 * is going, and how far it needs to stop on the ground there is. From these it chooses, once a frame,
 *   - how far beside the racing line to drive (its offset): to pass, to leave room, to get out of the way;
 *   - how fast it may be: for the corners ahead, and never faster than it can stop behind the car before it.
 *
 * Along the line everything is in metres from its start, beside it in metres towards (cos heading, sin heading): the car's right.
 */
#ifndef GT4_AI_DRIVER_H
#define GT4_AI_DRIVER_H
#ifdef __cplusplus
extern "C" {
#endif

#define AI_CARS 128 /* the most cars of a race (GT4_GRID_MAX) */

/* A point of the racing line, AiLine.step metres after the one before it */
typedef struct AiStation
{
    float x, y, z;     /* the course's plane, and the height */
    float heading;     /* of the line; it grows to the left */
    float curve;       /* 1 / radius, above 0 to the left */
    float minus, plus; /* metres of road beside the line, on its left and on its right */
    unsigned short triangle; /* of the course's mesh under it */
    unsigned char surface, node; /* that one's surface; the line's own piece it lies on */
} AiStation;
typedef struct AiLine
{
    const AiStation *at;
    int count;
    float step, length;
    float pit_s, pit_d; /* where the course's pit entry begins (line 3), and the offset to hold there */
    int pit_side;       /* which side of the line it leaves on (-1 left, 1 right, 0 none) */
} AiLine;

/* A piece of the line and how fast this car can take it (AI_FAST: a straight) */
#define AI_FAST 1000.0f
typedef struct AiPiece
{
    float from, curve, slope, late; /* slope: sin of the climb; late: how much further than others it is braked for (GT4's own word on it) */
} AiPiece;

/* A car as the others see it */
typedef struct AiSeen
{
    int here;           /* on the road, and in the race */
    int human;          /* the player: less predictable, and hits hurt their race */
    int pitting;        /* coming in for a pit stop on this lap */
    float s, d;         /* where */
    float vs, vd;       /* how fast, along and to the right */
    float half, front, rear; /* its size about that point, as it stands (a car across the road is wide) */
    float want;         /* the offset a driver of ours is going to; its own d otherwise */
    float progress;     /* metres since the start line, laps and all */
    float still;        /* for how many seconds it has stood, though the race goes on (0: on the grid) */
} AiSeen;

/* What a driver keeps in mind from one frame to the next */
typedef struct AiMind
{
    float offset, rate; /* where beside the line it steers now, and how fast that moves */
    float want;         /* where it is going */
    float held;         /* seconds it has lost behind a slower car */
    float beside;       /* seconds beside another car */
    float bold;         /* 0.6 .. 1.4: how small a gap, how long it waits */
    int rival;          /* the car it is held up by, or -1 */
    int prey, side;     /* the car it is passing, or -1, and on which side of it: -1 left, 1 right */
    float trying, nearest; /* for how many seconds without getting any nearer, and how near it was */
    int dull;           /* a car it has given up passing, for tired seconds */
    float tired;
    int yield_to;       /* a faster car behind it is moving out of the way for, or -1 */
    int yield_side;     /* -1 left, 1 right: committed side so it does not weave */
    float yield_hold;   /* seconds it holds off the line after yielding */
    float prev_v;       /* speed on the previous frame, to avoid moving under braking */
    int passed;         /* the car it last went by, or -1, */
    float since;        /* and for how many seconds more it doesn't let that one back past of its own accord */
} AiMind;

typedef struct AiPlan
{
    float speed;   /* no faster than this, for the cars around it (AI_FAST: free) */
    float easy;    /* 0 .. 1: how much of the throttle it uses (it lets a car a lap ahead by) */
    int squeezed;  /* no room beside another car */
    int avoiding;  /* actively holding or opening lateral space beside another car */
} AiPlan;

#define AI_EDGE 0.35f       /* kept from the road's edge */
#define AI_BESIDE 0.55f     /* and from a car beside it */
#define AI_BESIDE_HUMAN 0.85f

static inline float ai_abs(float v) { return v < 0 ? -v : v; }
static inline float ai_min(float a, float b) { return a < b ? a : b; }
static inline float ai_max(float a, float b) { return a > b ? a : b; }
static inline float ai_clamp(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }
static inline float ai_root(float v) { return v <= 0 ? 0 : __builtin_sqrtf(v); }

static inline float ai_wrap(float s, float length)
{
    while (s < 0)
        s += length;
    while (s >= length)
        s -= length;
    return s;
}
/* metres from one place to another, the short way round */
static inline float ai_gap(float from, float to, float length)
{
    float g = to - from;
    while (g > length * .5f)
        g -= length;
    while (g < -length * .5f)
        g += length;
    return g;
}
static inline int ai_station(const AiLine *l, float s)
{
    int i = (int)(ai_wrap(s, l->length) / l->step);
    return i >= l->count ? l->count - 1 : i;
}
/* The smaller difference of two headings */
static inline float ai_turn(float from, float to)
{
    float t = to - from;
    while (t > 3.14159265f)
        t -= 6.2831853f;
    while (t < -3.14159265f)
        t += 6.2831853f;
    return t;
}

/* Where a point is on the line: near is a guess of the station, within reach stations of it */
static inline int ai_locate(const AiLine *l, float x, float y, float z, int near, int reach, float cos_of(float), float sin_of(float), float *s, float *d)
{
    int i, best = near;
    float least = 1e30f;
    for (i = -reach; i <= reach; i++)
    {
        const int k = ((near + i) % l->count + l->count) % l->count;
        const AiStation *a = l->at + k;
        const float dx = x - a->x, dy = y - a->y, dz = z - a->z, far = dx * dx + dy * dy + 4 * dz * dz;
        if (far < least)
            least = far, best = k;
    }
    {
        const AiStation *a = l->at + best;
        const float c = cos_of(a->heading), n = sin_of(a->heading), dx = x - a->x, dy = y - a->y;
        const float along = ai_clamp(dy * c - dx * n, -l->step, l->step);
        *s = ai_wrap(best * l->step + along, l->length);
        *d = dx * c + dy * n + .5f * a->curve * along * along; /* (the line has turned away by then) */
    }
    return best;
}

/* ---- Corners ---- */

/* The brakes a car has to use now, 1: all of it, for the corners ahead; *speed: no faster than this where it is.
 * speeds: how fast it can take each piece; now: the piece it is on; reach: how far it needs from full speed (the search's end);
 * brake: what its brakes and its tyres can do there, m/s2 */
static inline float ai_corners(const AiPiece *p, const float *speeds, int count, int now, float s, float length, float v, float d, float brake, float *speed)
{
    const float reach = v * v / (2 * brake) + v * .5f + 20;
    float need = 0, away;
    int i, k = now;
    const float bend = ai_clamp(1 + p[now].curve * d, .65f, 1.04f);
    *speed = speeds[now] >= AI_FAST ? AI_FAST : speeds[now] * ai_root(bend);
    for (i = 1; i < count; i++)
    {
        float to, able, room;
        k = k + 1 >= count ? 0 : k + 1;
        away = p[k].from - s;
        if (away < -1)
            away += length;
        if (away > reach)
            break;
        if (speeds[k] >= AI_FAST)
            continue;
        to = speeds[k] * ai_root(ai_clamp(1 + p[k].curve * d * .65f, .68f, 1.02f));
        if (to >= v)
            continue;
        able = brake * ai_clamp(1 + p[k].slope, .5f, 1.5f);
        room = away / ai_max(1 + p[k].late, .3f) - v * .05f;
        need = ai_max(need, room <= .5f ? 2 : (v * v - to * to) / (2 * room * able));
    }
    return need;
}

/* The pedals for it. need: ai_corners'; speed: what the piece it is on allows; cap: what the cars around it do, which matters more */
static inline void ai_pedals(float v, float need, float speed, float cap, float *throttle, float *brake)
{
    const float over = v - speed, near = v - cap;
    *throttle = ai_min(over < -1.2f ? 1 : ai_clamp(.4f - over * .5f, 0, 1), near < -1.2f ? 1 : ai_clamp(.4f - near * .5f, 0, 1));
    *brake = ai_max(ai_clamp((over - .5f) * .4f, 0, 1), ai_clamp((near - .25f) * .9f, 0, 1));
    if (need > .86f) /* off the throttle, then onto the brakes */
        *throttle = 0;
    if (need > .9f)
        *brake = ai_max(*brake, ai_clamp((need - .88f) * 8, 0, 1));
    if (cap < .3f) /* it is to stand */
        *throttle = 0, *brake = 1;
}

/* ---- Traffic ---- */

/* The room beside the line for a car this wide, from here on: it may use more of the road the further away the narrow place is, beyond
 * the late metres it goes before it has moved over at all */
static inline void ai_room(const AiLine *l, float s, float half, float look, float late, float *lo, float *hi)
{
    const int first = ai_station(l, s), n = (int)(look / l->step) + 1;
    int i;
    *lo = -30;
    *hi = 30;
    for (i = 0; i <= n; i++)
    {
        const AiStation *a = l->at + (first + i) % l->count;
        const float ease = .045f * ai_max(l->step * i - late, 0);
        *lo = ai_max(*lo, -(a->minus - half - AI_EDGE) - ease);
        *hi = ai_min(*hi, a->plus - half - AI_EDGE + ease);
    }
    *lo = ai_min(*lo, 0); /* the line itself always can be driven */
    *hi = ai_max(*hi, 0);
}

/* The speed from which a car can still stop behind the one before it if that one brakes: gap in metres between them, wait seconds
 * to notice */
static inline float ai_behind(float gap, float ahead, float brake, float theirs, float wait)
{
    const float w = brake * wait + .4f;
    if (gap <= 0)
        return ai_max(ahead - 2, 0);
    return ai_max(ai_root(w * w + 2 * brake * gap + ahead * ahead * brake / theirs) - w, 0);
}

/* ... as it does it: a computer's car brakes as well as it does itself, the player may brake later or harder; what is slippery it can't judge as well */
static inline float ai_follow(float gap, float ahead, float brake, float grip, int human)
{
    return ai_behind(gap, ahead, brake * ((human ? .95f : .96f) - .15f * (1 - ai_min(grip, 1))), brake * (human ? 1.05f : 1), human ? .3f : .18f);
}

/* ... and closer once it is quicker than the one ahead and wants to go by (keen, 0 .. 1): from far back nobody gets alongside */
static inline float ai_chase(float gap, float ahead, float brake, float grip, int human, float keen)
{
    const float sure = (1 - keen) * ai_min(grip, 1) + 1 - ai_min(grip, 1); /* (where it is slippery it keeps its distance) */
    return ai_behind(gap, ahead, brake * (1 - (human ? .05f : .04f) * sure - .15f * (1 - ai_min(grip, 1))), brake * (human ? 1 + .05f * sure : 1), human ? .14f + .16f * sure : .18f);
}

/* Where a car will be beside the line, t seconds from now */
static inline float ai_later(const AiSeen *c, float t)
{
    if (!c->human)
        return c->d + ai_clamp(c->want - c->d, -1.6f * t, 1.6f * t);
    return c->d + c->vd * ai_min(t, .6f);
}

static inline void ai_forget(AiMind *m, float d, float bold)
{
    m->offset = m->want = d;
    m->rate = m->held = m->beside = 0;
    m->bold = bold;
    m->rival = m->prey = m->dull = m->yield_to = m->passed = -1;
    m->side = m->yield_side = 0;
    m->trying = m->nearest = m->tired = m->yield_hold = m->prev_v = m->since = 0;
}
/* How far a driver can hold an offset before the road gets too narrow for it, up to look metres */
static inline float ai_holds(const AiLine *l, float s, float half, float at, float look)
{
    const int first = ai_station(l, s), n = (int)(look / l->step);
    int i;
    for (i = 0; i <= n; i++)
    {
        const AiStation *a = l->at + (first + i) % l->count;
        if (at < ai_min(-(a->minus - half - AI_EDGE), 0) - .1f || at > ai_max(a->plus - half - AI_EDGE, 0) + .1f)
            return i * l->step;
    }
    return look;
}

/* The road a car may be on now, so that it can stay on the road from here on: at every place ahead it has had the time to get there to move
 * over at quick m/s, after late seconds. Where the racing line itself hangs over the edge, it is driven further in */
#define AI_OVER .1f /* that much of a car may (its wheels are further in) */
static inline void ai_lane(const AiLine *l, float s, float half, float v, float quick, float late, float *lo, float *hi)
{
    const float speed = ai_max(v, 6), look = ai_min(speed * (late + 6 / quick), 280); /* (6 m aside is as far as it matters) */
    const int first = ai_station(l, s), n = (int)(look / l->step) + 1;
    int i;
    *lo = -30;
    *hi = 30;
    for (i = 0; i <= n; i++)
    {
        const AiStation *a = l->at + (first + i) % l->count;
        const float ease = quick * ai_max(l->step * i / speed - late, 0), wide = a->minus + a->plus;
        float left = ai_min(half + AI_EDGE - a->minus, ai_max(half - AI_OVER - a->minus, 0));
        float right = ai_max(a->plus - half - AI_EDGE, ai_min(a->plus - half + AI_OVER, 0));
        if (wide < 2 * half + .2f) /* a road that is measured narrower than the car: the line knows better */
            left = right = 0;
        else if (left > right)
            left = right = (left + right) * .5f;
        *lo = ai_max(*lo, left - ease);
        *hi = ai_min(*hi, right + ease);
    }
    if (*lo > *hi) /* it can't have both: between them */
        *lo = *hi = (*lo + *hi) * .5f;
}

/* How far there is room for a car beside another one that keeps to its place there, on its right (side 1) or left (-1), up to look metres:
 * it need not hold its own place all the way, only find one between that car and the road's edge */
static inline float ai_beside(const AiLine *l, float s, float half, float there, float need, int side, float look)
{
    const int first = ai_station(l, s), n = (int)(look / l->step);
    int i;
    for (i = 0; i <= n; i++)
    {
        const AiStation *a = l->at + (first + i) % l->count;
        if (side > 0 ? a->plus - half + AI_OVER < there + need : half - AI_OVER - a->minus > there - need)
            return i * l->step;
    }
    return look;
}

/* How far a car at d hangs over the road's edge: below 0 on the left, above 0 on the right */
static inline float ai_over(const AiLine *l, float s, float half, float d)
{
    const AiStation *a = l->at + ai_station(l, s);
    const float left = -a->minus - (d - half), right = d + half - a->plus;
    return left > 0 && left > right ? -left : right > 0 && right > left ? right : 0;
}

/* One frame's decision. free: how fast it could be without the others; brake: m/s2; grip: 1 on a dry road, less on others */
static inline void ai_plan(const AiLine *l, const AiSeen *cars, int count, int me, float free, float brake, float grip, float dt, AiMind *m, AiPlan *p)
{
    enum { NEAR = 14 };
    const AiSeen *c = cars + me;
    const float v = ai_max(c->vs, 0), look = ai_clamp(v * 2.2f, 24, 110);
    int near[NEAR], n = 0, i, k, tries = 0;
    float gap[NEAR], back[NEAR]; /* bumper to bumper: how far ahead of it that one is, and how far behind it */
    float lo, hi, road_lo, road_hi, edge_lo, edge_hi, soon_lo, soon_hi, tight, cars_lo = -30, cars_hi = 30, slow = AI_FAST, pit_block = AI_FAST, tried[NEAR * 2 + 14], best = 0, best_score = -1e30f, stay = -1e30f, fast, bend, curve_now;
    int side = 0, near_side = 0, limited = 0, passing = 0, next = 0; /* next: the side (1 right) that is the inside of the corner to come */
    int yield_car = -1, yield_side = 0;
    float yield_urg = 0, yield_clear = 0, yield_target = 0;
    const float pit_zone = ai_clamp(v * 4.5f, 180.0f, 380.0f);
    const float to_pit = c->pitting && l->pit_side ? ai_gap(c->s, l->pit_s, l->length) : -1;
    const int pit_soon = to_pit > 0 && to_pit < pit_zone;
    float pit_at = 0;
    const float swing = ai_clamp(ai_min(.35f * v, 1.2f + .06f * v), .1f, 3.4f) * ai_root(grip); /* how fast it can move over */
    const float lift = ai_max(ai_min(free, 40) * .5f, 5); /* who gives way does no more than that: two that do it for each other would stop */
    const float slip = .45f * (1 - ai_min(grip, 1)); /* cars slide on such ground: more room */
    p->speed = AI_FAST;
    p->easy = 1;
    p->squeezed = 0;
    p->avoiding = 0;
    bend = 0; /* the corner ahead, and where we are right now */
    {
        const int first = ai_station(l, c->s), far = (int)(look / l->step);
        curve_now = l->at[first].curve;
        for (i = 0; i <= far; i += 2)
        {
            const float b = l->at[(first + i) % l->count].curve;
            if (ai_abs(b) > ai_abs(bend))
                bend = b;
        }
        for (i = (int)(v * .7f / l->step); i <= (int)(ai_clamp(v * 6, 60, 300) / l->step) && !next; i++)
        {
            const float b = l->at[(first + i) % l->count].curve;
            next = b > .006f ? -1 : b < -.006f ? 1 : 0;
        }
    }
    /* the road it has: at its ease; at the most, moving over as hard as it can; and soon, while there is still the time to fall in behind
     * somebody. Nobody's room is found beside that */
    ai_lane(l, c->s, c->half, v, ai_clamp(.55f * swing, .8f, 1.5f), .7f, &road_lo, &road_hi);
    ai_lane(l, c->s, c->half, v, ai_clamp(1.1f * swing, 1.3f, 3), .35f, &edge_lo, &edge_hi);
    ai_lane(l, c->s, c->half, v, ai_clamp(.55f * swing, .8f, 1.5f), 1.6f, &soon_lo, &soon_hi);
    if (v < 9) /* slowly it stays on the line to the inch, and some lines go nearer to a wall than half a car */
        for (i = 0; i < 4; i++)
        {
            const AiStation *a = l->at + (ai_station(l, c->s) + i) % l->count;
            const float clear = c->half + .3f, left = clear - a->minus, right = a->plus - clear;
            if (left > 0 && right > 0)
                road_lo = ai_max(road_lo, ai_min(left, right)), road_hi = ai_max(road_hi, road_lo);
            else if (right < 0 && left < 0)
                road_hi = ai_min(road_hi, ai_max(right, left)), road_lo = ai_min(road_lo, road_hi);
        }
    for (i = 0; i < count; i++)
    {
        float to;
        int at = n;
        if (i == me || !cars[i].here)
            continue;
        to = ai_gap(c->s, cars[i].s, l->length);
        if (to < -100 || to > look + 25)
            continue;
        if (n < NEAR)
            n++;
        else /* a crowd: the nearest ones count */
        {
            for (at = 0, k = 1; k < n; k++)
                if (ai_max(gap[k], back[k]) > ai_max(gap[at], back[at]))
                    at = k;
            if (ai_max(gap[at], back[at]) <= ai_max(to - cars[i].rear - c->front, -to - c->rear - cars[i].front))
                continue;
        }
        near[at] = i;
        gap[at] = to - cars[i].rear - c->front;
        back[at] = -to - c->rear - cars[i].front;
    }

    /* the cars beside it, and those about to be: how far it may go towards them */
    for (k = 0; k < n; k++)
    {
        const AiSeen *o = cars + near[k];
        const float halves = c->half + o->half;
        const float bend_pad = ai_clamp(ai_abs(bend) * 10.0f, 0, .15f);
        const float keep = halves + (o->human ? AI_BESIDE_HUMAN : AI_BESIDE) + slip + bend_pad;
        const float quick = o->vs - v, away = o->d - c->d;
        const int right = away > 0 || (away == 0 && near[k] > me);
        float at, bound;
        const int beside = gap[k] < .5f && back[k] < .5f;
        const int approaching = !beside && gap[k] < .5f && ai_abs(away) >= halves * .65f &&
            (o->human ? (back[k] < 2.5f + ai_max(quick, 0) * 1.1f && quick > -2.0f)
                      : (back[k] < 1.5f + ai_max(quick, 0) * .9f && quick > .5f));
        if (!beside && !approaching && !(gap[k] < 0 ? back[k] < (o->human ? 4.5f : 3) + ai_max(quick, 0) * 1.4f : gap[k] < 1.5f + ai_max(-quick, 0) * .5f))
            continue;
        if (ai_abs(away) < halves * .6f && !beside)
            continue; /* one behind the other: not a matter of room */
        side |= beside;
        near_side |= approaching;
        at = o->d;
        {
            const float horizon = o->human && (beside || approaching) ? .85f : .55f;
            const float soon = o->human ? o->d + ai_clamp(o->vd * horizon, -2.5f, 2.5f) : ai_later(o, horizon);
            if (right ? soon < at : soon > at)
                at = soon;
            /* a corner that leaves the inside car no room on its side: it will need some of ours. Reserve its apex corridor
             * before turn-in so we hold an outside line instead of turning across its nose */
            {
                const int on_inside = bend != 0 && ((bend > 0 && !right) || (bend < 0 && right));
                const int reserve_apex = o->human ? (beside || approaching)
                                                  : ((beside && ai_gap(c->s, o->s, l->length) + o->front > -c->rear * .7f) || (approaching && on_inside));
                if (reserve_apex)
                {
                    float its_lo, its_hi;
                    const float apex_look = ai_clamp(v * 1.35f, 16, 48);
                    ai_room(l, o->s, o->half, apex_look, apex_look + l->step, &its_lo, &its_hi);
                    at = right ? ai_min(at, its_hi) : ai_max(at, its_lo);
                }
            }
        }
        bound = right ? at - keep : at + keep;
        if (!beside && !approaching) /* it only comes no nearer */
            bound = right ? ai_max(bound, ai_min(c->d, m->offset)) : ai_min(bound, ai_max(c->d, m->offset));
        if (right)
            cars_hi = ai_min(cars_hi, bound);
        else
            cars_lo = ai_max(cars_lo, bound);
        passing |= o->human || o->vs < v * .8f - 2;
        if (pit_soon && (beside || approaching) && (l->pit_side < 0 ? !right : right))
            pit_block = ai_min(pit_block, o->vs);
        if (o->vs >= v * .8f - 2 && beside && ai_gap(c->s, o->s, l->length) + o->front > 0)
            slow = ai_min(slow, o->vs);
        /* no room for both on the road, not even close together: the one that is behind, by its nose, gives way. The other one keeps
         * its place at the road's edge */
        tight = keep - halves - (o->human ? .45f : .3f);
        if (beside && (right ? bound < soon_lo - tight : bound > soon_hi + tight))
        {
            const float nose = ai_gap(c->s + c->front, o->s + o->front, l->length);
            const int now = right ? bound < edge_lo : bound > edge_hi; /* it is at the narrow place */
            p->squeezed = 1;
            const int claims = o->human && (right ? bend > .006f : bend < -.006f); /* on the inside and well alongside: that place is its own */
            /* (as much slower as lets the other one by in time) */
            if (nose > (claims ? 1 : o->human ? (now ? -.9f : -.3f) : ai_abs(away) < halves + .25f || now ? 0 : c->front))
                p->speed = ai_min(p->speed, ai_max(o->vs - (now ? (o->human ? ai_clamp((.8f - gap[k]) / .5f, 3, 5.5f) : 5.5f) : o->human ? ai_clamp((.8f - gap[k]) / .9f, 1.5f, 4) : 4), lift));
        }
    }
    lo = ai_max(road_lo, cars_lo);
    hi = ai_min(road_hi, cars_hi);
    if (lo > hi)
    {
        /* between two with no room for three: the one in the middle gives way */
        if (cars_lo > cars_hi + .5f && slow < AI_FAST)
            p->speed = ai_min(p->speed, ai_max(slow - 2.5f, lift));
        /* as much room for the others as there is on the road, and no more: what narrows further on can wait until one has given way,
         * but not longer than it takes to get there */
        lo = hi = ai_clamp(cars_lo > cars_hi ? (cars_lo + cars_hi) * .5f : road_lo > cars_hi ? cars_hi : cars_lo, edge_lo, edge_hi);
        p->squeezed = 1;
    }
    m->beside = side ? m->beside + dt : 0;
    m->tired = ai_max(m->tired - dt, 0);
    if (pit_soon)
        pit_at = ai_clamp(l->pit_d, lo, hi);

    /* a faster or lapping car coming from behind: move smoothly off the racing line to a committed side without moving under braking or crossing its path
     * (unless this car is about to enter the pits: it lines up on the pit-entry side instead of moving away from it) */
    if (!pit_soon)
    {
        const float decel = m->prev_v > 0 && dt > 0 ? (m->prev_v - v) / dt : 0;
        const int braking = decel > 1.5f;
        for (k = 0; k < n; k++)
        {
            const AiSeen *o = cars + near[k];
            const float closing = o->vs - v;
            const int lapped = o->progress - c->progress > l->length * .5f;
            float urg = 0;
            if (gap[k] > -1 || back[k] < -1.5f)
                continue;
            if (lapped)
            {
                const float reach_b = ai_clamp(v * 2.5f + 25.0f, 50.0f, 95.0f);
                if (back[k] < reach_b && closing > -2.5f && (!braking || m->yield_to == near[k]))
                    urg = 8.0f * (1.0f - ai_clamp(back[k] / reach_b, 0, .8f));
            }
            else if (v >= 10.0f && m->rival < 0 && (!braking || m->yield_to == near[k]) && !(m->since > 0 && m->passed == near[k]))
            {
                if (o->human)
                {
                    const float reach_b = ai_clamp(22.0f + ai_max(closing, 0) * 3.5f, 22.0f, 68.0f);
                    const int fast_behind = closing > 1.5f && back[k] < reach_b;
                    const int tailgating = back[k] < 16.0f && closing > .25f;
                    const int keeping = m->yield_to == near[k] && back[k] < 30.0f && closing > -1.5f;
                    if (fast_behind || tailgating || keeping)
                        urg = 6.0f * (1.0f - ai_clamp(back[k] / ai_max(reach_b, 30.0f), 0, .75f));
                }
                else if (closing > 6.0f && !p->squeezed && ai_abs(bend) < .004f)
                {
                    const float reach_b = ai_clamp(18.0f + closing * 2.5f, 18.0f, 55.0f);
                    if (back[k] < reach_b)
                        urg = 4.5f * (1.0f - ai_clamp(back[k] / reach_b, 0, .75f));
                }
            }
            if (urg > yield_urg)
            {
                yield_urg = urg;
                yield_car = near[k];
                yield_clear = c->half + o->half + (o->human ? AI_BESIDE_HUMAN : AI_BESIDE) + slip + .2f;
            }
        }
    }
    else if (m->yield_side != 0 && m->yield_side != l->pit_side)
    {
        m->yield_to = -1, m->yield_side = 0, m->yield_hold = 0;
    }
    if (yield_car >= 0)
    {
        const AiSeen *o = cars + yield_car;
        const float o_bias = o->d + ai_clamp(o->vd * .5f, -2.0f, 2.0f);
        const float o_line = ai_clamp(o_bias, -2.0f, 2.0f);
        const float left_at = ai_min(0.0f, o_line) - yield_clear;
        const float right_at = ai_max(0.0f, o_line) + yield_clear;
        const float need_hold = ai_clamp(v * 1.2f, 25.0f, 75.0f);
        const int left_ok = lo <= ai_min(0.0f, o_line) - yield_clear * .82f && ai_holds(l, c->s, c->half, ai_max(lo, left_at), need_hold) >= ai_min(need_hold, 24.0f);
        const int right_ok = hi >= ai_max(0.0f, o_line) + yield_clear * .82f && ai_holds(l, c->s, c->half, ai_min(hi, right_at), need_hold) >= ai_min(need_hold, 24.0f);
        const int sharp_now = ai_abs(curve_now) > .016f;
        const int o_left = o_bias < c->d - .7f || (o->d < -.9f && o->vd < -.3f);
        const int o_right = o_bias > c->d + .7f || (o->d > .9f && o->vd > .3f);
        const int can_left = left_ok && !o_left;
        const int can_right = right_ok && !o_right;
        if (m->yield_to == yield_car && m->yield_side != 0 && (m->yield_side < 0 ? can_left : can_right))
            yield_side = m->yield_side;
        else if (!sharp_now || m->yield_to == yield_car)
        {
            if (can_left && can_right)
            {
                if (ai_abs(bend) > .004f)
                    yield_side = bend > 0 ? 1 : -1;
                else if (ai_abs(o_bias) > .35f)
                    yield_side = o_bias > 0 ? -1 : 1;
                else
                    yield_side = hi >= -lo ? 1 : -1;
            }
            else if (can_right)
                yield_side = 1;
            else if (can_left)
                yield_side = -1;
        }
        if (yield_side != 0)
        {
            yield_target = ai_clamp(yield_side > 0 ? right_at : left_at, lo, hi);
            m->yield_to = yield_car;
            m->yield_side = yield_side;
            m->yield_hold = .7f;
        }
    }
    else if (m->yield_hold > 0)
    {
        m->yield_hold = ai_max(m->yield_hold - dt, 0);
        if (m->yield_hold <= 0)
            m->yield_to = -1, m->yield_side = 0;
    }

    /* where it could go: the line, where it is, the pit-entry line, the yielding side, the edges, and past each car ahead on either side */
    tried[tries++] = ai_clamp(m->want, lo, hi);
    tried[tries++] = ai_clamp(0, lo, hi);
    tried[tries++] = ai_clamp(m->offset, lo, hi);
    if (pit_soon)
        tried[tries++] = pit_at;
    if (yield_side != 0)
        tried[tries++] = yield_target;
    if (yield_car >= 0)
    {
        if (lo < -.5f)
            tried[tries++] = lo;
        if (hi > .5f)
            tried[tries++] = hi;
    }
    for (k = 0; k < n; k++)
        if (gap[k] > -1)
        {
            const AiSeen *o = cars + near[k];
            const float keep = c->half + o->half + (o->human ? AI_BESIDE_HUMAN : AI_BESIDE) + slip + .1f, at = ai_later(o, 1);
            const float least = o->human && o->vs > 5 ? c->half + o->half + .6f + slip : keep; /* (closer to it where the road leaves no more) */
            if (!(pit_soon && l->pit_side > 0) && at - least >= lo && at - keep <= hi)
                tried[tries++] = ai_max(at - keep, lo);
            if (!(pit_soon && l->pit_side < 0) && at + least <= hi && at + keep >= lo)
                tried[tries++] = ai_min(at + keep, hi);
        }
    fast = ai_min(free, v + 12);
    for (i = 0; i < tries; i++)
    {
        const float at = tried[i];
        float score = 0, gain = 0, effort = 0;
        int attack = 0, inside = 0; /* it goes on with a pass */
        for (k = 0; k < n; k++)
        {
            const AiSeen *o = cars + near[k];
            const float need = c->half + o->half + (o->human ? .5f : .3f);
            int him; /* the player, and driving: that one it is keen to get by */
            float t, there, want;
            if (gap[k] <= -1)
            {
                /* a car a lap ahead comes from behind: out of its way (unless we are lining up for the pits) */
                if (!pit_soon && o->progress - c->progress > l->length * .5f && back[k] > 0 && back[k] < 60 && o->vs > v - 1 && ai_abs(at - ai_clamp(o->d, -1.5f, 1.5f)) < need + .3f)
                    score -= 4;
                continue;
            }
            him = o->human && o->vs > 5;
            t = ai_clamp(gap[k] / ai_max(ai_max(v, fast - 4) - o->vs, .8f), 0, 5);
            there = ai_later(o, t);
            if (ai_abs(at - there) >= need && !(near[k] == m->dull && m->tired > 0 && gap[k] > 0) && !(o->human && o->vs > 5 && t > 1.2f && ai_abs(bend) > .004f && ai_abs(at - there * .4f) < need))
            {
                /* past it: worth it when the road is wide enough for long enough. It stays on the side it has chosen */
                const float quicker = ai_max(v - o->vs, 1.2f + ai_max(m->held, 0) * .5f);
                const float reach = v * ai_max(gap[k], 0) / quicker, takes = ai_min(v * (gap[k] + c->front + c->rear + o->front + o->rear + 3) / quicker, 220);
                const float holds = ai_max(ai_holds(l, c->s, c->half, at, takes), !him ? 0 : ai_beside(l, c->s, c->half, there, need, at > there ? 1 : -1, takes));
                /* on its other side from here: is there the time to cross behind it? */
                const int late = (c->d - there) * (at - there) < 0 && v > 8 && v - o->vs > 1 && ai_abs(at - c->d) / swing + .4f > 1.5f * gap[k] / (v - o->vs); /* (it brakes meanwhile) */
                /* and one that stands: is the gap long enough to turn out to that side? */
                const int cramped = o->still > 0 && v < 8 && gap[k] > 0 && need - (at > there ? c->d - there : there - c->d) > gap[k] * .38f;
                /* do not dive-bomb the player from behind into a sharp corner without a real speed advantage */
                const int divebomb = o->human && gap[k] > 1.5f && gap[k] < 14.0f && o->vs > 10.0f && v - o->vs < 4.5f && ai_abs(bend) > .012f && bend * at < 0;
                /* and is there a road on that side of it at all? */
                const AiStation *os = l->at + ai_station(l, o->s);
                const int walled = o->still > 0 && ai_abs(ai_clamp(at, ai_min(-(os->minus - c->half - AI_EDGE), 0), ai_max(os->plus - c->half - AI_EDGE, 0)) - there) < need;
                /* (when it has waited for long enough it goes for any room there is for the next seconds: it can still fall in again) */
                const float enough = him && (m->held > 1.5f / m->bold || near[k] == m->prey) ? ai_min(reach, v * 1.8f) : ai_min(reach, 180);
                if (holds >= enough && !late && !cramped && !walled)
                {
                    effort = ai_max(effort, 1.6f * (1 - holds / ai_max(takes, 1)));
                    if (near[k] == m->prey && (at > there ? 1 : -1) != m->side)
                        effort += 1.5f;
                    if (divebomb)
                        effort += m->held > 2 ? .5f : 2;
                    attack |= him && near[k] == m->prey;
                    if (him && gap[k] < 25 && m->held > 1.5f / m->bold)
                        inside |= (at > there ? 1 : -1) == next;
                    continue;
                }
                if (late || cramped || walled)
                    effort += 2;
            }
            /* behind it: what that costs, less the further away it is */
            want = ai_max(v - o->vs, ai_min(fast - o->vs, (m->held - .8f / m->bold) * 1.6f * m->bold));
            want = ai_max(want, 0) * (1 - ai_clamp(gap[k] / look, 0, 1) * .8f);
            gain = ai_max(gain, want);
        }
        if (pit_soon)
        {
            const float away = (at - pit_at) * -l->pit_side;
            const float close = 1.0f - ai_clamp(to_pit / pit_zone, 0, 1);
            if (away > .1f)
                score -= away * (3.0f + 6.0f * close);
        }
        if (yield_side != 0)
        {
            const float deficit = yield_side > 0 ? yield_target - at : at - yield_target;
            if (deficit > .15f)
                score -= yield_urg * ai_clamp(deficit / ai_max(yield_clear, 1.0f), .25f, 1.2f);
            if (at * yield_side < -.2f)
                score -= 2.5f;
        }
        score -= gain + effort;
        score -= ai_abs(at) * (.22f + 10 * ai_abs(bend)) * (attack ? .4f : 1);
        if (bend * at < 0) /* the inside: the shorter way */
            score += ai_min(ai_abs(at), 3) * 6 * ai_abs(bend);
        score += inside * .9f; /* it gets by where the other one has to go the longer way */
        score -= ai_abs(at - m->want) * .12f;
        if (i == 0)
            stay = score;
        if (score > best_score)
            best_score = score, best = at;
    }
    m->want = best_score > stay + (best == tried[1] || (pit_soon && best == pit_at) ? .05f : .35f) ? best : tried[0]; /* (back to the line whenever it can) */

    /* the car it is passing now: the nearest one ahead that it drives beside of. No nearer for seconds: it falls in behind and waits */
    {
        int prey = -1;
        float nearest = 0;
        for (k = 0; k < n; k++)
            if (gap[k] > -(cars[near[k]].front + cars[near[k]].rear + c->front + c->rear) && gap[k] < 25 && ai_abs(m->want - ai_later(cars + near[k], 1)) >= c->half + cars[near[k]].half && (prey < 0 || gap[k] < nearest) && back[k] < 0)
                prey = near[k], nearest = gap[k];
        m->since = ai_max(m->since - dt, 0);
        if (prey != m->prey && m->prey >= 0 && ai_gap(c->s, cars[m->prey].s, l->length) < 0)
            m->passed = m->prey, m->since = 15;
        if (prey != m->prey)
        {
            m->prey = prey;
            m->trying = 0;
            m->nearest = nearest;
            m->side = prey < 0 ? 0 : m->want > cars[prey].d ? 1 : -1;
        }
        else if (prey >= 0)
        {
            m->trying += dt;
            if (nearest < m->nearest - 1)
                m->nearest = nearest, m->trying = 0;
            else if (m->trying > 10 * m->bold && nearest > 0)
                m->dull = prey, m->tired = 5, m->held = ai_min(m->held, 0), m->trying = 0, m->prey = -1;
        }
    }

    /* it moves over, no faster than the ground allows; urgent avoidance reverses and moves immediately, and stops without overshoot */
    {
        const int urgent = (side || near_side) && ((cars_lo > -25 && m->offset < cars_lo - .1f) || (cars_hi < 25 && m->offset > cars_hi + .1f));
        const float most = urgent ? swing * 1.4f : swing;
        const float keen = urgent ? 3.5f : yield_side != 0 || pit_soon ? 2.0f : !passing && (m->offset < road_lo - .6f || m->offset > road_hi + .6f) ? 2.0f : 1.4f;
        float to, pull;
        int braking_rate;
        p->avoiding = side || near_side || urgent;
        if (urgent)
        {
            if ((m->want - m->offset) * m->rate < 0)
                m->rate = 0;
            if (cars_lo > -25 && m->offset < c->d && m->want > c->d)
                m->offset = c->d;
            if (cars_hi < 25 && m->offset > c->d && m->want < c->d)
                m->offset = c->d;
        }
        to = ai_clamp((m->want - m->offset) * keen, -most, most);
        braking_rate = (m->want - m->offset) * m->rate < 0 || (ai_abs(m->rate) > swing && ai_abs(m->want - m->offset) < .8f);
        pull = (urgent || braking_rate ? 9.5f : yield_side != 0 || pit_soon ? 4.8f : 3.2f) * grip;
        m->rate += ai_clamp(to - m->rate, -pull * dt, pull * dt);
        m->offset += m->rate * dt;
        if (!urgent && ai_abs(c->d - m->offset) > 2.5f && !(pit_soon && (c->d - m->offset) * l->pit_side < 0)) /* it was pushed off its way */
            m->offset += ai_clamp(c->d - m->offset, -4 * dt, 4 * dt);
        /* and whatever for, it stays on the road */
        if (m->offset < edge_lo)
            m->offset = ai_min(edge_lo, m->offset + 4 * dt), m->rate = ai_max(m->rate, 0);
        else if (m->offset > edge_hi)
            m->offset = ai_max(edge_hi, m->offset - 4 * dt), m->rate = ai_min(m->rate, 0);
    }

    /* and it never drives into the car before it, wherever it wants to go */
    m->rival = -1;
    for (k = 0; k < n; k++)
    {
        const AiSeen *o = cars + near[k];
        const float need = c->half + o->half + (o->human ? .3f : .15f), soon = c->d + ai_clamp(m->offset + m->rate * .5f - c->d, -1.2f, 1.2f), there = ai_later(o, .5f);
        float aim_d = soon;
        float mine_lo, mine_hi, other_lo, other_hi;
        if (o->still > 0)
        {
            const AiStation *os = l->at + ai_station(l, o->s);
            const float o_lo = ai_min(-(os->minus - c->half - AI_EDGE), 0), o_hi = ai_max(os->plus - c->half - AI_EDGE, 0);
            aim_d = ai_clamp(m->want, o_lo, o_hi);
        }
        mine_lo = ai_min(ai_min(c->d, soon), aim_d) - need;
        mine_hi = ai_max(ai_max(c->d, soon), aim_d) + need;
        other_lo = ai_min(o->d, there);
        other_hi = ai_max(o->d, there);
        const float room = 1 + .012f * v + (o->human ? .8f : 0) + ai_clamp(4 - o->vs, 0, 4) * 2.8f * ai_min(o->still, 1); /* (room to drive round one that stands) */
        const float keen = o->human && o->vs > 5 && free > o->vs + 1 ? ai_clamp(m->held * .5f, 0, 1) : 0; /* it is quicker, and was held up for long enough */
        float cap;
        if (gap[k] < -(c->front + o->rear) * .5f || other_hi < mine_lo || other_lo > mine_hi)
            continue;
        if (gap[k] < 0 && ai_abs(o->d - c->d) > (c->half + o->half) * .9f)
            continue; /* (beside it already: that is a matter of room) */
        cap = ai_chase(gap[k] - room * (1 - .4f * keen * ai_min(grip, 1)), o->vs, brake, grip, o->human, keen);
        /* round one that hardly moves, slowly: the gap is long enough to turn out of it */
        if (o->still > 0 && gap[k] > .5f && ai_abs(aim_d - there) >= need && need - ai_abs(there - c->d) < gap[k] * .42f)
            cap = ai_max(cap, 3 + ai_max(o->vs, 0));
        if (cap < p->speed)
            p->speed = cap, m->rival = near[k];
    }
    limited = p->speed < free - .5f && m->rival >= 0;
    if (pit_soon)
    {
        /* blocked on the pit side by another car alongside: ease just below its speed so it clears ahead and we can tuck in behind it */
        if (pit_block < AI_FAST && (l->pit_side < 0 ? cars_lo > l->pit_d + .5f : cars_hi < l->pit_d - .5f))
            p->speed = ai_min(p->speed, ai_max(pit_block - 3.5f, lift));
        /* carried wide away from the pit-entry side in a fast bend: ease off so the tyres can pull down to the entry line */
        if (v > 18.0f)
        {
            const float wide_pit = (c->d + c->vd * .4f - pit_at) * -l->pit_side;
            const float tol = p->avoiding ? .8f : 1.2f;
            if (wide_pit > tol)
            {
                const float ease = ai_clamp(1.0f - (wide_pit - tol) * .035f, .76f, .96f);
                p->speed = ai_min(p->speed, ai_max(free * ease, 18.0f));
            }
        }
    }
    if (v > 8) /* carried over the road's edge: off the throttle until it comes no further. (Sliding along it, as on dirt, costs nothing) */
    {
        const float wide = ai_over(l, c->s + v * .35f, c->half, c->d + c->vd * .35f);
        if (wide * c->vd > 0 && ai_abs(c->vd) > .5f && ai_abs(wide) > (wide * curve_now > 0 ? .2f : .5f))
            p->speed = ai_min(p->speed, v - ai_min(ai_abs(wide), .7f));
    }
    if (limited)
        m->held = ai_min(m->held + dt, 6);
    else
        m->held = m->held < 0 ? m->held + dt * .5f : ai_max(m->held - dt * (m->prey >= 0 && cars[m->prey].human && cars[m->prey].vs > 5 ? 0 : side ? .1f : .5f), 0);
    for (k = 0; k < n; k++) /* a car that laps it goes by (only once off-line or already alongside, never brake-checking on the line) */
        if (cars[near[k]].progress - c->progress > l->length * .5f && back[k] < 16 && gap[k] < 2 && cars[near[k]].vs > v - 2 && (ai_abs(c->d - cars[near[k]].d) > c->half + cars[near[k]].half || back[k] < 2))
            p->easy = .7f;
    m->prev_v = v;
}

/* ---- Whose fault a contact was ---- */

/* n: the way the first car was pushed (a unit vector); t: the way the road goes there; a, b: the cars' speeds before it; ahead: how far
 * the first car's middle was before the second's, along the road; length: the two half lengths together. 0 the second car's alone,
 * 1 the first's */
static inline float ai_blame(float nx, float ny, float tx, float ty, float ax, float ay, float bx, float by, float ahead, float length)
{
    const float along = nx * tx + ny * ty, across = nx * ty - ny * tx; /* across: to the right of the road */
    const float a_across = ax * ty - ay * tx, b_across = bx * ty - by * tx;
    const float a_along = ax * tx + ay * ty, b_along = bx * tx + by * ty;
    /* nose to tail: the one behind should have stopped */
    float tail = ai_clamp((ai_abs(ahead) / ai_max(length, 1) - .55f) / .3f, 0, 1) * ai_clamp((ai_abs(along) - .3f) / .4f, 0, 1);
    float rear = ahead > 0 ? 0 : 1;
    float to_a = ai_max(-a_across * across, 0), to_b = ai_max(b_across * across, 0), sides;
    /* unless the one ahead stood there because it had hardly any speed, or drove the wrong way: then nobody could tell */
    if (tail > 0 && (ahead > 0 ? a_along : b_along) < -2)
        rear = ahead > 0 ? 1 : 0;
    sides = to_a + to_b < .15f ? .5f : to_a / (to_a + to_b); /* side to side: the one that moved over */
    return rear * tail + sides * (1 - tail);
}
#ifdef __cplusplus
}
#endif
#endif
