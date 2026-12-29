// The course's tunnels, for the sound in them (engine_synth.cpp): the map of what is overhead that Rygar Edition's weather has
// (rygar/roofs.h), made on a thread of its own as a race begins.
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstring>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "hal/disc_volume.h"
#include "hal/engine_synth.h"
#include "hal/game_abi.h"
#include "host/log.h"
#include "hal/rygar/road_map.h"
#include "hal/rygar/roofs.h"

namespace
{
std::mutex g_lock;
std::shared_ptr<const hal::rygar::RoofMap> g_map;
std::string g_name; // the course it is, or is to be, of
unsigned g_turn = 0;
}

extern "C" void GT4_GAME_ABI gt4_engine_course(const char* name, const void* runway)
{
    using namespace hal::rygar;
    if (!name || !*name || g_name == name)
        return;
    RoadMesh m;
    if (!MeshOf(runway, m))
        return;
    g_name = name;
    unsigned turn;
    {
        std::lock_guard lock(g_lock);
        g_map = nullptr, turn = ++g_turn;
    }
    std::vector<roofs::Triangle> ground; // (the game's own memory: taken now)
    ground.reserve(size_t(m.triangleCount));
    for (int i = 0; i < m.triangleCount; i++)
    {
        uint16_t v[3];
        memcpy(v, m.triangles + i * 12, 6);
        roofs::Triangle t;
        for (int k = 0; k < 3; k++)
            memcpy(&t.p[k], m.vertices + size_t(v[k] < m.vertexCount ? v[k] : 0) * 4, sizeof t.p[k]);
        ground.push_back(t);
    }
    std::thread([turn, course = g_name, ground = std::move(ground)] {
        try
        {
            const auto from = std::chrono::steady_clock::now();
            const auto file = hal::DiscVolumeFile(("crs/" + course).c_str());
            auto map = std::make_shared<const RoofMap>(MakeRoofMap(file, ground));
            Log("engine synth: %s: %zu tiles with a roof (%.0f ms)", course.c_str(), map->tops.size() / (RoofMap::kSide * RoofMap::kSide),
                std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - from).count());
            std::lock_guard lock(g_lock);
            if (turn == g_turn)
                g_map = std::move(map);
        }
        catch (const std::exception&) // (no memory for it: no echo)
        {
        }
    }).detach();
}

float hal::Roofed(float x, float y, float z, float ax, float az)
{
    std::shared_ptr<const rygar::RoofMap> map;
    {
        std::lock_guard lock(g_lock);
        map = g_map;
    }
    if (!map || !map->Any() || !map->Under(x, y, z))
        return 0;
    // (a bridge is over in a car's length or two, and gives back next to nothing)
    static constexpr float kAlong[] = { -24, -16, -9, -4, 4, 9, 16, 24 };
    int under = 0;
    for (const float a : kAlong)
        under += map->Top(x + ax * a, z + az * a) > y - 3;
    return std::clamp(float(under - 1) / 6, 0.0f, 1.0f);
}
