// Z-tune's start question before a time trial or a practice run: Rolling or Standing (docs/SOLO-STARTS.md).
// The menus ask it with GT4's own dialogue (vspec_script.cpp, SoloStart); the answer is kept here until the next one, so a
// restart starts the same way. The game's side: src/game/runtime/solo_start.c.
#include "solo_start.h"

#include "../host/log.h"
#include "../host/settings.h"
#include "game_abi.h"
#include "low_memory.h"
#include "vspec.h"

#include <cstdlib>
#include <cstring>
#include <mutex>

extern "C" int GT4_GAME_ABI gt4_solo_can_roll(const char* course);

namespace
{
std::mutex g_lock;
int g_choice = 0, g_last = 1; // 0 as GT4 has it, 1 rolling, 2 standing; the answer the box is at when it opens
bool g_box = false;           // the box now opening is ours: Back leaves it
}

std::string hal::SoloCommand(const std::string& w)
{
    if (!w.compare(0, 4, "ask|")) // ask|race code|course: the kind of box to open, GT4's 1 (at its first button) or 3 (at its second); "" no question
    {
        const size_t bar = w.find('|', 4);
        const std::string course = bar == std::string::npos ? "" : w.substr(bar + 1);
        const bool can = !course.empty() && gt4_solo_can_roll(GameString(course.c_str()));
        std::lock_guard guard(g_lock);
        g_choice = 0;
        g_box = can;
        Log("solo start: %s on %s: %s", w.substr(4, bar == std::string::npos ? bar : bar - 4).c_str(), course.c_str(), can ? "asked" : "no rolling start here, not asked");
        return !can ? "" : g_last == 2 ? "3" : "1";
    }
    std::lock_guard guard(g_lock);
    if (w == "back") // the box opens: "1" when Back may leave it (GT4 holds a box with buttons of its own names)
    {
        const bool ours = g_box;
        g_box = false;
        return ours ? "1" : "";
    }
    if (w == "1" || w == "0")
    {
        g_choice = g_last = w == "1" ? 1 : 2;
        Log("solo start: %s", w == "1" ? "rolling" : "standing");
    }
    return {};
}

// how a time trial or a practice run starts: 0 as GT4 has it, 1 rolling, 2 standing
extern "C" int GT4_GAME_ABI gt4_solo_start()
{
    if (const char* e = std::getenv("GT4_SOLO_START")) // (test runs)
        return atoi(e);
    if (!hal::VspecFeature("solo_starts"))
        return 0;
    std::lock_guard guard(g_lock);
    return g_choice;
}
