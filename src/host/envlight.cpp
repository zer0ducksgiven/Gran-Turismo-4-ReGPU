// Rygar Edition's night and weather in the race's picture (envlight.h): each picture's own numbers from the game's thread, and
// the pass that draws them (its shaders: envlight_hlsl.h).
#include "list_thread.h"
#include "envlight.h"

#include <d3dcompiler.h>
#include <windows.h>
#include <wrl/client.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <future>
#include <map>
#include <memory>
#include <mutex>
#include <random>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "castshadow.h"
#include "envlight_hlsl.h"
#include "hal/challenge.h"
#include "hal/game_abi.h"
#include "hal/gs.h"
#include "hal/memory.h"
#include "hal/modules.h"
#include "hal/rygar/head_lamps.h"
#include "hal/rygar/clouds.h"
#include "hal/rygar/sun.h"
#include "hal/rygar/weather.h"
#include "log.h"
#include "hal/mirrors.h"
#include "presenter.h"
#include "settings.h"
#include "shader_cache.h"
#include "sslight.h"

using Microsoft::WRL::ComPtr;

namespace
{
struct Vec
{
    float x = 0, y = 0, z = 0;
    Vec operator+(const Vec& o) const { return { x + o.x, y + o.y, z + o.z }; }
    Vec operator-(const Vec& o) const { return { x - o.x, y - o.y, z - o.z }; }
    Vec operator*(float k) const { return { x * k, y * k, z * k }; }
    float Dot(const Vec& o) const { return x * o.x + y * o.y + z * o.z; }
    Vec Cross(const Vec& o) const { return { y * o.z - z * o.y, z * o.x - x * o.z, x * o.y - y * o.x }; }
    const float* Data() const { return &x; }
    float Length() const { return std::sqrt(Dot(*this)); }
    Vec Unit() const
    {
        const float l = Length();
        return l > 0 ? *this * (1 / l) : *this;
    }
};
struct Car
{
    int index;
    Vec at, right, up, ahead; // in the view (z ahead of it)
    std::vector<Vec> heads, tails; // the lenses, in the view (heads: the left and the right one, HeadLamps)
    Vec colour{ 1, .97f, .85f };   // the headlights'
    float clean = 1;               // how much of their light gets out (ThroughDirt)
};
// What one picture of the race is drawn with, by its number
struct Picture
{
    uint32_t id = 0;
    int view = -1;
    float own = 0;       // the course is painted as a night itself (1), or as an evening
    bool painted = false; // and its corners have the day's light by day (src/hal/rygar/day_paint.h)
    bool mirror = false; // the mirror's: with its own camera, in a rectangle of the picture (GS pixels)
    float camera[4]{}, rect[4]{};
    float depthK = 0, depthBase = 0; // a point's depth at the distance w: depthK / w + depthBase
    float to[3][4]{}; // the world into the view: rows, x right, y up, z ahead
    Vec axes[3]{ { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } }; // the view's in the game's own: a side screen's looks another way (hal/triple.h)
    Vec Turned(const Vec& v) const { return { v.Dot(axes[0]), v.Dot(axes[1]), v.Dot(axes[2]) }; }
    Vec eye;          // the camera in the world
    Vec forward{ 0, 0, 1 }; // center-screen look direction in the world (same across triple screens)
    hal::rygar::WeatherShown shown;
    std::shared_ptr<const hal::rygar::CourseGround> ground;
    std::vector<Car> cars;
    struct Flame
    {
        Vec at, back; // where, and which way it goes
        float strength, warm;
    };
    std::vector<Flame> flames; // of the exhausts, in the view
    // What of the course GT4 has drawn: a bit for each shape of its set, and for each model. Empty: not known
    std::vector<uint32_t> shapes, models;
    bool Drawn(const hal::rygar::LampPane& p) const
    {
        const auto in = [](const std::vector<uint32_t>& bits, uint32_t i) { return i / 32 < bits.size() && (bits[i / 32] >> (i % 32) & 1); };
        return in(shapes, p.shape) && in(models, p.model);
    }
    float rain = 0, snow = 0; // what comes down outside, at the camera's place on the lap
    float shelter = 0;        // the camera is under a roof
    Vec fall;                              // how the drops fall with the wind, in the world, metres a second: a streak lies along that, however the camera moves
    Vec dropAt;                            // and where it is among them (envlight_hlsl.h)
    Vec fallFlake, flakeAt;                // the same of the flakes
    float blown[2]{};                      // how far the wind has carried the sheets of rain
    float clock = 0;
    float drift = 0, cloudAt[2]{}; // how far the wind has carried the clouds
    float flash = 0;
    hal::rygar::SunPlace sun;
    float cloudy = 0; // how much of the sun's light a single cloud before it keeps away
    float risen = 1;  // how much of it is over the hills painted on the sky
    // How grey the day's light is: by all the clouds, and under one that is before the sun nearly as under a closed sky
    float Grey() const
    {
        const float all = std::min(shown.plan.now.clouds * .5f, 1.0f);
        return all + std::max(.9f - all, 0.0f) * sun.strength * cloudy;
    }
    int quality = 1;
    float light = 1; // the night's brightness
};
std::mutex g_lock;
const bool g_debug = getenv("GT4_ENV_DEBUG") != nullptr; // (asking for it is slow)
std::atomic<bool> g_notDry{ false }; // (GT4_ENV_LIVE: Dry says no)
std::map<uint32_t, std::shared_ptr<Picture>> g_pictures; // the last ones
std::shared_ptr<Picture> g_now;                          // (the game's thread's)

float Smooth(float from, float to, float x)
{
    x = std::clamp((x - from) / (to - from), 0.0f, 1.0f);
    return x * x * (3 - 2 * x);
}
double Seconds()
{
    static LARGE_INTEGER f = [] { LARGE_INTEGER v; QueryPerformanceFrequency(&v); return v; }();
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return double(t.QuadPart) / double(f.QuadPart);
}

// Paired native renderer captures need identical grain, rain and cloud motion at a given race step.
// Keep shader compilation timings on the real clock.
double WeatherSeconds()
{
    static const bool steps = [] {
        const char* e = getenv("GT4_ENV_STEP_CLOCK");
        if (!e || !atoi(e))
            return false;
        Log("envlight: race step clock");
        return true;
    }();
    return steps ? (hal::RaceStepsDrawn() + 1.0) / 60.0 : Seconds();
}

// Where on the lap the camera is: the nearest triangle of the course, looked for a few times a second
struct Place
{
    uint32_t ground = 0;
    double at = 0;
    float along = 0;
};
void Find(Place& p, const hal::rygar::CourseGround& g, const Vec& eye, double now)
{
    if (p.ground == g.serial && now - p.at < .1)
        return;
    float best = 1e30f;
    const hal::rygar::RoadPlace* found = nullptr;
    for (const hal::rygar::RoadPlace& t : g.places.places)
        if (t.road)
        {
            const float dx = t.x - eye.x, dy = (t.y - eye.y) * 3, dz = t.z - eye.z, d = dx * dx + dy * dy + dz * dz;
            if (d < best)
                best = d, found = &t;
        }
    if (found)
        p.along = found->along;
    p.ground = g.serial, p.at = now;
}

// How they come down, metres a second
Vec Drops(const RygarWeatherRow& now, bool flakes) { return flakes ? Vec{ now.wind_x * .35f, -1.5f, now.wind_z * .35f } : Vec{ now.wind_x * .5f, -8.5f, now.wind_z * .5f }; }

// How hard it rains or snows there
float RainAt(const RygarWeatherPlan& p, float along)
{
    if (p.way >= 5) // (the first Sunday Cup's two halves of the lap; showers: ShowerAt)
        return p.now.rain * (p.heavy_rain > 0 ? rw_mix(1, p.climate.heavy, rygar_weather_heavy(&p, along)) : 1);
    return (p.now.rain + (p.heavy_rain - p.now.rain) * rygar_weather_heavy(&p, along)) * rygar_weather_precip_shower(&p, along);
}
float SnowAt(const RygarWeatherPlan& p, float along)
{
    return p.way >= 4 ? p.now.snow * rygar_weather_precip_shower(&p, along) : p.now.snow;
}
// How much of the sky's rain or snow falls there (way >= 5; else 1)
float ShowerAt(const hal::rygar::WeatherShown& w, float x, float z)
{
    return w.plan.way >= 5 && !(w.plan.heavy_rain > 0) ? rygar_climate_shower(&w.plan.climate, x, z, float(w.ms)) : 1;
}
float NightOf(const RygarWeatherPlan& p)
{
    return p.way >= 4 ? rygar_weather_night_at(p.now.minute, hal::rygar::kSunRise, hal::rygar::kSunSet) : rygar_weather_night(p.now.minute);
}
float WarmOf(const RygarWeatherPlan& p)
{
    return p.way >= 4 ? rygar_weather_warm_at(p.now.minute, hal::rygar::kSunRise, hal::rygar::kSunSet) : rygar_weather_warm(p.now.minute);
}

// How thick the air is where the camera is, a metre of it
float HazeOf(const Picture& p)
{
    const RygarWeatherRow& now = p.shown.plan.now;
    return now.fog * now.fog * .030f + (p.rain * .0014f + p.snow * .0045f + std::max(p.rain, p.snow) * .0004f) * (1 - p.shelter * .7f);
}

// (GT4_ENV_LIVE) a ground with so much water all over
std::shared_ptr<const RygarGround> Everywhere(float wet)
{
    const auto g = std::make_shared<RygarGround>();
    for (int i = 0; i < RW_CELLS; i++)
        g->wet[i] = g->line[i] = g->pool[i] = wet;
    g->most_wet = g->mean_wet = g->mean_pool = wet;
    return g;
}

struct Eye // of each screen
{
    double when = 0;
    float shelter = 0;
    Place place;
};
float g_flash = 0;
Eye g_eyes[5]; // the screens or eyes, the ordinary view, the mirror
}

bool envlight::On()
{
    static const bool mod = hal::ModuleFeatureOn("rygar", "weather"), old = OldRenderer();
    return !old && (mod || hal::rygar::RunSky().load(std::memory_order_relaxed));
}

bool envlight::Due()
{
    static const bool old = OldRenderer();
    return On() || (!old && hal::RunOn());
}

// The game's thread: a picture of the race's world begins
extern "C" int GT4_GAME_ABI gt4_rygar_env_begin(int screen, const float* m, const float* projection, float depths, const float* rect, float volume, float own)
{
    g_now.reset();
    if (!envlight::On())
        return 0;
    auto p = std::make_shared<Picture>();
    p->shown = hal::rygar::Weather();
    if (!p->shown.on)
        return 0;
    static const char* const live = getenv("GT4_ENV_LIVE"); // (while it is worked on: a file with the minute of the day, clouds, fog, rain and wet for the picture alone, 1 for the shaders of wet weather in the dry too, and how far the clouds have drifted)
    float stay = -1;
    if (FILE* f = live ? fopen(live, "rb") : nullptr)
    {
        RygarWeatherRow& r = p->shown.plan.now;
        if (float v[7]{ 0, 0, 0, 0, 0, 0, -1 }; fscanf(f, "%f %f %f %f %f %f %f", v, v + 1, v + 2, v + 3, v + 4, v + 5, v + 6) >= 5)
            r.minute = v[0], r.clouds = v[1], r.fog = v[2], r.rain = v[3], r.wet = v[4], p->shown.plan.wet_out = p->shown.plan.wet_in = v[4], p->shown.ground = Everywhere(v[4] * 1.4f), p->shown.plan.climate.scatter = 0, p->shown.plan.lamps = v[0] < 420 || v[0] > 1060, g_notDry = v[5] > 0, stay = v[6];
        fclose(f);
    }
    p->ground = hal::rygar::Ground();
    p->view = screen, p->own = own;
    // What the projection makes of a place in the game's view (x right, y up, z ahead) gives the way this screen looks: its w grows
    // that way alone. A depth is the middle of its near and far one, 24 bits of it
    const auto column = [&](int k) { return Vec{ projection[k], projection[4 + k], -projection[8 + k] }; };
    const Vec across = column(0), upward = column(1), deep = column(2), w = column(3);
    const float long_ = w.Length();
    if (!(long_ > 1e-4f))
        return 0;
    const Vec ahead = w * (1 / long_);
    Vec up = (upward - ahead * upward.Dot(ahead)).Unit();
    if (up.y < 0)
        up = up * -1.0f;
    const Vec right = up.Cross(ahead);
    p->axes[0] = right, p->axes[1] = up, p->axes[2] = ahead;
    p->camera[0] = across.Dot(right) / long_, p->camera[1] = across.Dot(ahead) / long_, p->camera[2] = upward.Dot(up) / long_, p->camera[3] = upward.Dot(ahead) / long_;
    p->depthK = -projection[14] / long_ * .5f * (depths / 16777216), p->depthBase = (1 - deep.Dot(ahead) / long_) * .5f * (depths / 16777216);
    if (!(std::fabs(p->camera[0]) > 1e-4f && std::fabs(p->camera[2]) > 1e-4f && p->depthK > 0))
        return 0;
    if (rect)
        p->mirror = true, std::copy_n(rect, 4, p->rect);
    // the game's matrix: a place (row) times it is in the view, x right, y up, z behind. Its rows can have a scale
    float scale = 0;
    for (int r = 0; r < 3; r++)
        scale += m[r * 4] * m[r * 4] + m[r * 4 + 1] * m[r * 4 + 1] + m[r * 4 + 2] * m[r * 4 + 2];
    scale = std::sqrt(scale / 3);
    if (!(scale > 1e-6f))
        return 0;
    for (int r = 0; r < 4; r++)
    {
        const Vec at = p->Turned(Vec{ m[r * 4], m[r * 4 + 1], -m[r * 4 + 2] } * (1 / scale));
        p->to[0][r] = at.x, p->to[1][r] = at.y, p->to[2][r] = at.z;
    }
    const Vec shift{ p->to[0][3], p->to[1][3], p->to[2][3] };
    p->eye = { -(p->to[0][0] * shift.x + p->to[1][0] * shift.y + p->to[2][0] * shift.z), -(p->to[0][1] * shift.x + p->to[1][1] * shift.y + p->to[2][1] * shift.z),
        -(p->to[0][2] * shift.x + p->to[1][2] * shift.y + p->to[2][2] * shift.z) };
    p->forward = Vec{ -m[2], -m[6], -m[10] }.Unit();
    const RygarWeatherRow& now = p->shown.plan.now;
    Eye& e = g_eyes[p->mirror ? 4 : screen >= 0 && screen < 3 ? screen : 3];
    const double t = WeatherSeconds(), dt = std::clamp(t - e.when, 0.0, 0.1);
    if (p->ground && (p->shown.plan.way < 5 || p->shown.plan.heavy_rain > 0)) // (else the showers go by the place itself)
        Find(e.place, *p->ground, p->eye, t);
    // how hard it falls here
    const bool under = p->ground && p->ground->roofs.Under(p->eye.x, p->eye.y - hal::rygar::RoofMap::kHead, p->eye.z);
    e.shelter += (float(under) - e.shelter) * float(std::min(1.0, dt * 4));
    const float shower = ShowerAt(p->shown, p->eye.x, p->eye.z);
    p->rain = RainAt(p->shown.plan, e.place.along) * shower;
    p->snow = SnowAt(p->shown.plan, e.place.along) * shower, p->shelter = e.shelter;
    e.when = t;
    // the drops fall the same for every screen and mirror; their boxes repeat every 384 m
    static double fell[2][3]{}, blown[2]{}, fellAt = 0;
    const double passed = std::clamp(t - fellAt, 0.0, .1);
    const bool both = p->shown.plan.way >= 5; // (sleet: some of each; the ways before have either)
    for (int kind = 0; kind < 2; kind++)
    {
        const Vec falls = Drops(now, both ? kind != 0 : p->snow > p->rain);
        (kind ? p->fallFlake : p->fall) = falls;
        for (int a = 0; a < 3; a++)
        {
            fell[kind][a] = std::fmod(fell[kind][a] + (&falls.x)[a] * passed, 384.0);
            (&(kind ? p->flakeAt : p->dropAt).x)[a] = float(std::fmod((&p->eye.x)[a] - fell[kind][a], 384.0));
        }
    }
    const float white = p->rain + p->snow > 0 ? p->snow / (p->rain + p->snow) : 0;
    for (int a = 0; a < 2; a++)
    {
        const float rain = (&p->fall.x)[a * 2], snow = (&p->fallFlake.x)[a * 2];
        blown[a] = std::fmod(blown[a] - (rain + (snow - rain) * white) * passed, 100000.0), p->blown[a] = float(blown[a]);
    }
    fellAt = t;
    static double drift = 0, driftAt = 0;
    if (driftAt > 0)
        drift += std::clamp(t - driftAt, 0.0, .1) * now.cloud_speed;
    driftAt = t;
    p->drift = stay >= 0 ? stay : float(std::fmod(drift, 100000.0));
    const float wind_ = std::sqrt(now.wind_x * now.wind_x + now.wind_z * now.wind_z);
    p->cloudAt[0] = p->drift * .012f * (wind_ > .01f ? now.wind_x / wind_ : 1), p->cloudAt[1] = p->drift * .012f * (wind_ > .01f ? now.wind_z / wind_ : 0);
    if (!p->mirror && screen <= 0)
    {
        // lightning in the worst of it; its thunder follows
        static double strike = 0, struck = -10;
        static float power = 0;
        static std::mt19937 random{ 7 };
        const auto draw = [&] { return float(random() >> 8) * (1.0f / 16777216); };
        const bool storm = now.rain + p->shown.plan.heavy_rain > .7f && now.clouds > 1.5f && p->shown.racing;
        if (!storm || t - strike > 60)
            strike = t + 4 + 14 * draw();
        else if (t >= strike)
        {
            const float metres = 400 + 4200 * draw();
            struck = t, power = std::clamp(1.1f - metres / 4600, .15f, 1.0f), strike = t + 9 + 26 * draw();
            hal::rygar::Thunder(metres);
        }
        const float since = float(t - struck);
        g_flash = since < .7f ? power * (std::exp(-since * 9) + (since > .16f ? .7f * std::exp(-(since - .16f) * 11) : 0)) * std::min(since * 40, 1.0f) : 0;
        const float wind = std::min(std::sqrt(now.wind_x * now.wind_x + now.wind_z * now.wind_z) / 7, 1.0f);
        if (p->shown.racing)
            hal::rygar::Storm(p->rain, wind * std::clamp(now.clouds * .5f + p->rain + p->snow, .15f, 1.0f), under ? 1.0f : 0.0f, volume);
    }
    p->flash = g_flash;
    p->sun = hal::rygar::SunAt(p->ground ? p->ground->casters.sun : Vec{}.Data(), now, p->shown.plan.way);
    p->risen = p->ground ? hal::rygar::OverHills(p->ground->casters, p->sun.to) : 1;
    p->cloudy = p->sun.strength > 0 ? hal::rygar::CloudBefore(p->sun.to, now.clouds, p->cloudAt) : 0;
    p->clock = float(std::fmod(t, 1000.0));
    p->quality = int(hal::ModuleOptionValue("rygar", "weather_quality"));
    p->light = float(hal::ModuleOptionValue("rygar", "night_light"));
    static uint32_t next = 0;
    p->id = ++next;
    g_now = p;
    std::lock_guard guard(g_lock);
    g_pictures[p->id] = p;
    while (g_pictures.size() > 4096) // (Draw lets go of them; none was drawn for long)
        g_pictures.erase(g_pictures.begin());
    return int(p->id);
}

