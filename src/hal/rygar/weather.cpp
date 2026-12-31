// Rygar Edition's weather, the host's side for the game's code (src/game/include/rygar.h): which weather an event has, by its
// series, and the course's mesh told where each of its triangles lies on the lap.
#include "hal/rygar/tips.h"
#include "hal/rygar/weather.h"
#include "hal/run_play.h"

#include <windows.h>

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <random>
#include <string>

#include "game/include/rygar_rules.h"
#include "hal/disc_volume.h"
#include "hal/event_info.h"
#include "hal/game_abi.h"
#include "hal/low_memory.h"
#include "hal/modules.h"
#include "hal/rygar/features.h"
#include "hal/rygar/lamp_models.h"
#include "hal/rygar/scope.h"
#include "hal/rygar/storm_sound.h"
#include "hal/spu2.h"
#include "hal/vspec.h"
#include "host/log.h"
#include "host/settings.h"

extern "C" int GT4_GAME_ABI gt4_lap_percent_host(void);

namespace
{
using namespace hal;
std::mutex g_lock;
rygar::WeatherShown g_shown;
std::shared_ptr<const rygar::CourseGround> g_ground;
std::shared_ptr<const rygar::CourseGround> g_under; // (the game threads': what gt4_rygar_weather_place looks at; it changes as a course is loaded)
rygar::LinePoints g_line;

int Env(const char* name, int normal)
{
    char v[32];
    const DWORD n = GetEnvironmentVariableA(name, v, sizeof v);
    return n && n < sizeof v ? int(strtol(v, nullptr, 0)) : normal;
}
// The picture of it needs the native renderer: without rain to see, a slippery road would be unfair
bool Possible()
{
#if GT4_X64
    static const bool possible = [] {
        const bool old = OldRenderer();
        if (old)
            ModuleNotApplied(rygar::kId, "weather", "the old renderer cannot draw it");
        return !old;
    }();
    return possible;
#else
    ModuleNotApplied(rygar::kId, "weather", "the 32-bit build cannot draw it");
    return false;
#endif
}
}

// The storm's sound, pulled by the mix's thread
namespace
{
std::mutex g_stormLock;
rygar::StormSound g_storm;
rygar::StormSound::Wanted g_stormWanted;
uint64_t g_stormAt = 0;
bool PullStorm(int16_t* out, uint32_t frames)
{
    std::lock_guard guard(g_stormLock);
    if (GetTickCount64() - g_stormAt > 250) // (paused, or the race is over)
        g_stormWanted.volume = 0;
    if (g_storm.Silent() && g_stormWanted.volume <= 0)
        return false;
    static std::vector<float> made;
    made.resize(size_t(frames) * 2);
    g_storm.Render(made.data(), frames, g_stormWanted);
    for (size_t i = 0; i < made.size(); i++)
        out[i] = int16_t(std::clamp(made[i] * 26000.0f, -32000.0f, 32000.0f));
    return true;
}
}
void hal::rygar::Storm(float rain, float wind, float roofed, float volume)
{
    static std::once_flag once;
    std::call_once(once, [] { hal::spu2::SetAmbience(PullStorm); });
    std::lock_guard guard(g_stormLock);
    g_stormWanted = { rain, wind, roofed, volume };
    g_stormAt = GetTickCount64();
}
void hal::rygar::Thunder(float metres)
{
    std::lock_guard guard(g_stormLock);
    g_storm.Thunder(metres);
}

hal::rygar::WeatherShown hal::rygar::Weather()
{
    std::lock_guard guard(g_lock);
    return g_shown;
}
std::shared_ptr<const hal::rygar::CourseGround> hal::rygar::Ground()
{
    std::lock_guard guard(g_lock);
    return g_ground;
}

std::atomic<bool>& hal::rygar::RunSky()
{
    static std::atomic<bool> on{ false };
    return on;
}
bool hal::rygar::WeatherPossible() { return Possible(); }

