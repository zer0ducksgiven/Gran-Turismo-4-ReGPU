/* Rygar Edition's weather since way 5 (rygar_weather.h, docs/RYGAR-EDITION-PLAN.md 5.8): no table of moments with something between
 * them, but a sky that is worked out for any millisecond of the race, and a ground that fills and dries under it.
 *
 *   the sky      fronts: clouds build, it begins, swells and eases in gusts, and clears. It falls in showers that drift over the
 *                course with the wind, or everywhere alike. How cold it is says how much of it is snow.
 *   the ground   the lap in RW_CELLS stretches. Each has its water (a film, in millimetres or so), the water on the racing line,
 *                which the cars drive dry, what stands in the hollows, and the snow on the road and beside it.
 *   a place      the film there, its puddle and its snow come from its stretch and from the ground's own unevenness.
 *
 * Plain arithmetic, no state of its own: the same for the grip (src/game/runtime/rygar_weather.c), the picture
 * (src/host/envlight.cpp, whose shader does rygar_climate_spot again: change both) and the unit tests. A replay works all of it out
 * again from the seed: any change to these numbers is a new RYGAR_WEATHER_VERSION. Included by rygar_weather.h alone. */
#ifndef GT4_RYGAR_CLIMATE_H
#define GT4_RYGAR_CLIMATE_H

static inline float rw_smooth(float a) { a = rw_unit(a); return a * a * (3 - 2 * a); }
static inline float rw_mix(float a, float b, float t) { return a + (b - a) * t; }
static inline float rw_most(float a, float b) { return a > b ? a : b; }
static inline int rw_floor(float a) { return (int)a - (a < (int)a); }
/* e to the -a, for a >= 0, to a thousandth (the game's code has no <math.h>) */
static inline float rw_fade(float a)
{
    const float b = a * .125f, c = 1 / (1 + b + b * b * (.5f + b * (1 / 6.0f))), d = c * c, e = d * d;
    return e * e;
}
/* A number that wanders between 0 and 1: another one at each whole t, smooth between them */
static inline float rw_wander(float t, unsigned seed)
{
    const int i = rw_floor(t);
    const float a = rw_noise(i, 0, seed);
    return a + (rw_noise(i + 1, 0, seed) - a) * rw_smooth(t - i);
}
/* The same over a plane */
static inline float rw_field(float x, float z, unsigned seed)
{
    const int i = rw_floor(x), k = rw_floor(z);
    const float t = rw_smooth(x - i), u = rw_smooth(z - k);
    const float a = rw_mix(rw_noise(i, k, seed), rw_noise(i + 1, k, seed), t), b = rw_mix(rw_noise(i, k + 1, seed), rw_noise(i + 1, k + 1, seed), t);
    return rw_mix(a, b, u);
}

