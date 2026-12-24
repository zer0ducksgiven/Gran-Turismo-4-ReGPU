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

#define AI_CARS 64 /* the most cars of a race (GT4_GRID_MAX) */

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
} AiMind;

typedef struct AiPlan
{
    float speed;   /* no faster than this, for the cars around it (AI_FAST: free) */
    float easy;    /* 0 .. 1: how much of the throttle it uses (it lets a car a lap ahead by) */
    int squeezed;  /* no room beside another car */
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
    const float bend = ai_clamp(1 + p[now].curve * d, .6f, 1.6f);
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
        to = speeds[k] * ai_root(ai_clamp(1 + p[k].curve * d * .5f, .7f, 1.4f)); /* (it will have come nearer to the line) */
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
    m->rival = m->prey = m->dull = -1;
    m->side = 0;
    m->trying = m->nearest = m->tired = 0;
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

/* One frame's decision. free: how fast it could be without the others; brake: m/s2; grip: 1 on a dry road, less on others */
static inline void ai_plan(const AiLine *l, const AiSeen *cars, int count, int me, float free, float brake, float grip, float dt, AiMind *m, AiPlan *p)
{
    enum { NEAR = 14 };
    const AiSeen *c = cars + me;
    const float v = ai_max(c->vs, 0), look = ai_clamp(v * 2.2f, 24, 110);
    int near[NEAR], n = 0, i, k, tries = 0;
    float gap[NEAR], back[NEAR]; /* bumper to bumper: how far ahead of it that one is, and how far behind it */
    float lo, hi, road_lo, road_hi, edge_lo, edge_hi, cars_lo = -30, cars_hi = 30, slow = AI_FAST, tried[NEAR * 2 + 6], best = 0, best_score = -1e30f, stay = -1e30f, fast, bend;
    int side = 0, limited = 0, passing = 0;
    const float swing = ai_clamp(ai_min(.35f * v, 1.2f + .06f * v), .1f, 3.4f) * ai_root(grip); /* how fast it can move over */
    const float lift = ai_max(ai_min(free, 40) * .5f, 5); /* who gives way does no more than that: two that do it for each other would stop */
    const float slip = .45f * (1 - ai_min(grip, 1)); /* cars slide on such ground: more room */
    p->speed = AI_FAST;
    p->easy = 1;
    p->squeezed = 0;
    ai_room(l, c->s, c->half, ai_max(look, 90), v * .7f, &road_lo, &road_hi); /* (from far out it takes long to come back) */
    ai_room(l, c->s, c->half, v, v * .4f, &edge_lo, &edge_hi); /* the road's edge right here */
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
        if (to < -45 || to > look + 25)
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
        const float halves = c->half + o->half, keep = halves + (o->human ? AI_BESIDE_HUMAN : AI_BESIDE) + slip;
        const float quick = o->vs - v, away = o->d - c->d;
        const int right = away > 0 || (away == 0 && near[k] > me);
        float at, bound;
        const int beside = gap[k] < .5f && back[k] < .5f;
        if (!beside && !(gap[k] < 0 ? back[k] < (o->human ? 4.5f : 3) + ai_max(quick, 0) * 1.4f : gap[k] < 1.5f + ai_max(-quick, 0) * .5f))
            continue;
        if (ai_abs(away) < halves * .6f && !beside)
            continue; /* one behind the other: not a matter of room */
        side |= beside;
        at = o->d;
        {
            const float soon = ai_later(o, .45f);
            if (right ? soon < at : soon > at)
                at = soon;
            /* a corner that leaves it no room on its side: it will need some of ours, if its nose is up to our doors. If not, the corner
             * is ours, and it sees to that itself (below) */
            if (beside && ai_gap(c->s, o->s, l->length) + o->front > (o->human ? -.8f : 0))
            {
                float its_lo, its_hi;
                ai_room(l, o->s, o->half, ai_min(look, 60), v * .7f, &its_lo, &its_hi);
                at = right ? ai_min(at, its_hi) : ai_max(at, its_lo);
            }
        }
        bound = right ? at - keep : at + keep;
        if (!beside) /* it only comes no nearer */
            bound = right ? ai_max(bound, ai_min(c->d, m->offset)) : ai_min(bound, ai_max(c->d, m->offset));
        if (right)
            cars_hi = ai_min(cars_hi, bound);
        else
            cars_lo = ai_max(cars_lo, bound);
        passing |= o->human || o->vs < v * .8f - 2;
        if (o->vs >= v * .8f - 2 && beside && ai_gap(c->s, o->s, l->length) + o->front > 0)
            slow = ai_min(slow, o->vs);
        /* no room for both: the one that is behind, by its nose, gives way */
        if (beside && (right ? bound < road_lo - .25f : bound > road_hi + .25f))
        {
            const float nose = ai_gap(c->s + c->front, o->s + o->front, l->length);
            const int now = right ? bound < edge_lo : bound > edge_hi; /* it is at the narrow place */
            p->squeezed = 1;
            if (nose > (o->human ? .3f : ai_abs(away) < halves + .25f || now ? 0 : c->front))
                p->speed = ai_min(p->speed, ai_max(o->vs - 2, lift));
        }
    }
    lo = ai_max(road_lo, cars_lo);
    hi = ai_min(road_hi, cars_hi);
    if (lo > hi)
    {
        /* between two with no room for three: the one in the middle gives way */
        if (cars_lo > cars_hi + .5f && slow < AI_FAST)
            p->speed = ai_min(p->speed, ai_max(slow - 2, lift));
        /* no nearer to the others than to the road's own edge: what narrows further on can wait until one has given way,
         * or until it is past one that won't: the player, or one that is much slower */
        if (passing)
            ai_room(l, c->s, c->half, v * .5f, 0, &edge_lo, &edge_hi);
        lo = hi = ai_clamp(cars_lo > cars_hi ? (cars_lo + cars_hi) * .5f : road_lo > cars_hi ? cars_hi : cars_lo, edge_lo, edge_hi);
        p->squeezed = 1;
    }
    m->beside = side ? m->beside + dt : 0;
    m->tired = ai_max(m->tired - dt, 0);

    /* where it could go: the line, where it is, the edges, and past each car ahead on either side */
    tried[tries++] = ai_clamp(m->want, lo, hi);
    tried[tries++] = ai_clamp(0, lo, hi);
    tried[tries++] = ai_clamp(m->offset, lo, hi);
    for (k = 0; k < n; k++)
        if (gap[k] > -1)
        {
            const AiSeen *o = cars + near[k];
            const float keep = c->half + o->half + (o->human ? AI_BESIDE_HUMAN : AI_BESIDE) + slip + .1f, at = ai_later(o, 1);
            if (at - keep >= lo && at - keep <= hi)
                tried[tries++] = at - keep;
            if (at + keep >= lo && at + keep <= hi)
                tried[tries++] = at + keep;
        }
    bend = 0; /* the corner ahead: passing on its outside is the longer way */
    {
        const int first = ai_station(l, c->s), far = (int)(look / l->step);
        for (i = 0; i <= far; i += 2)
        {
            const float b = l->at[(first + i) % l->count].curve;
            if (ai_abs(b) > ai_abs(bend))
                bend = b;
        }
    }
    fast = ai_min(free, v + 12);
    for (i = 0; i < tries; i++)
    {
        const float at = tried[i];
        float score = 0, gain = 0, effort = 0;
        for (k = 0; k < n; k++)
        {
            const AiSeen *o = cars + near[k];
            const float need = c->half + o->half + (o->human ? .5f : .3f);
            float t, there, want;
            if (gap[k] <= -1)
            {
                /* a car a lap ahead comes from behind: out of its way */
                if (o->progress - c->progress > l->length * .5f && back[k] > 0 && back[k] < 40 && o->vs > v - 1 && ai_abs(at - ai_clamp(o->d, -1.5f, 1.5f)) < need + .3f)
                    score -= 3;
                continue;
            }
            t = ai_clamp(gap[k] / ai_max(ai_max(v, fast - 4) - o->vs, .8f), 0, 5);
            there = ai_later(o, t);
            if (ai_abs(at - there) >= need && !(near[k] == m->dull && m->tired > 0 && gap[k] > 0) && !(o->human && o->vs > 5 && t > 1.2f && ai_abs(bend) > .004f && ai_abs(at - there * .4f) < need))
            {
                /* past it: worth it when the road is wide enough for long enough. It stays on the side it has chosen */
                const float quicker = ai_max(v - o->vs, 1.2f + ai_max(m->held, 0) * .5f);
                const float reach = v * ai_max(gap[k], 0) / quicker, takes = ai_min(v * (gap[k] + c->front + c->rear + o->front + o->rear + 3) / quicker, 220);
                const float holds = ai_holds(l, c->s, c->half, at, takes);
                /* on its other side from here: is there the time to cross behind it? */
                const int late = (c->d - there) * (at - there) < 0 && v > 8 && v - o->vs > 1 && ai_abs(at - c->d) / swing + .4f > 1.5f * gap[k] / (v - o->vs); /* (it brakes meanwhile) */
                /* and one that stands: is the gap long enough to turn out to that side? */
                const int cramped = o->still > 0 && v < 8 && gap[k] > 0 && need - (at > there ? c->d - there : there - c->d) > gap[k] * .38f;
                if (holds >= ai_min(reach, 180) && !late && !cramped)
                {
                    effort = ai_max(effort, 1.6f * (1 - holds / ai_max(takes, 1)));
                    if (near[k] == m->prey && (at > there ? 1 : -1) != m->side)
                        effort += 1.5f;
                    continue;
                }
                if (late || cramped)
                    effort += 2;
            }
            /* behind it: what that costs, less the further away it is */
            want = ai_max(v - o->vs, ai_min(fast - o->vs, (m->held - .8f / m->bold) * 1.6f * m->bold));
            want = ai_max(want, 0) * (1 - ai_clamp(gap[k] / look, 0, 1) * .8f);
            gain = ai_max(gain, want);
        }
        score -= gain + effort;
        score -= ai_abs(at) * (.22f + 10 * ai_abs(bend)) ;
        if (bend * at < 0) /* the inside: the shorter way */
            score += ai_min(ai_abs(at), 3) * 6 * ai_abs(bend);
        score -= ai_abs(at - m->want) * .12f;
        if (i == 0)
            stay = score;
        if (score > best_score)
            best_score = score, best = at;
    }
    m->want = best_score > stay + (best == tried[1] ? .05f : .35f) ? best : tried[0]; /* (back to the line whenever it can) */

    /* the car it is passing now: the nearest one ahead that it drives beside of. No nearer for seconds: it falls in behind and waits */
    {
        int prey = -1;
        float nearest = 0;
        for (k = 0; k < n; k++)
            if (gap[k] > -(cars[near[k]].front + cars[near[k]].rear + c->front + c->rear) && gap[k] < 25 && ai_abs(m->want - ai_later(cars + near[k], 1)) >= c->half + cars[near[k]].half && (prey < 0 || gap[k] < nearest) && back[k] < 0)
                prey = near[k], nearest = gap[k];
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

    /* it moves over, no faster than the ground allows */
    {
        const float most = swing, pull = 3.2f * grip, keen = !passing && (m->offset < road_lo - .6f || m->offset > road_hi + .6f) ? 2 : 1.4f /* (the road ends there) */, to = ai_clamp((m->want - m->offset) * keen, -most, most);
        m->rate += ai_clamp(to - m->rate, -pull * dt, pull * dt);
        m->offset += m->rate * dt;
        if (ai_abs(c->d - m->offset) > 2.5f) /* it was pushed off its way */
            m->offset += ai_clamp(c->d - m->offset, -4 * dt, 4 * dt);
    }

    /* and it never drives into the car before it, wherever it wants to go */
    m->rival = -1;
    for (k = 0; k < n; k++)
    {
        const AiSeen *o = cars + near[k];
        const float need = c->half + o->half + (o->human ? .3f : .15f), soon = c->d + ai_clamp(m->offset + m->rate * .5f - c->d, -1.2f, 1.2f), there = ai_later(o, .5f);
        const float mine_lo = ai_min(c->d, soon) - need, mine_hi = ai_max(c->d, soon) + need, other_lo = ai_min(o->d, there), other_hi = ai_max(o->d, there);
        const float room = 1 + .012f * v + (o->human ? .8f : 0) + ai_clamp(4 - o->vs, 0, 4) * 2.8f * ai_min(o->still, 1); /* (room to drive round one that stands) */
        float cap;
        if (gap[k] < -(c->front + o->rear) * .5f || other_hi < mine_lo || other_lo > mine_hi)
            continue;
        if (gap[k] < 0 && ai_abs(o->d - c->d) > (c->half + o->half) * .9f)
            continue; /* (beside it already: that is a matter of room) */
        cap = ai_follow(gap[k] - room, o->vs, brake, grip, o->human);
        /* round one that hardly moves, slowly: the gap is long enough to turn out of it */
        if (o->still > 0 && gap[k] > .5f && ai_abs(m->want - there) >= need && need - ai_abs(there - c->d) < gap[k] * .42f)
            cap = ai_max(cap, 3 + ai_max(o->vs, 0));
        if (cap < p->speed)
            p->speed = cap, m->rival = near[k];
    }
    limited = p->speed < free - .5f && m->rival >= 0;
    if (limited)
        m->held = ai_min(m->held + dt, 6);
    else
        m->held = m->held < 0 ? m->held + dt * .5f : ai_max(m->held - dt * (side ? .1f : .5f), 0);
    for (k = 0; k < n; k++) /* a car that laps it goes by */
        if (cars[near[k]].progress - c->progress > l->length * .5f && back[k] < 12 && gap[k] < 0 && cars[near[k]].vs > v - 2)
            p->easy = .7f;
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
