// Rygar Edition's snow tyres without the game: what they hold, and when a stop for other tyres pays (src/game/include/rygar_tyres.h).
// tests/rygar/run_unit.sh builds and runs it.
#include "game/include/rygar_tyres.h"
#include <cmath>
#include <cstdio>
#include <initializer_list>

static int g_bad = 0, g_done = 0;
#define CHECK(x) (g_done++, (x) ? void() : (void)(g_bad++, printf("%s:%d: %s\n", __FILE__, __LINE__, #x)))

static void Hold()
{
    constexpr float kDry[] = { .995f, 1.094f, 1.194f, 1.3f, 1.35f, 1.4f, 1.5f, 1.6f, 1.7f, 1.8f, 1.9f }, kWet[] = { .796f, .854f, .907f, .845f, .877f, .91f, .975f, 1.04f, 1.105f, 1.17f, 1.235f };
    constexpr float kOwnDry = 1.094f, kOwnWet = 1.008f, kOwnSnow = 1.008f, kSnow = 1.08f; // (as measured in the game, without ours)
    for (int kind = 0; kind <= RYGAR_TYRE_ROAD; kind++)
    {
        for (int surface = 0; surface < 24; surface++)
            CHECK(rygar_tyre_hold(kind, surface) == 1); // GT4's tyres stay as they are
        CHECK(kOwnSnow * rygar_tyre_hold(RYGAR_TYRE_SNOW, 5) > kSnow * 1.35f); // far more on snow than any of them
        CHECK(kOwnDry * rygar_tyre_hold(RYGAR_TYRE_SNOW, 0) < kDry[kind]);     // less than every one on tarmac
        CHECK(kOwnWet * rygar_tyre_hold(RYGAR_TYRE_SNOW, 20) < kWet[kind] * 1.02f);
    }
    for (int surface : { 2, 3, 4, 6, 8, 13 }) // grass, sand, gravel: GT4's
        CHECK(rygar_tyre_hold(RYGAR_TYRE_SNOW, surface) == 1);
}

static void Laps()
{
    for (int kind = 0; kind <= RYGAR_TYRE_ROAD; kind++)
    {
        CHECK(rygar_tyre_time(kind, 0) < rygar_tyre_time(RYGAR_TYRE_SNOW, 0));
        CHECK(rygar_tyre_time(kind, 1) > rygar_tyre_time(RYGAR_TYRE_SNOW, 1) * 1.08f);
        for (float w = 0; w < 1; w += .1f) // the whiter the slower, for both
            CHECK(rygar_tyre_time(kind, w) < rygar_tyre_time(kind, w + .1f) && rygar_tyre_time(RYGAR_TYRE_SNOW, w) < rygar_tyre_time(RYGAR_TYRE_SNOW, w + .1f));
    }
    CHECK(rygar_tyre_time(4, -3) == rygar_tyre_time(4, 0) && rygar_tyre_time(4, 3) == rygar_tyre_time(4, 1));
}

static void Plans()
{
    CHECK(rygar_tyre_plan(1) == 1 && rygar_tyre_plan(.8f) == .8f); // less grip is all of it less
    CHECK(rygar_tyre_plan(1.5f) > 1.25f && rygar_tyre_plan(1.5f) < 1.35f);
}

static void Stops()
{
    constexpr float kStop = 32, kLap = 100;
    const auto to_snow = [](float white, float trend, int laps) { return rygar_tyres_win(4, RYGAR_TYRE_SNOW, white, trend, laps, kLap); };
    const auto to_dry = [](float white, float trend, int laps) { return rygar_tyres_win(RYGAR_TYRE_SNOW, 4, white, trend, laps, kLap); };
    CHECK(to_snow(1, 0, 5) > kStop && to_snow(1, 0, 1) < kStop && to_snow(1, 0, 0) == 0); // a white road: with laps enough to win it back
    CHECK(to_snow(0, 0, 50) < 0 && to_snow(.1f, 0, 50) < kStop);                         // a dry one, or a patch: never
    CHECK(to_dry(0, 0, 6) > kStop && to_dry(0, 0, 1) < kStop && to_dry(1, 0, 50) < 0);   // and back
    CHECK(to_snow(.4f, .3f, 5) > to_snow(.4f, 0, 5) && to_snow(.4f, 0, 5) > to_snow(.4f, -.3f, 5)); // it is settling, or melting
    CHECK(to_snow(1, 0, 500) == to_snow(1, 0, RYGAR_TYRE_AHEAD));                        // no further than it can see
    for (float w = 0; w <= 1; w += .05f) // never both ways on the same road: no driver goes in every lap
        for (int laps = 0; laps < 20; laps++)
            CHECK(!(to_snow(w, 0, laps) > 0 && to_dry(w, 0, laps) > 0));
}

int main()
{
    Hold(), Laps(), Plans(), Stops();
    printf("snow tyres: %d checks, %d failed\n", g_done, g_bad);
    return g_bad != 0;
}
