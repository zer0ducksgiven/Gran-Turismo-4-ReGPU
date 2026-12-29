/* Rygar Edition's weather as plain arithmetic (docs/RYGAR-EDITION-PLAN.md, 5.8): the plan of a race from a seed, what it is
 * like at a moment and at a place, and the grip it leaves. Shared by the game's side (src/game/runtime/rygar_weather.c), the
 * host's and the unit tests; no state of its own.
 *
 * A replay keeps only the seed and works the plan out again: any change to the numbers below is a new RYGAR_WEATHER_VERSION,
 * and the old way stays for the replays made with it.
 * Adapted from the PS2 mod "Gran Turismo 4 Rygar Edition" 1.3.3 (rygar_weather_plan.c, rygar_weather_render.c, rygar_grip.c)
 * by its author's permission (appendix B of the plan). With the odds at 1 it gives the very same plans. */
#ifndef GT4_RYGAR_WEATHER_H
#define GT4_RYGAR_WEATHER_H

#define RYGAR_WEATHER_VERSION 5 /* 5: a sky and a ground without steps (rygar_climate.h); 4: rain and snow form only where it falls, seasonal daylight and twilight; 3: some skies without a cloud (rygar_weather_clear); 2: a wet road is GT4's own wet road, a white one its snow; 1: the tyres' grip alone, coming slowly */
#define RW_MAX_ROWS 24
/* RW_LIGHT: Professional and regional cups without a licence or with B. A raises the odds of rain and snow, IB changes during the
 * race, IA has a little more of both and more weather in a part of the lap only. */
enum { RW_NONE, RW_BEGINNER, RW_LIGHT, RW_EXTREME, RW_ENDURANCE, RW_LIGHT_A, RW_LIGHT_IB, RW_LIGHT_IA };
enum { RW_ALL, RW_SECTOR, RW_PATCHES }; /* where: the whole lap, one stretch of it, patches of road */

typedef struct RygarWeatherRow
{
    unsigned at_ms;
    float minute, clouds, cloud_speed, fog, rain, snow, wet, cover, wind_x, wind_z; /* minute: of the day, on past 1440; clouds 0..2, the others 0..1 */
    unsigned ground_seed, air_seed, transition_ms;
    int ground_mode, air_mode;
} RygarWeatherRow;
/* Way 5 (rygar_climate.h): when it falls. Milliseconds from the line, below 0 before it */
#define RW_FRONTS 12
typedef struct RygarFront
{
    float from, full, ease, gone, power;
} RygarFront;
typedef struct RygarClimate
{
    int fronts, steady, scripted, fog_lifts; /* steady: a sky that was chosen; scripted: the hours, clouds and mist are the rows' */
    float whole, minute, pace, slow;         /* the race, ms; the hour at the line, minutes of it a minute; how fast weather goes (the endurance races': 1/5) */
    float lead, open, cloud_speed, fog;      /* how long the clouds are there before; the clouds without a front */
    float wind_x, wind_z, degrees, swing;    /* at the line; how much warmer the day makes it */
    float scatter, size, gaps, drift_x, drift_z; /* of the showers: 0 everywhere alike; metres; how much stays dry between; metres a second */
    unsigned shower_seed;
    float heavy;                             /* the second half of the lap beside the first (heavy_rain) */
    float wet0, snow0, keep_wet, keep_snow;  /* on the ground at the start; no less than that */
    float shown_wet, shown_snow;             /* what the ground is like now, all round (rygar_ground_go) */
    RygarFront front[RW_FRONTS];
} RygarClimate;
/* The ground of way 5, in stretches of the lap */
#define RW_CELLS 256
typedef struct RygarGround
{
    float wet[RW_CELLS], line[RW_CELLS], pool[RW_CELLS], snow[RW_CELLS], track[RW_CELLS], beside[RW_CELLS]; /* line, track: on the racing line; beside: the snow off the road */
    float at[RW_CELLS];              /* how much of the sky's rain falls there */
    unsigned char passed[RW_CELLS];  /* cars since the last step */
    int begun, shown, steps;
    float most_wet, most_snow, mean_wet, mean_pool, mean_snow, mean_beside;
} RygarGround;
typedef struct RygarWeatherPlan
{
    unsigned seed;
    int category, count, year, month, day;
    int lamps;    /* the cars' */
    int sheltered; /* roofed road keeps dry (since way 2 it always does) */
    int way;       /* RYGAR_WEATHER_VERSION it is driven by */
    float heavy_rain, heavy_loss; /* the second half of the lap: more rain, and at once less grip */
    RygarWeatherRow rows[RW_MAX_ROWS], now;
    float wet_out, wet_in, cover_out, cover_in; /* way 4: outside vs inside the shower (rygar_weather_at) */
    RygarClimate climate;                       /* way >= 5 */
} RygarWeatherPlan;

static inline float rw_unit(float a) { return a < 0 ? 0 : a > 1 ? 1 : a; }
static inline unsigned rw_word(unsigned *s)
{
    unsigned v = *s;
    v ^= v << 13;
    v ^= v >> 17;
    v ^= v << 5;
    return *s = v;
}
static inline float rw_random(unsigned *s) { return (rw_word(s) >> 8) * (1.0f / 16777216); }

/* 1 in December to February, 0 in June to August, between them a straight line */
static inline float rygar_weather_winter(int month, int day)
{
    static const short first[12] = { 0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334 };
    int n;
    if (month < 1 || month > 12 || day < 1 || day > 31)
        return 0;
    n = first[month - 1] + day - 1;
    return rw_unit(n < 197 ? 1 - (n - 59) / 92.0f : (n - 243) / 91.0f);
}