/* --- the sky --- */
/* 0 before from, 1 between full and ease, 0 from gone on */
static inline float rw_swell(float t, float from, float full, float ease, float gone)
{
    if (t <= from || t >= gone)
        return 0;
    return t < full ? rw_smooth((t - from) / (full - from)) : t > ease ? rw_smooth((gone - t) / (gone - ease)) : 1;
}
/* How warm the hour is, -1 at 03:00 to 1 at 15:00 */
static inline float rw_warmth(float minute)
{
    float a = (minute - 180) / 720;
    a -= 2 * rw_floor(a * .5f);
    return 2 * rw_smooth(a < 1 ? a : 2 - a) - 1;
}
static inline float rygar_climate_degrees(const RygarClimate *c, float minute)
{
    return c->degrees + c->swing * (rw_warmth(minute) - rw_warmth(c->minute));
}
/* How much of what falls is snow, by the air: sleet between the two */
static inline float rygar_climate_snows(float degrees) { return 1 - rw_smooth((degrees + .5f) / 3); }
/* The sky at t milliseconds (it goes back before the race, for the ground to be as wet as it would be): all of it but the ground */
static inline void rygar_climate_sky(const RygarWeatherPlan *p, float t, RygarWeatherRow *r)
{
    const RygarClimate *c = &p->climate;
    const float s = t * .001f, slow = c->slow, calm = c->steady ? .25f : 1;
    float falls = 0, shut = 0, snows, morning, blows;
    int i;
    r->minute = c->minute + t * (1 / 60000.0f) * c->pace;
    r->clouds = c->open * (1 + .5f * calm * (rw_wander(s * slow / 90, p->seed ^ 0x11) - .5f));
    for (i = 0; i < c->fronts; ++i)
    {
        const RygarFront *f = c->front + i;
        const float e = f->power * rw_swell(t, f->from, f->full, f->ease, f->gone);
        /* (the clouds are there before it falls, and stay a little longer) */
        const float k = rw_swell(t, f->from - c->lead, f->from + (f->full - f->from) * .2f, f->gone - (f->gone - f->ease) * .2f, f->gone + c->lead * 1.5f);
        falls = falls + e - falls * e;
        shut = rw_most(shut, k * (1.35f + .65f * rw_unit(f->power * 1.3f)));
        r->clouds = rw_mix(r->clouds, rw_most(shut, r->clouds), k);
    }
    r->clouds = r->clouds > 2 ? 2 : r->clouds;
    if (falls > 0) /* gusts and lulls */
        falls = rw_unit(falls * (1 + calm * (.52f * (rw_wander(s * slow / 37, p->seed ^ 0x22) - .5f) + .30f * (rw_wander(s * slow / 11, p->seed ^ 0x33) - .5f))));
    snows = rygar_climate_snows(rygar_climate_degrees(c, r->minute));
    r->rain = falls * (1 - snows);
    r->snow = falls * snows;
    r->fog = c->fog * (1 + .4f * calm * (rw_wander(s * slow / 120, p->seed ^ 0x44) - .5f));
    if (c->fog_lifts)
    {
        morning = r->minute - 1440 * rw_floor(r->minute / 1440);
        r->fog *= morning < 720 ? rw_smooth((570 - morning) / 150) : rw_smooth((morning - 1290) / 150);
    }
    r->fog = rw_unit(r->fog);
    blows = 1 + .30f * calm * (rw_wander(s / 6, p->seed ^ 0x55) - .5f);
    r->wind_x = c->wind_x * blows;
    r->wind_z = c->wind_z * blows;
    r->cloud_speed = c->cloud_speed;
}
/* How much of it falls at a place of the course, beside what the sky holds: 1, or in showers 0 to 1.3 */
#define RW_SHOWER_MOST 1.3f
static inline float rygar_climate_shower(const RygarClimate *c, float x, float z, float t)
{
    float n;
    if (!(c->scatter > 0))
        return 1;
    x = (x - c->drift_x * t * .001f) / c->size;
    z = (z - c->drift_z * t * .001f) / c->size;
    n = .72f * rw_field(x, z, c->shower_seed) + .28f * rw_field(x * 1.7f - z * 1.2f + 7.3f, x * 1.2f + z * 1.7f + 2.9f, c->shower_seed ^ 0x9E37);
    return rw_mix(1, RW_SHOWER_MOST * rw_smooth((n - c->gaps) / .34f), c->scatter);
}