extern "C" void GT4_GAME_ABI gt4_rygar_weather_seed(const char* label, int year, int month, int day, RygarWeatherSeed* to)
{
    // a challenge run's race has its own hour and sky, chosen on its map, with the mod on or off
    if (int time = 0, sky = 0; RunWeather(std::string_view(label, strnlen(label, 64)), time, sky))
    {
        to->category = RW_NONE;
        const bool on = (time || sky) && Possible();
        rygar::RunSky() = on;
        Log("run: the weather of %.40s: time %d sky %d%s", label, time, sky, on ? "" : ", none");
        if (!on)
            return;
        static std::mt19937 random{ std::random_device{}() };
        *to = {};
        to->seed = random(), to->year = int16_t(year);
        to->month = sky == RW_SKY_SNOW ? 1 : 5, to->day = 10;
        to->odds = 10, to->duration_ms = 600000;
        to->time = uint8_t(time), to->sky = uint8_t(sky);
        to->way = RYGAR_WEATHER_VERSION, to->category = RW_LIGHT;
        return;
    }
    rygar::RunSky() = false;
    const EventInfo e = EventOf(std::string_view(label, strnlen(label, 64)));
    const rygar::WeatherOf w = rygar::WeatherFor(e);
    to->category = RW_NONE;
    if (w.category == RW_NONE || rygar::WeatherOdds() < 0 || !Possible())
        return;
    static std::mt19937 random{ std::random_device{}() };
    to->seed = random();
    to->year = int16_t(year), to->month = uint8_t(month), to->day = uint8_t(day);
    if (w.anyDay) // (not the career's date: rain or snow anywhere)
        to->month = uint8_t(random() % 12 + 1), to->day = uint8_t(random() % 28 + 1);
    to->odds = uint8_t(rygar::WeatherOdds());
    to->sunday = uint8_t(rygar_weather_sunday(label));
    // The clock's own laps stay as long; the option that makes the races longer makes the plan longer
    const uint32_t percent = uint32_t(std::max(gt4_lap_percent_host(), 100));
    to->duration_ms = uint32_t(w.minutes) * 600u * percent;
    to->lap_ms = w.laps ? uint32_t(w.minutes) * 60000u / w.laps : 0;
    if (e.origin == EventOrigin::Arcade)
    {
        to->time = uint8_t(ModuleOptionValue(rygar::kId, "arcade_time"));
        to->sky = uint8_t(ModuleOptionValue(rygar::kId, "arcade_sky"));
    }
    // test runs
    to->seed = uint32_t(Env("GT4_RYGAR_SEED", int(to->seed)));
    to->time = uint8_t(Env("GT4_RYGAR_TIME", to->time)), to->sky = uint8_t(Env("GT4_RYGAR_SKY", to->sky));
    to->month = uint8_t(Env("GT4_RYGAR_MONTH", to->month)), to->day = uint8_t(Env("GT4_RYGAR_DAY", to->day));
    const int kind = Env("GT4_RYGAR_KIND", w.category); // (RW_*: the weather of another series)
    if (kind != w.category)
        to->duration_ms = uint32_t(Env("GT4_RYGAR_MINUTES", w.minutes)) * 60000u;
    if (to->time || to->sky || kind != w.category)
        to->sunday = 0;
    to->way = uint8_t(Env("GT4_RYGAR_WAY", RYGAR_WEATHER_VERSION));
    to->category = uint8_t(kind);
}

extern "C" void GT4_GAME_ABI gt4_rygar_weather_log(const char* label, const RygarWeatherSeed* s, const RygarWeatherPlan* p)
{
    static const char* const places[] = { "whole lap", "a sector", "patches" };
    if (p->way >= 5)
    {
        const RygarClimate& c = p->climate;
        std::string fronts;
        for (int i = 0; i < c.fronts; i++)
        {
            char one[96];
            snprintf(one, sizeof one, "%s%.2f from %.0f to %.0f s", i ? ", " : "", c.front[i].power, c.front[i].from / 1000, c.front[i].gone / 1000);
            fronts += one;
        }
        Log("rygar: weather of %s: kind %d, seed %08x, %d/%d; at the start %02d:%02d, %.1f degrees, clouds %.2f, fog %.2f, rain %.2f, snow %.2f, wet %.2f, white %.2f; fronts: %s; %s", label,
            s->category, s->seed, s->day, s->month, int(p->now.minute) % 1440 / 60, int(p->now.minute) % 60, rygar_climate_degrees(&c, p->now.minute), p->now.clouds, p->now.fog, p->now.rain,
            p->now.snow, p->now.wet, p->now.cover, fronts.empty() ? "none" : fronts.c_str(), c.scatter > 0 ? "in showers" : "everywhere alike");
        return;
    }
    Log("rygar: weather of %s: kind %d, seed %08x, %d/%d, %d rows; at the start %02d:%02d, clouds %.2f, fog %.2f, rain %.2f, snow %.2f, wet %.2f, white %.2f (%s)", label,
        s->category, s->seed, s->day, s->month, p->count, int(p->now.minute) % 1440 / 60, int(p->now.minute) % 60, p->now.clouds, p->now.fog, p->now.rain, p->now.snow,
        p->now.wet, p->now.cover, places[p->now.ground_mode % 3]);
}