// A car's lamps: groups of 0x70 bytes each (RaceCarModel__virtual_35): the ones always lit at +0x18, reversing's at +0x20, the
// brakes' at +0x28, a count and a pointer
extern "C" void GT4_GAME_ABI gt4_rygar_env_car(int i, const float* m, const void* lamps, float dirt)
{
    if (!g_now)
        return;
    const auto row = [&](int r) { return g_now->Turned({ m[r * 4], m[r * 4 + 1], -m[r * 4 + 2] }); };
    Car c;
    c.index = i, c.clean = hal::rygar::ThroughDirt(dirt);
    const Vec x = row(0), y = row(1), z = row(2); // (a car's own axes: z behind it)
    c.at = row(3), c.right = x.Unit(), c.up = y.Unit(), c.ahead = z.Unit() * -1;
    std::vector<hal::rygar::FrontLamp> front;
    if (const auto* groups = static_cast<const uint32_t*>(lamps))
        for (uint32_t k = 0; k < std::min(groups[6], 12u) && groups[7]; k++)
        {
            const float* f = reinterpret_cast<const float*>(hal::Ptr(groups[7]) + k * 0x70) + 18; // the lens, and its colour; before them its width and height
            if (f[2] < 0)
                front.push_back({ f[0], f[1], f[2], f[-2] * f[-1], f[3], f[4], f[5] });
            else
                c.tails.push_back(c.at + x * f[0] + y * f[1] + z * f[2]);
        }
    for (const hal::rygar::FrontLamp& l : hal::rygar::HeadLamps(front))
        c.heads.push_back(c.at + x * l.x + y * l.y + z * l.z), c.colour = { l.r, l.g, l.b };
    g_now->cars.push_back(std::move(c));
}

// What of the course is in the picture (rygar_scene.c)
extern "C" void GT4_GAME_ABI gt4_rygar_env_drawn(int picture, const unsigned* shapes, const unsigned* models, int words)
{
    if (g_now && g_now->id == uint32_t(picture))
        g_now->shapes.assign(shapes, shapes + words), g_now->models.assign(models, models + words);
}

// An exhaust's flame (rygar_scene.c)
extern "C" void GT4_GAME_ABI gt4_rygar_env_flame(const float* m, const float* at, float strength, float warm)
{
    if (!g_now)
        return;
    const auto row = [&](int r) { return g_now->Turned({ m[r * 4], m[r * 4 + 1], -m[r * 4 + 2] }); };
    g_now->flames.push_back({ row(3) + row(0) * at[0] + row(1) * at[1] + row(2) * at[2], row(2).Unit(), strength, warm });
}
// How bright a thing that doesn't shine is now against the day, as it is painted (not squared)
extern "C" float GT4_GAME_ABI gt4_rygar_env_day()
{
    if (!g_now)
        return 1;
    const float day = 1 - .27f * g_now->Grey(), n = NightOf(g_now->shown.plan);
    return std::pow(day + (.075f - day) * n, 1 - g_now->own * n); // (.075: the root of Fill's dark)
}

extern "C" float GT4_GAME_ABI gt4_rygar_env_night(float* lamps)
{
    *lamps = g_now ? rygar_weather_street_lamps(g_now->shown.plan.now.minute, hal::rygar::kSunRise, hal::rygar::kSunSet) : 1;
    return g_now ? NightOf(g_now->shown.plan) : 0;
}
// is -1: as the picture before it (the mirror's)
extern "C" void GT4_GAME_ABI gt4_rygar_env_painted(int is)
{
    static bool last = false;
    if (is >= 0)
        last = is != 0;
    if (g_now)
        g_now->painted = last;
}

// How much of its light a lamp that is lit has lost to it so many metres away: 0 to 255, 128 all
extern "C" int GT4_GAME_ABI gt4_rygar_env_lit(float metres)
{
    if (!g_now)
        return 0;
    const float gone = 1 - gt4_rygar_env_day();
    return gone > .03f ? int(std::clamp(gone * 128 * std::exp(-HazeOf(*g_now) * metres), 0.0f, 255.0f)) : 0;
}
// How much of the sun's light the hills on the course's sky and the clouds that pass before it let through (the weather's own amount of
// them: rygar_weather_sun)
extern "C" float GT4_GAME_ABI gt4_rygar_env_sunlight() { return g_now ? (1 - g_now->cloudy) * g_now->risen : 1; }

// How much of the sun is seen from the camera, by what stands on the course and round it. GT4's own test of it (src/hal/gs.cpp, FlareHold)
// says so some pictures late, and knows only what has left a depth. Leaves are left to that one
extern "C" float GT4_GAME_ABI gt4_rygar_env_sunseen()
{
    if (!g_now || !g_now->ground)
        return 1;
    const float seen = std::min(hal::rygar::SunSeen(g_now->ground->blocks, g_now->eye.Data(), g_now->sun.to, false, 8, .008f) * 2.5f, 1.0f);
    return seen * seen * (3 - 2 * seen);
}

// How far a car is out of the shade, 0 to 1: its shadow goes by it. shade: what GT4 has painted on the road there for a sun that never
// moves, which still counts in its tunnels and by the lamps of its night courses. light: the same for the light on the car, which gets the
// sun's shadows with the rest of the picture (ShadeStep) and none of them here
extern "C" float GT4_GAME_ABI gt4_rygar_env_car_sun(const void* car, const float* at, float shade, float* light)
{
    if (!g_now || !g_now->ground || !g_now->ground->blocks.Any() || g_now->ground->casters.sun[1] <= 0)
        return shade;
    const auto& ground = *g_now->ground;
    struct Known
    {
        uint32_t ground = 0, picture = 0;
        double when = 0;
        float at[3]{}, seen = 1, now = 1;
    };
    static std::map<const void*, Known> known;
    if (known.size() > 256) // (twice GT4_GRID_MAX)
        known.clear();
    Known& k = known[car];
    if (k.picture != g_now->id || k.ground != ground.serial)
    {
        const double t = WeatherSeconds();
        const float moved = std::hypot(at[0] - k.at[0], at[1] - k.at[1], at[2] - k.at[2]);
        const bool new_ = k.ground != ground.serial || moved > 15 || t - k.when > .5;
        if (new_ || moved > .2f || g_now->id % 32 == 0)
        {
            static constexpr float kPlaces[5][2] = { { 0, 0 }, { 1.3f, .9f }, { -1.3f, -.9f }, { -.9f, 1.3f }, { .9f, -1.3f } };
            float seen = 0;
            for (const auto& p : kPlaces)
            {
                const float from[3] = { at[0] + p[0], at[1] + .7f, at[2] + p[1] };
                seen += !ground.blocks.Blocked(from, g_now->sun.to, true, .3f) * .2f;
            }
            k.seen = seen, std::copy_n(at, 3, k.at);
        }
        k.now = new_ ? k.seen : k.now + (k.seen - k.now) * float(1 - std::exp(-std::clamp(t - k.when, 0.0, .1) / .06)); // (it drives into a shadow, not from one picture to the next)
        k.when = t, k.picture = g_now->id, k.ground = ground.serial;
    }
    const float sun = g_now->sun.strength * g_now->risen * (1 - g_now->cloudy) * k.now, room = ground.roofs.Open(at[0], at[1] + .3f, at[2]);
    const float ours = Smooth(.015f, .06f, room) * (1 - g_now->own);
    // (the sky's own shade under a bridge, as the road has it there)
    *light = shade + (1 - .5f * (1 - sun) * (1 - Smooth(0, .6f, room)) * (1 - NightOf(g_now->shown.plan)) - shade) * ours;
    return shade + (1 - g_now->sun.strength * g_now->risen * (1 - g_now->cloudy) * (1 - k.now) - shade) * ours;
}

// Where its sun stands: x, y, z towards it, and in GT4's degrees (func_00398438). 0: no picture of ours
extern "C" int GT4_GAME_ABI gt4_rygar_env_sun(float* to)
{
    if (!g_now)
        return 0;
    const float* s = g_now->sun.to;
    std::copy_n(s, 3, to);
    to[3] = std::asin(std::clamp(s[1], -1.0f, 1.0f)) * 57.29578f, to[4] = std::atan2(-s[0], s[2]) * 57.29578f;
    return 1;
}

bool envlight::Has(uint32_t picture)
{
    std::lock_guard guard(g_lock);
    return g_pictures.count(picture) != 0;
}

// --- the renderer's thread ---
namespace
{
constexpr float kPlainLens = 1.75f; // the race's own views' focal length; (as in the shader)
constexpr int kTilesX = 32, kTilesY = 18, kTile = 160; // (as in the shader: a count and up to 159 lights: a tower beside the track has a hundred lamps)
struct Light
{
    Vec pos;
    float reach = 0;
    Vec colour;
    float kind = 0; // 0 a lamp beside the track, 1 a car's beam, 2 a point, 3 a car's box
    Vec dir{ 0, 0, 1 };
    float cosOuter = -2; // (of a beam: kOnlyLit, kOnlySeen)
    Vec up{ 0, 1, 0 };
    float cosInner = 0;
};
static_assert(sizeof(Light) == 64);
struct Corner
{
    float pos[3], along;
    uint32_t what;
    float slopeX, slopeZ; // the ground's upward normal there, smooth over the triangles that meet
    float lapAt, aside;   // (hal/rygar/ground_map.h)
};
static_assert(sizeof(Corner) == 36);
struct GlassCorner // the shader's Glass: of the glass of a lamp beside the track
{
    static constexpr uint32_t kSquare = 1, kOneSide = 2;
    Vec at; // in the view
    float u, v;
    uint32_t colour, what;
    float there; // how much of it
};
static_assert(sizeof(GlassCorner) == 32);
struct Constants // the shader's C
{
    float toWorld[3][4], toView[3][4];
    float area[4];
    float texSize[2], fx, ox;
    float fy, oy, depthK, clock;
    Vec ambient; float night;
    Vec skyTint; float warm;
    Vec fogColour; float fog;
    float clouds, rain, snow, stars;
    float wet, white, wetMode, rainLevel;
    Vec moon; float moonOn;
    Vec fall; float fallSpeed;
    float drift, albedo, flash, skyKept;
    uint32_t groundSeed, airSeed, lights, quality;
    float cloudAt[2], wetSoak, showerStart;
    float showerLength, moonAge, depthBase, debug;
    Vec skyDay; float own;
    float roofAt[2], roofLow; uint32_t roofX;
    float lean[2]; uint32_t roofZ; float roofNone;
    Vec dropAt; float rainMost;
    float fieldAt[2], fieldCell, fieldSide;
    Vec aside; float bare;
    Vec onward; float cloudSun;
    castshadow::Map cast[castshadow::kMaps];
    float castTexel[4];
    float castTexelV[4];
    Vec sun; float sunOn;
    Vec sunOwn; float castOn;
    Vec roadShine; float shineCell;
    float shineAt[2], shineSize[2];
    Vec shadeAt; float shadeNew;
    float wetOut, wetIn, coverOut, coverIn;
    float way4, snowMost, fieldGain, snowShare;
    Vec fallFlake; float flakeSpeed;
    Vec flakeAt; float nearMost;
    float blown[2], castWide[2];
    uint32_t roofOpen; float dayPaint, normals, roofMaxY;
};
static_assert(sizeof(Constants) == 55 * 16);

struct Pass
{
    std::atomic<int> state{ 0 }; // 0 nothing yet, 1 on its way, 2 ready, 3 failed
    ComPtr<ID3D12RootSignature> root;
    ComPtr<ID3D12PipelineState> ground, drops, holds, tile4Pso, tile16Pso, env, most, dark, wet, wetDay, wetDark, wetNight, skyPso, skyDay, skyNight, rest, half, dryMost, dryDark, drySky, drySkyDay, drySkyNight, dryHalf, dryHalfNoFog, dryRest, dryEnv, dryNight, shade, panes; // (env, by night dryNight: every pixel; most/dark, wet, sky, then rest: the same in specialized passes, see Env)
    ComPtr<ID3D12DescriptorHeap> srvs, rtvs;
    UINT srvStep = 0, next = 0;
    ComPtr<ID3D12Resource> mask, maskDepth, falling, sky, held; // and the depths it was made with; the drops in the air; the sky alone; a pixel a light (HeldPS)
    ComPtr<ID3D12Resource> tile4, tile16; // 1/4 and 1/16 tile summaries of the minimum sky hill score
    ComPtr<ID3D12Resource> air[3]; // AirPS's
    ComPtr<ID3D12Resource> eyes;   // one pixel, ShadePS's: how much shade the eye is used to
    ComPtr<ID3D12Resource> marks; // a stencil as large as the target: which pixels are done
    ComPtr<ID3D12DescriptorHeap> marksAt;
    UINT maskW = 0, maskH = 0, airW = 0, airH = 0, tile4W = 0, tile4H = 0, tile16W = 0, tile16H = 0;
    uint32_t grounded = 0, skyOf = 0; // the pictures whose road and whose sky are in them already
    // memory a frame slot: a new frame starts at its beginning; gpuBuf mirrors per-frame SRV data in DEFAULT heap for GPU L2 caching
    struct Upload
    {
        ComPtr<ID3D12Resource> memory, gpu;
        uint8_t* at = nullptr;
        UINT64 size = 0, used = 0, frame = ~0ull;
    } uploads[8];
    ComPtr<ID3D12Resource> rough, roughStaging; // random numbers for clouds, puddles and sheets of rain
    // the course's corners
    ComPtr<ID3D12Resource> corners, staging, roofs, shine, shineStaging;
    UINT64 roofTiles = 0, roofTops = 0; // how many of each: the tiles' numbers (32 bits), then the heights (16)
    float roofMaxY = -1e9f;
    std::vector<float> fieldAlong; // of the rain's map: where on the lap the road nearest to each place is
    std::vector<uint8_t> showers;  // the map of the last showers (Showers), and what it is of
    uint32_t showersOf = 0, showersAt = 0, showersSeed = 0;
    float showersMost = 0;
    float fieldX = 0, fieldZ = 0, fieldCell = 1;
    uint32_t course = 0;
    UINT cornerCount = 0;
};
Pass g;
constexpr int kField = 128; // the rain's map: places a side
constexpr int kShowers = 64; // since way 5: showers have no sharp edges
constexpr UINT kHeld = 2048; // lamps
std::atomic<uint32_t> g_lit{ 0 }, g_unlit{ 0 }, g_cars{ 0 }; // (Counted)
constexpr UINT kViews = 26, kRing = 256 * kViews; // descriptors, so many a pass, two passes a world

// GT4_GPU_SECTIONS: what the GPU does from here on is counted as `line 90NN` (0 the sky's copy, 1 the course's shadows, 2 the road's
// mask, 3 the rain, 4 the lamps' masts, 5 the lamps at half size, 6 the first light pass (opaque dry), 7 the final pass (rest), 8 the depths' copy they read,
// 9 the rest of the picture, 10 the picture's copy they read, 11 the ground they light, drawn again, 12 which way the cars' surfaces face,
// 13 the wet road pass, 14 the sky pass)
void Mark(uint32_t step) { PresenterGpuMark((9000 + step) << 16); }
void Barrier(ID3D12GraphicsCommandList* list, ID3D12Resource* r, D3D12_RESOURCE_STATES from, D3D12_RESOURCE_STATES to)
{
    D3D12_RESOURCE_BARRIER b{};
    b.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    b.Transition = { r, D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES, from, to };
    list->ResourceBarrier(1, &b);
}
// Several in one go: the GPU stops once for all of them, not for each
struct Change { ID3D12Resource* r; D3D12_RESOURCE_STATES from, to; };
void Barriers(ID3D12GraphicsCommandList* list, std::initializer_list<Change> all)
{
    D3D12_RESOURCE_BARRIER b[8]{};
    UINT n = 0;
    for (const Change& c : all)
        if (c.r && n < 8)
            b[n].Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION, b[n++].Transition = { c.r, D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES, c.from, c.to };
    if (n)
        list->ResourceBarrier(n, b);
}
constexpr D3D12_RESOURCE_STATES kRead = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, kDrawn = D3D12_RESOURCE_STATE_RENDER_TARGET;
ComPtr<ID3D12Resource> Buffer(ID3D12Device* device, UINT64 size, D3D12_HEAP_TYPE heap, D3D12_RESOURCE_STATES state)
{
    D3D12_HEAP_PROPERTIES hp{};
    hp.Type = heap;
    D3D12_RESOURCE_DESC rd{};
    rd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    rd.Width = size, rd.Height = 1, rd.DepthOrArraySize = 1, rd.MipLevels = 1, rd.SampleDesc.Count = 1;
    rd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    ComPtr<ID3D12Resource> r;
    device->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd, state, nullptr, IID_PPV_ARGS(&r));
    PresenterName(r, L"a buffer of the night and weather");
    return r;
}

