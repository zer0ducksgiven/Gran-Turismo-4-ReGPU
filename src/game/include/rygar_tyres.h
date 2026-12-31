/* Rygar Edition's snow tyres (docs/RYGAR-EDITION-PLAN.md, gt4.ini rygar_off snow_tyres): what they hold on snow and on tarmac, and
 * whether a stop for other tyres pays. The arithmetic is plain, for tests/rygar/test_tyres_unit.cpp too; the race's side is
 * src/game/runtime/rygar_tyres.c, the shop's row src/hal/rygar/snow_tyres.cpp.
 *
 * GT4's own snow tyre is the comfort tyre N2 on tarmac, and on snow its grip is below a sports tyre's: on the snow courses, where every
 * car is on it, nobody could tell. Beside other tyres it has to be what it is for. */
#ifndef GT4_RYGAR_TYRES_H
#define GT4_RYGAR_TYRES_H
#ifdef __cplusplus
extern "C" {
#endif

enum
{
    RYGAR_TYRE_KINDS = 13,  /* GT4's: 0-2 N1 to N3, 3-5 S1 to S3, 6-10 R1 to R5, 11 dirt, 12 snow */
    RYGAR_TYRE_ROAD = 10,   /* the last of those for tarmac */
    RYGAR_TYRE_SNOW = 12,
    RYGAR_TYRE_AHEAD = 12   /* the laps a driver looks ahead at most: the weather won't be the same for longer */
};

/* What a snow tyre holds on a surface of the course, beside GT4's own numbers for it. Only on tarmac courses: the snow courses
 * and the rally stages stay as GT4 has them */
static inline float rygar_tyre_hold(int kind, int surface)
{
    if (kind != RYGAR_TYRE_SNOW)
        return 1;
    switch (surface)
    {
    case 5: return 1.5f;                                               /* snow, and ice under it */
    case 20: case 21: case 22: return .8f;                             /* tarmac, kerbs and paint in the wet */
    case 0: case 1: case 7: case 9: case 10: case 11: case 12: return .88f; /* the same dry: its blocks give way */
    }
    return 1;
}

/* What a computer driver counts on of that when it plans its speeds: three fifths of what is more than GT4's. With four fifths they are
 * 2 % faster round a white Autumn Ring, and slide three times as often */
static inline float rygar_tyre_plan(float hold) { return hold > 1 ? 1 + (hold - 1) * .6f : hold; }

/* The time a lap takes on these tyres beside the best on a dry road, on a road of which so much (0..1) is white. What a tyre holds
 * (measured in the game; on snow every other tyre holds the same) counts by its square root, for the three fifths of a lap that go into
 * corners and braking */
static inline float rygar_tyre_time(int kind, float white)
{
    static const float dry[RYGAR_TYRE_KINDS] = { .995f, 1.094f, 1.194f, 1.3f, 1.35f, 1.4f, 1.5f, 1.6f, 1.7f, 1.8f, 1.9f, 1.35f, .963f }, white_too = .62f;
    const int k = kind < 0 ? 0 : kind >= RYGAR_TYRE_KINDS ? RYGAR_TYRE_KINDS - 1 : kind;
    const float w = white < 0 ? 0 : white > 1 ? 1 : white;
    return .4f + .6f * ((1 - w) / __builtin_sqrtf(dry[k]) + w / __builtin_sqrtf(k == RYGAR_TYRE_SNOW ? 1.5f * white_too : white_too));
}

/* The seconds tyres of kind to win over those of kind from in the laps left. white: how much of the lap just driven was; trend: how
 * much more than in the lap before, which goes on for three laps and no longer */
static inline float rygar_tyres_win(int from, int to, float white, float trend, int laps, float lap_s)
{
    float sum = 0;
    int n;
    for (n = 1; n <= laps && n <= RYGAR_TYRE_AHEAD; n++)
    {
        const float w = white + trend * (n < 3 ? n : 3);
        sum += rygar_tyre_time(from, w) - rygar_tyre_time(to, w);
    }
    return sum * lap_s;
}

/* the game's side; car: an entrant */
void gt4_rygar_tyres_race(void *conductor);                /* a race (or its replay) is set up: what each car may change to */
void gt4_rygar_tyres_part(int car, int axle, int kind, long long part); /* one of those (axle 0 front, 1 rear); -1: none */
long long gt4_rygar_tyres_change(void *conductor, int car, int axle, int kind); /* the part for a change GT4 itself doesn't offer, or -1 */
void gt4_rygar_tyres_menu(void *list, const void *parts, int front, int rear); /* the pit menu's tyres (func_003DCC50), those fitted at the start */
void gt4_rygar_tyres_grip(void *car, int wheels);          /* after gt4_rygar_weather_tyres */
float gt4_rygar_tyres_left(const void *car, int surface);  /* the same for a computer driver: the axle with less */
void gt4_rygar_tyres_frame(void *conductor);               /* once a game frame, after the physics: our computer drivers' tyres */
int gt4_rygar_tyres_replay_save(void);                     /* whether they change them in this race: a replay's drivers drive again */
void gt4_rygar_tyres_replay_load(int kept);
/* the host's (src/hal/rygar/snow_tyres.cpp): the snow tyre's row for table 25 (front) or 26 (rear), 0 if there is none; sold: only
 * with the feature on, for the shops */
unsigned gt4_rygar_snow_tyre(unsigned table, int sold);

#ifdef __cplusplus
}
#endif
#endif