/* 1..3 for the first Sunday Cup's three races, else 0 */
static inline int rygar_weather_sunday(const char *a)
{
    const char *b = "am_sunday_000";
    while (a && *b && *a == *b)
    {
        ++a;
        ++b;
    }
    return a && !*b && *a >= '1' && *a <= '3' && !a[1] ? *a - '0' : 0;
}

/* odds: the player's multiplier (0 never .. 2 twice as often) */
#define RW_HOLD .65f
static inline float rw_chance(int category, const RygarWeatherRow *before, float odds)
{
    float c = category == RW_LIGHT_IA ? .62f : category >= RW_LIGHT_A ? .55f : .38f;
    if (odds != 1)
        c = c * odds > .95f ? .95f : c * odds;
    if (!before || category < RW_LIGHT_IB)
        return c;
    if (before->rain > 0 || before->snow > 0)
        return odds < 1 ? RW_HOLD * odds : RW_HOLD;
    c = c * (1 - RW_HOLD) / (1 - c);
    return c > .95f ? .95f : c;
}
static inline void rw_row(RygarWeatherRow *r, unsigned *s, int category, float winter, const RygarWeatherRow *before, float odds)
{
    const int light = category == RW_LIGHT || category >= RW_LIGHT_A;
    r->clouds = rw_random(s) * 2;
    r->cloud_speed = .15f + rw_random(s) * 2.85f;
    r->wind_x = (rw_random(s) - .5f) * 12;
    r->wind_z = (rw_random(s) - .5f) * 6;
    if (category == RW_BEGINNER)
        return;
    if (rw_random(s) < rw_chance(category, before, odds))
    {
        const float intensity = light ? .08f + rw_random(s) * .18f : .10f + rw_random(s) * .90f;
        r->clouds = 1.2f + rw_random(s) * .8f;
        if (rw_random(s) < winter)
        {
            r->snow = intensity;
            r->cover = .12f + rw_random(s) * .88f;
        }
        else
        {
            r->rain = intensity;
            r->wet = .25f + rw_random(s) * .75f;
        }
    }
    if (rw_random(s) < (odds == 1 ? .28f : .28f * odds))
        r->fog = rw_random(s) * (light ? .22f : .85f);
}
/* How much of the road a wet or snowy row covers */
static inline float rw_share(int mode, unsigned *s)
{
    return mode == RW_ALL ? 1 : mode == RW_PATCHES ? .08f + rw_random(s) * .14f : .25f + rw_random(s) * .50f;
}
/* A dry row after rain or snow keeps half to four fifths of that road, less 5% of the lap, under a clearing sky. The first row can
 * be the day after a front: its road is wet or white in 22% of the cases. A row has either wet or snowy road, never both. */
static inline void rw_after(RygarWeatherRow *r, unsigned *s, float winter, int mode, const RygarWeatherRow *before, float odds)
{
    float left = before ? before->wet + before->cover : 0;
    int snow;
    if (r->rain + r->snow > 0)
        return;
    if (left > 0)
    {
        snow = before->cover > 0;
        left = left * (.50f + rw_random(s) * .30f) - .05f;
        if (!(left > 0))
            return;
    }
    else if (!before && rw_random(s) < (odds == 1 ? .22f : .22f * odds))
    {
        snow = rw_random(s) < winter;
        left = (.15f + rw_random(s) * .85f) * rw_share(mode, s);
    }
    else
        return;
    r->clouds = rw_random(s) * .8f;
    *(snow ? &r->cover : &r->wet) = left;
}
/* IB and IA: one wind for the race, rain and snow that change slowly, clouds before them, and road that gets no drier while it falls */
static inline void rw_steady(RygarWeatherRow *r, unsigned *s, RygarWeatherRow *before, const RygarWeatherRow *first)
{
    const float k = .85f + rw_random(s) * .30f;
    r->wind_x = first->wind_x * k;
    r->wind_z = first->wind_z * k;
    r->cloud_speed = first->cloud_speed * k;
    if (!(r->rain + r->snow > 0))
        return;
    if (before->rain + before->snow > 0)
    {
        r->rain = before->rain + (r->rain - before->rain) * .4f;
        r->snow = before->snow + (r->snow - before->snow) * .4f;
    }
    else if (before->clouds < 1)
        before->clouds = 1 + rw_random(s) * .2f;
    r->cover = r->cover < before->cover ? before->cover : r->cover;
    r->wet = r->wet < before->wet ? before->wet : r->wet;
}
static inline int rw_mode(unsigned *s, int category)
{
    unsigned v = rw_word(s);
    if (category != RW_LIGHT_IA)
        return v % 3;
    v %= 20;
    return v < 3 ? RW_ALL : v < 12 ? RW_SECTOR : RW_PATCHES;
}
/* Extreme and the day-long races: none to two fronts (clouds build for a row or two, it falls for one to four, the sky clears and
 * the road dries), at most one of them strong; fog on some nights, lifting in the morning */