// The shaders and what goes with them: on a thread of its own, long before the first race (Warm)
bool Make(ID3D12Device* device)
{
    const char* source = envlight::kShader;
    size_t length = sizeof envlight::kShader - 1;
    std::string file;
    if (const char* path = getenv("GT4_ENV_HLSL")) // (while they are worked on)
        if (FILE* f = fopen(path, "rb"))
        {
            char part[4096];
            for (size_t n; (n = fread(part, 1, sizeof part, f)) > 0;)
                file.append(part, n);
            fclose(f);
            source = file.data(), length = file.size();
        }
    ComPtr<ID3DBlob> full, envVs, groundVs, groundPs, dropVs, dropPs, heldPs, tile4Ps, tile16Ps, envPs, mostPs, darkPs, wetPs, wetDayPs, wetDarkPs, wetNightPs, skyPs, skyDayPs, skyNightPs, airPs, dryMostPs, dryDarkPs, drySkyPs, drySkyDayPs, drySkyNightPs, dryAirPs, dryAirNoFogPs, dryEnvPs, dryNightPs, shadePs, glassVs, glassPs, err, sig;
    const auto compile = [source, length](const char* entry, const char* target, ComPtr<ID3DBlob>& out, bool dry = false) {
        ComPtr<ID3DBlob> err;
        static constexpr D3D_SHADER_MACRO kDry[] = { { "DRY", "1" }, {} };
        if (CompileShaderCached(dry ? "envlight-dry" : "envlight", source, length, entry, target, out, err, dry ? kDry : nullptr))
            return true;
        Log("envlight: shader %s: %s", entry, err ? static_cast<const char*>(err->GetBufferPointer()) : "?");
        return false;
    };
    // (the big ones side by side: they take a second or two each, on the first start; then they are in the shader cache)
    std::future<bool> big[] = {
        std::async(std::launch::async, compile, "EnvPS", "ps_5_0", std::ref(envPs), false),
        std::async(std::launch::async, compile, "EnvMostPS", "ps_5_0", std::ref(mostPs), false),
        std::async(std::launch::async, compile, "EnvDarkPS", "ps_5_0", std::ref(darkPs), false),
        std::async(std::launch::async, compile, "EnvWetPS", "ps_5_0", std::ref(wetPs), false),
        std::async(std::launch::async, compile, "EnvWetDayPS", "ps_5_0", std::ref(wetDayPs), false),
        std::async(std::launch::async, compile, "EnvWetDarkPS", "ps_5_0", std::ref(wetDarkPs), false),
        std::async(std::launch::async, compile, "EnvWetNightPS", "ps_5_0", std::ref(wetNightPs), false),
        std::async(std::launch::async, compile, "EnvSkyPS", "ps_5_0", std::ref(skyPs), false),
        std::async(std::launch::async, compile, "EnvSkyDayPS", "ps_5_0", std::ref(skyDayPs), false),
        std::async(std::launch::async, compile, "EnvSkyNightPS", "ps_5_0", std::ref(skyNightPs), false),
        std::async(std::launch::async, compile, "AirPS", "ps_5_0", std::ref(airPs), false),
        std::async(std::launch::async, compile, "EnvMostPS", "ps_5_0", std::ref(dryMostPs), true),
        std::async(std::launch::async, compile, "EnvSkyPS", "ps_5_0", std::ref(drySkyPs), true),
        std::async(std::launch::async, compile, "EnvSkyDayPS", "ps_5_0", std::ref(drySkyDayPs), true),
        std::async(std::launch::async, compile, "EnvSkyNightPS", "ps_5_0", std::ref(drySkyNightPs), true),
        std::async(std::launch::async, compile, "EnvPS", "ps_5_0", std::ref(dryEnvPs), true),
        std::async(std::launch::async, compile, "EnvDarkPS", "ps_5_0", std::ref(dryDarkPs), true),
        std::async(std::launch::async, compile, "EnvNightPS", "ps_5_0", std::ref(dryNightPs), true),
        std::async(std::launch::async, compile, "AirPS", "ps_5_0", std::ref(dryAirPs), true),
        std::async(std::launch::async, compile, "AirNoShinePS", "ps_5_0", std::ref(dryAirNoFogPs), true),
    };
    bool good = compile("FullVS", "vs_5_0", full) && compile("EnvVS", "vs_5_0", envVs) && compile("GroundVS", "vs_5_0", groundVs) && compile("GroundPS", "ps_5_0", groundPs) && compile("DropVS", "vs_5_0", dropVs) && compile("DropPS", "ps_5_0", dropPs) && compile("HeldPS", "ps_5_0", heldPs) && compile("Tile4PS", "ps_5_0", tile4Ps) && compile("Tile16PS", "ps_5_0", tile16Ps) && compile("ShadePS", "ps_5_0", shadePs) && compile("GlassVS", "vs_5_0", glassVs) && compile("GlassPS", "ps_5_0", glassPs);
    for (std::future<bool>& b : big)
        good &= b.get();
    if (!good)
        return false;
    // b0 the constants; t0..t2 the scene, its depth, the mask; t3 the lights, t4 the tiles, t5 the course; t6, t7 its roofs (all of them views
    // with a size: what is read past them is 0, where a bare address in the root lets the GPU read on into memory that isn't there, and
    // hang), t8 the depths of the mask, t9 the drops, t10 the sky alone,
    // t11 which lamps hang on something, t12 the rain's map, t13 random numbers,
    // t14..t16 the lamps and the mist at half the width and height (AirPS), t17 the sun's shadows (castshadow.h), t18 how much the road mirrors, t19 how much
    // shade the eye is used to, t20 the glass of the lamps beside the track, t21 what lies on the stretches of the lap,
    // t22 which way the cars' surfaces face
    const D3D12_DESCRIPTOR_RANGE range{ D3D12_DESCRIPTOR_RANGE_TYPE_SRV, kViews, 0, 0, 0 };
    D3D12_ROOT_PARAMETER params[2]{};
    params[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
    params[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
    params[1].DescriptorTable = { 1, &range };
    D3D12_STATIC_SAMPLER_DESC samplers[3]{}; // the sun's shadows: s0 compares, s1 reads; s2 the road's shine
    for (UINT k = 0; k < 3; k++)
    {
        samplers[k].Filter = k == 2 ? D3D12_FILTER_MIN_MAG_LINEAR_MIP_POINT : k ? D3D12_FILTER_MIN_MAG_MIP_POINT : D3D12_FILTER_COMPARISON_MIN_MAG_LINEAR_MIP_POINT;
        samplers[k].AddressU = samplers[k].AddressV = samplers[k].AddressW = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
        samplers[k].ComparisonFunc = k ? D3D12_COMPARISON_FUNC_NEVER : D3D12_COMPARISON_FUNC_LESS_EQUAL;
        samplers[k].ShaderRegister = k, samplers[k].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;
    }
    const D3D12_ROOT_SIGNATURE_DESC rd{ 2, params, 3, samplers, D3D12_ROOT_SIGNATURE_FLAG_NONE };
    if (FAILED(D3D12SerializeRootSignature(&rd, D3D_ROOT_SIGNATURE_VERSION_1, &sig, &err)) ||
        FAILED(device->CreateRootSignature(0, sig->GetBufferPointer(), sig->GetBufferSize(), IID_PPV_ARGS(&g.root))))
        return Log("envlight: root signature failed"), false;
    const auto pipeline = [&](ID3DBlob* vs, ID3DBlob* ps, ComPtr<ID3D12PipelineState>& out, bool depths = false, DXGI_FORMAT only = DXGI_FORMAT_R8G8B8A8_UNORM) {
        D3D12_GRAPHICS_PIPELINE_STATE_DESC pd{};
        pd.pRootSignature = g.root.Get();
        pd.VS = { vs->GetBufferPointer(), vs->GetBufferSize() };
        pd.PS = { ps->GetBufferPointer(), ps->GetBufferSize() };
        pd.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
        pd.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
        pd.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
        pd.BlendState.RenderTarget[0].RenderTargetWriteMask = pd.BlendState.RenderTarget[1].RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
        pd.SampleMask = ~0u;
        pd.NumRenderTargets = depths ? 2 : 1;
        pd.RTVFormats[0] = only, pd.RTVFormats[1] = depths ? DXGI_FORMAT_R32G32_FLOAT : DXGI_FORMAT_UNKNOWN;
        pd.SampleDesc.Count = 1;
        if (ps == airPs.Get() || ps == dryAirPs.Get())
        {
            pd.NumRenderTargets = 3;
            for (UINT k = 0; k < 3; k++)
                pd.RTVFormats[k] = DXGI_FORMAT_R16G16B16A16_FLOAT, pd.BlendState.RenderTarget[k].RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
        }
        else if (ps == dryAirNoFogPs.Get())
        {
            pd.NumRenderTargets = 2;
            for (UINT k = 0; k < 2; k++)
                pd.RTVFormats[k] = DXGI_FORMAT_R16G16B16A16_FLOAT, pd.BlendState.RenderTarget[k].RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
        }
        if (&out == &g.most || &out == &g.dark || &out == &g.wet || &out == &g.wetDay || &out == &g.wetDark || &out == &g.wetNight || &out == &g.skyPso || &out == &g.skyDay || &out == &g.skyNight || &out == &g.dryMost || &out == &g.dryDark || &out == &g.drySky || &out == &g.drySkyDay || &out == &g.drySkyNight || &out == &g.rest || &out == &g.dryRest) // (each specialized pass marks its pixels with stencil 1; later passes skip them)
        {
            pd.DSVFormat = DXGI_FORMAT_D24_UNORM_S8_UINT;
            pd.DepthStencilState.StencilEnable = TRUE;
            pd.DepthStencilState.StencilReadMask = pd.DepthStencilState.StencilWriteMask = 0xFF;
            const bool first = &out == &g.most || &out == &g.dark || &out == &g.dryMost || &out == &g.dryDark;
            const bool last = &out == &g.rest || &out == &g.dryRest;
            pd.DepthStencilState.FrontFace = pd.DepthStencilState.BackFace = { D3D12_STENCIL_OP_KEEP, D3D12_STENCIL_OP_KEEP, last ? D3D12_STENCIL_OP_KEEP : D3D12_STENCIL_OP_REPLACE, first ? D3D12_COMPARISON_FUNC_ALWAYS : D3D12_COMPARISON_FUNC_NOT_EQUAL };
        }
        if (ps == shadePs.Get()) // (a share of the new, the rest stays)
            pd.BlendState.RenderTarget[0] = { TRUE, FALSE, D3D12_BLEND_SRC_ALPHA, D3D12_BLEND_INV_SRC_ALPHA, D3D12_BLEND_OP_ADD, D3D12_BLEND_ONE, D3D12_BLEND_ZERO, D3D12_BLEND_OP_ADD, D3D12_LOGIC_OP_NOOP, D3D12_COLOR_WRITE_ENABLE_ALL };
        if (ps == glassPs.Get()) // (its colour is multiplied already; the picture's alpha stays)
            pd.BlendState.RenderTarget[0] = { TRUE, FALSE, D3D12_BLEND_ONE, D3D12_BLEND_INV_SRC_ALPHA, D3D12_BLEND_OP_ADD, D3D12_BLEND_ZERO, D3D12_BLEND_ONE, D3D12_BLEND_OP_ADD, D3D12_LOGIC_OP_NOOP, D3D12_COLOR_WRITE_ENABLE_ALL };
        if (ps == dropPs.Get())
            pd.BlendState.RenderTarget[0] = { TRUE, FALSE, D3D12_BLEND_ONE, D3D12_BLEND_ONE, D3D12_BLEND_OP_ADD, D3D12_BLEND_ONE, D3D12_BLEND_ONE, D3D12_BLEND_OP_ADD, D3D12_LOGIC_OP_NOOP, D3D12_COLOR_WRITE_ENABLE_ALL };
        return SUCCEEDED(device->CreateGraphicsPipelineState(&pd, IID_PPV_ARGS(&out)));
    };
    if (!pipeline(groundVs.Get(), groundPs.Get(), g.ground, true) || !pipeline(dropVs.Get(), dropPs.Get(), g.drops, false, DXGI_FORMAT_R8G8_UNORM) || !pipeline(full.Get(), heldPs.Get(), g.holds, false, DXGI_FORMAT_R8_UNORM) || !pipeline(full.Get(), tile4Ps.Get(), g.tile4Pso, false, DXGI_FORMAT_R8_UNORM) || !pipeline(full.Get(), tile16Ps.Get(), g.tile16Pso, false, DXGI_FORMAT_R8_UNORM) || !pipeline(envVs.Get(), envPs.Get(), g.env) || !pipeline(envVs.Get(), mostPs.Get(), g.most) || !pipeline(envVs.Get(), darkPs.Get(), g.dark) || !pipeline(envVs.Get(), wetPs.Get(), g.wet) || !pipeline(envVs.Get(), wetDayPs.Get(), g.wetDay) || !pipeline(envVs.Get(), wetDarkPs.Get(), g.wetDark) || !pipeline(envVs.Get(), wetNightPs.Get(), g.wetNight) || !pipeline(envVs.Get(), skyPs.Get(), g.skyPso) || !pipeline(envVs.Get(), skyDayPs.Get(), g.skyDay) || !pipeline(envVs.Get(), skyNightPs.Get(), g.skyNight) || !pipeline(envVs.Get(), envPs.Get(), g.rest) || !pipeline(full.Get(), airPs.Get(), g.half) ||
        !pipeline(envVs.Get(), dryMostPs.Get(), g.dryMost) || !pipeline(envVs.Get(), dryDarkPs.Get(), g.dryDark) || !pipeline(envVs.Get(), drySkyPs.Get(), g.drySky) || !pipeline(envVs.Get(), drySkyDayPs.Get(), g.drySkyDay) || !pipeline(envVs.Get(), drySkyNightPs.Get(), g.drySkyNight) || !pipeline(full.Get(), dryAirPs.Get(), g.dryHalf) || !pipeline(full.Get(), dryAirNoFogPs.Get(), g.dryHalfNoFog) || !pipeline(envVs.Get(), dryEnvPs.Get(), g.dryRest) ||
        !pipeline(envVs.Get(), dryEnvPs.Get(), g.dryEnv) || !pipeline(envVs.Get(), dryNightPs.Get(), g.dryNight) ||
        !pipeline(full.Get(), shadePs.Get(), g.shade, false, DXGI_FORMAT_R32_FLOAT) || !pipeline(glassVs.Get(), glassPs.Get(), g.panes))
        return Log("envlight: pipelines failed"), false;
    D3D12_DESCRIPTOR_HEAP_DESC hd{ D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, kRing, D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE, 0 };
    D3D12_DESCRIPTOR_HEAP_DESC rh{ D3D12_DESCRIPTOR_HEAP_TYPE_RTV, 11, D3D12_DESCRIPTOR_HEAP_FLAG_NONE, 0 };
    if (!g.srvs && (FAILED(device->CreateDescriptorHeap(&hd, IID_PPV_ARGS(&g.srvs))) || FAILED(device->CreateDescriptorHeap(&rh, IID_PPV_ARGS(&g.rtvs)))))
        return false;
    g.srvStep = device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
    if (!castshadow::Make(device))
        Log("envlight: no shadows of the course");
    return true;
}
bool Ready(ID3D12Device* device)
{
    static const char* const file = getenv("GT4_ENV_HLSL"); // (while the shaders are worked on: made anew when their file has changed)
    if (static int turn = 0; file && ++turn % 60 == 0 && g.state >= 2)
    {
        static FILETIME last{};
        WIN32_FILE_ATTRIBUTE_DATA now{};
        if (GetFileAttributesExA(file, GetFileExInfoStandard, &now) && CompareFileTime(&last, &now.ftLastWriteTime))
            if (std::exchange(last, now.ftLastWriteTime).dwLowDateTime)
                g.state = 0;
    }
    int none = 0;
    if (g.state.compare_exchange_strong(none, 1))
    {
        ComPtr<ID3D12Device> held = device;
        std::thread([held] {
            SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
            const double t = Seconds();
            const bool made = Make(held.Get());
            Log("envlight: shaders %s in %.0f ms", made ? "ready" : "failed", (Seconds() - t) * 1000);
            g.state = made ? 2 : 3;
        }).detach();
    }
    return g.state == 2;
}

// A piece of this frame's memory
uint8_t* Take(ID3D12Device* device, const envlight::Target& t, UINT64 size, D3D12_GPU_VIRTUAL_ADDRESS& gpu)
{
    Pass::Upload& u = g.uploads[t.slot % 8];
    if (u.frame != t.frame)
        u.frame = t.frame, u.used = 0;
    size = (size + 255) & ~255ull;
    if (u.used + size > u.size)
    {
        if (u.memory)
            PresenterRetire(u.memory.Detach());
        if (u.gpu)
            PresenterRetire(u.gpu.Detach());
        u.size = std::max(u.size * 2, std::max(size, UINT64(1) << 19)), u.used = 0, u.at = nullptr;
        u.memory = Buffer(device, u.size, D3D12_HEAP_TYPE_UPLOAD, D3D12_RESOURCE_STATE_GENERIC_READ);
        u.gpu = Buffer(device, u.size, D3D12_HEAP_TYPE_DEFAULT, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE | D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
        const D3D12_RANGE none{ 0, 0 };
        if (!u.memory || !u.gpu || FAILED(u.memory->Map(0, &none, reinterpret_cast<void**>(&u.at))))
            return u.memory.Reset(), u.gpu.Reset(), u.size = 0, nullptr;
    }
    gpu = u.memory->GetGPUVirtualAddress() + u.used;
    uint8_t* at = u.at + u.used;
    u.used += size;
    return at;
}
bool MaskFor(ID3D12Device* device, UINT w, UINT h)
{
    if (g.mask && g.maskDepth && g.falling && g.sky && g.held && g.maskW == w && g.maskH == h)
        return true;
    g.grounded = g.skyOf = 0;
    for (ComPtr<ID3D12Resource>* old : { std::addressof(g.mask), std::addressof(g.maskDepth), std::addressof(g.falling), std::addressof(g.sky), std::addressof(g.held) })
        if (*old)
            PresenterRetire(old->Detach());
    D3D12_HEAP_PROPERTIES hp{};
    hp.Type = D3D12_HEAP_TYPE_DEFAULT;
    D3D12_RESOURCE_DESC rd{};
    rd.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    rd.Width = w, rd.Height = h, rd.DepthOrArraySize = 1, rd.MipLevels = 1, rd.SampleDesc.Count = 1;
    rd.Flags = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
    D3D12_CPU_DESCRIPTOR_HANDLE rtv = g.rtvs->GetCPUDescriptorHandleForHeapStart();
    for (ComPtr<ID3D12Resource>* made : { std::addressof(g.mask), std::addressof(g.maskDepth), std::addressof(g.falling), std::addressof(g.sky), std::addressof(g.held) })
    {
        if (made == std::addressof(g.held))
            rd.Width = kHeld, rd.Height = 1;
        D3D12_CLEAR_VALUE clear{};
        clear.Format = rd.Format = made == std::addressof(g.mask) || made == std::addressof(g.sky) ? DXGI_FORMAT_R8G8B8A8_UNORM : made == std::addressof(g.maskDepth) ? DXGI_FORMAT_R32G32_FLOAT : made == std::addressof(g.falling) ? DXGI_FORMAT_R8G8_UNORM : DXGI_FORMAT_R8_UNORM;
        if (FAILED(device->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, &clear, IID_PPV_ARGS(made->ReleaseAndGetAddressOf()))))
            return made->Reset(), false;
        PresenterName(*made, L"a mask of the night and weather");
        host::list_thread::Drain(), device->CreateRenderTargetView(made->Get(), nullptr, rtv);
        rtv.ptr += device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
    }
    g.maskW = w, g.maskH = h;
    const UINT t4w = (w + 3) / 4, t4h = (h + 3) / 4, t16w = (w + 15) / 16, t16h = (h + 15) / 16;
    const UINT step = device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
    for (int k = 0; k < 2; k++)
    {
        ComPtr<ID3D12Resource>& tr = k ? g.tile16 : g.tile4;
        if (tr)
            PresenterRetire(tr.Detach());
        D3D12_RESOURCE_DESC trd{};
        trd.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
        trd.Width = k ? t16w : t4w, trd.Height = k ? t16h : t4h, trd.DepthOrArraySize = 1, trd.MipLevels = 1, trd.SampleDesc.Count = 1, trd.Format = DXGI_FORMAT_R8_UNORM;
        trd.Flags = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
        D3D12_CLEAR_VALUE tcv{};
        tcv.Format = trd.Format;
        if (FAILED(device->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &trd, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, &tcv, IID_PPV_ARGS(tr.ReleaseAndGetAddressOf()))))
            return tr.Reset(), false;
        PresenterName(tr, L"the tile summary of the night and weather");
        D3D12_CPU_DESCRIPTOR_HANDLE trtv = g.rtvs->GetCPUDescriptorHandleForHeapStart();
        trtv.ptr += SIZE_T(9 + k) * step;
        host::list_thread::Drain(), device->CreateRenderTargetView(tr.Get(), nullptr, trtv);
    }
    g.tile4W = t4w, g.tile4H = t4h, g.tile16W = t16w, g.tile16H = t16h;
    return true;
}
// Room for AirPS: half of the picture's width and height
bool AirFor(ID3D12Device* device, UINT w, UINT h)
{
    w = (w + 1) / 2, h = (h + 1) / 2;
    if (g.air[0] && g.air[1] && g.air[2] && g.airW == w && g.airH == h)
        return true;
    D3D12_HEAP_PROPERTIES hp{};
    hp.Type = D3D12_HEAP_TYPE_DEFAULT;
    D3D12_RESOURCE_DESC rd{};
    rd.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    rd.Width = w, rd.Height = h, rd.DepthOrArraySize = 1, rd.MipLevels = 1, rd.SampleDesc.Count = 1, rd.Format = DXGI_FORMAT_R16G16B16A16_FLOAT;
    rd.Flags = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
    D3D12_CLEAR_VALUE clear{};
    clear.Format = rd.Format;
    const UINT step = device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
    for (UINT k = 0; k < 3; k++)
    {
        if (g.air[k])
            PresenterRetire(g.air[k].Detach());
        if (FAILED(device->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, &clear, IID_PPV_ARGS(g.air[k].ReleaseAndGetAddressOf()))))
            return g.air[k].Reset(), false;
        PresenterName(g.air[k], L"the lit air");
        D3D12_CPU_DESCRIPTOR_HANDLE rtv = g.rtvs->GetCPUDescriptorHandleForHeapStart();
        rtv.ptr += (5 + k) * step;
        host::list_thread::Drain(), device->CreateRenderTargetView(g.air[k].Get(), nullptr, rtv);
    }
    g.airW = w, g.airH = h;
    return true;
}
bool MarksFor(ID3D12Device* device, ID3D12Resource* scene)
{
    D3D12_RESOURCE_DESC rd = scene->GetDesc();
    if (g.marks)
        if (const D3D12_RESOURCE_DESC now = g.marks->GetDesc(); now.Width == rd.Width && now.Height == rd.Height)
            return true;
    if (g.marks)
        PresenterRetire(g.marks.Detach());
    D3D12_DESCRIPTOR_HEAP_DESC hd{ D3D12_DESCRIPTOR_HEAP_TYPE_DSV, 1, D3D12_DESCRIPTOR_HEAP_FLAG_NONE, 0 };
    if (!g.marksAt && FAILED(device->CreateDescriptorHeap(&hd, IID_PPV_ARGS(&g.marksAt))))
        return false;
    D3D12_HEAP_PROPERTIES hp{};
    hp.Type = D3D12_HEAP_TYPE_DEFAULT;
    rd.Format = DXGI_FORMAT_D24_UNORM_S8_UINT, rd.MipLevels = 1, rd.Flags = D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL | D3D12_RESOURCE_FLAG_DENY_SHADER_RESOURCE;
    D3D12_CLEAR_VALUE clear{};
    clear.Format = rd.Format, clear.DepthStencil.Depth = 1;
    if (FAILED(device->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd, D3D12_RESOURCE_STATE_DEPTH_WRITE, &clear, IID_PPV_ARGS(g.marks.ReleaseAndGetAddressOf()))))
        return g.marks.Reset(), false;
    PresenterName(g.marks, L"the lamps' marks");
    host::list_thread::Drain(), device->CreateDepthStencilView(g.marks.Get(), nullptr, g.marksAt->GetCPUDescriptorHandleForHeapStart());
    return true;
}
// The random numbers behind clouds, puddles and sheets of rain: each beside those to its right, below it and across from it, so that a
// place between four of them takes one read
bool RoughFor(ID3D12Device* device, ID3D12GraphicsCommandList* list)
{
    if (g.rough)
        return true;
    constexpr UINT kSide = 256;
    ComPtr<ID3D12Resource> made, staging = Buffer(device, kSide * kSide * 4, D3D12_HEAP_TYPE_UPLOAD, D3D12_RESOURCE_STATE_GENERIC_READ);
    D3D12_HEAP_PROPERTIES hp{};
    hp.Type = D3D12_HEAP_TYPE_DEFAULT;
    D3D12_RESOURCE_DESC rd{};
    rd.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    rd.Width = kSide, rd.Height = kSide, rd.DepthOrArraySize = 1, rd.MipLevels = 1, rd.SampleDesc.Count = 1, rd.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    uint8_t* to = nullptr;
    const D3D12_RANGE none{ 0, 0 };
    if (!staging || FAILED(staging->Map(0, &none, reinterpret_cast<void**>(&to))) ||
        FAILED(device->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd, D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(&made))))
        return false;
    const auto& value = hal::rygar::Rough();
    static_assert(kSide == hal::rygar::kRoughSide);
    for (UINT i = 0; i < kSide * kSide; i++)
        for (UINT k = 0; k < 4; k++)
            to[i * 4 + k] = value[((i / kSide + k / 2) % kSide) * kSide + (i + k % 2) % kSide];
    staging->Unmap(0, nullptr);
    D3D12_TEXTURE_COPY_LOCATION dst{ made.Get(), D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX, {} }, src{ staging.Get(), D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT, {} };
    src.PlacedFootprint.Footprint = { DXGI_FORMAT_R8G8B8A8_UNORM, kSide, kSide, 1, kSide * 4 };
    list->CopyTextureRegion(&dst, 0, 0, 0, &src, nullptr);
    Barrier(list, made.Get(), D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    g.rough = std::move(made), g.roughStaging = std::move(staging);
    return true;
}
// The map of the rain: the nearest road to each of its places
void MakeField(const hal::rygar::CourseGround& ground)
{
    g.fieldAlong.clear();
    float x0 = 1e9f, x1 = -1e9f, z0 = 1e9f, z1 = -1e9f;
    std::vector<const hal::rygar::RoadPlace*> road;
    for (const hal::rygar::RoadPlace& p : ground.places.places)
        if (p.road)
            road.push_back(&p), x0 = std::min(x0, p.x), x1 = std::max(x1, p.x), z0 = std::min(z0, p.z), z1 = std::max(z1, p.z);
    if (road.empty())
        return;
    g.fieldCell = std::max(std::max(x1 - x0, z1 - z0) + 200, 400.0f) / kField;
    g.fieldX = (x0 + x1 - g.fieldCell * kField) * .5f, g.fieldZ = (z0 + z1 - g.fieldCell * kField) * .5f;
    std::vector<const hal::rygar::RoadPlace*> nearest(kField * kField, nullptr);
    const auto take = [&](int x, int y, const hal::rygar::RoadPlace* p) {
        if (!p || x < 0 || y < 0 || x >= kField || y >= kField)
            return;
        const float cx = g.fieldX + (x + .5f) * g.fieldCell, cz = g.fieldZ + (y + .5f) * g.fieldCell;
        const auto off = [&](const hal::rygar::RoadPlace* q) { return (q->x - cx) * (q->x - cx) + (q->z - cz) * (q->z - cz); };
        const hal::rygar::RoadPlace*& have = nearest[size_t(y) * kField + x];
        if (!have || off(p) < off(have))
            have = p;
    };
    for (const hal::rygar::RoadPlace* p : road)
        take(int((p->x - g.fieldX) / g.fieldCell), int((p->z - g.fieldZ) / g.fieldCell), p);
    for (int step = kField / 2; step; step /= 2) // (from place to place, each time half as far)
        for (int y = 0; y < kField; y++)
            for (int x = 0; x < kField; x++)
                if (const hal::rygar::RoadPlace* p = nearest[size_t(y) * kField + x])
                    for (int k = 0; k < 9; k++)
                        take(x + (k % 3 - 1) * step, y + (k / 3 - 1) * step, p);
    g.fieldAlong.resize(kField * kField);
    for (size_t i = 0; i < nearest.size(); i++)
        g.fieldAlong[i] = nearest[i] ? nearest[i]->along : 0;
}
// How much the road mirrors by day, seen from above
void ShineFor(ID3D12Device* device, ID3D12GraphicsCommandList* list, const hal::rygar::Casters& c)
{
    if (c.shineMap.empty())
        return;
    D3D12_HEAP_PROPERTIES hp{};
    hp.Type = D3D12_HEAP_TYPE_DEFAULT;
    D3D12_RESOURCE_DESC rd{};
    rd.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    rd.Width = UINT64(c.shineW), rd.Height = UINT(c.shineH), rd.DepthOrArraySize = 1, rd.MipLevels = 1, rd.SampleDesc.Count = 1, rd.Format = DXGI_FORMAT_R8_UNORM;
    const UINT pitch = (UINT(c.shineW) + 255) & ~255u;
    ComPtr<ID3D12Resource> made, staging = Buffer(device, UINT64(pitch) * c.shineH, D3D12_HEAP_TYPE_UPLOAD, D3D12_RESOURCE_STATE_GENERIC_READ);
    uint8_t* to = nullptr;
    const D3D12_RANGE none{ 0, 0 };
    if (!staging || FAILED(staging->Map(0, &none, reinterpret_cast<void**>(&to))) || FAILED(device->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd, D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(&made))))
        return;
    for (int y = 0; y < c.shineH; y++)
        memcpy(to + size_t(y) * pitch, &c.shineMap[size_t(y) * c.shineW], size_t(c.shineW));
    staging->Unmap(0, nullptr);
    D3D12_TEXTURE_COPY_LOCATION dst{ made.Get(), D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX, {} }, src{ staging.Get(), D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT, {} };
    src.PlacedFootprint.Footprint = { DXGI_FORMAT_R8_UNORM, UINT(c.shineW), UINT(c.shineH), 1, pitch };
    list->CopyTextureRegion(&dst, 0, 0, 0, &src, nullptr);
    Barrier(list, made.Get(), D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    g.shine = std::move(made), g.shineStaging = std::move(staging);
}
void CourseFor(ID3D12Device* device, ID3D12GraphicsCommandList* list, const hal::rygar::CourseGround* ground)
{
    if (!ground || g.course == ground->serial)
        return;
    g.course = ground->serial, g.cornerCount = 0, g.roofTiles = g.roofTops = 0, g.roofMaxY = -1e9f;
    for (ComPtr<ID3D12Resource>* old : { std::addressof(g.corners), std::addressof(g.roofs), std::addressof(g.shine), std::addressof(g.shineStaging) })
        if (*old)
            PresenterRetire(old->Detach());
    if (g.staging)
        PresenterRetire(g.staging.Detach());
    MakeField(*ground);
    ShineFor(device, list, ground->casters);
    const size_t n = ground->map.corners.size();
    if (!n)
        return;
    const hal::rygar::RoofMap& roofs = ground->roofs;
    const UINT64 size = n * sizeof(Corner), tiles = roofs.tiles.size() * 4, blank = hal::rygar::RoofMap::kSide * hal::rygar::RoofMap::kSide * 2, tops = blank + roofs.tops.size() * 2, all = roofs.Any() ? tiles + tops * (roofs.open.empty() ? 1 : 2) : 0;
    g.corners = Buffer(device, size, D3D12_HEAP_TYPE_DEFAULT, D3D12_RESOURCE_STATE_COMMON);
    g.staging = Buffer(device, size + all, D3D12_HEAP_TYPE_UPLOAD, D3D12_RESOURCE_STATE_GENERIC_READ);
    Corner* to = nullptr;
    const D3D12_RANGE none{ 0, 0 };
    if (!g.corners || !g.staging || FAILED(g.staging->Map(0, &none, reinterpret_cast<void**>(&to))))
        return;
    for (size_t i = 0; i < n; i++)
    {
        const hal::rygar::RoadPlace& p = ground->places.places[i / 3];
        memcpy(to[i].pos, &ground->vertices[ground->indices[i] * 3], 12);
        const hal::rygar::GroundCorner& k = ground->map.corners[i];
        to[i].along = p.along, to[i].what = p.road ? 1u : 2u;
        to[i].slopeX = k.slopeX, to[i].slopeZ = k.slopeZ, to[i].lapAt = k.along, to[i].aside = k.aside;
    }
    if (all)
    {
        uint16_t maxV = 0;
        for (uint16_t v : roofs.tops)
            if (v > 1 && v > maxV)
                maxV = v;
        if (maxV > 1)
            g.roofMaxY = roofs.low + float(maxV) * .05f + .01f;
        g.roofs = Buffer(device, all, D3D12_HEAP_TYPE_DEFAULT, D3D12_RESOURCE_STATE_COMMON);
        memcpy(reinterpret_cast<uint8_t*>(to) + size, roofs.tiles.data(), tiles);
        memset(reinterpret_cast<uint8_t*>(to) + size + tiles, 0, blank);
        memcpy(reinterpret_cast<uint8_t*>(to) + size + tiles + blank, roofs.tops.data(), roofs.tops.size() * 2);
        uint16_t* open = reinterpret_cast<uint16_t*>(reinterpret_cast<uint8_t*>(to) + size + tiles + tops); // (as many places as the tops have)
        if (!roofs.open.empty())
            std::fill_n(open, blank / 2, uint16_t(255)), std::copy(roofs.open.begin(), roofs.open.end(), open + blank / 2);
        for (size_t i = 0; !roofs.open.empty() && i < roofs.lit.size(); i++)
            open[blank / 2 + i] |= uint16_t(roofs.lit[i] << 8);
    }
    g.staging->Unmap(0, nullptr);
    if (g.roofs)
    {
        Barrier(list, g.roofs.Get(), D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_COPY_DEST);
        list->CopyBufferRegion(g.roofs.Get(), 0, g.staging.Get(), size, all);
        Barrier(list, g.roofs.Get(), D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
        g.roofTiles = roofs.tiles.size(), g.roofTops = (all - tiles) / 2;
    }
    Barrier(list, g.corners.Get(), D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_COPY_DEST);
    list->CopyBufferRegion(g.corners.Get(), 0, g.staging.Get(), 0, size);
    Barrier(list, g.corners.Get(), D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
    g.cornerCount = UINT(n);
}

Vec Mix(const Vec& a, const Vec& b, float t) { return a + (b - a) * t; }
Vec Times(const Vec& a, const Vec& b) { return { a.x * b.x, a.y * b.y, a.z * b.z }; }

constexpr float kOnlyLit = 2, kOnlySeen = 3;
// A car's beams: so many times as strong as one that only shows the road (the lamps themselves are seen no brighter for it: SEEN in the shader),
// and lighting it as far as low beams do, some 70 m, with a rest of light past that
constexpr float kBeam = 4, kBeamReach = 130;
// Of a beam and of a lamp beside the track: one that lights and isn't seen itself, and the other way round. (A lamp's cosOuter is its
// cone's when it lights; so its up, of which the shader reads x alone, says that it isn't seen)
bool OnlySeen(const Light& l) { return l.kind < 2 && l.cosOuter == kOnlySeen; }
bool OnlyLit(const Light& l) { return l.kind == 1 ? l.cosOuter == kOnlyLit : l.kind == 0 && l.up.x == 1 && l.up.y == 1; }
bool Burns(const hal::rygar::TrackLight& k, int minute) { return k.from <= k.to ? minute >= k.from && minute < k.to : minute >= k.from || minute < k.to; }
// The glass of the lamps beside the track that are on, of those that GT4 has drawn
void GlassOf(const Picture& p, std::vector<GlassCorner>& out)
{
    if (!p.ground || p.shapes.empty())
        return;
    const auto turn = [&](const hal::rygar::roofs::Point& a) { return Vec{ p.to[0][0] * a.x + p.to[0][1] * a.y + p.to[0][2] * a.z, p.to[1][0] * a.x + p.to[1][1] * a.y + p.to[1][2] * a.z, p.to[2][0] * a.x + p.to[2][1] * a.y + p.to[2][2] * a.z }; };
    const Vec origin{ p.to[0][3], p.to[1][3], p.to[2][3] };
    const int minute = int(p.shown.plan.now.minute) % 1440;
    const float haze = HazeOf(p);
    for (const hal::rygar::CourseLight& l : p.ground->lights.lights)
        if (Burns(l.light, minute))
            for (int i = 0; i < l.count; i++)
            {
                const hal::rygar::LampHead& h = p.ground->lights.heads[size_t(l.first + i)];
                const Vec at = turn(h.at) + origin;
                const float there = std::exp(-haze * at.Length());
                if (at.z < -5 || there < .004f)
                    continue;
                for (uint32_t k = h.glass; k < h.glass + h.panes; k++)
                    if (const hal::rygar::LampPane& t = p.ground->lights.glass[k]; p.Drawn(t))
                        for (const auto& c : t.c)
                            out.push_back({ turn(c.p) + origin, c.u, c.v, l.light.colour, (t.square ? GlassCorner::kSquare : 0u) | (t.oneSide ? GlassCorner::kOneSide : 0u), there });
            }
}
// The lamps this picture is lit by, the cars' boxes first; width: the picture's pixels
void LightsOf(const Picture& p, float width, std::vector<Light>& out)
{
    // a camera beside the track looks at a car far away through a long lens: what counts is how far away it seems
    const float zoom = std::max(1.0f, std::fabs(p.camera[0]) / kPlainLens);
    static constexpr int kBeams[] = { 4, 10, 24 }, kTrack[] = { 32, 80, 200 }, kTunnel[] = { 8, 16, 32 };
    static constexpr float kApart[] = { 120, 180, 260 }; // metres up to which a rig's lamps are seen one by one
    const int quality = std::clamp(p.quality, 0, 2);
    std::vector<const Car*> cars, boxes; // (boxes: the cars whose boxes are in out, in its order)
    for (const Car& c : p.cars)
        cars.push_back(&c);
    std::sort(cars.begin(), cars.end(), [](const Car* a, const Car* b) { return a->at.Length() < b->at.Length(); });
    for (const Car* c : cars)
        if (c->at.Length() < 150 * zoom)
        {
            Light l;
            l.kind = 3, l.reach = 8, // (as far as its shadow under a lamp of the track is drawn)
             l.pos = c->at + c->up * .6f, l.dir = c->ahead, l.up = c->up;
            out.push_back(l), boxes.push_back(c);
        }
    // the cars a beam meets, the nearest three (Past in the shader)
    const auto before = [&](const Car* own, const Vec& at, const Vec& way) {
        uint32_t found = 0;
        for (int n = 0; n < 3; n++)
        {
            float best = 1e9f;
            int which = -1;
            for (size_t i = 0; i < boxes.size() && i < 255; i++)
            {
                const Vec to = boxes[i]->at - at;
                const float along = to.Dot(way), aside = (to - way * along).Length();
                bool had = false;
                for (int k = 0; k < n; k++)
                    had |= (found >> (k * 8) & 255) == i + 1;
                if (boxes[i] != own && !had && along > -2 && along < kBeamReach + 2 && aside < along * 1.1f + 4 && along < best)
                    best = along, which = int(i);
            }
            if (which < 0)
                break;
            found |= uint32_t(which + 1) << (n * 8);
        }
        return float(found); // (24 bits: exact)
    };
    // the exhausts' flames: by day there is GT4's own light on the road
    const float night = NightOf(p.shown.plan);
    for (const Picture::Flame& f : p.flames)
        if (night > .02f && f.at.Length() < 150 * zoom)
        {
            Light l;
            l.reach = 7, l.pos = f.at, l.dir = f.back, l.cosOuter = -.2f, l.cosInner = .5f; // (its own car is between it and what is ahead)
            l.colour = Mix({ .35f, .55f, 1.3f }, { 1.5f, .62f, .17f }, f.warm) * (f.strength * night * (p.rain > .05f || p.snow > .05f || p.shown.plan.now.fog > .3f ? .3f : .6f)); // (damp air makes a great glow of it)
            out.push_back(l);
        }
    if (p.shown.plan.lamps)
    {
        int beams = 0;
        for (const Car* c : cars)
        {
            const float away = c->at.Length();
            if (away > 420 * zoom || c->heads.empty())
                continue;
            Light l;
            l.kind = 1, l.reach = kBeamReach, l.up = c->up;
            l.dir = (c->ahead - c->up * .035f).Unit();
            l.cosInner = before(c, c->at + c->ahead * 1.9f, l.dir);
            l.colour = Mix({ 1, .98f, .94f }, c->colour, .2f) * ((c->index ? 1.7f : 2.2f) * kBeam * c->clean);
            // two beams from the outer lenses; past the first cars one from their middle, with both lenses seen
            const Vec *left = &c->heads[0], *right = left;
            for (const Vec& h : c->heads)
            {
                if ((h - c->at).Dot(c->right) < (*left - c->at).Dot(c->right))
                    left = &h;
                if ((h - c->at).Dot(c->right) > (*right - c->at).Dot(c->right))
                    right = &h;
            }
            const bool apart = (*left - *right).Length() * std::fabs(p.camera[0]) * .5f * width > away; // (by a pixel)
            if (!apart || beams < kBeams[quality])
            {
                l.pos = *left, out.push_back(l);
                l.pos = *right, out.push_back(l);
                if (apart)
                    beams += 2;
                else
                    out.pop_back(), out.back().colour = l.colour * 2;
            }
            else
            {
                l.cosOuter = kOnlySeen;
                l.pos = *left, out.push_back(l);
                l.pos = *right, out.push_back(l);
                l.cosOuter = kOnlyLit, l.pos = (*left + *right) * .5f, l.colour = l.colour * 2;
                out.push_back(l);
            }
        }
        for (const Car* c : cars)
            if (const float seen = std::clamp(5 - c->at.Length() / (32 * zoom), 0.0f, 1.0f); seen > 0) // (gone at 160 m)
                for (const Vec& t : c->tails)
                {
                    Light l;
                    l.kind = 2, l.reach = 25, l.pos = t, l.dir = c->ahead * -1, l.up = c->up, l.colour = Vec{ .55f, .02f, .01f } * seen;
                    out.push_back(l);
                }
    }
    // beside the track, from dusk to dawn
    const int minute = int(p.shown.plan.now.minute) % 1440;
    struct Mast
    {
        Light light;
        const hal::rygar::CourseLight* of;
    };
    std::vector<Mast> track;
    const auto turn = [&](float x, float y, float z) { return Vec{ p.to[0][0] * x + p.to[0][1] * y + p.to[0][2] * z, p.to[1][0] * x + p.to[1][1] * y + p.to[1][2] * z, p.to[2][0] * x + p.to[2][1] * y + p.to[2][2] * z }; };
    const Vec origin{ p.to[0][3], p.to[1][3], p.to[2][3] };
    if (p.ground)
        for (const hal::rygar::CourseLight& own : p.ground->lights.lights)
        {
            const hal::rygar::TrackLight& k = own.light;
            if (!Burns(k, minute))
                continue;
            Light l;
            l.pos = turn(k.x, k.y, k.z) + origin;
            if (l.pos.z < -k.reach || l.pos.Length() > (own.tunnel ? 160 * zoom : 500) + k.reach)
                continue;
            const float d = 3.14159265f / 180, cp = std::cos(k.pitch * d);
            const auto part = [&](int shift) { const float v = float(k.colour >> shift & 255) / 255; return std::pow(v, 1.5f); };
            l.colour = Vec{ part(16), part(8), part(0) } * (k.strength * .75f);
            l.reach = k.reach, l.up = { 1, 0, 0 }; // (HeldPS)
            l.dir = turn(std::sin(k.yaw * d) * cp, std::sin(k.pitch * d), std::cos(k.yaw * d) * cp);
            if (k.cone < 180)
                l.cosOuter = std::cos(k.cone * d), l.cosInner = std::cos(k.cone * .75f * d);
            track.push_back({ l, &own });
        }
    std::sort(track.begin(), track.end(), [](const Mast& a, const Mast& b) { return a.light.pos.Length() - a.light.reach * .5f < b.light.pos.Length() - b.light.reach * .5f; });
    int listed = 0, tunnel = 0; // (a tunnel's many lamps take no other light's place)
    std::erase_if(track, [&](const Mast& m) { return m.of->tunnel ? tunnel++ >= kTunnel[quality] : listed++ >= kTrack[quality]; });
    // What shines are its lamps (lamp_heads.h). From where they are no longer told apart it is the light itself, which stands before them
    // or between them; on the way there the one fades into the other
    std::vector<Light> glows;
    for (Mast& m : track)
    {
        const int count = m.of->count;
        const float seems = m.light.pos.Length() / zoom, apart = count < 2 ? 1.0f : std::clamp((kApart[quality] - seems) / (kApart[quality] * .2f), 0.0f, 1.0f);
        const size_t before = glows.size();
        float seen = 0; // of them, those that face this way
        for (int i = 0; i < count && apart > 0; i++)
        {
            const hal::rygar::LampHead& h = p.ground->lights.heads[size_t(m.of->first + i)];
            Light g = m.light;
            g.cosOuter = kOnlySeen, g.cosInner = 0;
            const Vec face = turn(h.face.x, h.face.y, h.face.z);
            g.pos = turn(h.at.x, h.at.y, h.at.z) + origin + face * .05f;
            // (a lens is dark from behind)
            const float facing = face.Dot(face) < .5f ? 1.0f : std::clamp(.15f - face.Dot(g.pos.Unit()) * 2, 0.0f, 1.0f);
            if (g.pos.z < -5 || facing <= 0)
                continue;
            seen += facing;
            g.colour = m.light.colour * (apart * facing);
            if (std::any_of(p.ground->lights.glass.begin() + h.glass, p.ground->lights.glass.begin() + h.glass + h.panes, [&](const auto& t) { return p.Drawn(t); }))
                g.up = { 0, 0, 1 }; // (it is there, whatever HeldPS makes of the depths: a lamp cut out of a flat picture may leave none. And its glass is drawn: Panes)
            glows.push_back(g);
        }
        // a rig's many lamps are not each as bright as a mast's only one
        for (size_t i = before; i < glows.size(); i++)
            glows[i].colour = glows[i].colour * std::max(1 / std::sqrt(std::max(seen, 1.0f)), .35f);
        const float whole = m.of->shines ? 1 - (count ? apart : 0) : 0;
        if (whole > 0 && whole < 1)
        {
            Light g = m.light;
            g.cosOuter = kOnlySeen, g.cosInner = 0, g.colour = g.colour * whole;
            glows.push_back(g);
        }
        m.light.up.y = whole < 1 ? 1.0f : 0.0f; // (OnlyLit)
        out.push_back(m.light);
    }
    out.insert(out.end(), glows.begin(), glows.end());
}
// Which of them each part of the picture needs: separated into [boxes][lit][seen] behind a 2-word header per tile.
// Uses exact conservative sphere-vs-tile-frustum-plane culling (works even when spheres surround the camera or fx < 0 in mirror).
void TilesOf(const std::vector<Light>& lights, const float cam[4], bool hasWet, std::vector<uint32_t>& packed)
{
    constexpr int kNumTiles = kTilesX * kTilesY;
    struct TileBuf
    {
        std::vector<uint32_t> boxes, lit, seen;
        void Clear() { boxes.clear(), lit.clear(), seen.clear(); }
    };
    static std::vector<TileBuf> scratch(kNumTiles);
    for (TileBuf& b : scratch)
        b.Clear();
    // Precompute view-space plane coefficients for the 33 X-boundaries and 19 Y-boundaries:
    // ndc_x >= nx  <==>  fx * x + (ox - nx) * z >= 0  (for z > 0, regardless of sign of fx)
    const float fx = cam[0], ox = cam[1], fy = cam[2], oy = cam[3];
    float dx[kTilesX + 1], lx[kTilesX + 1], dy[kTilesY + 1], ly[kTilesY + 1];
    for (int i = 0; i <= kTilesX; i++)
    {
        const float nx = float(i) * (2.0f / kTilesX) - 1.0f;
        dx[i] = ox - nx, lx[i] = std::hypot(fx, dx[i]);
    }
    for (int j = 0; j <= kTilesY; j++)
    {
        const float ny = 1.0f - float(j) * (2.0f / kTilesY);
        dy[j] = oy - ny, ly[j] = std::hypot(fy, dy[j]);
    }
    struct Range { int x0 = 0, x1 = -1, y0 = 0, y1 = -1; };
    const auto cover = [&](const Vec& p, float r) {
        Range k;
        if (p.z + r < .1f)
            return k;
        int x0 = kTilesX, x1 = -1, y0 = kTilesY, y1 = -1;
        const float px = fx * p.x, py = fy * p.y;
        for (int tx = 0; tx < kTilesX; tx++)
            if (px + dx[tx] * p.z >= -r * lx[tx] && px + dx[tx + 1] * p.z <= r * lx[tx + 1])
                x0 = std::min(x0, tx), x1 = std::max(x1, tx);
        if (x1 < x0)
            return k;
        for (int ty = 0; ty < kTilesY; ty++)
            // tile ty has ndc_y in [ny(ty+1), ny(ty)], so lower plane is ty+1 and upper plane is ty
            if (py + dy[ty + 1] * p.z >= -r * ly[ty + 1] && py + dy[ty] * p.z <= r * ly[ty])
                y0 = std::min(y0, ty), y1 = std::max(y1, ty);
        if (y1 < y0)
            return k;
        return Range{ x0, x1, y0, y1 };
    };
    const auto coverHull = [&](const Vec pts[8]) {
        Range k;
        bool inFront = false;
        for (int m = 0; m < 8; m++)
            inFront |= pts[m].z >= .1f;
        if (!inFront)
            return k;
        int x0 = kTilesX, x1 = -1, y0 = kTilesY, y1 = -1;
        for (int tx = 0; tx < kTilesX; tx++)
        {
            bool rightOfLeft = false, leftOfRight = false;
            for (int m = 0; m < 8; m++)
            {
                const float v0 = fx * pts[m].x + dx[tx] * pts[m].z;
                const float v1 = fx * pts[m].x + dx[tx + 1] * pts[m].z;
                rightOfLeft |= v0 >= 0;
                leftOfRight |= v1 <= 0;
            }
            if (rightOfLeft && leftOfRight)
                x0 = std::min(x0, tx), x1 = std::max(x1, tx);
        }
        if (x1 < x0)
            return k;
        for (int ty = 0; ty < kTilesY; ty++)
        {
            bool aboveBottom = false, belowTop = false;
            for (int m = 0; m < 8; m++)
            {
                const float v0 = fy * pts[m].y + dy[ty + 1] * pts[m].z;
                const float v1 = fy * pts[m].y + dy[ty] * pts[m].z;
                aboveBottom |= v0 >= 0;
                belowTop |= v1 <= 0;
            }
            if (aboveBottom && belowTop)
                y0 = std::min(y0, ty), y1 = std::max(y1, ty);
        }
        if (y1 < y0)
            return k;
        return Range{ x0, x1, y0, y1 };
    };
    for (size_t i = 0; i < std::min<size_t>(lights.size(), 0xFFFF); i++)
    {
        const Light& l = lights[i];
        const bool isBox = l.kind > 2.5f;
        Range lit;
        if (!OnlySeen(l) && (hasWet || !(l.kind > 1.5f && l.kind < 2.5f)))
        {
            if (l.kind == 1 && !hasWet)
            {
                // Exact conservative frustum hull for headlight beam in dry weather (no specular hemisphere):
                // z in [0, reach], |x| <= 2.2*z + 0.5, y in [-1.0*z - 0.5, 0.45*z + 0.5] (outside: Beam < 1e-5)
                const Vec side = l.up.Cross(l.dir).Unit(), up = l.dir.Cross(side);
                const Vec base = l.pos, farC = l.pos + l.dir * l.reach;
                const float fxFar = 2.2f * l.reach + .5f, fyLo = -1.0f * l.reach - .5f, fyHi = .45f * l.reach + .5f;
                const Vec pts[8] = {
                    base + side * -.5f + up * -.5f, base + side * .5f + up * -.5f,
                    base + side * -.5f + up * .5f,  base + side * .5f + up * .5f,
                    farC + side * -fxFar + up * fyLo, farC + side * fxFar + up * fyLo,
                    farC + side * -fxFar + up * fyHi, farC + side * fxFar + up * fyHi,
                };
                lit = coverHull(pts);
            }
            else if (l.kind == 1)
            {
                // Wet weather: tight forward bounding sphere for specular hemisphere
                lit = cover(l.pos + l.dir * (l.reach * .5f), l.reach * .56f);
            }
            else
            {
                Vec at = l.pos;
                float r = l.reach;
                if (l.kind == 0 && l.cosOuter > 0)
                    at = l.pos + l.dir * (l.reach * std::min(l.cosOuter, .7071f)), r = l.reach * (l.cosOuter < .7071f ? std::sqrt(1 - l.cosOuter * l.cosOuter) : .7071f);
                lit = cover(at, r);
            }
        }
        const Range seen = !isBox && !OnlyLit(l) ? cover(l.pos, 5) : Range{};
        const uint32_t id = uint32_t(i);
        if (lit.x1 >= lit.x0)
            for (int y = lit.y0; y <= lit.y1; y++)
                for (int x = lit.x0; x <= lit.x1; x++)
                {
                    auto& dst = isBox ? scratch[y * kTilesX + x].boxes : scratch[y * kTilesX + x].lit;
                    if (dst.size() < 255)
                        dst.push_back(id);
                }
        if (seen.x1 >= seen.x0)
            for (int y = seen.y0; y <= seen.y1; y++)
                for (int x = seen.x0; x <= seen.x1; x++)
                {
                    auto& dst = scratch[y * kTilesX + x].seen;
                    if (dst.size() < 255)
                        dst.push_back(id);
                }
    }
    packed.resize(kNumTiles * 2);
    for (int k = 0; k < kNumTiles; k++)
    {
        const TileBuf& b = scratch[k];
        packed[k * 2] = uint32_t(packed.size());
        packed[k * 2 + 1] = uint32_t(b.boxes.size()) | (uint32_t(b.lit.size()) << 8) | (uint32_t(b.seen.size()) << 16);
        packed.insert(packed.end(), b.boxes.begin(), b.boxes.end());
        packed.insert(packed.end(), b.lit.begin(), b.lit.end());
        packed.insert(packed.end(), b.seen.begin(), b.seen.end());
    }
}

// The moon goes over by its phase (a full moon rises at dusk and sets at dawn; waxing in the evening, waning before dawn),
// with Hapke-like opposition brightness (dark at new moon, bright at full). How bright it stands there, 0..1
float Moon(Constants& c, const RygarWeatherPlan& plan)
{
    c.moon = { 0, 1, 0 };
    const float phase = std::fmod(plan.day + plan.month * 1.5f, 29.5f) / 29.5f;
    c.moonAge = phase * 6.2831853f;
    float m;
    if (plan.way >= 4)
    {
        const float rise = 360.0f + phase * 1440.0f;
        m = std::fmod(plan.now.minute - rise + 2880.0f, 1440.0f) / 720.0f;
    }
    else
        m = std::fmod(plan.now.minute + 360, 1440.0f) / 720; // 0 at 18:00, 1 at 06:00
    if (m >= 1)
        return 0;
    const float illum = .5f - .5f * std::cos(c.moonAge);
    const float full = plan.way >= 4 ? std::pow(illum, 1.8f) : .35f + .65f * illum;
    const float a = m * 3.14159265f, high = .55f;
    c.moon = Vec{ std::cos(a), std::sin(a) * high + .05f, .62f }.Unit();
    return full * std::clamp(m * 8, 0.0f, 1.0f) * std::clamp((1 - m) * 8, 0.0f, 1.0f);
}
void Fill(Constants& c, const Picture& p, const envlight::Target& t, const float cam[4], UINT w, UINT h)
{
    memset(&c, 0, sizeof c);
    const RygarWeatherPlan& plan = p.shown.plan;
    const RygarWeatherRow& now = plan.now;
    for (int a = 0; a < 3; a++)
        for (int k = 0; k < 3; k++)
            c.toView[a][k] = p.to[a][k], c.toWorld[k][a] = p.to[a][k];
    for (int a = 0; a < 3; a++)
        c.toView[a][3] = p.to[a][3], c.toWorld[a][3] = (&p.eye.x)[a];
    c.texSize[0] = float(w), c.texSize[1] = float(h);
    c.area[2] = float(w), c.area[3] = float(h);
    if (p.mirror)
        c.area[0] = std::round(p.rect[0] * t.sx), c.area[1] = std::round(p.rect[1] * t.sy), c.area[2] = std::round(p.rect[2] * t.sx), c.area[3] = std::round(p.rect[3] * t.sy);
    c.fx = cam[0], c.ox = cam[1], c.fy = cam[2], c.oy = cam[3], c.depthK = p.depthK, c.depthBase = p.depthBase, c.clock = p.clock;
    const float n = NightOf(plan), warm = WarmOf(plan), grey = std::min(now.clouds * .5f, 1.0f);
    // what is left of the painted daylight (of squared colours)
    const auto daylight = [&](float g_) { return Times(Mix({ 1, 1, 1 }, { .50f, .54f, .60f }, g_), Mix({ 1, 1, 1 }, { .95f, .62f, .40f }, warm * (1 - g_ * .6f))); };
    const Vec day = daylight(p.Grey());
    // (the night's own light: that of the stars and of a lit-up land's sky, and the moon's. An unlit road is next to black on the
    // screen, about 15 of 255; under a full moon twice that. The lamps are what one sees by)
    const float moon = Moon(c, plan) * n;
    const Vec dark = (Mix(Vec{ .0036f, .0044f, .0066f }, Vec{ .0027f, .0030f, .0037f }, grey) + Vec{ .0075f, .0092f, .0125f } * (moon * (1 - grey * .85f))) * (p.light * p.light);
    const auto between = [&](float a, float b) { return std::pow(a, 1 - n) * std::pow(b, n); };
    c.ambient = { between(day.x, dark.x), between(day.y, dark.y), between(day.z, dark.z) };
    c.night = n, c.warm = warm, c.moonOn = moon;
    c.skyTint = Vec{ 1, 1, 1 } * (p.light * p.light);
    const float falls = std::max(p.rain, p.snow);
    c.fog = HazeOf(p);
    c.fogColour = Mix(Times(Vec{ .150f, .162f, .180f }, Mix({ 1, 1, 1 }, { 1, .74f, .55f }, warm)) * (1 - grey * .45f), (Vec{ .00095f, .00110f, .00145f } + Vec{ .0011f, .0014f, .0019f } * moon) * (p.light * p.light), n);
    c.clouds = now.clouds, c.rain = p.rain, c.snow = p.snow, c.stars = n;
    c.wet = now.wet, c.white = now.cover, c.wetMode = float(now.ground_mode), c.rainLevel = rygar_weather_rain_level(p.rain);
    c.wetOut = plan.wet_out, c.wetIn = plan.wet_in, c.coverOut = plan.cover_out, c.coverIn = plan.cover_in;
    c.way4 = plan.way >= 5 ? 2.0f : plan.way >= 4 ? 1.0f : 0.0f, c.snowMost = p.snow, c.fieldGain = 1;
    if (plan.way >= 5)
    {
        const RygarGround* const on = p.shown.ground.get();
        c.wet = on ? on->most_wet : 0, c.white = on ? on->most_snow : 0, c.wetOut = c.wetIn = c.coverOut = 0;
        c.coverIn = on ? rw_smooth((on->mean_beside - .06f) / .40f) : 0; // (FieldFor: in showers its own at each place)
    }
    const auto falling = [&](const Vec& falls, Vec& to, float& speed) {
        speed = falls.Length();
        const Vec f = speed > .01f ? falls * (1 / speed) : Vec{ 0, -1, 0 };
        to = { p.to[0][0] * f.x + p.to[0][1] * f.y + p.to[0][2] * f.z, p.to[1][0] * f.x + p.to[1][1] * f.y + p.to[1][2] * f.z, p.to[2][0] * f.x + p.to[2][1] * f.y + p.to[2][2] * f.z };
    };
    falling(p.fall, c.fall, c.fallSpeed), falling(p.fallFlake, c.fallFlake, c.flakeSpeed);
    c.dropAt = p.dropAt, c.flakeAt = p.flakeAt, c.albedo = 1;
    c.blown[0] = p.blown[0], c.blown[1] = p.blown[1];
    c.cloudAt[0] = p.cloudAt[0], c.cloudAt[1] = p.cloudAt[1];
    c.drift = p.drift;
    c.groundSeed = plan.way >= 5 ? plan.seed : now.ground_seed, c.airSeed = now.air_seed, c.quality = uint32_t(std::clamp(p.quality, 0, 2));
    if (plan.way >= 5)
        c.showerLength = 1;
    else if (plan.way >= 4)
    {
        float s0 = 0, sl = 1;
        if (rygar_weather_shower_span(&plan, &s0, &sl))
            c.showerStart = s0, c.showerLength = sl;
        else
            c.showerStart = 0, c.showerLength = 1;
    }
    else if (now.ground_mode == RW_PATCHES && now.air_seed && now.rain > 0) // (rygar_weather_wet_at)
        c.wetSoak = rygar_weather_rain_level(now.rain), c.showerStart = (now.air_seed & 65535) * (1.0f / 65536), c.showerLength = .20f + .20f * (now.air_seed >> 16) * (1.0f / 65536);
    if (p.ground && g.roofTops && p.ground->serial == g.course)
    {
        const hal::rygar::RoofMap& r = p.ground->roofs;
        c.roofAt[0] = r.x0, c.roofAt[1] = r.z0, c.roofLow = r.low, c.roofX = uint32_t(r.nx), c.roofZ = uint32_t(r.nz), c.roofOpen = r.open.empty() ? 0 : uint32_t(g.roofTops / 2), c.roofMaxY = g.roofMaxY;
    }
    else
        c.roofMaxY = -1e9f;
    // a metre up, how far back to where a drop or a flake was
    const float white = p.rain + p.snow > 0 ? p.snow / (p.rain + p.snow) : 0;
    if (p.fall.y < -.01f && p.fallFlake.y < -.01f) // (else nothing comes down)
        for (int a = 0; a < 2; a++)
            c.lean[a] = rw_mix((&p.fall.x)[a * 2] / p.fall.y, (&p.fallFlake.x)[a * 2] / p.fallFlake.y, white);
    c.skyDay = Times(Mix({ .045f, .080f, .140f }, { .105f, .112f, .125f }, grey), daylight(grey));
    static const float debug = getenv("GT4_ENV_DEBUG") ? float(atof(getenv("GT4_ENV_DEBUG"))) : 0;
    c.aside = { p.axes[0].x, p.axes[1].x, p.axes[2].x }, c.onward = { p.axes[0].z, p.axes[1].z, p.axes[2].z };
    c.debug = debug, c.flash = p.flash * (.10f + .30f * n), c.own = p.own, c.dayPaint = p.painted, c.normals = t.normals ? 1.0f : 0.0f;
}

// What falls through the player's beams is lit by them: the shader takes the length for how strong they are
void LitFlakes(Constants& c, const Picture& p)
{
    for (const Car& k : p.cars)
        if (!k.index)
            c.onward = c.onward * k.clean;
}

// The course's shadows for this picture: around the camera, or around the car a long lens looks at
void Shadows(ID3D12Device* device, ID3D12GraphicsCommandList* list, const Picture& p, Constants& c)
{
    if (!p.ground)
        return;
    Vec centre = p.eye;
    const bool longLens = std::fabs(p.camera[0]) > kPlainLens * 1.6f;
    if (longLens)
    {
        const Car* nearest = nullptr;
        for (const Car& k : p.cars)
            if (k.at.z > 0 && std::fabs(k.at.x * p.camera[0]) < k.at.z && (!nearest || k.at.z < nearest->at.z))
                nearest = &k;
        if (nearest)
        {
            const Vec v = nearest->at - Vec{ p.to[0][3], p.to[1][3], p.to[2][3] };
            centre = { p.to[0][0] * v.x + p.to[1][0] * v.y + p.to[2][0] * v.z, p.to[0][1] * v.x + p.to[1][1] * v.y + p.to[2][1] * v.z, p.to[0][2] * v.x + p.to[1][2] * v.y + p.to[2][2] * v.z };
        }
    }
    castshadow::Maps maps;
    if (!castshadow::Draw(device, list, *p.ground, centre.Data(), (!p.mirror && !longLens) ? p.forward.Data() : nullptr, p.mirror, p.sun.to, p.sun.strength > 0, int(c.quality), maps))
        return;
    memcpy(c.cast, maps.map, sizeof c.cast), memcpy(c.castTexel, maps.texel, sizeof c.castTexel), memcpy(c.castTexelV, maps.texelV, sizeof c.castTexelV);
    c.castWide[0] = maps.texel[castshadow::kWide], c.castWide[1] = maps.texelV[castshadow::kWide];
    const float* own = p.ground->casters.sun;
    c.sun = { p.sun.to[0], p.sun.to[1], p.sun.to[2] }, c.sunOn = p.sun.strength * p.risen * (1 - p.cloudy), c.cloudSun = p.sun.strength, c.sunOwn = Vec{ own[0], own[1], own[2] } * (p.painted ? 0.0f : 1.0f), c.castOn = 1;
    c.shadeAt = centre;
    const float* shine = p.ground->casters.shine;
    if (g.shine)
        c.roadShine = { shine[0], shine[1], shine[2] };
    const hal::rygar::Casters& k = p.ground->casters;
    c.shineCell = k.shineCell, c.shineAt[0] = k.shineX, c.shineAt[1] = k.shineZ, c.shineSize[0] = float(k.shineW), c.shineSize[1] = float(k.shineH);
}

// Places in this frame's memory: Take's last piece
struct Piece { ID3D12Resource* memory = nullptr; UINT64 at = 0; };
Piece PieceAt(const envlight::Target& t, D3D12_GPU_VIRTUAL_ADDRESS gpu)
{
    ID3D12Resource* memory = g.uploads[t.slot % 8].memory.Get();
    return { memory, gpu - memory->GetGPUVirtualAddress() };
}
// What of the rain comes down in showers since way 5, all of it as a share of the hardest: they drift over the course with the wind. And
// how white the land is beside the nearest road. Made four times a second, for every view
void Showers(const Picture& p, float hardest)
{
    const RygarWeatherPlan& plan = p.shown.plan;
    const uint32_t at = p.shown.ms / 250 + 1;
    if (g.showersOf == g.course && g.showersAt == at && g.showersSeed == plan.seed && !g.showers.empty())
        return;
    g.showersOf = g.course, g.showersAt = at, g.showersSeed = plan.seed, g.showersMost = 0;
    g.showers.assign(size_t(kShowers) * kShowers * 2, 0);
    const float cell = g.fieldCell * kField / kShowers;
    const RygarGround* const on = p.shown.ground.get();
    for (int z = 0; z < kShowers; z++)
        for (int x = 0; x < kShowers; x++)
        {
            const float along = g.fieldAlong[size_t(z * (kField / kShowers) + kField / kShowers / 2) * kField + x * (kField / kShowers) + kField / kShowers / 2];
            const float falls = plan.heavy_rain > 0 ? rw_mix(1, plan.climate.heavy, rygar_weather_heavy(&plan, along)) : ShowerAt(p.shown, g.fieldX + (x + .5f) * cell, g.fieldZ + (z + .5f) * cell);
            uint8_t* const to = &g.showers[size_t(z * kShowers + x) * 2];
            g.showersMost = std::max(g.showersMost, falls);
            to[0] = uint8_t(std::lround(std::clamp(falls / hardest, 0.0f, 1.0f) * 255));
            to[1] = on && on->most_snow > 0 ? uint8_t(std::lround(rw_smooth((on->beside[int(along * RW_CELLS) & (RW_CELLS - 1)] - .06f) / .40f) * 255)) : uint8_t(0);
        }
}
Piece ShowersFor(ID3D12Device* device, const envlight::Target& t, const Picture& p, Constants& c)
{
    const RygarWeatherPlan& plan = p.shown.plan;
    const float all = plan.now.rain + plan.now.snow, white = all > 0 ? plan.now.snow / all : 0;
    c.snowShare = white, c.nearMost = p.rain + p.snow;
    if (g.fieldAlong.empty() || (!(plan.heavy_rain > 0) && !(plan.climate.scatter > 0)) || (all <= 0 && !(c.white > 0)))
        return {}; // (everywhere alike)
    const float hardest = plan.heavy_rain > 0 ? std::max(plan.climate.heavy, 1.0f) : RW_SHOWER_MOST;
    Showers(p, hardest);
    c.fieldGain = hardest * all;
    c.rainMost = std::max(c.rainMost, plan.now.rain * g.showersMost), c.snowMost = std::max(c.snowMost, plan.now.snow * g.showersMost);
    D3D12_GPU_VIRTUAL_ADDRESS gpu;
    uint8_t* const to = Take(device, t, g.showers.size(), gpu);
    if (!to)
        return {};
    memcpy(to, g.showers.data(), g.showers.size());
    c.fieldAt[0] = g.fieldX, c.fieldAt[1] = g.fieldZ, c.fieldCell = g.fieldCell * kField / kShowers, c.fieldSide = float(kShowers);
    c.coverIn = c.white > 0 ? 1.0f : 0.0f;
    // the hardest of it as far as there are drops: what falls elsewhere needs none
    constexpr float kDrops = 200;
    const auto cell = [&](float at) { return std::clamp(int(std::floor(at / c.fieldCell)), 0, kShowers - 1); };
    int most = 0;
    for (int z = cell(p.eye.z - g.fieldZ - kDrops) - 1; z <= cell(p.eye.z - g.fieldZ + kDrops) + 1; z++)
        for (int x = cell(p.eye.x - g.fieldX - kDrops) - 1; x <= cell(p.eye.x - g.fieldX + kDrops) + 1; x++)
            if (x >= 0 && z >= 0 && x < kShowers && z < kShowers)
                most = std::max(most, int(g.showers[size_t(z * kShowers + x) * 2]));
    c.nearMost = std::max(c.nearMost, float(most) / 255 * c.fieldGain);
    // (Veil has the rain and the snow of the air then)
    c.fog = std::max(c.fog - (p.rain * .0014f + p.snow * .0045f + std::max(p.rain, p.snow) * .0004f) * (1 - p.shelter * .7f), 0.0f);
    return PieceAt(t, gpu);
}
// What lies on the stretches of the lap, for GroundPS
Piece LapFor(ID3D12Device* device, const envlight::Target& t, const Picture& p, const Constants& c)
{
    const RygarGround* const on = p.shown.ground.get();
    D3D12_GPU_VIRTUAL_ADDRESS gpu;
    if (!on || c.way4 < 1.5f || (c.wet <= 0 && c.white <= 0))
        return {};
    std::vector<float> rows(RW_CELLS * 8);
    for (size_t i = 0; i < RW_CELLS; i++)
    {
        const float row[8]{ on->wet[i], on->line[i], on->pool[i], 0, on->snow[i], on->track[i], on->beside[i], 0 };
        std::copy_n(row, 8, &rows[i * 8]);
    }
    uint8_t* const to = Take(device, t, rows.size() * 4, gpu);
    if (!to)
        return {};
    memcpy(to, rows.data(), rows.size() * 4);
    return PieceAt(t, gpu);
}
// Where on the course it rains or snows how hard (x: rate, y: shower mask for off-track snow cover)
Piece FieldFor(ID3D12Device* device, const envlight::Target& t, const Picture& p, Constants& c)
{
    const RygarWeatherPlan& plan = p.shown.plan;
    c.rainMost = p.rain, c.snowMost = p.snow;
    if (plan.way >= 5)
        return ShowersFor(device, t, p, c);
    float s0 = 0, sl = 1;
    const bool local = plan.way >= 4 ? rygar_weather_shower_span(&plan, &s0, &sl) != 0 : (plan.now.air_seed != 0);
    const bool hasRain = plan.now.rain + plan.heavy_rain > 0 && (local || plan.heavy_rain > 0);
    const bool hasSnow = plan.way >= 4 && local && (plan.now.snow > 0 || plan.cover_in > plan.cover_out);
    if (g.fieldAlong.empty() || (!hasRain && !hasSnow))
        return {};
    const bool snowField = hasSnow && !hasRain;
    static std::vector<float> a, b, sa, sb;
    a.resize(kField * kField), b.resize(kField * kField), sa.resize(kField * kField), sb.resize(kField * kField);
    for (int i = 0; i < kField * kField; i++)
    {
        a[i] = snowField ? SnowAt(plan, g.fieldAlong[i]) : RainAt(plan, g.fieldAlong[i]);
        sa[i] = plan.way >= 4 ? rygar_weather_precip_shower(&plan, g.fieldAlong[i]) : 1.0f;
    }
    const auto blur = [](std::vector<float>& u, std::vector<float>& v) {
        for (int pass = 0; pass < 2; pass++) // (soft where two stretches of road lie side by side)
        {
            for (int y = 0; y < kField; y++)
                for (int x = 0; x < kField; x++)
                    v[y * kField + x] = (u[y * kField + std::max(x - 1, 0)] + 2 * u[y * kField + x] + u[y * kField + std::min(x + 1, kField - 1)]) * .25f;
            for (int y = 0; y < kField; y++)
                for (int x = 0; x < kField; x++)
                    u[y * kField + x] = (v[std::max(y - 1, 0) * kField + x] + 2 * v[y * kField + x] + v[std::min(y + 1, kField - 1) * kField + x]) * .25f;
        }
    };
    blur(a, b);
    if (plan.way >= 4)
        blur(sa, sb);
    D3D12_GPU_VIRTUAL_ADDRESS gpu;
    uint8_t* to = Take(device, t, kField * kField * 2, gpu);
    if (!to)
        return {};
    for (int i = 0; i < kField * kField; i++)
    {
        if (snowField)
            c.snowMost = std::max(c.snowMost, a[i]);
        else
            c.rainMost = std::max(c.rainMost, a[i]);
        to[i * 2] = uint8_t(std::lround(std::clamp(a[i], 0.0f, 1.0f) * 255));
        to[i * 2 + 1] = uint8_t(std::lround(std::clamp(sa[i], 0.0f, 1.0f) * 255));
    }
    c.fieldAt[0] = g.fieldX, c.fieldAt[1] = g.fieldZ, c.fieldCell = g.fieldCell, c.fieldSide = float(kField);
    if (hasRain)
        c.fog = std::max(c.fog - (p.rain * .0018f) * (1 - p.shelter * .7f), 0.0f);
    else if (snowField && plan.now.snow > 0)
        c.fog = std::max(c.fog - (p.snow * .0049f) * (1 - p.shelter * .7f), 0.0f);
    return PieceAt(t, gpu);
}
// A camera nothing can be drawn with: every drop of the rain would be as large as the picture
bool Odd(const float cam[4], float depthK) { return !(std::fabs(cam[0]) > 1e-3f && std::fabs(cam[0]) < 1e4f && std::fabs(cam[2]) > 1e-3f && std::fabs(cam[2]) < 1e4f && std::fabs(cam[1]) < 1e4f && std::fabs(cam[3]) < 1e4f && std::isfinite(depthK)); }

// What both passes are drawn with: the constants, the views, the part of the picture. False: no memory for it
bool Bind(ID3D12Device* device, ID3D12GraphicsCommandList* list, const envlight::Target& t, const Constants& made, UINT w, UINT h, const Piece& lights = {}, const Piece& tiles = {}, UINT inTiles = 0, const Piece& field = {}, const Piece& glass = {}, UINT inGlass = 0, const Piece& lap = {})
{
    D3D12_GPU_VIRTUAL_ADDRESS constants;
    uint8_t* c = Take(device, t, sizeof made, constants);
    if (!c)
        return false;
    memcpy(c, &made, sizeof made);
    const UINT at = (g.next++ % (kRing / kViews)) * kViews;
    D3D12_CPU_DESCRIPTOR_HANDLE cpu = g.srvs->GetCPUDescriptorHandleForHeapStart();
    D3D12_GPU_DESCRIPTOR_HANDLE gpu = g.srvs->GetGPUDescriptorHandleForHeapStart();
    cpu.ptr += SIZE_T(at) * g.srvStep, gpu.ptr += UINT64(at) * g.srvStep;
    const auto picture = [&](ID3D12Resource* r, DXGI_FORMAT format) {
        D3D12_SHADER_RESOURCE_VIEW_DESC sd{};
        sd.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
        sd.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
        sd.Texture2D.MipLevels = 1;
        sd.Format = format, device->CreateShaderResourceView(r, &sd, cpu), cpu.ptr += g.srvStep;
    };
    picture(t.scene, DXGI_FORMAT_R8G8B8A8_UNORM), picture(t.depth, DXGI_FORMAT_R32_FLOAT), picture(g.mask.Get(), DXGI_FORMAT_R8G8B8A8_UNORM);
    const auto rows = [&](ID3D12Resource* r, UINT64 from, UINT n, UINT size) {
        D3D12_SHADER_RESOURCE_VIEW_DESC sd{};
        sd.ViewDimension = D3D12_SRV_DIMENSION_BUFFER, sd.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING, sd.Format = DXGI_FORMAT_UNKNOWN;
        sd.Buffer.FirstElement = from / size, sd.Buffer.NumElements = std::max(n, 1u), sd.Buffer.StructureByteStride = size; // (Take's pieces start at multiples of 256)
        device->CreateShaderResourceView(n ? r : nullptr, &sd, cpu), cpu.ptr += g.srvStep;
    };
    static_assert(256 % sizeof(Light) == 0);
    rows(lights.memory, lights.at, lights.memory ? made.lights : 0, sizeof(Light)), rows(tiles.memory, tiles.at, tiles.memory ? inTiles : 0, 4);
    rows(g.corners.Get(), 0, g.corners ? g.cornerCount : 0, sizeof(Corner));
    for (const bool tops : { false, true })
    {
        D3D12_SHADER_RESOURCE_VIEW_DESC sd{};
        sd.ViewDimension = D3D12_SRV_DIMENSION_BUFFER, sd.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
        sd.Format = tops ? DXGI_FORMAT_R16_UINT : DXGI_FORMAT_R32_UINT;
        sd.Buffer.FirstElement = tops ? g.roofTiles * 2 : 0, sd.Buffer.NumElements = g.roofs ? UINT(tops ? g.roofTops : g.roofTiles) : 1;
        device->CreateShaderResourceView(g.roofs.Get(), &sd, cpu), cpu.ptr += g.srvStep;
    }
    picture(g.maskDepth.Get(), DXGI_FORMAT_R32G32_FLOAT), picture(g.falling.Get(), DXGI_FORMAT_R8G8_UNORM), picture(g.sky.Get(), DXGI_FORMAT_R8G8B8A8_UNORM), picture(g.held.Get(), DXGI_FORMAT_R8_UNORM);
    {
        D3D12_SHADER_RESOURCE_VIEW_DESC sd{};
        sd.ViewDimension = D3D12_SRV_DIMENSION_BUFFER, sd.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
        sd.Format = DXGI_FORMAT_R8G8_UNORM;
        sd.Buffer.FirstElement = field.at / 2, sd.Buffer.NumElements = field.memory ? UINT(made.fieldSide * made.fieldSide) : 1;
        device->CreateShaderResourceView(field.memory, &sd, cpu), cpu.ptr += g.srvStep;
    }
    picture(g.rough.Get(), DXGI_FORMAT_R8G8B8A8_UNORM);
    for (const ComPtr<ID3D12Resource>& r : g.air)
        picture(r.Get(), DXGI_FORMAT_R16G16B16A16_FLOAT);
    {
        D3D12_SHADER_RESOURCE_VIEW_DESC sd{};
        sd.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2DARRAY, sd.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING, sd.Format = DXGI_FORMAT_R32_FLOAT;
        sd.Texture2DArray.MipLevels = 1, sd.Texture2DArray.ArraySize = castshadow::kMaps;
        device->CreateShaderResourceView(castshadow::Texture(), &sd, cpu), cpu.ptr += g.srvStep;
    }
    picture(g.shine.Get(), DXGI_FORMAT_R8_UNORM), picture(g.eyes.Get(), DXGI_FORMAT_R32_FLOAT);
    rows(glass.memory, glass.at, inGlass, sizeof(GlassCorner)), rows(lap.memory, lap.at, lap.memory ? RW_CELLS * 2 : 0, 16);
    picture(t.normals, DXGI_FORMAT_R10G10B10A2_UNORM);
    {
        D3D12_SHADER_RESOURCE_VIEW_DESC sd{};
        sd.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2DARRAY, sd.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING, sd.Format = DXGI_FORMAT_R32G32_FLOAT;
        sd.Texture2DArray.MipLevels = ~0u, sd.Texture2DArray.ArraySize = castshadow::kMaps;
        device->CreateShaderResourceView(castshadow::Bounds(), &sd, cpu), cpu.ptr += g.srvStep;
    }
    picture(g.tile4.Get(), DXGI_FORMAT_R8_UNORM), picture(g.tile16.Get(), DXGI_FORMAT_R8_UNORM);

    ID3D12DescriptorHeap* heaps[] = { g.srvs.Get() };
    list->SetDescriptorHeaps(1, heaps);
    list->SetGraphicsRootSignature(g.root.Get());
    list->SetGraphicsRootConstantBufferView(0, constants);
    list->SetGraphicsRootDescriptorTable(1, gpu);
    list->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    const float* a = made.area;
    const D3D12_VIEWPORT vp{ a[0], a[1], a[2], a[3], 0, 1 };
    const D3D12_RECT rect{ LONG(a[0]), LONG(a[1]), LONG(std::min(a[0] + a[2], float(w))), LONG(std::min(a[1] + a[3], float(h))) };
    list->RSSetViewports(1, &vp);
    list->RSSetScissorRects(1, &rect);
    return true;
}
// Where the road is wet or white, from the depths there are now (t.depth, readable); after Bind
void Road(ID3D12Device* device, ID3D12GraphicsCommandList* list, const Constants& made)
{
    Barriers(list, { { g.mask.Get(), kRead, kDrawn }, { g.maskDepth.Get(), kRead, kDrawn } });
    D3D12_CPU_DESCRIPTOR_HANDLE rtvs[2] = { g.rtvs->GetCPUDescriptorHandleForHeapStart() };
    rtvs[1].ptr = rtvs[0].ptr + device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
    list->OMSetRenderTargets(2, rtvs, FALSE, nullptr);
    const float nothing[4]{};
    for (const D3D12_CPU_DESCRIPTOR_HANDLE& rtv : rtvs)
        list->ClearRenderTargetView(rtv, nothing, 0, nullptr);
    if (g.cornerCount && (made.wet > 0 || made.wetSoak > 0 || made.wetOut > 0 || made.wetIn > 0 || made.white > 0 || made.coverOut > 0 || made.coverIn > 0 || (made.roadShine.x > 0 && made.night < 1 && made.sunOn > 0) || made.debug > 0))
    {
        list->SetPipelineState(g.ground.Get());
        list->DrawInstanced(g.cornerCount, 1, 0, 0);
    }
    Barriers(list, { { g.mask.Get(), kDrawn, kRead }, { g.maskDepth.Get(), kDrawn, kRead } });
}
// Which of the lamps hang on something that is in the picture (t.depth, readable); after Bind
void Holds(ID3D12Device* device, ID3D12GraphicsCommandList* list, const Constants& made)
{
    if (!made.lights)
        return;
    Barrier(list, g.held.Get(), D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_RENDER_TARGET);
    D3D12_CPU_DESCRIPTOR_HANDLE rtv = g.rtvs->GetCPUDescriptorHandleForHeapStart();
    rtv.ptr += 4 * device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
    list->OMSetRenderTargets(1, &rtv, FALSE, nullptr);
    const D3D12_VIEWPORT vp{ 0, 0, float(kHeld), 1, 0, 1 };
    const D3D12_RECT rect{ 0, 0, LONG(std::min<UINT>(made.lights, kHeld)), 1 };
    list->RSSetViewports(1, &vp), list->RSSetScissorRects(1, &rect);
    list->SetPipelineState(g.holds.Get());
    list->DrawInstanced(3, 1, 0, 0);
    Barrier(list, g.held.Get(), D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
}
// The glass of the lamps beside the track that are on, over what is there already (t.depth, readable); after Bind
void Panes(ID3D12GraphicsCommandList* list, const envlight::Target& t, UINT corners)
{
    if (!corners)
        return;
    list->OMSetRenderTargets(1, &t.rtv, FALSE, nullptr);
    list->SetPipelineState(g.panes.Get());
    list->DrawInstanced(corners, 1, 0, 0);
}
// What comes down between the camera and the picture
void Falling(ID3D12Device* device, ID3D12GraphicsCommandList* list, const Constants& made)
{
    const float amount = made.nearMost;
    if (std::max(made.rainMost, made.snowMost) <= 0)
        return;
    Barrier(list, g.falling.Get(), D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_RENDER_TARGET);
    D3D12_CPU_DESCRIPTOR_HANDLE rtv = g.rtvs->GetCPUDescriptorHandleForHeapStart();
    rtv.ptr += 2 * device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
    list->OMSetRenderTargets(1, &rtv, FALSE, nullptr);
    const float nothing[4]{};
    list->ClearRenderTargetView(rtv, nothing, 0, nullptr);
    list->SetPipelineState(g.drops.Get());
    static constexpr float kMost[] = { 32000, 56000, 84000 }; // by the quality
    list->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
    if (amount > 0)
        list->DrawInstanced(4, UINT(kMost[made.quality] * std::min(.12f + .85f * amount, 1.0f)), 0, 0);
    list->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    Barrier(list, g.falling.Get(), D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
}
// Nothing falls and nothing lies on the ground, anywhere in the picture: the shaders without all of that do (DRY), the same but quicker
bool Dry(const Constants& c)
{
    static const bool off = getenv("GT4_ENV_NO_DRY") != nullptr; // (to compare the two)
    return !off && !g_notDry && c.wet <= 0 && c.wetSoak <= 0 && c.wetOut <= 0 && c.wetIn <= 0 && c.white <= 0 && c.coverOut <= 0 && c.coverIn <= 0 && c.rain <= 0 && c.snow <= 0 && c.rainMost <= 0 && c.snowMost <= 0 && c.fieldSide <= 0;
}
// 1/4 -> 1/16 tile summary of dilated min sky hill score (for exact Hills() skip), scissored strictly to the
// horizon band where dirW.y can lie in [-0.01, 0.32].
void TileSummary(ID3D12Device* device, ID3D12GraphicsCommandList* list, const Constants& made)
{
    if (!g.tile4 || !g.tile16 || made.skyKept <= 0 || made.own > 0.6f || made.area[0] != 0 || made.area[1] != 0 || std::max(int(made.area[3] / 448.0f), 1) > 3)
        return;
    // Compute exact conservative tile16 row range [tyMin, tyMax] where dirW.y can ever be in [-0.01, 0.32].
    const float rScaleX = 2.0f / (made.area[2] * made.fx), rScaleY = -2.0f / (made.area[3] * made.fy);
    const float rBiasX = (-1.0f - made.ox) / made.fx, rBiasY = (1.0f - made.oy) / made.fy;
    const float rxA = 0.5f * rScaleX + rBiasX, rxB = (made.area[2] - 0.5f) * rScaleX + rBiasX;
    const float wx = made.toWorld[1][0], wy = made.toWorld[1][1], wz = made.toWorld[1][2];
    const float rxLo = std::min(wx * rxA, wx * rxB), rxHi = std::max(wx * rxA, wx * rxB);
    const float rxMax2 = std::max(rxA * rxA, rxB * rxB);
    LONG tyMin = LONG(g.tile16H), tyMax = -1;
    for (UINT ty = 0; ty < g.tile16H; ty++)
    {
        const float y0 = float(ty * 16) + 0.5f, y1 = float(std::min<UINT>((ty + 1) * 16, UINT(made.area[3]))) - 0.5f;
        const float ryA = y0 * rScaleY + rBiasY, ryB = std::max(y1, y0) * rScaleY + rBiasY;
        const float numLo = rxLo + std::min(wy * ryA, wy * ryB) + wz;
        const float numHi = rxHi + std::max(wy * ryA, wy * ryB) + wz;
        const float lenMax = std::sqrt(rxMax2 + std::max(ryA * ryA, ryB * ryB) + 1.0f);
        const float minDirY = numLo < 0.0f ? numLo : numLo / lenMax;
        const float maxDirY = numHi > 0.0f ? numHi : numHi / lenMax;
        if (maxDirY >= -0.015f && minDirY <= 0.325f)
            tyMin = std::min(tyMin, LONG(ty)), tyMax = std::max(tyMax, LONG(ty));
    }
    if (tyMin > tyMax)
        return;
    const LONG t4y0 = std::max<LONG>(0, tyMin * 4 - 4);
    const LONG t4y1 = std::min<LONG>(LONG(g.tile4H), (tyMax + 1) * 4 + 3);
    const UINT step = device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
    D3D12_CPU_DESCRIPTOR_HANDLE r4 = g.rtvs->GetCPUDescriptorHandleForHeapStart();
    r4.ptr += 9 * step;
    D3D12_CPU_DESCRIPTOR_HANDLE r16 = r4;
    r16.ptr += step;
    Barrier(list, g.tile4.Get(), kRead, kDrawn);
    list->OMSetRenderTargets(1, &r4, FALSE, nullptr);
    const D3D12_VIEWPORT vp4{ 0, 0, float(g.tile4W), float(g.tile4H), 0, 1 };
    const D3D12_RECT rc4{ 0, t4y0, LONG(g.tile4W), t4y1 };
    list->RSSetViewports(1, &vp4), list->RSSetScissorRects(1, &rc4);
    list->SetPipelineState(g.tile4Pso.Get());
    list->DrawInstanced(3, 1, 0, 0);
    Barriers(list, { { g.tile4.Get(), kDrawn, kRead }, { g.tile16.Get(), kRead, kDrawn } });
    list->OMSetRenderTargets(1, &r16, FALSE, nullptr);
    const D3D12_VIEWPORT vp16{ 0, 0, float(g.tile16W), float(g.tile16H), 0, 1 };
    const D3D12_RECT rc16{ 0, tyMin, LONG(g.tile16W), tyMax + 1 };
    list->RSSetViewports(1, &vp16), list->RSSetScissorRects(1, &rc16);
    list->SetPipelineState(g.tile16Pso.Get());
    list->DrawInstanced(3, 1, 0, 0);
    Barrier(list, g.tile16.Get(), kDrawn, kRead);
}
// The lamps and the mist at half the width and height, for all but the high quality (there only a wet road's mirror reads them); after Holds
void Air(ID3D12Device* device, ID3D12GraphicsCommandList* list, const Constants& made)
{
    if (made.bare > 0 || (made.quality > 1 && Dry(made) && made.debug <= 0) || !g.air[0] || !g.air[1] || !g.air[2])
        return;
    const bool dry = Dry(made);
    const bool noShine = dry && made.fog <= 0;
    D3D12_CPU_DESCRIPTOR_HANDLE rtvs[3];
    for (UINT k = 0; k < 3; k++)
    {
        rtvs[k] = g.rtvs->GetCPUDescriptorHandleForHeapStart();
        rtvs[k].ptr += (5 + k) * device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
    }
    const D3D12_VIEWPORT vp{ 0, 0, float(g.airW), float(g.airH), 0, 1 };
    const float* a = made.area;
    const D3D12_RECT rect{ LONG(a[0]) / 2, LONG(a[1]) / 2, std::min(LONG(a[0] + a[2] + 1) / 2, LONG(g.airW)), std::min(LONG(a[1] + a[3] + 1) / 2, LONG(g.airH)) };
    if (noShine)
    {
        Barriers(list, { { g.air[0].Get(), kRead, kDrawn }, { g.air[2].Get(), kRead, kDrawn } });
        const D3D12_CPU_DESCRIPTOR_HANDLE two[2] = { rtvs[0], rtvs[2] };
        list->OMSetRenderTargets(2, two, FALSE, nullptr);
        list->RSSetViewports(1, &vp), list->RSSetScissorRects(1, &rect);
        list->SetPipelineState(g.dryHalfNoFog.Get());
        list->DrawInstanced(3, 1, 0, 0);
        Barriers(list, { { g.air[0].Get(), kDrawn, kRead }, { g.air[2].Get(), kDrawn, kRead } });
    }
    else
    {
        Barriers(list, { { g.air[0].Get(), kRead, kDrawn }, { g.air[1].Get(), kRead, kDrawn }, { g.air[2].Get(), kRead, kDrawn } });
        list->OMSetRenderTargets(3, rtvs, FALSE, nullptr);
        list->RSSetViewports(1, &vp), list->RSSetScissorRects(1, &rect);
        list->SetPipelineState(dry ? g.dryHalf.Get() : g.half.Get());
        list->DrawInstanced(3, 1, 0, 0);
        Barriers(list, { { g.air[0].Get(), kDrawn, kRead }, { g.air[1].Get(), kDrawn, kRead }, { g.air[2].Get(), kDrawn, kRead } });
    }
}
// How much shade there is round here (ShadePS): one value for all the screens and the mirror. It changes with the metres the camera goes,
// a tenth of the way in a hundred: along a street with crossings the shadows would get lighter and darker all the time, and a race that
// stands keeps it. Afresh on another course only. After Shadows and Bind; leaves its own viewport
constexpr D3D12_RESOURCE_STATES kReadAll = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE | D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;

// Copies what this frame's memory got since `start` to the card's own memory, and points the pieces there. If Take() found
// no room since then, `before` is not its memory any more: the new one is filled from its beginning.
void ToCard(ID3D12GraphicsCommandList* list, Pass::Upload& u, const ID3D12Resource* before, UINT64 start, std::initializer_list<Piece*> pieces)
{
    if (u.memory.Get() != before)
        start = 0;
    if (!u.gpu || u.used <= start)
        return;
    Barrier(list, u.gpu.Get(), kReadAll, D3D12_RESOURCE_STATE_COPY_DEST);
    list->CopyBufferRegion(u.gpu.Get(), start, u.memory.Get(), start, u.used - start);
    Barrier(list, u.gpu.Get(), D3D12_RESOURCE_STATE_COPY_DEST, kReadAll);
    for (Piece* piece : pieces)
        if (piece->memory == u.memory.Get()) // (one from before stays where it was written)
            piece->memory = u.gpu.Get();
}
struct Shaded
{
    uint32_t course = 0;
    Vec at;
} g_shaded;
void EyesFor(ID3D12Device* device)
{
    if (g.eyes)
        return;
    D3D12_HEAP_PROPERTIES hp{};
    hp.Type = D3D12_HEAP_TYPE_DEFAULT;
    D3D12_RESOURCE_DESC rd{};
    rd.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    rd.Width = 1, rd.Height = 1, rd.DepthOrArraySize = 1, rd.MipLevels = 1, rd.SampleDesc.Count = 1, rd.Format = DXGI_FORMAT_R32_FLOAT;
    rd.Flags = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
    D3D12_CLEAR_VALUE clear{};
    clear.Format = rd.Format;
    if (FAILED(device->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd, kReadAll, &clear, IID_PPV_ARGS(&g.eyes))))
        return;
    D3D12_CPU_DESCRIPTOR_HANDLE rtv = g.rtvs->GetCPUDescriptorHandleForHeapStart();
    rtv.ptr += 8 * device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
    host::list_thread::Drain(), device->CreateRenderTargetView(g.eyes.Get(), nullptr, rtv);
    g_shaded = {};
}
// How much of what is there now is new (made.shadeNew); before Bind
void ShadeStep(ID3D12Device* device, const Picture& p, Constants& made)
{
    EyesFor(device);
    if (made.castOn <= 0 || p.sun.strength <= 0 || !p.ground || (p.mirror && g_shaded.course == p.ground->serial))
        return;
    constexpr float kMetres = 1000, kCut = 5; // (from one camera to the next is no way gone)
    const float way = (made.shadeAt - g_shaded.at).Length();
    made.shadeNew = g_shaded.course != p.ground->serial ? 1 : 1 - std::exp(-std::min(way, kCut) / kMetres);
    g_shaded = { p.ground->serial, made.shadeAt };
}
void Shade(ID3D12Device* device, ID3D12GraphicsCommandList* list, const Constants& made)
{
    if (made.shadeNew <= 0 || !g.eyes)
        return;
    Barrier(list, g.eyes.Get(), kReadAll, kDrawn);
    D3D12_CPU_DESCRIPTOR_HANDLE rtv = g.rtvs->GetCPUDescriptorHandleForHeapStart();
    rtv.ptr += 8 * device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
    list->OMSetRenderTargets(1, &rtv, FALSE, nullptr);
    const D3D12_VIEWPORT vp{ 0, 0, 1, 1, 0, 1 };
    const D3D12_RECT rect{ 0, 0, 1, 1 };
    list->RSSetViewports(1, &vp), list->RSSetScissorRects(1, &rect);
    list->SetPipelineState(g.shade.Get());
    list->DrawInstanced(3, 1, 0, 0);
    Barrier(list, g.eyes.Get(), kDrawn, kReadAll);
}
std::shared_ptr<const Picture> Of(uint32_t picture)
{
    std::lock_guard guard(g_lock);
    const auto at = g_pictures.find(picture);
    return at != g_pictures.end() ? at->second : nullptr;
}
}

void envlight::Warm(ID3D12Device* device) { Ready(device); }
float envlight::Normals(uint32_t picture)
{
    const auto p = Of(picture);
    if (!p || g.state != 2)
        return 0;
    const int minute = int(p->shown.plan.now.minute) % 1440;
    // (by day only the lamps of a tunnel burn)
    const bool lit = p->shown.plan.lamps || NightOf(p->shown.plan) > 0 || !p->flames.empty() ||
        (p->ground && std::any_of(p->ground->lights.lights.begin(), p->ground->lights.lights.end(), [&](const hal::rygar::CourseLight& l) {
            return Burns(l.light, minute) && (Vec{ l.light.x, l.light.y, l.light.z } - p->eye).Length() < 150 + l.light.reach;
        }));
    return lit ? 150 * std::max(1.0f, std::fabs(p->camera[0]) / kPlainLens) : 0;
}
float envlight::Dials(uint32_t picture)
{
    const auto p = Of(picture);
    return p && p->shown.plan.lamps ? .15f + .85f * std::sqrt(std::clamp(NightOf(p->shown.plan), 0.0f, 1.0f)) : 0;
}
bool envlight::Aside(uint32_t picture)
{
    const auto p = Of(picture);
    return p && p->mirror && p->rect[0] == float(mirrors::kLeft) && p->rect[1] == float(mirrors::kTop) && p->rect[2] == float(mirrors::kWide) && p->rect[3] == float(mirrors::kHigh);
}
bool envlight::HasGround(uint32_t picture)
{
    const auto p = Of(picture);
    if (p && p->shown.plan.way >= 5)
        return g.state == 2 && p->ground && p->shown.ground && (p->shown.ground->most_wet > 0 || p->shown.ground->most_snow > 0);
    return p && g.state == 2 && p->ground && (p->shown.plan.now.wet > 0 || p->shown.plan.now.rain > 0 || p->shown.plan.now.cover > 0 || p->shown.plan.wet_out > 0 || p->shown.plan.wet_in > 0 || p->shown.plan.cover_out > 0 || p->shown.plan.cover_in > 0);
}
void envlight::DrawGround(ID3D12Device* device, ID3D12GraphicsCommandList* list, uint32_t picture, const Target& t)
{
    const auto p = Of(picture);
    const UINT w = UINT(std::lround(t.gsW * t.sx)), h = UINT(std::lround(t.gsH * t.sy));
    if (!p || Odd(p->camera, p->depthK) || !Ready(device) || !w || !h || !MaskFor(device, w, h) || !RoughFor(device, list))
        return;
    CourseFor(device, list, p->ground.get());
    Constants made;
    Fill(made, *p, t, p->camera, w, h);
    // Copy per-frame SRV data (lap) from UPLOAD to DEFAULT heap for GPU L2 caching
    Pass::Upload& u = g.uploads[t.slot % 8];
    const UINT64 copyStart = u.frame == t.frame ? u.used : 0;
    const ID3D12Resource* const before = u.memory.Get();
    Piece lap = LapFor(device, t, *p, made);
    if (lap.memory)
        ToCard(list, u, before, copyStart, { &lap });
    if (!Bind(device, list, t, made, w, h, {}, {}, 0, {}, {}, 0, lap))
        return;
    Barrier(list, t.depth, D3D12_RESOURCE_STATE_DEPTH_WRITE, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    Mark(2), Road(device, list, made), Mark(9);
    Barrier(list, t.depth, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_DEPTH_WRITE);
    g.grounded = picture;
}
void envlight::KeepSky(ID3D12Device* device, ID3D12GraphicsCommandList* list, uint32_t picture, ID3D12Resource* target, const Target& t)
{
    const UINT w = UINT(std::lround(t.gsW * t.sx)), h = UINT(std::lround(t.gsH * t.sy));
    if (!Ready(device) || !w || !h || !MaskFor(device, w, h))
        return;
    const D3D12_RESOURCE_DESC have = target->GetDesc();
    const D3D12_BOX box{ 0, 0, 0, std::min(w, UINT(have.Width)), std::min(h, have.Height), 1 };
    D3D12_TEXTURE_COPY_LOCATION to{ g.sky.Get(), D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX, {} }, from{ target, D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX, {} };
    Mark(0), Barrier(list, g.sky.Get(), D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_COPY_DEST);
    list->CopyTextureRegion(&to, 0, 0, 0, &from, &box);
    Barrier(list, g.sky.Get(), D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    g.skyOf = picture, Mark(9);
}
bool envlight::Draw(ID3D12Device* device, ID3D12GraphicsCommandList* list, uint32_t picture, const Target& t)
{
    std::shared_ptr<const Picture> p;
    {
        std::lock_guard guard(g_lock);
        if (const auto at = g_pictures.find(picture); at != g_pictures.end())
            p = at->second;
        // (the game can be many pictures ahead; one in between two pictures is drawn from the last ones again)
        g_pictures.erase(g_pictures.begin(), g_pictures.lower_bound(picture > 64 ? picture - 64 : 0));
    }
    if (!p || Odd(p->camera, p->depthK) || !Ready(device))
        return false;
    const float* cam = p->camera;
    const UINT w = UINT(std::lround(t.gsW * t.sx)), h = UINT(std::lround(t.gsH * t.sy));
    if (!w || !h || !MaskFor(device, w, h) || !RoughFor(device, list))
        return false;
    CourseFor(device, list, p->ground.get());

    g_cars = uint32_t(p->cars.size());
    std::vector<Light> lights;
    LightsOf(*p, float(p->mirror ? p->rect[2] * t.sx : w), lights);
    Constants made;
    Fill(made, *p, t, cam, w, h);
    LitFlakes(made, *p);
    if (!AirFor(device, w, h))
        made.quality = 2; // (no room for it: pixel by pixel)
    if (g_debug && g.next % 60 == 0 && !p->cars.empty())
        Log("envlight: car 0 at %.3f %.3f %.3f, up %.3f %.3f %.3f, eye %.3f %.3f %.3f, view up %.4f %.4f %.4f", p->cars[0].at.x, p->cars[0].at.y, p->cars[0].at.z, p->cars[0].up.x, p->cars[0].up.y, p->cars[0].up.z, p->eye.x, p->eye.y, p->eye.z, p->to[0][1], p->to[1][1], p->to[2][1]);
    made.lights = uint32_t(lights.size()), made.skyKept = g.skyOf == picture ? 1.0f : 0.0f;
    const bool dry = Dry(made);
    // Pack lights, tiles, field, lap and glass contiguously so one CopyBufferRegion moves them all to GPU-cached DEFAULT heap
    Pass::Upload& u = g.uploads[t.slot % 8];
    const UINT64 copyStart = u.frame == t.frame ? u.used : 0;
    const ID3D12Resource* const before = u.memory.Get();
    D3D12_GPU_VIRTUAL_ADDRESS lightsAt, tilesAt;
    auto* l = Take(device, t, std::max<size_t>(lights.size(), 1) * sizeof(Light), lightsAt);
    Piece lightRows = l ? PieceAt(t, lightsAt) : Piece{};
    if (!l)
        return false;
    memcpy(l, lights.data(), lights.size() * sizeof(Light));
    // the tiles' lights one after the other, behind two words per tile: offset and packed (nBox, nLit, nSeen, hasCar<<24) counts (TileHeader in the shader).
    static std::vector<uint32_t> packed;
    TilesOf(lights, cam, !dry, packed);
    for (int ty = 0; ty < kTilesY; ty++)
    {
        const uint32_t mask = !p->mirror && t.carTiles ? t.carTiles[ty] : ~0u;
        for (int tx = 0; tx < kTilesX; tx++)
            if (mask & (1u << tx))
                packed[(size_t(ty) * kTilesX + tx) * 2 + 1] |= 1u << 24;
    }
    if (static uint32_t most = 0; g_debug)
        for (size_t k = 0; k < size_t(kTilesX) * kTilesY; k++)
        {
            const uint32_t c = packed[k * 2 + 1], total = (c & 255) + ((c >> 8) & 255) + ((c >> 16) & 255);
            if (total > most)
                most = total, Log("envlight: %u lights in a tile, of %zu", most, lights.size());
        }
    uint8_t* tiles = Take(device, t, packed.size() * 4, tilesAt);
    if (!tiles)
        return false;
    memcpy(tiles, packed.data(), packed.size() * 4);
    Piece tileRows = PieceAt(t, tilesAt);
    Piece field = FieldFor(device, t, *p, made), lapRows = LapFor(device, t, *p, made);
    if (p->shown.plan.way < 5)
        made.nearMost = std::max(made.rainMost, made.snowMost), made.snowShare = made.snowMost > made.rainMost ? 1.0f : 0.0f;
    Mark(1), Shadows(device, list, *p, made), ShadeStep(device, *p, made);
    made.bare = std::none_of(lights.begin(), lights.end(), [](const Light& a) { return a.kind < 3; }) && made.fieldSide <= 0 && (made.fog <= 0 || !made.roofX) ? 1.0f : 0.0f;
    static std::vector<GlassCorner> glass;
    glass.clear(), GlassOf(*p, glass);
    D3D12_GPU_VIRTUAL_ADDRESS glassAt;
    Piece glassRows;
    if (uint8_t* to = glass.empty() ? nullptr : Take(device, t, glass.size() * sizeof(GlassCorner), glassAt))
        memcpy(to, glass.data(), glass.size() * sizeof(GlassCorner)), glassRows = PieceAt(t, glassAt);
    else
        glass.clear();
    ToCard(list, u, before, copyStart, { &lightRows, &tileRows, &field, &lapRows, &glassRows });
    if (!Bind(device, list, t, made, w, h, lightRows, tileRows, UINT(packed.size()), field, glassRows, UINT(glass.size()), lapRows))
        return false;
    Barrier(list, t.depth, D3D12_RESOURCE_STATE_DEPTH_WRITE, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    if (g.grounded != picture && !(dry && made.sunOn <= 0 && made.debug <= 0))
        Mark(2), Road(device, list, made);
    g.grounded = 0;
    Mark(3), Falling(device, list, made);
    Mark(4), Holds(device, list, made);
    TileSummary(device, list, made);
    Mark(5), Air(device, list, made);
    Shade(device, list, made);
    Mark(6);
    {
        const D3D12_VIEWPORT vp{ made.area[0], made.area[1], made.area[2], made.area[3], 0, 1 };
        const D3D12_RECT rect{ LONG(made.area[0]), LONG(made.area[1]), LONG(std::min(made.area[0] + made.area[2], float(w))), LONG(std::min(made.area[1] + made.area[3], float(h))) };
        list->RSSetViewports(1, &vp), list->RSSetScissorRects(1, &rect);
    }
    static const bool whole = getenv("GT4_ENV_WHOLE") != nullptr; // (all in one go: to compare the two)
    const char* used = dry ? "dry weather" : "wet weather";
    if (whole || made.quality > 1 || made.debug > 0 || !MarksFor(device, t.scene))
    {
        list->OMSetRenderTargets(1, &t.rtv, FALSE, nullptr);
        const bool quick = !whole && made.debug <= 0 && dry;
        used = !quick ? "wet weather, every pixel" : made.sunOn > 0 ? "dry weather, every pixel" : "dry weather, every pixel by night";
        list->SetPipelineState(!quick ? g.env.Get() : made.sunOn > 0 ? g.dryEnv.Get() : g.dryNight.Get());
        list->DrawInstanced(3, 1, 0, 0);
    }
    else
    {
        const D3D12_CPU_DESCRIPTOR_HANDLE marks = g.marksAt->GetCPUDescriptorHandleForHeapStart();
        list->OMSetRenderTargets(1, &t.rtv, FALSE, &marks);
        list->ClearDepthStencilView(marks, D3D12_CLEAR_FLAG_DEPTH | D3D12_CLEAR_FLAG_STENCIL, 1, 0, 0, nullptr);
        list->OMSetStencilRef(1);
        // Pass 1: opaque dry world (no Sky/Hills/Wet/SSR/Ripples/Lamps/Veil VGPRs)
        list->SetPipelineState(dry ? (made.sunOn > 0 ? g.dryMost.Get() : g.dryDark.Get()) : (made.sunOn > 0 ? g.most.Get() : g.dark.Get()));
        list->DrawInstanced(3, 1, 0, 0);
        // Pass 2: wet road (only when wet surfaces can exist; coherent waves, no Hills/ClearSky/Lamps/Veil)
        if (!dry && (made.wet > 0 || made.wetSoak > 0 || made.wetOut > 0 || made.wetIn > 0))
        {
            ID3D12PipelineState* wetPso = made.sunOn > 0 ? (made.night <= 0 ? g.wetDay.Get() : g.wet.Get()) : (made.night >= 1 ? g.wetNight.Get() : g.wetDark.Get());
            Mark(13), list->SetPipelineState(wetPso);
            list->DrawInstanced(3, 1, 0, 0);
        }
        // Pass 3: sky and flat distant scenery (no Shadows/Roofs/Wet/SSR/Lamps/Veil; specialized by day/night)
        ID3D12PipelineState* sky = dry ? (made.night <= 0 ? g.drySkyDay.Get() : made.night >= 1 ? g.drySkyNight.Get() : g.drySky.Get())
                                       : (made.night <= 0 ? g.skyDay.Get() : made.night >= 1 ? g.skyNight.Get() : g.skyPso.Get());
        Mark(14), list->SetPipelineState(sky);
        list->DrawInstanced(3, 1, 0, 0);
        // Pass 4: remaining edge/foliage pixels (Hi-Stencil skips already-shaded tiles)
        Mark(7), list->SetPipelineState(dry ? g.dryRest.Get() : g.rest.Get());
        list->DrawInstanced(3, 1, 0, 0);
        list->OMSetRenderTargets(1, &t.rtv, FALSE, nullptr);
    }
    Panes(list, t, UINT(glass.size()));
    Barrier(list, t.depth, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_DEPTH_WRITE);
    Mark(9);
    if (static const char* was = ""; strcmp(was, used))
        if (static int turns = 0; turns < 20)
            was = used, turns++, Log("envlight: the shaders of %s", used);
    static int told = 0;
    if (told < 3 || (g_debug && g.next % 60 == 0))
        told++, Log("envlight: view %d%s: %ux%u, %02d:%02d, night %.2f, %zu cars, %zu lights, %u corners of the course; camera %.3f %.3f %.3f %.3f, depth %.5f %.7f", t.view, p->mirror ? " mirror" : "", w, h, int(p->shown.plan.now.minute) % 1440 / 60, int(p->shown.plan.now.minute) % 60, made.night,
            p->cars.size(), lights.size(), g.cornerCount, cam[0], cam[1], cam[2], cam[3], p->depthK, p->depthBase);
    return true;
}

envlight::Count envlight::Counted() { return { g_lit, g_unlit, g_cars }; }
void envlight::Note(uint32_t picture, bool drawn)
{
    if (drawn)
        g_lit++;
    else if (g.state == 2)
        if (const uint32_t n = ++g_unlit; n <= 20 || n % 100 == 0)
            Log("envlight: picture %u without its light (%u of %u so far)", picture, n, n + g_lit.load());
}