/* --- the ground --- */
/* A state at the race's start, and the time of one step of it in milliseconds. */
static inline int rygar_climate_step(const RygarClimate *c) { return c->slow < 1 ? 4000 : 250; }
/* The water a road keeps under so much rain: a drizzle never floods it */
static inline float rygar_climate_full(float rain) { return rain * (2.9f - .45f * rain); }
/* What is next to nothing is nothing, once it gets less: the quick shaders are for a road that is dry */
static inline float rw_dries(float a, float was, float least, float most) { return a <= 0 || (a < least && a <= was) ? 0 : a > most ? most : a; }
/* One step of it, at t. at: how much of the sky's rain falls on each stretch; passed: how many cars have gone over it since the last */
static inline void rygar_ground_step(RygarGround *g, const RygarWeatherPlan *p, float t, const float *at, const unsigned char *passed)
{
    const RygarClimate *c = &p->climate;
    RygarWeatherRow now;
    float dt, sun, degrees, blows, fill, dry, sink, stays, seep, gone, melt, white, wet_floor;
    int i;
    rygar_climate_sky(p, t, &now);
    dt = rygar_climate_step(c) * .001f * c->slow;
    sun = p->way >= 4 ? rygar_weather_sun_at(&now, 370.0f, 1100.0f) : 0;
    degrees = rygar_climate_degrees(c, now.minute);
    blows = rw_unit((rw_most(c->wind_x, -c->wind_x) + rw_most(c->wind_z, -c->wind_z)) / 8);
    fill = rw_fade(dt / 70);
    dry = rw_fade(dt * (1 + .7f * sun + .3f * blows + .02f * rw_most(degrees - 10, 0)) / 170);
    gone = dt * .0010f * (1 + sun + .5f * blows);
    sink = rw_fade(dt / 80);  /* the hollows fill */
    stays = rw_fade(dt * (1 + .6f * sun) / 480); /* and keep it longest */
    seep = 1 - rw_fade(dt / 110);
    melt = degrees > 0 || sun > 0 ? dt * (.0011f * rw_most(degrees, 0) + .0010f * sun) : 0;
    white = now.snow * dt * .0065f;
    wet_floor = c->keep_wet;
    for (i = 0; i < RW_CELLS; ++i)
    {
        const float rain = now.rain * at[i], full = rygar_climate_full(rain > 1 ? 1 : rain), lies = white * at[i];
        float thaw = g->snow[i] < melt ? g->snow[i] : melt;
        float w = g->wet[i], l = g->line[i];
        const float road = rw_mix(1, .35f, rw_unit(w * 1.5f)); /* (on a wet road snow melts as it falls, at first) */
        thaw = c->keep_snow > 0 ? 0 : thaw;
        w = full + (w - full) * (full > w ? fill : dry) + thaw * .8f + lies * (1 - road) * .5f;
        l = full + (l - full) * (full > l ? fill : dry) + thaw * .8f + lies * (1 - road) * .5f;
        l += (w - l) * seep * rw_unit(w);
        if (passed[i]) /* what the tyres take away */
        {
            const float off = passed[i] > 8 ? .25f : passed[i] * .035f;
            l -= l * off;
            g->track[i] -= g->track[i] * off * .5f;
        }
        if (full <= .02f)
            w -= gone, l -= gone * 1.2f;
        w = w < wet_floor ? wet_floor : w;
        l = l < wet_floor * .4f ? wet_floor * .4f : l;
        g->wet[i] = rw_dries(w, g->wet[i], .004f, 3);
        g->line[i] = rw_dries(l, g->line[i], .004f, 3);
        w = g->wet[i] > g->pool[i] ? g->wet[i] + (g->pool[i] - g->wet[i]) * sink : g->wet[i] + (g->pool[i] - g->wet[i]) * stays - (full <= .02f ? gone * .4f : 0);
        g->pool[i] = rw_dries(w, g->pool[i], .02f, 3);
        w = g->snow[i] - thaw + lies * road;
        g->snow[i] = rw_dries(w, g->snow[i], .002f, 1.4f);
        w = g->track[i] - thaw * 1.1f + lies * road;
        g->track[i] = rw_dries(w, g->track[i], .002f, g->snow[i]);
        w = g->beside[i] - thaw * .7f + lies * 2.2f;
        g->beside[i] = rw_dries(w, g->beside[i], .002f, 1.4f);
    }
}
/* How the shower lies over the stretches; x, z: where each of them is. halves: more of it on the second half of the lap (Sunday Cup) */
static inline void rygar_ground_showers(const RygarWeatherPlan *p, float t, const float *x, const float *z, float *at)
{
    int i;
    for (i = 0; i < RW_CELLS; ++i)
        at[i] = p->heavy_rain > 0 ? rw_mix(1, p->climate.heavy, rygar_weather_heavy(p, (i + .5f) / RW_CELLS)) : rygar_climate_shower(&p->climate, x[i], z[i], t);
}
/* Goes on to ms (or begins again, when that lies behind it). False: nothing has changed */
static inline int rygar_ground_go(RygarGround *g, const RygarWeatherPlan *p, unsigned ms, const float *x, const float *z)
{
    const RygarClimate *c = &p->climate;
    const int step = rygar_climate_step(c), to = (int)(ms / (unsigned)step);
    static const unsigned char nobody[RW_CELLS] = { 0 };
    int i, changed = 0;
    if (!g->begun || to < g->steps)
    {
        /* as wet as the hours before have left it */
        for (i = 0; i < RW_CELLS; ++i)
        {
            g->wet[i] = c->wet0, g->pool[i] = c->wet0 * .9f, g->line[i] = c->wet0 * .8f;
            g->snow[i] = c->snow0, g->track[i] = c->snow0 * .85f, g->beside[i] = c->snow0;
            g->passed[i] = 0;
        }
        g->begun = changed = 1, g->shown = 0;
        g->steps = c->fronts ? -(int)(480000 / c->slow) / step : 0; /* (else nothing has fallen before it) */
    }
    for (; g->steps < to; ++g->steps, changed = 1)
    {
        if (g->steps % 8 == 0 || !g->shown)
            rygar_ground_showers(p, (float)g->steps * step, x, z, g->at), g->shown = 1;
        rygar_ground_step(g, p, (float)g->steps * step, g->at, g->steps < 0 ? nobody : g->passed);
        if (g->steps >= 0)
            for (i = 0; i < RW_CELLS; ++i)
                g->passed[i] = 0;
    }
    if (changed)
    {
        float wet = 0, pool = 0, snow = 0, beside = 0;
        g->most_wet = g->most_snow = 0;
        for (i = 0; i < RW_CELLS; ++i)
        {
            wet += g->wet[i], pool += g->pool[i], snow += g->snow[i], beside += g->beside[i];
            g->most_wet = rw_most(g->most_wet, rw_most(g->wet[i], g->pool[i]));
            g->most_snow = rw_most(g->most_snow, rw_most(g->snow[i], g->beside[i]));
        }
        g->mean_wet = wet / RW_CELLS, g->mean_pool = pool / RW_CELLS, g->mean_snow = snow / RW_CELLS, g->mean_beside = beside / RW_CELLS;
    }
    return changed;
}
/* What the menus and the automation call wet and white: how far the road is there, all round */
static inline void rygar_ground_shown(const RygarGround *g, RygarClimate *c)
{
    c->shown_wet = rw_smooth(g->mean_wet / .85f);
    c->shown_snow = rw_smooth((g->mean_snow - .06f) / .40f);
}