#define RW_DAY_RACE_MS 72000000u
static inline void rw_fronts(RygarWeatherPlan *p, unsigned *s, int snow, int mode, float odds)
{
    float power[RW_MAX_ROWS], clouds = 0, ground = 0; /* power 0 fair, -1 clouds building, above 0 it falls that hard */
    const float most = rw_share(mode, s), wind = rw_random(s) * 6 - 3;
    float fog = rw_random(s) - .55f;
    const float fog_from = rw_random(s) * 300;
    int i, f, fronts = rw_word(s) % 3;
    const int n = p->count;
    if (odds != 1) /* (other draws, so that at 1 nothing moves) */
    {
        unsigned other = p->seed ^ 0x5BD1E995u;
        const int once = fronts;
        other = other ? other : 1;
        for (i = 0; i < once; ++i)
            fronts += odds < 1 ? -(rw_random(&other) >= odds) : rw_random(&other) < odds - 1;
        if (rw_random(&other) >= odds)
            fog = 0;
    }
    for (i = 0; i < n; ++i)
        power[i] = 0;
    for (f = 0; f < fronts; ++f)
    {
        const unsigned v = rw_word(s);
        const int build = 1 + (v & 1), end = build + 1 + (v >> 1 & 3), at = (int)((v >> 8) % (n + build)) - build;
        const float w = .1f + rw_random(s) * (f ? .35f : .9f);
        for (i = at < 0 ? 0 : at; i < at + end && i < n; ++i)
            if (i >= at + build)
                power[i] = w > power[i] ? w : power[i];
            else if (!power[i])
                power[i] = -1;
    }
    for (i = 0; i < n; ++i)
    {
        RygarWeatherRow *r = p->rows + i;
        const float m = r->minute - (int)(r->minute / 1440) * 1440, w = power[i];
        float u = rw_random(s);
        if (w > 0)
        {
            *(snow ? &r->snow : &r->rain) = w;
            clouds = 1.5f + u * .5f;
            ground = 1;
            r->fog = u < .5f ? u * .5f : 0;
        }
        else
        {
            clouds = w < 0 ? 1 + u * .4f : clouds * .5f + u * .45f;
            u = m < 420 || m >= 1320 ? .27f : .45f; /* dries in two or three rows, slower at night and for snow */
            ground -= snow ? u * .45f : u;
            ground = ground < 0 ? 0 : ground;
            if (fog > 0 && m >= fog_from && m < 480 + fog_from * .4f)
                r->fog = .2f + fog * .8f;
        }
        r->clouds = clouds;
        r->wind_x = wind;
        r->wind_z = wind * .5f;
        r->cloud_speed = (wind < 0 ? -wind : wind) * .5f + (w ? 1 : .3f);
        *(snow ? &r->cover : &r->wet) = ground * most;
    }
}

/* Seasonal sunrise and sunset (minutes of the day) at mid-latitudes (~40 deg N): ~04:50..19:30 in June, ~07:20..17:00 in December,
 * ~06:10..18:20 at the equinoxes (and when month is 0). */
static inline void rygar_weather_daylight(int month, int day, float *rise, float *set)
{
    static const short first[12] = { 0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334 };
    if (month < 1 || month > 12 || day < 1 || day > 31)
    {
        *rise = 370.0f;
        *set = 1100.0f;
        return;
    }
    {
        /* sin(2*pi*(doy - 80)/365) via Bhaskara/cubic approximation (no <math.h> dependency in C game runtime) */
        const int doy = first[month - 1] + day - 1;
        float x = (float)(doy - 80) * (1.0f / 365.0f);
        float s, shift;
        x -= (int)x;
        if (x < 0)
            x += 1.0f;
        if (x < 0.5f)
        {
            const float t = x * 2.0f;
            s = 4.0f * t * (1.0f - t);
            s = s * (0.225f * s + 0.775f);
        }
        else
        {
            const float t = (x - 0.5f) * 2.0f;
            s = 4.0f * t * (1.0f - t);
            s = -(s * (0.225f * s + 0.775f));
        }
        shift = s * 75.0f; /* +/- 75 minutes around equinox */
        *rise = 370.0f - shift;
        *set = 1100.0f + shift;
    }
}

/* Where precipitation falls for way >= 4: fixed stretch of the lap for the race, shared by rain, snow, puddles and cover.
 * Returns 1 if localized (start, length in 0..1), 0 if whole-lap. */
static inline int rygar_weather_shower_span(const RygarWeatherPlan *p, float *start, float *length)
{
    const RygarWeatherRow *r = &p->now;
    float place, size;
    if (!r->air_seed || p->heavy_rain > 0)
    {
        *start = 0.0f;
        *length = 1.0f;
        return 0;
    }
    place = (r->air_seed & 65535) * (1.0f / 65536);
    size = (r->air_seed >> 16) * (1.0f / 65536);
    if (r->ground_mode == RW_PATCHES)
    {
        *start = place;
        *length = .20f + .20f * size;
        return 1;
    }
    {
        const float share = size < .5f ? 1.0f : .45f + .7f * (size - .5f);
        if (r->ground_mode == RW_SECTOR)
        {
            float peak = 0.0f;
            int i;
            for (i = 0; i < p->count; ++i)
            {
                const float g = p->rows[i].wet > p->rows[i].cover ? p->rows[i].wet : p->rows[i].cover;
                if (g > peak)
                    peak = g;
            }
            if (peak <= 0.0f)
                peak = r->wet > r->cover ? r->wet : r->cover;
            if (peak >= 1.0f && share >= 1.0f)
            {
                *start = 0.0f;
                *length = 1.0f;
                return 0;
            }
            *length = share * peak;
            *start = place * (1.0f - share) * peak - (r->ground_seed & 65535) * (1.0f / 65536);
            *start -= (int)(*start);
            if (*start < 0.0f)
                *start += 1.0f;
            return 1;
        }
        if (share >= 1.0f)
        {
            *start = 0.0f;
            *length = 1.0f;
            return 0;
        }
        *start = place;
        *length = share;
        return 1;
    }
}

/* The moment elapsed_ms into the race: p->now. The clock runs evenly between two rows; the rest changes over the transition before the
 * second one, rain and snow in its first half, the road in its second (snow falls before the road whitens and stops before it melts). */
