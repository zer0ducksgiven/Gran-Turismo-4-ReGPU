/* The computer drivers as they were in 0.10.7 and 0.10.8 (VERSION 1 in ai_driver.c): a replay is driven by the ones its race had, so
 * these stay for the replays people have kept. Not for new races, and not to be changed: ai_driver.h has the drivers of today, and
 * what the two share. GT4_AI_VERSION=1 (tests) races with these. */
#ifndef GT4_AI_DRIVER_1_H
#define GT4_AI_DRIVER_1_H
#include "ai_driver.h"

/* The brakes a car has to use now, 1: all of it, for the corners ahead; *speed: no faster than this where it is.
 * speeds: how fast it can take each piece; now: the piece it is on; reach: how far it needs from full speed (the search's end);
 * brake: what its brakes and its tyres can do there, m/s2 */
static inline float ai_corners_1(const AiPiece *p, const float *speeds, int count, int now, float s, float length, float v, float d, float brake, float *speed)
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

/* One frame's decision. free: how fast it could be without the others; brake: m/s2; grip: 1 on a dry road, less on others */
static inline void ai_plan_1(const AiLine *l, const AiSeen *cars, int count, int me, float free, float brake, float grip, float dt, AiMind *m, AiPlan *p)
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
#endif