/* --- a place --- */
typedef struct RygarSpot
{
    float film, pool, white; /* millimetres; how much of a puddle, how white it is, 0..1 */
} RygarSpot;
/* The ground's unevenness: 0 a rise, 1 a hollow */
static inline float rygar_climate_hollow(float x, float z)
{
    return .62f * rw_field(x * .1067f + z * .080f, z * .1067f - x * .080f, 0x3C6EF372u) + .38f * rw_field(x * .34f - z * .12f + 5.7f, z * .34f + x * .12f + 1.3f, 0xA54FF53Au);
}
/* How much of the racing line's own water counts so many metres beside it */
static inline float rygar_climate_line(float metres)
{
    metres = metres < 0 ? -metres : metres;
    return 1 - rw_smooth((metres - 1.1f) / 2.2f);
}
/* cell: wet, line, pool, snow, track of the place along the lap. aside: from the racing line, metres; flat: 1 level, 0 a slope */
static inline void rygar_climate_spot(const float cell[5], float x, float z, float aside, float flat, unsigned seed, RygarSpot *s)
{
    const float on = rygar_climate_line(aside);
    const float water = rw_mix(cell[0], cell[1], on), snow = rw_mix(cell[3], cell[4], on);
    s->film = s->pool = s->white = 0;
    if (water > 0 || cell[2] > 0)
    {
        const float hollow = rygar_climate_hollow(x, z), swept = cell[0] > .01f ? rw_unit(water / cell[0]) : 1;
        s->film = water * (.65f + .7f * hollow);
        s->pool = flat * rw_smooth((hollow - (.775f - .172f * cell[2] * (.4f + .6f * swept))) / .20f) * rw_unit(cell[2] * 4);
    }
    if (snow > 0)
        s->white = rw_smooth((snow * (.45f + 1.1f * rw_field(x * .015625f, z * .015625f, seed)) - .06f) / .40f);
}
/* A level road keeps its puddles, a banked one or a hill doesn't. up: y of its upward normal */
static inline float rygar_climate_flat(float up) { return rw_smooth((up - .985f) / .013f); }
/* The five numbers of a place along the lap */
static inline void rygar_ground_cell(const RygarGround *g, float along, float cell[5])
{
    float a = rw_wrap(along) * RW_CELLS - .5f, t;
    int i, k;
    a = a < 0 ? a + RW_CELLS : a;
    i = (int)a % RW_CELLS, k = (i + 1) % RW_CELLS;
    t = a - (int)a;
    cell[0] = rw_mix(g->wet[i], g->wet[k], t);
    cell[1] = rw_mix(g->line[i], g->line[k], t);
    cell[2] = rw_mix(g->pool[i], g->pool[k], t);
    cell[3] = rw_mix(g->snow[i], g->snow[k], t);
    cell[4] = rw_mix(g->track[i], g->track[k], t);
}