static inline void rygar_climate_at(RygarWeatherPlan *p, unsigned ms);
static inline void rygar_weather_at(RygarWeatherPlan *p, unsigned elapsed_ms)
{
    int i, k;
    float t = 0, along = 0, minute, sm, u_ground;
    const RygarWeatherRow *a, *b;
    if (p->count < 1 || p->count > RW_MAX_ROWS)
        return;
    if (p->way >= 5 && !p->climate.scripted)
    {
        rygar_climate_at(p, elapsed_ms);
        goto lamps;
    }
    for (i = 0; i + 1 < p->count && p->rows[i + 1].at_ms <= elapsed_ms; ++i)
        ;
    a = p->rows + i;
    b = i + 1 < p->count ? a + 1 : a;
    p->now = *a;
    if (a != b && b->transition_ms)
    {
        const int span = b->at_ms - a->at_ms, left = b->at_ms - elapsed_ms;
        const int fade = (int)b->transition_ms > span ? span : (int)b->transition_ms;
        along = 1 - left / (float)span;
        if (left <= fade)
            t = rw_unit(1 - left / (float)fade);
    }
    sm = t * t * (3 - 2 * t);
    u_ground = rw_unit(2 * t - 1);
    u_ground = u_ground * u_ground * (3 - 2 * u_ground);
    for (k = 0; k < 10; ++k)
    {
        const float x = (&a->minute)[k], u = rw_unit(k == 4 || k == 5 ? 2 * t : k == 6 || k == 7 ? 2 * t - 1 : t);
        (&p->now.minute)[k] = x + ((&b->minute)[k] - x) * (k == 0 ? along : k < 4 || k > 7 ? sm : u * u * (3 - 2 * u));
    }
    /* way >= 4: track pre-existing ground moisture/snow outside the shower (can start with puddles/snow and dry, never grow where it
     * doesn't fall) separately from inside-shower accumulation. */
    if (p->way >= 5)
        rygar_climate_at(p, elapsed_ms);
    else if (p->way == 4)
    {
        float wo[RW_MAX_ROWS], co[RW_MAX_ROWS], wi[RW_MAX_ROWS], ci[RW_MAX_ROWS];
        float peak_w = 0.0f, peak_c = 0.0f, s0, sl;
        const int local = rygar_weather_shower_span(p, &s0, &sl);
        int j, rained = 0, snowed = 0;
        for (j = 0; j < p->count; ++j)
        {
            if (p->rows[j].wet > peak_w)
                peak_w = p->rows[j].wet;
            if (p->rows[j].cover > peak_c)
                peak_c = p->rows[j].cover;
        }
        for (j = 0; j < p->count; ++j)
        {
            const RygarWeatherRow *rj = p->rows + j;
            if (rj->rain > 0.0f)
                rained = 1;
            if (rj->snow > 0.0f)
                snowed = 1;
            /* Pre-existing puddles/snow at row 0 (when sky is dry, or full-course December/July week) may sit outside the shower,
             * and only dry/melt over subsequent rows -- never increase outside the shower. In RW_SECTOR all ground belongs to the sector. */
            if (j == 0)
            {
                const int dec_week = p->month == 12 && (unsigned)p->day - 22 <= 6 && rj->ground_mode == RW_ALL && rj->cover >= .99f;
                wo[0] = (!local || (rj->rain <= 0.0f && rj->ground_mode != RW_SECTOR)) ? rj->wet : 0.0f;
                co[0] = (!local || dec_week || (rj->snow <= 0.0f && rj->ground_mode != RW_SECTOR)) ? rj->cover : 0.0f;
            }
            else if (!local)
            {
                wo[j] = rj->wet;
                co[j] = rj->cover;
            }
            else
            {
                if (rj->rain <= 0.0f && rj->wet >= .99f && wo[j - 1] >= .99f)
                    wo[j] = 1.0f; /* July wet week */
                else if (rj->wet < wo[j - 1])
                    wo[j] = rj->wet;
                else
                    wo[j] = wo[j - 1] > 0.0f ? rw_unit(wo[j - 1] * .70f - .02f) : 0.0f;
                if (rj->snow <= 0.0f && rj->cover >= .99f && co[j - 1] >= .99f)
                    co[j] = 1.0f; /* December white week */
                else if (rj->cover < co[j - 1])
                    co[j] = rj->cover;
                else
                    co[j] = co[j - 1] > 0.0f ? rw_unit(co[j - 1] * .80f - .015f) : 0.0f;
            }
            /* Inside the shower: before any precipitation falls, matches outside (no telepathic pre-soaking). Once precipitation
             * falls, RW_SECTOR/RW_PATCHES accumulate smoothly across the shower and dry/melt gradually after it stops. */
            if (local && rj->ground_mode == RW_PATCHES)
            {
                if (!rained)
                    wi[j] = wo[j];
                else if (rj->rain > 0.0f)
                {
                    const float base = peak_w > 0.0f ? rw_unit(rj->wet / peak_w) : 0.0f;
                    const float soak = .35f + .65f * rw_unit(rj->rain * 2.5f);
                    wi[j] = soak > base ? soak : base;
                }
                else
                    wi[j] = j > 0 ? rw_unit(wi[j - 1] * .65f - .05f) : wo[0];
                if (!snowed)
                    ci[j] = co[j];
                else if (rj->snow > 0.0f)
                {
                    const float base = peak_c > 0.0f ? rw_unit(rj->cover / peak_c) : 0.0f;
                    const float soak = .35f + .65f * rw_unit(rj->snow * 2.5f);
                    ci[j] = soak > base ? soak : base;
                }
                else
                    ci[j] = j > 0 ? rw_unit(ci[j - 1] * .75f - .04f) : co[0];
            }
            else if (local && rj->ground_mode == RW_SECTOR)
            {
                wi[j] = peak_w > 0.0f ? rw_unit(rj->wet / peak_w) : 0.0f;
                ci[j] = peak_c > 0.0f ? rw_unit(rj->cover / peak_c) : 0.0f;
            }
            else
            {
                wi[j] = rj->wet;
                ci[j] = rj->cover;
            }
        }
        {
            const int j1 = i + 1 < p->count ? i + 1 : i;
            p->wet_out = wo[i] + (wo[j1] - wo[i]) * u_ground;
            p->wet_in = wi[i] + (wi[j1] - wi[i]) * u_ground;
            p->cover_out = co[i] + (co[j1] - co[i]) * u_ground;
            p->cover_in = ci[i] + (ci[j1] - ci[i]) * u_ground;
        }
    }
    else
    {
        p->wet_out = p->wet_in = p->now.wet;
        p->cover_out = p->cover_in = p->now.cover;
    }
lamps:
    minute = p->now.minute;
    minute -= (int)(minute / 1440) * 1440;
    if (minute >= 1080 || minute <= 360 || p->now.fog > .35f)
        p->lamps = 1;
    else if (p->now.fog < .30f)
        p->lamps = 0;
}