extern "C" void GT4_GAME_ABI gt4_rygar_weather_shown(int on, int racing, unsigned ms, const RygarWeatherPlan* plan, const RygarGround* ground)
{
    static RygarGround last; // (it changes a few times a second, its pictures come more often)
    const bool other = ground && (!g_shown.ground || last.steps != ground->steps || memcmp(last.wet, ground->wet, sizeof last.wet) || memcmp(last.snow, ground->snow, sizeof last.snow));
    std::shared_ptr<const RygarGround> now;
    if (other)
        last = *ground, now = std::make_shared<const RygarGround>(last);
    std::lock_guard guard(g_lock);
    if (other || !ground)
        g_shown.ground = std::move(now);
    g_shown.on = on && plan;
    g_shown.racing = racing;
    g_shown.ms = ms;
    if (g_shown.on)
        g_shown.plan = *plan;
    if (g_shown.on && racing && plan->lamps && !rygar::RunSky())
        rygar::TipDue("night");
}

extern "C" void GT4_GAME_ABI gt4_rygar_weather_line(const float* points, int count)
{
    g_line.clear();
    for (int i = 0; i < count; i++)
        g_line.push_back({ points[i * 3], points[i * 3 + 1], points[i * 3 + 2] });
}
extern "C" void GT4_GAME_ABI gt4_rygar_weather_stretches(float* x, float* z, int count)
{
    if (g_under && g_under->map.lapAt.size() == size_t(count))
        for (int i = 0; i < count; i++)
            x[i] = g_under->map.lapAt[size_t(i)][0], z[i] = g_under->map.lapAt[size_t(i)][1];
}
extern "C" void GT4_GAME_ABI gt4_rygar_weather_place(int triangle, float x, float z, float* along, float* aside, float* flat)
{
    const rygar::CourseGround* const g = g_under.get();
    float up = 1;
    if (g && g->map.At(g->vertices, g->indices, size_t(triangle), x, z, *along, *aside, up))
        *flat = rygar_climate_flat(up);
    else
        *along = g && size_t(triangle) < g->places.places.size() ? g->places.places[size_t(triangle)].along : 0, *aside = rygar::GroundCorner::kNoLine, *flat = 0;
}