/* --- the grip there ---
 * GT4 has three roads: dry, wet and snow, each with its own tyre curves. Between them this tyre's grip is worked out from its own on each
 * (wet, snow: beside a dry road's); the road that is nearer gets what is missing as a factor (left through its own share). So it never
 * jumps where the one takes over. */
typedef struct RygarHold
{
    int ground;  /* RYGAR_DRY, _WET, _SNOW, _ICE */
    float left;  /* of a dry road's grip */
    float loose; /* for the hands, 0..1 */
} RygarHold;
static inline float rygar_climate_soaked(float film) { return rw_smooth(film / .85f); }
static inline void rygar_climate_hold(const RygarSpot *s, float degrees, float speed, float wet, float snow, RygarHold *h)
{
    const float soaked = rygar_climate_soaked(s->film);
    /* a full film grips as Tsukuba Wet's road does, a cloudburst's less; over a puddle the tyre swims the more the faster it is */
    const float swims = 1 - .13f * s->pool * rw_unit((speed - 18) / 30);
    const float water = rw_mix(1, wet * (1.10f - .18f * rw_unit((s->film - .85f) / 1.6f)), soaked) * swims;
    const float ice = rw_smooth((-degrees - 1) / 5) * rw_smooth((s->white - .75f) * 4) * .5f;
    const float white = snow * rw_mix(.74f, .58f, ice) * (1 - .08f * soaked);
    h->left = rw_mix(water, white, s->white);
    h->loose = rw_mix(.35f * soaked + .35f * rw_unit(s->film / 2.3f), .8f + .2f * ice, s->white);
    if (s->white > .5f)
        h->ground = ice > .25f ? RYGAR_ICE : RYGAR_SNOW;
    else if (soaked > .35f || s->pool > .5f)
        h->ground = RYGAR_WET;
    else
        h->ground = RYGAR_DRY;
}

