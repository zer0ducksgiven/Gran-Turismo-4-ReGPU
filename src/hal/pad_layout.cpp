// What the controller's and the wheel's buttons do in a race. GT4 keeps it in each save (its own Controller page); the port
// keeps it in gt4.ini as well, where the launcher sets it, and the two are held the same:
//   pad_layout = forza | shoulder | modern | original | custom | auto, with pad_buttons = "cross:handbrake square:shift_down ..." for custom
//   wheel_buttons = original, or the same kind of list for a wheel (GT4's Driving Force Pro)
// A new career starts with gt4.ini's, a save that loads is given it, and a change on GT4's page goes into gt4.ini
// (src/game/runtime/pad_layout.c calls here). Without a line in gt4.ini the save's own is kept, and written there: as auto
// where the player never chose one, which is Z-tune's modern layout with its feature modern_pad on and GT4's own with it off
// (func_0043B808, func_0043C200). A layout chosen in gt4.ini goes before that feature.
#include "pad_layout.h"
#include "game_abi.h"
#include "../host/log.h"
#include "../host/settings.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cstdlib>
#include <cstring>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace
{
// GT4's controller functions by its numbers (the name table at 0x622E28)
constexpr const char* kFunctions[] = { "steer_left", "steer_right", "shift_down", "shift_up", "accelerate", "brake", "handbrake", "reverse", "nitrous",
    "change_view", "look_back", "look_front", "rear_view", "look_left", "look_right", "best_line", "ghost", "pause" };
constexpr int kNone = -1, kCount = int(std::size(kFunctions));

// A block of a save's options: some bytes for the axes, then one for each button (-1: does nothing)
struct Device
{
    const char* name;
    int axes, buttons;
    const char* names[18];
    signed char original[32];
};
constexpr Device kDevices[2] = {
    { "pad", 12, 16, { "left", "right", "up", "down", "triangle", "circle", "cross", "square", "l1", "r1", "l2", "r2", "l3", "r3", "start", "select" },
        { 0, -1, -1, -1, -1, -1, -1, -1, -1, -1, 3, 4, 0, 1, 16, -1, 7, 6, 4, 5, 10, 8, 2, 3, -1, 15, 17, 9 } },
    { "wheel", 3, 18, { "left", "right", "up", "down", "triangle", "circle", "cross", "square", "l2", "r2", "l3", "r3", "l1", "r1", "start", "select", "stick_up", "stick_down" },
        { 0, 3, 4, 13, 14, 16, 12, 7, 6, -1, -1, 10, 8, -1, 15, 2, 3, 17, 9, 3, 2 } },
};

// The ready-made ones: only what differs from GT4's own
struct Change { const char* button; const char* function; };
struct Preset { const char* name; std::array<Change, 8> changes; };
constexpr Preset kPresets[] = {
    // As in Forza: the triggers are the pedals, X (square) shifts down and B (circle) up
    { "forza", { { { "r2", "accelerate" }, { "l2", "brake" }, { "square", "shift_down" }, { "circle", "shift_up" }, { "cross", "handbrake" } } } },
    // The triggers are the pedals and the shoulder buttons above them shift
    { "shoulder", { { { "r2", "accelerate" }, { "l2", "brake" }, { "l1", "shift_down" }, { "r1", "shift_up" }, { "cross", "handbrake" }, { "circle", "look_back" }, { "square", "nitrous" } } } },
    // Z-tune's modern_pad: the triggers are the pedals, Cross shifts up and Square down
    { "modern", { { { "r2", "accelerate" }, { "l2", "brake" }, { "cross", "shift_up" }, { "square", "shift_down" } } } },
    { "original", {} },
};

using Block = std::array<signed char, 32>;

int FunctionOf(std::string_view name)
{
    for (int i = 0; i < kCount; i++)
        if (name == kFunctions[i])
            return i;
    return kNone;
}
int ButtonOf(const Device& d, std::string_view name)
{
    for (int i = 0; i < d.buttons; i++)
        if (name == d.names[i])
            return i;
    return -1;
}
Block Original(const Device& d)
{
    Block b{};
    memcpy(b.data(), d.original, size_t(d.axes + d.buttons));
    return b;
}
Block Of(const Device& d, const Preset& p)
{
    Block b = Original(d);
    for (const Change& c : p.changes)
        if (c.button)
            b[size_t(d.axes + ButtonOf(d, c.button))] = (signed char)FunctionOf(c.function);
    return b;
}

// "left:steer_left ... " of a block; its axes ("axes:0,-1,...") only when they aren't GT4's
std::string Text(const Device& d, const Block& b)
{
    std::string text;
    for (int i = 0; i < d.buttons; i++)
    {
        const int f = b[size_t(d.axes + i)];
        text += (i ? " " : "") + std::string(d.names[i]) + ":" + (f >= 0 && f < kCount ? kFunctions[f] : "none");
    }
    if (memcmp(b.data(), d.original, size_t(d.axes)))
        for (int i = 0; i < d.axes; i++)
            text += (i ? "," : " axes:") + std::to_string(b[size_t(i)]);
    return text;
}
Block Parsed(const Device& d, const std::string& text) // (a button it leaves out does what GT4 has on it)
{
    Block b = Original(d);
    std::istringstream words(text);
    for (std::string w; words >> w;)
    {
        const auto colon = w.find(':');
        if (colon == std::string::npos)
            continue;
        const std::string name = w.substr(0, colon), value = w.substr(colon + 1);
        if (name == "axes")
        {
            std::istringstream numbers(value);
            std::string n;
            for (int i = 0; i < d.axes && std::getline(numbers, n, ','); i++)
                b[size_t(i)] = (signed char)std::clamp(std::atoi(n.c_str()), -1, 7);
        }
        else if (const int at = ButtonOf(d, name); at >= 0)
            b[size_t(d.axes + at)] = (signed char)FunctionOf(value);
    }
    return b;
}

// gt4.ini's for a device; false: it has none
bool Chosen(int device, Block& b)
{
    const Device& d = kDevices[device];
    const Settings& s = GetSettings();
    const std::string& layout = device ? s.wheelButtons : s.padLayout;
    if (layout.empty() || (!device && layout == "auto"))
        return false;
    if (!device)
        for (const Preset& p : kPresets)
            if (layout == p.name)
                return b = Of(d, p), true;
    if (device && layout == "original")
        return b = Original(d), true;
    const std::string& buttons = device ? s.wheelButtons : s.padButtons;
    if (buttons.empty())
        return false;
    return b = Parsed(d, buttons), true;
}

// The report's bit (hal/iop_pad.cpp) of each controller button, and the one that does each function now
constexpr int kReportBit[16] = { 7, 5, 4, 6, 12, 13, 14, 15, 10, 11, 8, 9, 1, 2, 3, 0 };
std::atomic<signed char> g_bitOf[kCount];
std::atomic<bool> g_bitsKnown{ false };
void NoteBits(const signed char* pad)
{
    for (int f = 0; f < kCount; f++)
    {
        int bit = -1;
        for (int i = 0; i < 16 && bit < 0; i++)
            if (pad[kDevices[0].axes + i] == f)
                bit = kReportBit[i];
        g_bitOf[f].store((signed char)bit, std::memory_order_relaxed);
    }
    g_bitsKnown = true;
}
}