/* The plan of a race. label: only the first Sunday Cup's races are asked for by it. The world's clock runs 60 times as fast in Extreme,
 * 30 times in IB and IA cups, in real time in the endurance races and stands still in the others. */
static inline void rygar_weather_plan(RygarWeatherPlan *p, const char *label, int category, unsigned seed, int year, int month, int day, unsigned duration_ms, float odds)
{
    static const RygarWeatherPlan nothing = { 0 };
    static const RygarWeatherRow clear = { 0 };
    int i, n = 1, ground_mode, air_mode, week;
    unsigned s = seed ? seed : 0x9E3779B9u, ground, air;
    float minute, winter = rygar_weather_winter(month, day);
    const int dynamic = category == RW_LIGHT_IB || category == RW_LIGHT_IA;
    const int fronts = category == RW_EXTREME || (category == RW_ENDURANCE && duration_ms >= RW_DAY_RACE_MS);
    const int sunday = rygar_weather_sunday(label);
    *p = nothing;
    p->seed = s;
    p->category = category;
    p->year = year;
    p->month = month;
    p->day = day;
    if (category == RW_NONE)
        return;
    if (category == RW_EXTREME || category == RW_ENDURANCE || dynamic)
    {
        if (duration_ms < 60000)
            duration_ms = 60000;
        n = category == RW_EXTREME ? duration_ms / 60000u + 2 : category == RW_ENDURANCE ? duration_ms / 3600000u + 2 : (duration_ms + 239999u) / 240000u + 1;
        n = n < 2 ? 2 : n > RW_MAX_ROWS ? RW_MAX_ROWS : n;
    }
    p->count = n;
    minute = (float)(rw_word(&s) % 1440);
    ground = rw_word(&s);
    air = rw_word(&s);
    ground_mode = rw_mode(&s, category);
    air_mode = rw_mode(&s, category);
    if (dynamic || fronts || category == RW_ENDURANCE)
        winter = rw_random(&s) < winter; /* one kind for the whole race */
    /* 22 to 28 December four races in five find the whole course white, 22 to 28 July wet from end to end under the sun */
    week = category != RW_ENDURANCE && (month == 12 || month == 7) && (unsigned)day - 22 <= 6 && rw_random(&s) < (odds < 1 ? .80f * odds : .80f);
    if (week)
        ground_mode = RW_ALL;
    for (i = 0; i < n; ++i)
    {
        RygarWeatherRow *r = p->rows + i;
        *r = clear;
        r->at_ms = n > 1 ? (unsigned)((unsigned long long)duration_ms * (unsigned)i / (unsigned)(n - 1)) : 0;
        r->minute = minute + r->at_ms / 60000.0f * (category == RW_ENDURANCE ? 1 : dynamic ? 30 : 60);
        r->ground_seed = ground;
        r->air_seed = air;
        r->ground_mode = ground_mode;
        r->air_mode = air_mode;
        r->transition_ms = (i ? r->at_ms - p->rows[i - 1].at_ms : 0) >> dynamic; /* (these hold their weather for the first half) */
        if (fronts)
            continue;
        rw_row(r, &s, category, winter, i ? r - 1 : 0, odds);
        if (r->wet > 0)
            r->wet = rw_share(ground_mode, &s);
        if (r->cover > 0)
            r->cover = rw_share(ground_mode, &s);
        if (category != RW_BEGINNER && category != RW_ENDURANCE)
            rw_after(r, &s, winter, ground_mode, i ? r - 1 : 0, odds);
        if ((dynamic || category == RW_ENDURANCE) && i)
            rw_steady(r, &s, r - 1, p->rows);
    }
    if (fronts)
        rw_fronts(p, &s, winter > 0, ground_mode, odds);
    for (i = 0; week && i < n; ++i)
    {
        RygarWeatherRow *r = p->rows + i;
        if (month == 7)
        {
            r->rain = r->fog = 0;
            r->wet = 1;
            r->clouds *= .25f;
        }
        else
            r->cover = 1;
    }
    if (sunday)
    {
        /* hour, clouds, fog, cloud speed (hundredths), a row every 30 s: 1 a misty dawn to a clear evening, 2 the sunset into the
         * night, 3 an overcast noon with rain, light on the first half of the lap, heavy on the second */
        static const unsigned char rows[6][4] = { { 5, 165, 12, 80 }, { 12, 30, 0, 80 }, { 19, 0, 0, 80 }, { 19, 15, 0, 45 }, { 20, 15, 0, 45 }, { 12, 200, 0, 50 } };
        const unsigned char *e = rows[sunday == 1 ? 0 : sunday == 2 ? 3 : 5];
        p->count = n = 4 - sunday;
        for (i = 0; i < n; ++i, e += 4)
        {
            RygarWeatherRow *r = p->rows + i;
            *r = clear;
            r->at_ms = i * 30000;
            r->transition_ms = r->at_ms;
            r->minute = e[0] * 60;
            r->clouds = e[1] * .01f;
            r->fog = e[2] * .01f;
            r->cloud_speed = e[3] * .01f;
        }
        if (sunday == 3 && odds > 0)
        {
            p->rows[0].rain = .18f;
            p->rows[0].wet = 1;
            p->heavy_rain = .90f;
            p->heavy_loss = .10f;
            p->sheltered = 1;
        }
    }
    rygar_weather_at(p, 0);
}