/* --- the plan --- */
static inline void rw_front(RygarClimate *c, float from, float gone, float up, float down, float power, float whole)
{
    RygarFront *f = c->front + c->fronts;
    const float length = gone - from;
    if (c->fronts >= RW_FRONTS || !(length > 0) || gone < 0 || from > whole)
        return;
    if (up + down > length * .9f) /* (a short one has no time to be steady) */
    {
        const float k = length * .9f / (up + down);
        up *= k, down *= k;
    }
    f->from = from, f->full = from + up, f->ease = gone - down, f->gone = gone, f->power = power;
    c->fronts++;
}
/* The fronts of a race of so many milliseconds. The odds are those of the ways before: rw_chance for each four minutes (an hour in the
 * endurance races), none to two fronts in Extreme and the day-long ones; when each begins and ends is a draw of its own. (One draw a
 * variable, never two among a call's arguments: each compiler takes those in its own order, and a replay goes from one to the other) */
static inline void rw_fronts_of(RygarWeatherPlan *p, unsigned *s, float whole, float odds)
{
    RygarClimate *c = &p->climate;
    const int category = p->category, light = category == RW_LIGHT || category >= RW_LIGHT_A;
    const int few = category == RW_EXTREME || (category == RW_ENDURANCE && whole >= RW_DAY_RACE_MS);
    const float k = 1 / c->slow;
    int i, n;
    if (category == RW_BEGINNER || !(odds > 0))
        return;
    if (few)
    {
        const float unit = category == RW_EXTREME ? (whole / 22 > 60000 ? whole / 22 : 60000) : 3600000.0f;
        n = rw_word(s) % 3;
        for (i = 0; i < 2; ++i)
        {
            const float keep = rw_random(s), length = (1.5f + 3.5f * rw_random(s)) * unit, at = rw_random(s), power = .10f + rw_random(s) * (c->fronts ? .40f : .90f);
            const float up = (45 + 50 * rw_random(s)) * 1000 * k, down = (60 + 90 * rw_random(s)) * 1000 * k;
            const int is = odds <= 1 ? i < n && keep < odds : i < n || keep < (odds - 1) * .5f;
            if (is)
                rw_front(c, at * (whole + length * .6f) - length * .8f, at * (whole + length * .6f) + length * .2f, up, down, power, whole);
        }
        return;
    }
    if (category == RW_LIGHT || category == RW_LIGHT_A)
    {
        /* one, somewhere about the race: it begins in it, ends in it, or lasts */
        if (rw_random(s) < rw_chance(category, 0, odds))
        {
            const float length = (.45f + 1.1f * rw_random(s)) * whole, from = -length * .75f + rw_random(s) * (whole * .75f + length * .55f);
            const float up = (40 + 50 * rw_random(s)) * 1000, down = (60 + 60 * rw_random(s)) * 1000, strong = .06f + .28f * rw_random(s);
            rw_front(c, from, from + length, up, down, strong, whole);
        }
        return;
    }
    {
        const float unit = category == RW_ENDURANCE ? 3600000.0f : 240000.0f;
        RygarWeatherRow before = { 0 };
        float from = 0, power = 0, mild = 1;
        int wet = 0, count = 0;
        n = (int)(whole / unit) + (category == RW_ENDURANCE ? 2 : 1);
        n = n < 2 ? 2 : n > 24 ? 24 : n;
        for (i = 0; i <= n; ++i)
        {
            const float draw = rw_random(s), size = rw_random(s), early = rw_random(s);
            const int falls = i < n && draw < rw_chance(category, i ? &before : 0, odds);
            const float edge = (i - .35f + .7f * early) * (whole / (n - 1)) * (n > 2 ? 1 : .8f);
            if (falls && !wet)
                from = i ? edge : -early * whole / n - 30000 * k, power = 0, count = 0;
            if (falls)
                power += light ? .06f + .26f * size : .08f + .92f * size, count++;
            if (!falls && wet)
            {
                const float up = (45 + 60 * rw_random(s)) * 1000 * k, down = (60 + 90 * rw_random(s)) * 1000 * k;
                rw_front(c, from, edge, up, down, power / count * mild, whole);
            }
            wet = falls;
            before.rain = falls ? 1 : 0;
        }
    }
}
/* What the way before has made of the seed (its hour, its clouds, its showers' kind, its weeks) goes into a sky without steps */
static inline void rygar_climate_plan(RygarWeatherPlan *p, const char *label, unsigned duration_ms, float odds)
{
    static const RygarClimate nothing = { 0 };
    RygarClimate *c = &p->climate;
    unsigned s = p->seed * 0x9E3779B1u ^ 0xC2B2AE35u;
    const float whole = duration_ms < 60000 ? 60000.0f : (float)duration_ms, winter = rygar_weather_winter(p->month, p->day);
    const int category = p->category, light = category == RW_LIGHT || category >= RW_LIGHT_A, sunday = rygar_weather_sunday(label);
    const int week = category != RW_ENDURANCE && category != RW_NONE && !sunday && (unsigned)p->day - 22 <= 6 && (p->month == 12 || p->month == 7)
        && (p->month == 12 ? p->rows[0].cover == 1 : p->rows[0].wet == 1 && p->rows[0].rain == 0);
    const int mode = p->rows[0].ground_mode, cold = rw_random(&s) < winter;
    float a, b, blows;
    *c = nothing;
    if (category == RW_NONE || p->count < 1)
        return;
    c->whole = whole;
    c->minute = p->rows[0].minute;
    c->pace = category == RW_ENDURANCE ? 1 : category == RW_EXTREME ? 60 : 30;
    c->slow = category == RW_ENDURANCE ? .2f : 1;
    c->lead = 75000 / c->slow;
    c->open = rw_random(&s) * 1.5f;
    if (rw_random(&s) < RW_CLEAR)
        c->open = 0;
    c->cloud_speed = .3f + rw_random(&s) * 2;
    c->wind_x = (rw_random(&s) - .5f) * 12;
    c->wind_z = (rw_random(&s) - .5f) * 6;
    a = rw_random(&s), b = rw_random(&s);
    c->fog = a < (odds == 1 ? .28f : .28f * odds) && category != RW_BEGINNER ? b * (light ? .22f : .85f) : 0;
    c->fog_lifts = category == RW_EXTREME || (category == RW_ENDURANCE && whole >= RW_DAY_RACE_MS);
    /* cold: snow. One winter's race in five is near enough to nought for sleet, and may turn */
    a = rw_random(&s), b = rw_random(&s);
    c->degrees = cold ? (a < .22f ? .2f + 2.2f * b : -4.5f + 4 * b) : 4 + 16 * (1 - winter) + 5 * b;
    c->swing = cold ? 1 : 3;
    /* everywhere alike, in broad bands, or in small showers (the ways before: the whole lap, a sector, patches) */
    c->shower_seed = rw_word(&s);
    c->scatter = mode == RW_ALL ? 0 : mode == RW_SECTOR ? .85f : 1;
    c->size = mode == RW_SECTOR ? 1500.0f : 850.0f;
    c->gaps = mode == RW_SECTOR ? .26f : .34f;
    blows = rw_most(c->wind_x, -c->wind_x) + rw_most(c->wind_z, -c->wind_z);
    c->drift_x = (blows > .1f ? c->wind_x / blows : 1) * (5 + blows) * c->slow * 1.5f;
    c->drift_z = (blows > .1f ? c->wind_z / blows : 0) * (5 + blows) * c->slow * 1.5f;
    rw_fronts_of(p, &s, whole, odds);
    /* the day after a front: wet or white, under a sky that clears */
    a = rw_random(&s), b = rw_random(&s);
    if (!c->fronts && category != RW_BEGINNER && category != RW_ENDURANCE && a < .22f * odds)
        *(cold ? &c->snow0 : &c->wet0) = .25f + .9f * b, c->open *= .5f;
    if (week && p->month == 12)
        c->snow0 = c->keep_snow = 1, c->degrees = -4, c->swing = 1;
    else if (week)
        c->fronts = 0, c->fog = 0, c->open *= .4f, c->wet0 = 1.0f, c->keep_wet = .55f;
    if (sunday) /* the first Sunday Cup's own sky: its rows' (rygar_weather_plan) */
    {
        c->fronts = 0, c->fog = 0, c->wet0 = c->snow0 = 0, c->scripted = 1, c->scatter = 0;
        c->degrees = 14;
        if (p->heavy_rain > 0)
        {
            c->fronts = 1, c->steady = 1;
            c->front[0].from = -900000, c->front[0].full = -840000, c->front[0].ease = 3.0e8f, c->front[0].gone = 3.1e8f;
            c->front[0].power = p->rows[0].rain, c->heavy = p->heavy_rain / p->rows[0].rain;
        }
    }
}
/* Arcade's own choice of a sky or an hour: that hour stands still, that sky stays, in gusts of its own */
static inline void rygar_climate_choose(RygarWeatherPlan *p, int time, int sky)
{
    RygarClimate *c = &p->climate;
    const RygarWeatherRow *r = p->rows;
    if (time > 0)
        c->minute = r->minute, c->pace = 0;
    if (sky <= 0)
        return;
    c->fronts = 0, c->open = r->clouds, c->fog = r->fog, c->fog_lifts = 0, c->steady = 1, c->scatter = 0;
    c->wet0 = c->snow0 = c->keep_wet = c->keep_snow = 0;
    if (r->rain + r->snow > 0)
    {
        c->fronts = 1;
        c->front[0].from = -900000, c->front[0].full = -840000, c->front[0].ease = 3.0e8f, c->front[0].gone = 3.1e8f, c->front[0].power = r->rain + r->snow;
    }
    c->degrees = r->snow > 0 ? -3.0f : c->degrees < 6 ? 6 : c->degrees;
    c->swing = r->snow > 0 ? 0 : c->swing;
    c->snow0 = r->snow > 0 ? .8f : 0;
}
/* The noises a race can need: 4 a wet road's, 8 a white one's */
static inline int rygar_climate_noises(const RygarWeatherPlan *p)
{
    const RygarClimate *c = &p->climate;
    const int falls = c->fronts > 0;
    return (c->wet0 > 0 || c->snow0 > 0 || (falls && rygar_climate_snows(c->degrees + 2 * c->swing) < 1) ? 4 : 0)
        | (c->snow0 > 0 || (falls && rygar_climate_snows(c->degrees - 2 * c->swing) > 0) ? 8 : 0);
}
/* p->now at ms (rygar_weather_at) */
static inline void rygar_climate_at(RygarWeatherPlan *p, unsigned ms)
{
    RygarWeatherRow r = p->rows[0];
    const RygarClimate *c = &p->climate;
    if (c->scripted) /* (the hours, clouds and mist of its rows) */
        r = p->now;
    else
        rygar_climate_sky(p, (float)ms, &r);
    if (c->scripted && c->fronts)
    {
        RygarWeatherRow falls = r;
        rygar_climate_sky(p, (float)ms, &falls);
        r.rain = falls.rain, r.snow = falls.snow;
    }
    r.at_ms = ms;
    r.air_seed = 0;
    r.wet = rw_unit(c->shown_wet), r.cover = rw_unit(c->shown_snow);
    p->now = r;
    p->wet_out = p->wet_in = r.wet;
    p->cover_out = p->cover_in = r.cover;
}
#endif