extern "C" const RygarRoadTriangle* GT4_GAME_ABI gt4_rygar_weather_road(const char* course, const void* runway, int mode, unsigned seed, int* triangles)
{
    *triangles = 0;
    rygar::RoadMesh m;
    if (!rygar::MeshOf(runway, m))
        return nullptr;
    uint32_t mesh = rygar::RoadMeshHash(m.triangles, m.triangleCount);
    mesh = rygar::RoadMeshHash(m.checkpoints, m.checkpointCount * 10 / 3) ^ mesh * 31;
    const rygar::LampModels* const bodies = rygar::LampsWithBody();
    mesh = mesh * 2 + (bodies != nullptr);
    for (const auto& p : g_line)
        for (const float v : p)
            mesh = (mesh ^ uint32_t(int32_t(v * 16))) * 16777619u;
    static uint32_t held = 0;
    static std::shared_ptr<rygar::CourseGround> ground;
    if (!ground || held != mesh)
    {
        ground = std::make_shared<rygar::CourseGround>();
        ground->serial = held + mesh + 1;
        held = mesh;
        ground->places = rygar::MakeRoadPlaces(m);
        for (int i = 0; i < m.vertexCount; i++)
            ground->vertices.insert(ground->vertices.end(), m.vertices + i * 4, m.vertices + i * 4 + 3);
        for (int i = 0; i < m.triangleCount; i++)
        {
            uint16_t v[3];
            memcpy(v, m.triangles + i * 12, 6);
            for (const uint16_t k : v)
                ground->indices.push_back(k < m.vertexCount ? k : 0u);
        }
        ground->map = rygar::MakeGroundMap(ground->places, ground->vertices, ground->indices, g_line, RW_CELLS);
        // what it has overhead: from the course as it is drawn
        std::vector<rygar::roofs::Triangle> low;
        for (size_t i = 0; i + 2 < ground->indices.size(); i += 3)
        {
            rygar::roofs::Triangle t;
            for (int k = 0; k < 3; k++)
                memcpy(&t.p[k], &ground->vertices[ground->indices[i + k] * 3], sizeof t.p[k]);
            low.push_back(t);
        }
        const auto from = std::chrono::steady_clock::now();
        const auto file = hal::DiscVolumeFile(("crs/" + std::string(course ? course : "")).c_str());
        ground->roofs = rygar::MakeRoofMap(file, low);
        ground->casters = rygar::MakeCasters(file, bodies ? rygar::LampPicturesGone() : std::vector<uint32_t>());
        ground->blocks.Make(ground->casters);
        rygar::OpenUnder(ground->roofs, ground->blocks, low);
        ground->lights = rygar::MakeCourseLights(file, ground->places.course, &ground->roofs);
        rygar::LitUnder(ground->roofs, ground->lights);
        if (bodies)
            rygar::GlassOf(*bodies, ground->lights);
        ground->day = rygar::MakeDayPaint(file, ground->places, ground->roofs, ground->casters);
        int covered = 0;
        for (rygar::RoadPlace& p : ground->places.places)
            if (ground->roofs.Under(p.x, p.y, p.z))
                p.roofed |= RYGAR_ROOF, covered += p.road;
        Log("rygar: weather: course %s %08x, %.0f m, %d triangles, %d of its road under a roof, %zu pictures of painted shadows, %zu lights with %zu lamps, %zu points of the racing line, %zu corners of a night and %zu of glows (%.0f ms)", course ? course : "?", ground->places.course, ground->places.lap, m.triangleCount, covered, ground->casters.paintedTextures,
            ground->lights.lights.size(), ground->lights.heads.size(), g_line.size(), ground->day.corners.size(), ground->day.glows.size(), std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - from).count());
    }
    {
        std::lock_guard guard(g_lock);
        g_ground = ground;
    }
    g_under = ground;
    const std::vector<rygar::RoadPlace>& places = ground->places.places;
    static_assert(sizeof(RygarRoadTriangle) == 8);
    static RygarRoadTriangle* low = nullptr; // (a mesh has 65535 triangles at most: 512 KB, which the heap below 2 GB can give)
    if (!low)
        low = static_cast<RygarRoadTriangle*>(LowAlloc(65536 * sizeof(RygarRoadTriangle)));
    if (!low || places.empty())
        return Log("rygar: weather: no map of this course's ground: its road keeps its grip"), nullptr;
    for (size_t i = 0; i < places.size(); i++)
    {
        const rygar::RoadPlace& p = places[i];
        const auto part = [](float v) { return uint16_t(std::clamp(v * 65536.0f, 0.0f, 65535.0f)); };
        low[i] = { part(p.along), part(rygar_weather_region(p.x, p.z, p.along, mode, seed)), part(rygar_weather_region(p.x, p.z, p.along, mode & RW_SECTOR, seed)), p.road, p.roofed };
    }
    *triangles = int(places.size());
    return low;
}

// The course's models as they lie in memory (ModelSet2), once gt4_rygar_course_paint has seen them; 0: none
static const void* g_models = nullptr;
extern "C" const void* GT4_GAME_ABI gt4_rygar_course_models(void) { return g_models; }

