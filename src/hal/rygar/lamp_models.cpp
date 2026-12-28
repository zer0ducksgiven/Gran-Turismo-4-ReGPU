// The lamps with a body (lamp_models.h), put into a course that is in memory: its table of shapes names ours in the place of its own.
#include "hal/rygar/lamp_models.h"

#include <chrono>
#include <memory>
#include <string>

#include "hal/disc_volume.h"
#include "hal/dmac.h"
#include "hal/game_abi.h"
#include "hal/low_memory.h"
#include "hal/memory.h"
#include "hal/rygar/features.h"
#include "hal/rygar/weather.h"
#include "host/log.h"

namespace
{
using namespace hal;
struct Course
{
    rygar::LampModels models;
    uint32_t packets = 0; // where a display list finds them
    std::vector<uint8_t*> ours; // a shape's head each, in memory the game reaches
};
std::map<std::string, std::shared_ptr<Course>> g_courses; // (the game's thread alone; one that was made stays: its packets do)
std::shared_ptr<const Course> g_course;
bool g_wanted = false;

template <class T> T& At(uint32_t address) { return *reinterpret_cast<T*>(Ptr(address)); }
}

const hal::rygar::LampModels* hal::rygar::LampsWithBody() { return g_course && g_wanted ? &g_course->models : nullptr; }

// A scene on a course is set up
extern "C" void GT4_GAME_ABI gt4_rygar_lamps_course(const char* name)
{
    const std::string course = name ? name : "";
    g_wanted = ModuleFeatureOn(rygar::kId, "lamps_3d");
    g_course = nullptr;
    if (std::none_of(std::begin(rygar::kFlatLampCourses), std::end(rygar::kFlatLampCourses), [&](const char* c) { return course.find(c) != std::string::npos; }))
        return;
    const auto [it, fresh] = g_courses.try_emplace(course);
    if (fresh && g_wanted)
    {
        const auto from = std::chrono::steady_clock::now();
        auto made = std::make_shared<Course>();
        made->models = rygar::MakeLampModels(DiscVolumeFile(("crs/" + course).c_str()));
        rygar::LampModels& m = made->models;
        made->packets = m.packets.empty() ? 0 : DmacHostBlock(m.packets.data(), uint32_t(m.packets.size()));
        for (const rygar::LampModels::Shape& s : m.shapes)
            made->ours.push_back(made->packets ? static_cast<uint8_t*>(LowAlloc(16 + s.parts.size() * 8)) : nullptr);
        if (!made->packets || std::count(made->ours.begin(), made->ours.end(), nullptr))
            m = {};
        Log("rygar: %d lamps of %s are models: %zu shapes, %zu bytes (%.0f ms)", m.lamps, course.c_str(), m.shapes.size(), m.packets.size(), std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - from).count());
        it->second = made;
    }
    else if (fresh)
        g_courses.erase(it);
    if (const auto known = g_courses.find(course); known != g_courses.end())
        g_course = known->second;
}

// Before each picture. scene: the course's light, a part of its file as it lies in memory
extern "C" void GT4_GAME_ABI gt4_rygar_lamps_place(const void* scene)
{
    if (!g_course || !scene || g_course->models.shapes.empty())
        return;
    const rygar::LampModels& m = g_course->models;
    const uint32_t set = GuestAddr(scene) - m.scene + 0x100;
    if (memcmp(Ptr(set), "MDLS", 4)) // (another course's)
        return;
    const uint32_t table = At<uint32_t>(set + 0x3C), count = At<uint16_t>(set + 0x18);
    const auto entry = [&](size_t i) -> uint32_t& { return At<uint32_t>(table + m.shapes[i].number * 4); };
    if (!table || m.shapes.back().number >= count || (entry(0) == GuestAddr(g_course->ours[0])) == g_wanted)
        return;
    static std::vector<uint32_t> own; // the course's own shapes
    if (!g_wanted)
    {
        for (size_t i = 0; i < m.shapes.size() && i < own.size(); i++)
            if (entry(i) == GuestAddr(g_course->ours[i]))
                entry(i) = own[i];
        Log("rygar: the course has its own lamps again");
        return;
    }
    for (size_t i = 0; i < m.shapes.size(); i++)
        if (m.shapes[i].number >= count || !entry(i) || memcmp(Ptr(entry(i)) + 4, m.shapes[i].was.data() + 4, 12)) // (GT4 has a link of its own in the first word)
            return;
    own.clear();
    for (size_t i = 0; i < m.shapes.size(); i++)
    {
        const rygar::LampModels::Shape& s = m.shapes[i];
        const uint8_t* const was = Ptr(entry(i));
        own.push_back(entry(i));
        uint8_t* const to = g_course->ours[i];
        memcpy(to, was, 16);
        const uint16_t head[3] = { uint16_t(s.parts.size()), s.corners, s.triangles };
        memcpy(to + 10, head, sizeof head);
        for (size_t k = 0; k < s.parts.size(); k++)
        {
            const rygar::LampModels::Part& p = s.parts[k];
            struct
            {
                uint32_t at;
                uint16_t qwords, texture;
            } item{ g_course->packets + p.from, p.qwords, p.texture };
            if (p.old >= 0)
                memcpy(&item, was + 16 + p.old * 8, 8);
            memcpy(to + 16 + k * 8, &item, 8);
        }
        entry(i) = GuestAddr(to);
    }
    Log("rygar: %d lamps of the course are models now", m.lamps);
}