/* Since way 3: three races in ten have no cloud in the sky, but while something falls and before it does. The plan above leaves one in
 * nearly every sky. A draw of its own, so hour, rain, snow, fog and wind stay the seed's. (Not for the first Sunday Cup's races.) */
#define RW_CLEAR .30f
static inline void rygar_weather_clear(RygarWeatherPlan *p)
{
    unsigned s = p->seed * 0x9E3779B1u; /* (multiplied: a seed with bits flipped would draw much like the plan's first word) */
    int i;
    if (p->count < 1 || rw_random(&s) >= RW_CLEAR)
        return;
    for (i = 0; i < p->count; ++i)
        if (!(p->rows[i].rain + p->rows[i].snow > 0) && !(i + 1 < p->count && p->rows[i + 1].rain + p->rows[i + 1].snow > 0))
            p->rows[i].clouds = 0;
    rygar_weather_at(p, 0);
}

/* Arcade's own choices (0: as the seed has it). A chosen hour stands still. */
enum { RW_TIME_RANDOM, RW_TIME_DAWN, RW_TIME_MORNING, RW_TIME_NOON, RW_TIME_DUSK, RW_TIME_NIGHT, RW_TIMES };
enum { RW_SKY_RANDOM, RW_SKY_CLEAR, RW_SKY_CLOUDS, RW_SKY_RAIN, RW_SKY_STORM, RW_SKY_SNOW, RW_SKY_FOG, RW_SKIES };
static inline void rygar_weather_choose(RygarWeatherPlan *p, int time, int sky)
{
    static const short minutes[RW_TIMES] = { 0, 330, 540, 750, 1140, 1380 };
    /* clouds, fog, rain, snow, wet, cover (hundredths) */
    static const unsigned char skies[RW_SKIES][6] = { { 0 }, { 25 }, { 170 }, { 165, 0, 30, 0, 100, 0 }, { 200, 12, 95, 0, 100, 0 }, { 170, 8, 0, 55, 0, 100 }, { 110, 60, 0, 0, 0, 0 } };
    int i;
    if (p->count < 1 || (time <= 0 && sky <= 0) || time >= RW_TIMES || sky >= RW_SKIES)
        return;
    for (i = 0; i < p->count; ++i)
    {
        RygarWeatherRow *r = p->rows + i;
        if (time > 0)
            r->minute = minutes[time];
        if (sky > 0)
        {
            const unsigned char *k = skies[sky];
            r->clouds = sky == RW_SKY_CLEAR && p->way >= 3 ? 0 : k[0] * .01f;
            r->fog = k[1] * .01f;
            r->rain = k[2] * .01f;
            r->snow = k[3] * .01f;
            r->wet = k[4] * .01f;
            r->cover = k[5] * .01f;
            r->ground_mode = r->air_mode = RW_ALL;
            r->air_seed = 0; /* (all over the lap: rygar_weather_shower) */
            r->wind_x = p->rows[0].wind_x;
            r->wind_z = p->rows[0].wind_z;
            r->cloud_speed = p->rows[0].cloud_speed;
        }
    }
    rygar_weather_at(p, 0);
}

/* What a plan is worked out from: an event keeps it, and a replay its race's */
typedef struct RygarWeatherSeed
{
    unsigned seed, duration_ms, lap_ms; /* lap_ms: the clock moves by this at each crossing of the line (endurance races by laps) */
    short year;
    unsigned char category, month, day;
    unsigned char sunday;         /* rygar_weather_sunday */
    unsigned char odds;           /* tenths */
    unsigned char time, sky;      /* RW_TIME_*, RW_SKY_* */
    unsigned char way;            /* RYGAR_WEATHER_VERSION; 0 the first one's */
} RygarWeatherSeed;
/* A triangle of the course's collision mesh, for the ground under a wheel (the host makes them: src/hal/rygar/road_place.h) */
typedef struct RygarRoadTriangle
{
    unsigned short along, weight, white; /* in 65536ths: how far round the lap; rygar_weather_region of the ground and of the snow's field */
    unsigned char road, roofed; /* RYGAR_ROOF_* */
} RygarRoadTriangle;
enum { RYGAR_ROOF_LISTED = 1, RYGAR_ROOF = 2 }; /* a stretch the first way had written down; under something of the course itself */