// The shadows GT4 has painted on the course (casters.h) are taken away, or put back. scene: the course's light, a part of its file as
// it lies in memory. A course that is loaded again has them again: what is there tells
// 1: this course's are away
extern "C" int GT4_GAME_ABI gt4_rygar_course_paint(void* scene, int away)
{
    const std::shared_ptr<const rygar::CourseGround> ground = rygar::Ground();
    g_models = nullptr;
    if (!ground || !scene || !ground->casters.scene)
        return 0;
    const auto& paint = ground->casters.paint;
    uint8_t* const file = static_cast<uint8_t*>(scene) - ground->casters.scene;
    if (memcmp(file + 0x100, "MDLS", 4)) // (another course's, or a scene that is no part of one)
        return 0;
    g_models = file + 0x100;
    const auto is = [&](const auto& p, bool now) { return !memcmp(file + p.at, (now ? p.now : p.was).data(), 4); };
    const size_t step = std::max<size_t>(paint.size() / 8, 1);
    bool all = true;
    for (size_t i = 0; i < paint.size(); i += step)
    {
        if (!is(paint[i], true) && !is(paint[i], false))
            return 0;
        all &= is(paint[i], away != 0);
    }
    const int shines = away && ground->casters.shine[0] > 0;
    if (all)
        return shines;
    for (const auto& p : paint)
        if (is(p, !away))
            memcpy(file + p.at, (away ? p.now : p.was).data(), 4);
    Log("rygar: weather: the course's painted shadows are %s", away ? "taken away" : "back");
    return shines;
}

// A course that is painted as a night is lit by the day, and its glows are out (day_paint.h). day, lamps: how much of the day there is, how
// much of the lamps' light, 0 to 1; day below 0: GT4's own again. Behind gt4_rygar_course_paint, which knows whose scene it is
// 1: its corners have the day's light (or could have: this is such a course)
extern "C" int GT4_GAME_ABI gt4_rygar_course_day(void* scene, float day, float lamps)
{
    const std::shared_ptr<const rygar::CourseGround> ground = rygar::Ground();
    if (!ground || !scene || !g_models || !(ground->day.night > 0))
        return 0;
    uint8_t* const file = static_cast<uint8_t*>(scene) - ground->casters.scene;
    static uint32_t serial = 0;
    static int now[2]{ -1, -1 };
    if (serial != ground->serial)
        serial = ground->serial, now[0] = now[1] = -1;
    const std::vector<rygar::DayPaint::Corner>* const parts[2]{ &ground->day.corners, &ground->day.glows };
    constexpr int steps = rygar::DayPaint::kSteps;
    const int to[2]{ day < 0 ? -1 : int(std::clamp(day, 0.0f, 1.0f) * steps + .5f), day < 0 ? -1 : int((1 - std::clamp(lamps, 0.0f, 1.0f)) * steps + .5f) };
    for (int k = 0; k < 2; k++)
    {
        const auto& corners = *parts[k];
        if (corners.empty())
            continue;
        // (the same course loaded again has GT4's again; anything else there: not this course)
        const auto is = [&](int step) {
            for (size_t i = 0; i < corners.size(); i += std::max<size_t>(corners.size() / 8, 1))
                if (memcmp(file + corners[i].at, corners[i].At(step).data(), 4))
                    return false;
            return true;
        };
        if (!is(now[k]))
        {
            if (!is(-1))
                return 0;
            now[k] = -1;
        }
        if (now[k] == to[k])
            continue;
        for (const rygar::DayPaint::Corner& c : corners)
            memcpy(file + c.at, c.At(to[k]).data(), 4);
        now[k] = to[k];
    }
    return day >= 0;
}
// Whether a lamp of the course shines now (GT4's flares, func_003B7B70), at its place on it: from dusk to dawn, in a tunnel always. They
// go on one after the other. lamps: how much of their light there is; number: any of its own
extern "C" int GT4_GAME_ABI gt4_rygar_lamp_shines(const float* at, float lamps, unsigned number)
{
    if (lamps >= 1)
        return 1;
    const std::shared_ptr<const rygar::CourseGround> ground = rygar::Ground();
    if (!ground || lamps > float(number * 2654435761u >> 16 & 255) / 256)
        return 1;
    return ground->day.tunnels.In(at[0], at[1], at[2]) > .5f;
}