// The controller button that does this function in the race, as the report's bit; -1: none
int PadBitOf(int function)
{
    if (!g_bitsKnown)
        for (int i = 0; i < 16; i++)
            if (kDevices[0].original[kDevices[0].axes + i] == function)
                return kReportBit[i];
    return g_bitsKnown && function >= 0 && function < kCount ? g_bitOf[function].load(std::memory_order_relaxed) : -1;
}

// device 0 the controller, 1 the wheel. gt4.ini's into a save's block: 1, or 0 where gt4.ini has none
extern "C" int GT4_GAME_ABI gt4_layout_take(int device, signed char* block)
{
    Block b{};
    const Device& d = kDevices[device];
    if (!Chosen(device, b))
        return 0;
    static Block said[2]; // (GT4 sets its defaults dozens of times while it starts)
    if (memcmp(block, b.data(), size_t(d.axes + d.buttons)) && said[device] != b)
        said[device] = b, Log("controls: the %s's buttons as in gt4.ini: %s", d.name, Text(d, b).c_str());
    memcpy(block, b.data(), size_t(d.axes + d.buttons));
    return 1;
}

// A save's block into gt4.ini, unless it is there already. own: what the game gives a player who never chose
extern "C" void GT4_GAME_ABI gt4_layout_keep(int device, const signed char* block, int own)
{
    const Device& d = kDevices[device];
    Block now{}, was{};
    memcpy(now.data(), block, size_t(d.axes + d.buttons));
    if (Chosen(device, was) && was == now)
        return;
    std::string name = "custom";
    const std::string text = Text(d, now);
    if (device)
        name = now == Original(d) ? "original" : text;
    else
        for (const Preset& p : kPresets)
            if (Of(d, p) == now)
                name = p.name;
    Settings& s = GetSettings();
    if (!device && own)
        name = "auto";
    if (name == (device ? s.wheelButtons : s.padLayout) && name != "custom")
        return;
    (device ? s.wheelButtons : s.padLayout) = name;
    std::vector<std::pair<std::string, std::string>> want{ { device ? "wheel_buttons" : "pad_layout", name } };
    if (!device && name == "custom")
        s.padButtons = text, want.emplace_back("pad_buttons", text);
    Log("controls: the %s's buttons in the save: %s", d.name, name.c_str());
    SaveSettings(want, "# what the buttons do in a race (the launcher, or the game's own Controller page)");
}

extern "C" void GT4_GAME_ABI gt4_layout_live(const signed char* pad) { NoteBits(pad); }