/* --- where. along: how far round the lap, 0..1 --- */
static inline float rw_wrap(float a)
{
    a -= (int)a;
    return a < 0 ? a + 1 : a;
}
/* The heavy half's weight, over 1.25% of the lap at either end of it */
static inline float rygar_weather_heavy(const RygarWeatherPlan *p, float along)
{
    float d;
    if (!(p->heavy_rain > 0))
        return 0;
    along = rw_wrap(along);
    d = along < .5f ? (along - .5f > -along ? along - .5f : -along) : (along - .5f < 1 - along ? along - .5f : 1 - along);
    return rw_unit(.5f + d * (.5f / .0125f));
}
/* Where it falls: one stretch of the lap, over wet road only, or all of it */
static inline float rygar_weather_shower(const RygarWeatherRow *r, float along)
{
    float place, size, start, length;
    if (!r->air_seed)
        return 1;
    start = place = (r->air_seed & 65535) * (1.0f / 65536);
    size = (r->air_seed >> 16) * (1.0f / 65536);
    if (r->ground_mode == RW_PATCHES)
        length = .20f + .20f * size;
    else
    {
        const float share = size < .5f ? 1 : .45f + .7f * (size - .5f);
        if (r->ground_mode == RW_SECTOR)
        {
            length = share * r->wet;
            start = place * (1 - share) * r->wet - (r->ground_seed & 65535) * (1.0f / 65536);
        }
        else if (share == 1)
            return 1;
        else
            length = share;
    }
    along = rw_wrap(along - start);
    if (!(along < length))
        return 0;
    return rw_unit((along < length - along ? along : length - along) / .015f);
}
/* Way >= 4 shower mask (0..1) along the lap for both rain and snow; way < 4 keeps rygar_weather_shower. */
static inline float rygar_weather_precip_shower(const RygarWeatherPlan *p, float along)
{
    float start, length;
    if (p->way < 4)
        return rygar_weather_shower(&p->now, along);
    if (!rygar_weather_shower_span(p, &start, &length))
        return 1.0f;
    if (length <= 0.0f)
        return 0.0f;
    along = rw_wrap(along - start);
    if (!(along < length))
        return 0.0f;
    return rw_unit((along < length - along ? along : length - along) / .015f);
}
static inline float rygar_weather_rain_level(float rain) { return rw_unit(rain * (1.0f / .075f)); }
/* The share of wet road there; with patches the shower soaks its stretch as well */
static inline float rygar_weather_wet_at(const RygarWeatherRow *r, float along)
{
    float soak;
    if (r->ground_mode != RW_PATCHES || !r->air_seed || !(r->rain > 0))
        return r->wet;
    soak = rygar_weather_shower(r, along) * rygar_weather_rain_level(r->rain);
    return soak > r->wet ? soak : r->wet;
}
/* A place's weight, 0..1: it is wet (white) while the share is above it. Patches are 8 m, the snow's 64 m, a sector goes by the lap. */
static inline float rw_noise(int x, int z, unsigned seed)
{
    unsigned v = (unsigned)x * 0x9E3779B9u ^ (unsigned)z * 0x85EBCA6Bu ^ seed;
    v ^= v >> 16;
    v *= 0x7FEB352Du;
    v ^= v >> 15;
    v *= 0x846CA68Bu;
    return ((v ^ v >> 16) >> 8) * (1.0f / 16777216);
}
static inline float rygar_weather_region(float x, float z, float along, int mode, unsigned seed)
{
    float a, b, t, u;
    int ix, iz;
    if (mode == RW_SECTOR)
    {
        a = along + (seed & 65535) * (1.0f / 65536);
        return a - (int)a;
    }
    x *= mode == RW_PATCHES ? .125f : .015625f;
    z *= mode == RW_PATCHES ? .125f : .015625f;
    ix = (int)x - (x < (int)x);
    iz = (int)z - (z < (int)z);
    t = x - ix;
    u = z - iz;
    t = t * t * (3 - 2 * t);
    u = u * u * (3 - 2 * u);
    a = rw_noise(ix, iz, seed);
    a += (rw_noise(ix + 1, iz, seed) - a) * t;
    b = rw_noise(ix, iz + 1, seed);
    b += (rw_noise(ix + 1, iz + 1, seed) - b) * t;
    return a + (b - a) * u;
}

/* Seasonal twilight (way >= 4): ~115 min across civil/nautical/astronomical twilight (1 at rise-80..set+80, 0 from rise+35..set-35) */
static inline float rygar_weather_night_at(float minute, float rise, float set)
{
    const float mid = (rise + set) * 0.5f;
    minute -= (int)(minute / 1440) * 1440;
    if (minute < 0)
        minute += 1440;
    return rw_unit(minute < mid ? ((rise + 35.0f) - minute) / 115.0f : (minute - (set - 35.0f)) / 115.0f);
}
/* How much of the light of the lamps beside a course there is: they go on around sunset and out after sunrise */
static inline float rygar_weather_street_lamps(float minute, float rise, float set)
{
    const float mid = (rise + set) * 0.5f;
    minute -= (int)(minute / 1440) * 1440;
    if (minute < 0)
        minute += 1440;
    return rw_unit(minute < mid ? ((rise + 40.0f) - minute) / 45.0f : (minute - (set - 40.0f)) / 45.0f);
}
/* Seasonal golden-hour warmth (way >= 4): peaks right at sunrise and sunset */
static inline float rygar_weather_warm_at(float minute, float rise, float set)
{
    minute -= (int)(minute / 1440) * 1440;
    if (minute < 0)
        minute += 1440;
    if (minute >= rise - 55.0f && minute < rise + 70.0f)
        return minute < rise ? rw_unit((minute - (rise - 55.0f)) / 55.0f) : 1.0f - rw_unit((minute - rise) / 70.0f);
    if (minute >= set - 70.0f && minute < set + 55.0f)
        return minute < set ? rw_unit((minute - (set - 70.0f)) / 70.0f) : 1.0f - rw_unit((minute - set) / 55.0f);
    return 0.0f;
}
static inline float rygar_weather_sun_at(const RygarWeatherRow *r, float rise, float set)
{
    const float night = rygar_weather_night_at(r->minute, rise, set);
    const float less = rw_unit((night - .30f) * 3.5f) + rw_unit((r->clouds - .7f) * 2.5f) + rw_unit((r->fog - .1f) * 2.5f) + rw_unit((r->rain + r->snow) * 10);
    return 1 - rw_unit(less);
}

