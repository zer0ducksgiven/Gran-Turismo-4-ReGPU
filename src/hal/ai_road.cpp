// Our computer drivers' side of the host (src/game/runtime/ai_driver.c, docs/AI-DRIVERS.md): whether a race has them, and how much
// road there is beside its racing line.
#include "ai_road.h"
#include "event_info.h"
#include "game_abi.h"
#include "modules.h"
#include "../host/log.h"
#include "../host/settings.h"
#include <algorithm>
#include <cstdlib>
#include <cstring>


// 0: GT4's own drivers; else ours, at that strength in percent. Licences, missions and demos are GT4's own whatever is chosen:
// what their other cars do is part of the task.
extern "C" int GT4_GAME_ABI gt4_ai_drivers(const char* label)
{
    const Settings& s = GetSettings();
    int mode = int(s.aiDrivers), strength = int(s.aiStrength);
    if (const char* e = getenv("GT4_AI_DRIVERS")) // test runs
        mode = atoi(e);
    if (const char* e = getenv("GT4_AI_STRENGTH"))
        strength = atoi(e);
    if (mode == 0)
        mode = hal::ModuleOn("rygar") ? 1 : 2;
    if (mode == 2 || !label || hal::EventOf(std::string_view(label, strnlen(label, 64))).origin == hal::EventOrigin::None)
        return 0;
    return std::clamp(strength, 80, 110);
}

// The car whose driver this thread is thinking for: the cars are driven on several (car_pool.cpp)
static thread_local const void* t_driving = nullptr;
extern "C" void GT4_GAME_ABI gt4_ai_driving(const void* car) { t_driving = car; }
extern "C" const void* GT4_GAME_ABI gt4_ai_driving_now() { return t_driving; }

extern "C" void GT4_GAME_ABI gt4_ai_road(const void* runway, AiStation* at, int count, int limits)
{
    hal::rygar::RoadMesh m;
    if (!hal::rygar::MeshOf(runway, m))
    {
        for (int i = 0; i < count; i++)
            at[i].minus = at[i].plus = 2.5f;
        return Log("ai: this course has no mesh: its road is taken to be 5 m wide");
    }
    const uint8_t* legal = nullptr;
    if (limits)
        if (const auto& map = hal::rygar::LimitsOf(m, hal::rygar::RoadMeshHash(m.triangles, m.triangleCount)).legal; !map.empty())
            legal = map.data();
    hal::MeasureRoad(m, at, count, legal);
}