/* 1 until 04:00 and from 20:00, 0 from 08:00 to 17:00 */
static inline float rygar_weather_night(float minute)
{
    minute -= (int)(minute / 1440) * 1440;
    return rw_unit(minute < 720 ? (480 - minute) / 240 : (minute - 1020) / 180);
}
/* How much of the sun is seen: none at night (from about 18:20 to 06:10), under a closed sky, in rain, snow or thick fog */
static inline float rygar_weather_sun(const RygarWeatherRow *r)
{
    const float less = rw_unit((rygar_weather_night(r->minute) - .2f) * 4) + rw_unit((r->clouds - .7f) * 2.5f) + rw_unit((r->fog - .1f) * 2.5f) + rw_unit((r->rain + r->snow) * 10);
    return 1 - rw_unit(less);
}
/* The warm light of dawn (most at 05:00) and dusk (19:00) */
static inline float rygar_weather_warm(float minute)
{
    minute -= (int)(minute / 1440) * 1440;
    return minute >= 240 && minute < 480 ? (minute < 300 ? (minute - 240) / 60 : 1 - rw_unit((minute - 300) / 180))
        : minute >= 1020 && minute < 1200 ? (minute < 1140 ? rw_unit((minute - 1020) / 120) : (1200 - minute) / 60)
                                          : 0;
}

/* --- grip: what a wheel's tyre curves are multiplied by, along and across ---
 * GT4 has a wet road and snow of its own (Tsukuba Wet, the snow courses): a surface under the wheel, with its tyre's curves, noise
 * and spray (rygar_weather_surface). They count from the start; these numbers put them between a damp road and a cloudburst. */
typedef struct RygarGrip
{
    float wet, wet_heavy, snow, ice, ice_cover; /* ice_cover: the part of the snow that is ice */
} RygarGrip;
static inline void rygar_weather_grip(const RygarWeatherPlan *p, unsigned ms, RygarGrip *g)
{
    const float t = (float)ms, wet_age = t / (t + 120000), snow_age = t / (t + 180000);
    if (p->way >= 2)
    {
        g->wet = 1.10f - .18f * rw_unit(p->now.rain);
        g->wet_heavy = p->heavy_rain > 0 ? 1.10f - .18f * rw_unit(p->heavy_rain) : g->wet;
        g->snow = .74f - .10f * rw_unit(p->now.snow);
        g->ice = .50f;
        g->ice_cover = rygar_weather_winter(p->month, p->day) * (.08f + .22f * snow_age);
        return;
    }
    g->wet = 1 - (.08f + .20f * rw_unit(p->now.rain)) * wet_age;
    g->wet_heavy = p->heavy_rain > 0 ? 1 - (.08f + .20f * rw_unit(p->heavy_rain)) * wet_age - p->heavy_loss : g->wet;
    g->snow = 1 - (.08f + .12f * rw_unit(p->now.snow)) * snow_age;
    g->ice = .70f - .25f * snow_age;
    g->ice_cover = rygar_weather_winter(p->month, p->day) * (.08f + .42f * snow_age);
}
/* The road's own surfaces (a triangle's type): the paved ones and the kerbs; grass (2) and gravel (3) keep their grip in the wet */
static inline int rygar_weather_road(unsigned surface)
{
    surface &= 31;
    return surface == 0 || surface == 1 || surface == 7 || surface == 9 || (surface >= 10 && surface <= 12);
}
enum { RYGAR_DRY, RYGAR_WET, RYGAR_SNOW, RYGAR_ICE };
/* The surface GT4 has for it: its wet road, kerbs and paint (as func_003F4E40 makes them of its wet courses' ground), its snow */
static inline int rygar_weather_surface(int surface, int ground)
{
    if (!rygar_weather_road((unsigned)surface) || surface >= 20)
        return surface;
    return ground == RYGAR_WET ? (surface == 0 || surface == 7 ? 20 : surface == 9 ? 22 : 21) : ground >= RYGAR_SNOW ? 5 : surface;
}
/* What lies at a place. weight and white: rygar_weather_region of the ground (as its mode says) and of the snow's 64 m field */
static inline int rygar_weather_ground(const RygarWeatherPlan *p, const RygarGrip *g, float along, float weight, float white, int roofed)
{
    const RygarWeatherRow *r = &p->now;
    if (p->way >= 2 && roofed & RYGAR_ROOF)
        return RYGAR_DRY;
    if (p->way >= 4)
    {
        const float s = rygar_weather_precip_shower(p, along);
        const float cs = p->cover_in * s > p->cover_out ? p->cover_in * s : p->cover_out;
        const float ws = p->wet_in * s > p->wet_out ? p->wet_in * s : p->wet_out;
        if (cs > 0 && white < cs)
            return white < cs * g->ice_cover ? RYGAR_ICE : RYGAR_SNOW;
        if (ws <= 0)
            return RYGAR_DRY;
        return weight < ws ? RYGAR_WET : RYGAR_DRY;
    }
    if (r->cover > 0 && white < r->cover)
        return white < r->cover * g->ice_cover ? RYGAR_ICE : RYGAR_SNOW;
    if (r->wet <= 0 && r->rain <= 0)
        return RYGAR_DRY;
    return weight < rygar_weather_wet_at(r, along) && !(roofed & RYGAR_ROOF_LISTED && p->sheltered && p->way < 2) ? RYGAR_WET : RYGAR_DRY;
}

#include "rygar_climate.h"

/* A race's plan from what it is worked out from */
static inline void rygar_weather_make(RygarWeatherPlan *p, const RygarWeatherSeed *s)
{
    static const char *const sunday[] = { "", "am_sunday_0001", "am_sunday_0002", "am_sunday_0003" };
    rygar_weather_plan(p, sunday[s->sunday & 3], s->category, s->seed, s->year, s->month, s->day, s->duration_ms, s->odds * .1f);
    p->way = s->way;
    if (s->way >= 5)
        rygar_climate_plan(p, sunday[s->sunday & 3], s->duration_ms, s->odds * .1f);
    else if (s->way >= 3 && !(s->sunday & 3))
        rygar_weather_clear(p);
    rygar_weather_choose(p, s->time, s->sky);
    if (s->way >= 5)
        rygar_climate_choose(p, s->time, s->sky), rygar_weather_at(p, 0);
}
#endif
