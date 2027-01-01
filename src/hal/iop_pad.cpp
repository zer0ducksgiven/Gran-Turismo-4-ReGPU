// The controller service (dbcman/ds2u on the IOP, libdbc on the EE), natively. For now it only
// lets the EE library start: 0x80001300 function 0x80001363 reports the module version the
// library checks for ((version >> 4) == 0x31); every other call answers success and is logged
// once. A controller in port 0 is fed from the keyboard (KeyboardButtons has the key map) and an
// XInput controller (XInputPad: Xbox-style pads, the PS2 layout position for position) or a
// PlayStation one (host/ps_pad.h).
#include "hal/game_abi.h"
#include <windows.h>
#include <xinput.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <vector>

#include "hal/debug_panel.h"
#include "hal/coop.h"
#include "hal/iop.h"
#include "hal/gs.h"
#include "hal/kernel.h"
#include "hal/memory.h"
#include "hal/spu2.h"
#include "../game/include/run_rules.h"
#include "run_play.h"
#include "chase_camera.h"
#include "cockpit_seat.h"
#include "pad_layout.h"
#include "pause_menu.h"
#include "triple.h"
#include "host/automation.h"
#include "host/livery.h"
#include "host/log.h"
#include "host/pad_latch.h"
#include "host/presenter.h"
#include "host/ps_pad.h"
#include "hal/modules.h"
#include "host/settings.h"

namespace
{
std::mutex g_mutex;
std::set<uint64_t> g_seen;

void Answer(uint32_t sid, uint32_t fno, void* recv, uint32_t rsize, uint32_t value)
{
    {
        std::lock_guard lock(g_mutex);
        if (g_seen.insert((uint64_t(sid) << 32) | fno).second)
            Log("pad: server %08X function %08X (recv %u): answering %u", sid, fno, rsize, value);
    }
    if (recv && rsize)
    {
        memset(recv, 0, rsize);
        if (rsize >= 4)
            memcpy(recv, &value, 4);
    }
}

// sockets handed out by 0x80001301, and the EE connection table registered by 0x80001304 (one int
// per socket, 1 = a controller is there; the IOP keeps it current by DMA)
uint32_t g_nextSocket = 0;
uint32_t g_connTable = 0;
uint32_t g_socketBuf[16] = {};
#if GT4_SPECII
uint32_t g_stamp = 0;
#endif

// The keyboard as a DualShock 2: buttons active-low in the classic order (byte 0: Select, L3, R3,
// Start, Up, Right, Down, Left; byte 1: L2, R2, L1, R1, Triangle, Circle, Cross, Square), sticks
// centred. Only while one of this process's windows has focus.
// GT4_INPUT=time:button,...: presses each button for a quarter second at that many seconds after
// the pad starts, inside the process (a test aid; buttons: select l3 r3 start up right down left
// l2 r2 l1 r1 triangle circle cross square; rx- rx+ ry- ry+ lx- lx+ ly- ly+ push a stick fully that
// way). time:button*secs holds it that long instead. GT4_INPUT_CLOCK=frames counts the times in the
// game's own frames instead of vsyncs, so a host that runs the game below 60 fps (or stalls for a
// screenshot) still lands each press at the same point of play.
double ScriptNow()
{
    static const bool frames = [] { const char* c = getenv("GT4_INPUT_CLOCK"); return c && !strcmp(c, "frames"); }();
    return frames ? hal::FrameSeconds() : hal::GameSeconds(); // game frames (hal/gs.h) or vsyncs (hal/kernel.h)
}

uint32_t Scripted() // bits 0-15 buttons, 16-23 stick pushes
{
    struct Press { double at; int bit; double len; };
    static const std::vector<Press> presses = [] {
        static const char* const names[24] = { "select", "l3", "r3", "start", "up", "right", "down", "left",
                                               "l2", "r2", "l1", "r1", "triangle", "circle", "cross", "square",
                                               "rx-", "rx+", "ry-", "ry+", "lx-", "lx+", "ly-", "ly+" };
        std::vector<Press> v;
        const char* e = getenv("GT4_INPUT");
        for (const char* c = e ? e : ""; *c;)
        {
            const double at = atof(c);
            const char* colon = strchr(c, ':');
            if (!colon)
                break;
            const char* end = strchr(colon, ',');
            std::string name(colon + 1, end ? end : colon + strlen(colon));
            double len = 0.25;
            if (const size_t star = name.find('*'); star != std::string::npos)
            {
                len = atof(name.c_str() + star + 1);
                name.resize(star);
            }
            for (int b = 0; b < 24; b++)
                if (name == names[b])
                    v.push_back({ at, b, len });
            c = end ? end + 1 : "";
        }
        return v;
    }();
    const double now = ScriptNow();
    uint32_t bits = 0;
    for (const Press& p : presses)
        if (now >= p.at && now < p.at + p.len)
        {
            bits |= 1u << p.bit;
            static double logged = -1;
            if (logged != p.at)
            {
                logged = p.at;
                Log("pad: scripted press bit %d at %.2f s", p.bit, now);
            }
        }
    return bits;
}

// GT4_INPUT also takes time:lx=VALUE (rx ry lx ly; VALUE 0-255, 128 centred): holds that stick
// part way, for tests that need a steering angle between centre and full lock (*secs as above)
bool ScriptedStick(int axis, uint8_t& value)
{
    struct Hold { double at; int axis; int value; double len; };
    static const std::vector<Hold> holds = [] {
        static const char* const names[4] = { "rx=", "ry=", "lx=", "ly=" };
        std::vector<Hold> v;
        const char* e = getenv("GT4_INPUT");
        for (const char* c = e ? e : ""; *c;)
        {
            const double at = atof(c);
            const char* colon = strchr(c, ':');
            if (!colon)
                break;
            const char* end = strchr(colon, ',');
            std::string name(colon + 1, end ? end : colon + strlen(colon));
            c = end ? end + 1 : "";
            double len = 0.25;
            if (const size_t star = name.find('*'); star != std::string::npos)
                len = atof(name.c_str() + star + 1), name.resize(star);
            for (int a = 0; a < 4; a++)
                if (!name.compare(0, 3, names[a]))
                    v.push_back({ at, a, std::clamp(int(strtol(name.c_str() + 3, nullptr, 0)), 0, 255), len });
        }
        return v;
    }();
    const double now = ScriptNow();
    for (const Hold& h : holds)
        if (h.axis == axis && now >= h.at && now < h.at + h.len)
            return value = uint8_t(h.value), true;
    return false;
}

// GT4_INPUT also takes time:#KEY (a PC key through the key maps below, held like a button): a
// letter or digit, or SPACE ENTER ESC BACK TAB SHIFT CTRL UP DOWN LEFT RIGHT. True if it is held now.
bool ScriptedKey(int vk)
{
    struct Press { double at; int vk; double len; };
    static const std::vector<Press> presses = [] {
        static const struct { const char* name; int vk; } names[] = {
            { "SPACE", VK_SPACE }, { "ENTER", VK_RETURN }, { "ESC", VK_ESCAPE }, { "BACK", VK_BACK }, { "TAB", VK_TAB },
            { "SHIFT", VK_SHIFT }, { "CTRL", VK_CONTROL }, { "UP", VK_UP }, { "DOWN", VK_DOWN }, { "LEFT", VK_LEFT },
            { "RIGHT", VK_RIGHT }, { "F7", VK_F7 }, { "F4", VK_F4 },
        };
        std::vector<Press> v;
        const char* e = getenv("GT4_INPUT");
        for (const char* c = e ? e : ""; *c;)
        {
            const double at = atof(c);
            const char* colon = strchr(c, ':');
            if (!colon)
                break;
            const char* end = strchr(colon, ',');
            std::string name(colon + 1, end ? end : colon + strlen(colon));
            c = end ? end + 1 : "";
            if (name.empty() || name[0] != '#')
                continue;
            double len = 0.25;
            if (const size_t star = name.find('*'); star != std::string::npos)
            {
                len = atof(name.c_str() + star + 1);
                name.resize(star);
            }
            name.erase(0, 1);
            int vk = 0;
            if (name.size() == 1 && ((name[0] >= 'A' && name[0] <= 'Z') || (name[0] >= '0' && name[0] <= '9')))
                vk = name[0];
            for (const auto& n : names)
                if (name == n.name)
                    vk = n.vk;
            if (vk)
                v.push_back({ at, vk, len });
        }
        return v;
    }();
    if (presses.empty())
        return false;
    const double now = ScriptNow();
    for (const Press& p : presses)
        if (p.vk == vk && now >= p.at && now < p.at + p.len)
            return true;
    return false;
}

// GT4_INPUT also takes time:@X/Y (the mouse moves to X, Y: fractions of the window's client area) and
// time:@click / time:@rclick (a left / right click of 0.1 s there), time:@down / time:@up (the left button, for drags), posted to the game window as its
// Windows mouse messages, so scripted runs drive the mouse as a real one does (hidden windows too).
void ScriptedMouse()
{
    struct Event { double at; UINT msg; float x, y; };
    static std::vector<Event> events = [] {
        std::vector<Event> v;
        const char* e = getenv("GT4_INPUT");
        for (const char* c = e ? e : ""; *c;)
        {
            const double at = atof(c);
            const char* colon = strchr(c, ':');
            if (!colon)
                break;
            const char* end = strchr(colon, ',');
            const std::string item(colon + 1, end ? end : colon + strlen(colon));
            c = end ? end + 1 : "";
            if (item.empty() || item[0] != '@')
                continue;
            if (item == "@down" || item == "@up") // (the left button pressed or let go, for drags)
                v.push_back({ at, UINT(item == "@down" ? WM_LBUTTONDOWN : WM_LBUTTONUP), -1, -1 });
            else if (item == "@click" || item == "@rclick")
            {
                const bool left = item == "@click";
                v.push_back({ at, UINT(left ? WM_LBUTTONDOWN : WM_RBUTTONDOWN), -1, -1 });
                v.push_back({ at + 0.1, UINT(left ? WM_LBUTTONUP : WM_RBUTTONUP), -1, -1 });
            }
            else if (const size_t slash = item.find('/'); slash != std::string::npos)
                v.push_back({ at, UINT(WM_MOUSEMOVE), float(atof(item.c_str() + 1)), float(atof(item.c_str() + slash + 1)) });
        }
        std::stable_sort(v.begin(), v.end(), [](const Event& a, const Event& b) { return a.at < b.at; });
        return v;
    }();
    static size_t next = 0;
    static LPARAM at = 0;
    const HWND window = HWND(PresenterWindow());
    for (; next < events.size() && window && ScriptNow() >= events[next].at; next++)
    {
        const Event& ev = events[next];
        if (ev.msg == WM_MOUSEMOVE)
        {
            RECT r{};
            GetClientRect(window, &r);
            at = MAKELPARAM(int(ev.x * float(r.right) + 0.5f), int(ev.y * float(r.bottom) + 0.5f));
        }
        const WPARAM held = ev.msg == WM_LBUTTONDOWN ? MK_LBUTTON : ev.msg == WM_RBUTTONDOWN ? MK_RBUTTON : 0;
        PostMessageW(window, ev.msg, held, at);
        Log("pad: scripted mouse %s at %.2f s", ev.msg == WM_MOUSEMOVE ? "move" : (held ? "press" : "release"), ScriptNow());
    }
}

// GT4_INPUT also takes time:text=CHARS: types the characters one per 0.15 s from that time, as
// key events with the character as the key id (as a USB keyboard's would be)
extern "C" int GT4_GAME_ABI gt4_scripted_char()
{
    if (const int debugKey = hal::DebugPanelTakeKey())
        return debugKey;
    if (const int autoCh = host::AutomationTakeChar())
        return autoCh;
    struct Typed { double at; int ch; };
    static std::vector<Typed> typed = [] {
        std::vector<Typed> v;
        const char* e = getenv("GT4_INPUT");
        for (const char* c = e ? e : ""; *c;)
        {
            const double at = atof(c);
            const char* colon = strchr(c, ':');
            if (!colon)
                break;
            const char* end = strchr(colon, ',');
            const std::string item(colon + 1, end ? end : colon + strlen(colon));
            if (item.rfind("text=", 0) == 0)
                for (size_t i = 5; i < item.size(); i++)
                    v.push_back({ at + 0.15 * double(i - 5), (unsigned char)item[i] });
            c = end ? end + 1 : "";
        }
        return v;
    }();
    static size_t next = 0;
    if (next >= typed.size())
        return 0;
    if (ScriptNow() < typed[next].at)
        return 0;
    Log("pad: scripted char '%c'", typed[next].ch);
    if (CoopTyping()) // (the lobby's keyboard takes a PC keyboard's letters from the window; | is Enter)
        return CoopChar(typed[next].ch == '|' ? 13u : unsigned(typed[next].ch)), next++, 0;
    return typed[next++].ch;
}

// The mouse wheel as d-pad taps: each notch presses Up/Down (Left/Right for a horizontal wheel or
// Shift+wheel) for 3 frames and releases it for 3, so the game's menus see one step per notch.
// The menu shows a horizontal list with the focus (src/game/runtime/ui_natives.c reports it every
// frame it draws one): the wheel then steps it left/right. Lapses when no such list is drawn.
std::atomic<double> g_wheelHorizontalAt{ -1.0 };
extern "C" void GT4_GAME_ABI gt4_mouse_wheel_horizontal(int on)
{
    g_wheelHorizontalAt = on ? ScriptNow() : -1.0;
}

// The Extended Grid entry list (src/game/runtime/grid_list.c) polls each frame it is shown: the wheel's
// notches scroll it then, not the pointer.
std::atomic<double> g_listAt{ -1.0 };
std::atomic<int> g_listWheel{ 0 };
std::atomic<uint16_t> g_lastPressed{ 0 };
std::atomic<uint8_t> g_lastRightY{ 0x80 }; // the right stick's vertical (0 up, 0xFF down)
std::atomic<bool> g_listOwnsShoulders{ false };
std::atomic<double> g_resultsAt{ -1.0 };
bool ListShown() { const double at = g_listAt; return at >= 0 && ScriptNow() < at + 0.25; }

uint16_t WheelButtons()
{
    static int pending[2] = {};   // [0] vertical (+ up), [1] horizontal (+ right)
    static int tapBit = -1;
    static double phaseEnd = 0;   // the press, then the release, end here
    static bool pressing = false;
    if (livery::EditorOpen()) // (the wheel sizes and turns the livery's decal then: LiveryInput)
        return 0;
    for (int axis = 0; axis < 2; axis++)
        pending[axis] = std::clamp(pending[axis] + PresenterTakeWheel(axis == 1), -8, 8); // a fast spin is not a long scroll
    const double now = ScriptNow();
    if (tapBit >= 0 && now >= phaseEnd)
    {
        if (pressing)
            pressing = false, phaseEnd = now + 3 / 59.94;
        else
            tapBit = -1;
    }
    if (tapBit < 0)
        for (int axis = 0; axis < 2; axis++)
            if (pending[axis])
            {
                const bool positive = pending[axis] > 0;
                pending[axis] += positive ? -1 : 1;
                if (axis == 0 && ListShown())
                {
                    g_listWheel += positive ? -1 : 1; // wheel up: the list up
                    continue;
                }
                const double at = g_wheelHorizontalAt;
                if (axis == 0 && at >= 0 && now < at + 0.25)
                    tapBit = positive ? 7 : 5; // a horizontal list: wheel up = left, down = right
                else
                    tapBit = axis == 0 ? (positive ? 4 : 6) : (positive ? 5 : 7); // up/down, right/left
                pressing = true, phaseEnd = now + 3 / 59.94;
                break;
            }
    return tapBit >= 0 && pressing ? uint16_t(1u << tapBit) : 0;
}

// The entry list's step this frame: -1 up, +1 down, 0 none. L1 / R1 and the right stick up / down
// (each press or push, then every 0.1 s after 0.4 s held) and the wheel's notches.
extern "C" int GT4_GAME_ABI gt4_pad_list_scroll(int keepFocus)
{
    g_listOwnsShoulders = keepFocus != 0;
    const double now = ScriptNow();
    g_listAt = now;
    static uint16_t prev = 0;
    static double nextRepeat = 0;
    uint16_t cur = g_lastPressed & ((1u << 10) | (1u << 11));
    const int ry = g_lastRightY;
    if (ry < 0x40)
        cur |= 1u << 10; // (as L1: up)
    else if (ry > 0xC0)
        cur |= 1u << 11; // (as R1: down)
    int step = 0;
    if (cur != prev)
    {
        if (cur & ~prev)
            step = (cur & ~prev & (1u << 10)) ? -1 : 1, nextRepeat = now + 0.4;
        prev = cur;
    }
    else if (cur && now >= nextRepeat)
        step = (cur & (1u << 10)) ? -1 : 1, nextRepeat = now + 0.1;
    if (!step)
    {
        const int w = g_listWheel.exchange(0);
        step = w < 0 ? -1 : w > 0 ? 1 : 0;
        if (w < -1 || w > 1)
            g_listWheel += w < 0 ? w + 1 : w - 1; // (one row a frame)
    }
    return step;
}

// The same for the Extended Grid's results table after the finish line (src/game/runtime/results_list.c),
// with the car still on the track: the game sees none of those buttons then.
extern "C" int GT4_GAME_ABI gt4_pad_results_scroll(void)
{
    g_resultsAt = ScriptNow();
    return gt4_pad_list_scroll(0);
}

// A Cross tap from the menu pointer's click (src/game/runtime/input_natives.c), held 3 frames.
std::atomic<double> g_crossTapFrom{ -1.0 };

// The race tells each simulation step (RaceBase__updateRace): its mode (0x0CC8: below 2 a race
// being driven, 2-3 a replay), or -1 while it stands still. The driving keys apply while steps of
// a driven race keep coming (one within the last 8 game frames); its pause menu and everything
// else get the menu keys.
std::atomic<double> g_drivenAt{ -1.0 };
std::atomic<double> g_raceStepAt{ -1.0 }; // any race step, replays too (RaceRunning)
std::atomic<double> g_raceSince{ -1.0 };  // when the steps started again after a gap (a race, a resume from pause)
// GT4 takes the report the pad thread has just read once a frame (func_00551ED0's override). When it missed a frame the pad
// thread came round again first, and what was pressed in the report it never took is in the next one too. In a race it is
// the steps that use a report, and a frame can take one and have no step: after a slow frame they catch up two or three at
// once, and the next has none left to do.
std::atomic<bool> g_reportRead{ true }, g_reportStepped{ false };
extern "C" void GT4_GAME_ABI gt4_pad_report_read(void) { g_reportRead = true; }
extern "C" void GT4_GAME_ABI gt4_pad_race_step(int mode)
{
    if (mode >= 0)
    {
        const double now = hal::FrameSeconds(), last = g_raceStepAt;
        if (last < 0 || now >= last + 0.5) // (a pause or a load; heavy races leave gaps of several frames between steps)
            g_raceSince = now;
        g_raceStepAt = now;
    }
    static int last = -2;
    if (mode >= 0)
        PadLog('s', 0, 0);
    if (mode != last)
    {
        Log("pad: race step mode %d (%s keys)", mode, mode >= 0 && mode < 2 ? "driving" : "menu");
        last = mode;
    }
    if (mode >= 0 && mode < 2)
    {
        g_drivenAt = hal::FrameSeconds();
        if (g_reportRead)
            g_reportStepped = true;
    }
    host::AutomationNoteRaceStepMode(mode, mode >= 0 && mode < 2);
}
bool Driving()
{
    // by game frames, not VBLANKs: a slow frame (a high render scale) is no gap in the race
    const double at = g_drivenAt;
    const bool driving = at >= 0 && hal::FrameSeconds() < at + 8 / 59.94;
    static bool was = false;
    if (driving != was)
        Log("pad: %s keys at %.2f s", driving ? "driving" : "menu", ScriptNow()), was = driving;
    return driving;
}

// GT4_BOOT_RACE=1 (or --race on the command line): straight into a race for testing. Cross every
// 3 s from 20 s, the Arcade route of the scripted test runs (title -> Arcade -> World Circuits ->
// Nurburgring and the first car: driving at 50 s), until the race's first driven step; then hands the
// pad back untouched. A card saved in GT Mode skips the title, and the same presses end in a GT Mode
// race instead (port_mc_pc: a City Courses practice at 38 s). tools/race_check.ps1 uses it.
uint16_t BootRaceButtons()
{
    static const bool on = [] {
        const char* e = getenv("GT4_BOOT_RACE");
        const bool b = (e && atoi(e) != 0) || wcsstr(GetCommandLineW(), L" --race") != nullptr;
        if (b)
            Log("pad: boot into a race (GT4_BOOT_RACE / --race)");
        return b;
    }();
    static bool done = false;
    if (!on || done)
        return 0;
    if (g_drivenAt >= 0)
    {
        done = true;
        Log("pad: boot into a race: driving at %.2f s, the pad is yours", ScriptNow());
        return 0;
    }
    const double now = ScriptNow();
    if (now < 20.0)
        return 0;
    const double phase = std::fmod(now - 20.0, 3.0);
    if (phase < 0.25)
        return uint16_t(1u << 14); // Cross
    // Up taps between the first presses: the title's Arcade Mode, the upper of its two entries (a memory
    // card can leave it on GT Mode); several, as the title takes input a moment after it shows
    return now < 30.0 && phase >= 0.6 && std::fmod(phase - 0.6, 0.6) < 0.15 ? uint16_t(1u << 4) : 0;
}

// PC controls, WASD the way PC driving games have it (the keyboard counts only while this
// process's window has focus):
// - Menus: WASD/arrows move, Enter/Space/left click confirm (Cross; where GT4 shows its menu
//   pointer the mouse moves it and left click is its own click), Esc/Backspace/right click go back
//   (Triangle: GT4's menus take Circle as a second confirm), X Circle, F Square, Q/E L1/R1, 1/2
//   L2/R2, P/Pause/middle click Start, Tab Select; the wheel steps through lists.
// - Driving (a race running, not paused): W/Up accelerate, S/Down brake, A/D and Left/Right steer (the
//   left stick, full lock), Space handbrake, E/Shift shift up, Q/Ctrl shift down, R reverse, C look back,
//   V/Tab change view, Esc/P/Pause pause: each presses the controller button that has that function in the
//   player's layout (pad_layout.cpp), or gives the function itself where no button has it.
// The mouse comes from the window's own messages (Windows scrolls the window under the cursor even
// when it is not focused).
struct Key { int vk; int bit; }; // bit 16: steer left, 17: steer right
const Key kMenuKeys[] = {
    { VK_TAB, 0 }, { 'P', 3 }, { VK_PAUSE, 3 },
    { VK_UP, 4 }, { 'W', 4 }, { VK_RIGHT, 5 }, { 'D', 5 }, { VK_DOWN, 6 }, { 'S', 6 }, { VK_LEFT, 7 }, { 'A', 7 },
    { '1', 8 }, { '2', 9 }, { 'Q', 10 }, { 'E', 11 }, { VK_ESCAPE, 12 }, { VK_BACK, 12 },
    { 'X', 13 }, { VK_SPACE, 14 }, { VK_RETURN, 14 }, { 'F', 15 },
};
// The driving keys' functions, by GT4's numbers (pad_layout.cpp)
enum { kSteerLeft, kSteerRight, kShiftDown, kShiftUp, kAccelerate, kBrake, kHandbrake, kReverse, kChangeView = 9, kLookBack, kPause = 17 };
struct DrivingKey { int vk; int function; };
const DrivingKey kDrivingKeys[] = {
    { 'V', kChangeView }, { VK_TAB, kChangeView }, { VK_ESCAPE, kPause }, { 'P', kPause }, { VK_PAUSE, kPause },
    { 'Q', kShiftDown }, { VK_CONTROL, kShiftDown }, { 'E', kShiftUp }, { VK_SHIFT, kShiftUp }, { 'C', kLookBack }, { 'R', kReverse },
    { VK_SPACE, kHandbrake }, { 'W', kAccelerate }, { VK_UP, kAccelerate }, { 'S', kBrake }, { VK_DOWN, kBrake },
    { 'A', kSteerLeft }, { VK_LEFT, kSteerLeft }, { 'D', kSteerRight }, { VK_RIGHT, kSteerRight },
};
std::atomic<uint32_t> g_keyFunctions{ 0 }; // the pressed ones no button has, a bit each
extern "C" uint32_t GT4_GAME_ABI gt4_key_functions(void) { return g_keyFunctions.load(std::memory_order_relaxed); }

// Whether one of this process's windows has focus (the keyboard counts only then, and the controller too with
// gt4.ini's controller_background off)
bool Focused()
{
    DWORD pid = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &pid);
    return pid == GetCurrentProcessId();
}

// The keys as this report has them, taken once for all who ask: held now, or pressed and let go since the last one
// (host/pad_latch.h; the press's message comes to the window whenever it was, Windows' state of a key is that of now)
bool g_keys[256];
bool g_reportUsed = true; // the game has used the last report (ReportUsed)
void TakeKeys()
{
    static KeyLatch latch[256];
    const bool focused = Focused();
    const DWORD now = GetTickCount();
    // all that the port gives a meaning to (kMenuKeys, kDrivingKeys, the look, the restart, the triple screen's page)
    static const uint8_t kKeys[] = { VK_BACK, VK_TAB, VK_RETURN, VK_SHIFT, VK_CONTROL, VK_PAUSE, VK_ESCAPE, VK_SPACE, VK_LEFT, VK_UP, VK_RIGHT, VK_DOWN, VK_F7,
        '1', '2', 'A', 'C', 'D', 'E', 'F', 'G', 'I', 'J', 'K', 'L', 'P', 'Q', 'R', 'S', 'T', 'V', 'W', 'X', 'Z' };
    for (const uint8_t vk : kKeys)
    {
        while (const uint32_t at = PresenterTakeKeyPress(vk)) // (asked always: one from before the window lost the focus is over)
            if (focused)
                latch[vk].Press(at);
        g_keys[vk] = latch[vk].Take(focused && (GetAsyncKeyState(vk) & 0x8000), now, g_reportUsed);
    }
}
bool KeyHeld(int vk) { return g_keys[vk & 255] || ScriptedKey(vk); }

// The buttons pressed (bits as the report's, set = pressed) and the keyboard's steering (-1, 0, 1).
uint16_t KeyboardButtons(int& steer)
{
    ScriptedMouse();
    uint16_t pressed = uint16_t(Scripted() | WheelButtons() | BootRaceButtons());
    const bool driving = Driving();
    uint32_t keys = 0, functions = 0;
    const bool typing = CoopTyping(); // (letters go to the co-op lobby's keyboard)
    const auto down = [&](int vk) {
        if (typing && ((vk >= '0' && vk <= 'Z') || vk == VK_SPACE || vk == VK_BACK || (vk == VK_RETURN && CoopTypedLast())))
            return false;
        return KeyHeld(vk);
    };
    if (!driving)
    {
        for (const Key& k : kMenuKeys)
            if (down(k.vk))
                keys |= 1u << k.bit;
    }
    else
        for (const DrivingKey& k : kDrivingKeys)
            if (down(k.vk))
            {
                if (k.function <= kSteerRight)
                    keys |= 1u << (16 + k.function);
                else if (const int bit = PadBitOf(k.function); bit >= 0)
                    keys |= 1u << bit;
                else
                    functions |= 1u << k.function;
            }
    g_keyFunctions = functions;
    static uint32_t lastKeys = 0;
    if (keys & ~lastKeys)
        PresenterKeyInput(); // keyboard navigation: the menu pointer follows the focus again
    lastKeys = keys;
    steer = ((keys >> 17) & 1) - ((keys >> 16) & 1);
    pressed |= uint16_t(keys);
    if (const double from = g_crossTapFrom; from >= 0 && ScriptNow() < from + 3 / 59.94)
        pressed |= 1u << 14;
    const unsigned mouse = PresenterMouseButtons();
    if ((mouse & 1) && !PresenterGamePointerShown() && PresenterRaceMenuClick())
        pressed |= 1u << 14; // left: Cross (with the menu pointer shown it clicks what is under it)
    if (mouse & 2)
        pressed |= 1u << 12; // right: Triangle (back)
    if (mouse & 4)
        pressed |= 1u << 3;  // middle: Start
    return pressed;
}

// An XInput controller (Xbox and alike) as the DualShock 2, each button where the PS2 pad has it:
// A Cross, B Circle, X Square, Y Triangle (the face buttons by position), LB L1, RB R1, LT L2,
// RT R2 (analog: their pressure as the DualShock 2's pressure-sensitive L2/R2, the button itself
// pressed past a small deadzone), View/Back Select, Menu/Start Start, the stick
// clicks L3/R3, the d-pad, both sticks (analog, a round deadzone: gt4.ini's stick_deadzone_*, else XInput's
// recommended sizes).
// GT4's own controller options then work as on the PS2 (the right stick for throttle/brake, say).
// The first connected controller, in the background too (gt4.ini's controller_background = false: only while the
// game window has focus); never in hidden runs, and
// GT4_XINPUT=0 turns it off (1: in a hidden run too). xinput1_4.dll (Windows 8 and later) or xinput9_1_0.dll, loaded when
// first needed: no import, so a PC without either still starts.
struct XPad
{
    uint16_t buttons = 0;                           // report bits, set = pressed
    uint8_t sticks[4] = { 0x80, 0x80, 0x80, 0x80 }; // right x, right y, left x, left y (0 left/up)
    uint8_t l2 = 0, r2 = 0;                         // the triggers' pressure (0 released, 255 full)
};

// A trigger's pressure: none in a small deadzone at rest (the button is released there), past it
// the rest of the travel over 1-255, full a little before the stop. The game takes the pressures
// linearly (func_0043CF90's override), so the trigger's travel is the throttle's or the brake's.
// gt4.ini's trigger_response (side 0 L2, 1 R2) bends that line: travel^response.
constexpr int kTriggerRest = kPadTriggerRest, kTriggerFull = 250;
uint8_t TriggerPressure(BYTE t, int side)
{
    if (t <= kTriggerRest)
        return 0;
    const double x = std::min(double(t - kTriggerRest) / (kTriggerFull - kTriggerRest), 1.0);
    const double r = std::clamp(double(GetSettings().triggerResponse[side]), 0.5, 3.0);
    return uint8_t(std::clamp(int(std::lround(std::pow(x, r) * 255)), 1, 255));
}

// One stick to the DualShock's bytes: inside a round deadzone centred, past it the rest of the
// travel over the whole range. XInput's y is up-positive, the DualShock's down-positive.
void StickBytes(SHORT x, SHORT y, int deadzone, uint8_t& bx, uint8_t& by)
{
    const double fx = x, fy = -double(y), mag = std::sqrt(fx * fx + fy * fy);
    if (mag <= deadzone)
    {
        bx = by = 0x80;
        return;
    }
    const double scale = std::min((mag - deadzone) / (32767.0 - deadzone), 1.0) / mag;
    const auto byte = [](double v) { return uint8_t(std::clamp(int(std::lround(127.5 + v * 127.5)), 0, 255)); };
    bx = byte(std::clamp(fx * scale, -1.0, 1.0)), by = byte(std::clamp(fy * scale, -1.0, 1.0));
}

// A stick's deadzone: gt4.ini's (% of the travel), or with auto the controller's usual one
int StickDeadzone(float percent, int usual)
{
    return percent < 0.0f ? usual : int(std::lround(percent * 327.67f));
}

XPad FromXInput(const XINPUT_GAMEPAD& g)
{
    static const struct { WORD x; int bit; } kButtons[] = {
        { XINPUT_GAMEPAD_BACK, 0 }, { XINPUT_GAMEPAD_LEFT_THUMB, 1 }, { XINPUT_GAMEPAD_RIGHT_THUMB, 2 }, { XINPUT_GAMEPAD_START, 3 },
        { XINPUT_GAMEPAD_DPAD_UP, 4 }, { XINPUT_GAMEPAD_DPAD_RIGHT, 5 }, { XINPUT_GAMEPAD_DPAD_DOWN, 6 }, { XINPUT_GAMEPAD_DPAD_LEFT, 7 },
        { XINPUT_GAMEPAD_LEFT_SHOULDER, 10 }, { XINPUT_GAMEPAD_RIGHT_SHOULDER, 11 },
        { XINPUT_GAMEPAD_Y, 12 }, { XINPUT_GAMEPAD_B, 13 }, { XINPUT_GAMEPAD_A, 14 }, { XINPUT_GAMEPAD_X, 15 },
    };
    XPad p;
    for (const auto& b : kButtons)
        if (g.wButtons & b.x)
            p.buttons |= uint16_t(1u << b.bit);
    p.l2 = TriggerPressure(g.bLeftTrigger, 0), p.r2 = TriggerPressure(g.bRightTrigger, 1);
    if (p.l2)
        p.buttons |= 1u << 8; // L2
    if (p.r2)
        p.buttons |= 1u << 9; // R2
    StickBytes(g.sThumbRX, g.sThumbRY, StickDeadzone(GetSettings().stickDeadzoneRight, XINPUT_GAMEPAD_RIGHT_THUMB_DEADZONE), p.sticks[0], p.sticks[1]);
    StickBytes(g.sThumbLX, g.sThumbLY, StickDeadzone(GetSettings().stickDeadzoneLeft, XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE), p.sticks[2], p.sticks[3]);
    return p;
}

// XInput's function name (null: no library, or controllers are off: GT4_XINPUT=0, hidden test runs)
FARPROC XInputProc(const char* name)
{
    static const HMODULE lib = []() -> HMODULE {
        const char* e = getenv("GT4_XINPUT");
        if (e ? e[0] == '0' : getenv("GT4_HIDDEN") != nullptr)
            return nullptr;
        for (const wchar_t* dll : { L"xinput1_4.dll", L"xinput9_1_0.dll" })
            if (HMODULE m = LoadLibraryW(dll))
                return m;
        Log("pad: no XInput library; controllers are not read");
        return nullptr;
    }();
    return lib ? GetProcAddress(lib, name) : nullptr;
}

// Read a thousand times a second on a thread of its own: a press between two frames counts (host/pad_latch.h), and the
// game never waits for the driver (empty slots are slow to ask).
std::atomic<int> g_xuser{ -1 }; // the controller slot in use
std::mutex g_xLock;             // the three below
XINPUT_GAMEPAD g_xPad{};
ButtonLatch<WORD> g_xButtons;
TravelLatch g_xTravel[2];
using XGetState = DWORD(WINAPI*)(DWORD, XINPUT_STATE*);

void XInputLoop(XGetState get)
{
    SetThreadDescription(GetCurrentThread(), L"gt4 xinput");
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);
    for (;;)
    {
        XINPUT_STATE st{};
        int user = g_xuser;
        if (user >= 0 && get(DWORD(user), &st) != ERROR_SUCCESS)
        {
            Log("pad: XInput controller %d disconnected", user);
            std::lock_guard lock(g_xLock);
            g_xuser = user = -1, g_xPad = {}, g_xButtons = {}, g_xTravel[0] = g_xTravel[1] = {};
        }
        for (DWORD i = 0; i < XUSER_MAX_COUNT && user < 0; i++)
            if (get(i, &st) == ERROR_SUCCESS)
            {
                user = int(i);
                Log("pad: XInput controller %d connected", user);
            }
        if (user >= 0)
        {
            std::lock_guard lock(g_xLock);
            g_xuser = user, g_xPad = st.Gamepad;
            const uint32_t now = PressClock();
            g_xButtons.Note(st.Gamepad.wButtons, now), g_xTravel[0].Note(st.Gamepad.bLeftTrigger, now), g_xTravel[1].Note(st.Gamepad.bRightTrigger, now);
        }
        Sleep(user >= 0 ? 1 : 2000);
    }
}

// The controller's state now; false when there is none (or it does not count: see above)
bool XInputPad(XPad& out)
{
    static const bool on = [] {
        const XGetState get = reinterpret_cast<XGetState>(XInputProc("XInputGetState"));
        if (get)
            std::thread(XInputLoop, get).detach();
        return get != nullptr;
    }();
    if (!on)
        return false;
    std::lock_guard lock(g_xLock);
    if (g_xuser < 0)
        return false;
    XINPUT_GAMEPAD g = g_xPad;
    const uint32_t now = PressClock();
    g.wButtons = g_xButtons.Take(now, g_reportUsed);
    g.bLeftTrigger = g_xTravel[0].Take(kPadTriggerRest, now, g_reportUsed), g.bRightTrigger = g_xTravel[1].Take(kPadTriggerRest, now, g_reportUsed);
    out = FromXInput(g);
    return true;
}

// A DualShock 4 or DualSense (host/ps_pad.h), each button where the PS2 pad has it, with the triggers as
// above. Its sticks rest closer to their middle than XInput's deadzones allow for: a tenth of the travel.
constexpr int kPsDeadzone = 3277;
bool PsPad(XPad& out)
{
    PsPadInput in;
    if (!PsPadRead(in, g_reportUsed))
        return false;
    XPad p;
    p.buttons = uint16_t(in.buttons & ~0x300);
    p.l2 = TriggerPressure(in.l2, 0), p.r2 = TriggerPressure(in.r2, 1);
    if (p.l2)
        p.buttons |= 1u << 8;
    if (p.r2)
        p.buttons |= 1u << 9;
    const auto axis = [](uint8_t b) { return SHORT((int(b) - 128) * 32767 / (b < 128 ? 128 : 127)); };
    StickBytes(axis(in.rx), SHORT(-axis(in.ry)), StickDeadzone(GetSettings().stickDeadzoneRight, kPsDeadzone), p.sticks[0], p.sticks[1]);
    StickBytes(axis(in.lx), SHORT(-axis(in.ly)), StickDeadzone(GetSettings().stickDeadzoneLeft, kPsDeadzone), p.sticks[2], p.sticks[3]);
    static const bool logged = getenv("GT4_PSPAD_LOG") != nullptr; // test runs
    static uint8_t last[4] = {};
    if (logged && memcmp(last, p.sticks, 4))
    {
        memcpy(last, p.sticks, 4);
        Log("pad: sticks left %d,%d -> %d,%d, right %d,%d -> %d,%d", in.lx, in.ly, p.sticks[2], p.sticks[3], in.rx, in.ry, p.sticks[0], p.sticks[1]);
    }
    static uint8_t lastTriggers[2] = {};
    if (logged && (lastTriggers[0] != in.l2 || lastTriggers[1] != in.r2))
    {
        lastTriggers[0] = in.l2, lastTriggers[1] = in.r2;
        Log("pad: triggers L2 %d -> %d, R2 %d -> %d", in.l2, p.l2, in.r2, p.r2);
    }
    out = p;
    return true;
}

// The controller that counts: the only one there is, else the one last used (the other takes over while
// this one is let go). Never both at once: a program such as Steam or DS4Windows gives a PlayStation
// controller as an XInput one as well.
enum class Source { None, X, Ps };
Source g_source = Source::None;
bool AnyPad(XPad& out)
{
    XPad x, ps;
    const bool hasX = XInputPad(x), hasPs = PsPad(ps);
    const auto used = [](const XPad& p) {
        return p.buttons || std::any_of(std::begin(p.sticks), std::end(p.sticks), [](uint8_t s) { return s < 0x60 || s > 0xA0; });
    };
    if (!hasX || !hasPs)
        g_source = hasX ? Source::X : hasPs ? Source::Ps : Source::None;
    else if (g_source == Source::None)
        g_source = Source::X;
    else if (g_source == Source::X ? !used(x) && used(ps) : !used(ps) && used(x))
        g_source = g_source == Source::X ? Source::Ps : Source::X;
    if (g_source == Source::None)
        return false;
    out = g_source == Source::X ? x : ps;
    return true;
}

// Rumble: the DualShock 2's motors as GT4 sets them (func_0043D520's override, which leaves them off when
// the Options' Vibration is): the small one on or off, the big one 0-255. On the controller the big one
// is the left (low) motor, the small one the right; the big one's values are mostly low (11-37 on grass,
// a DualShock 2 motor barely turns below about 64), so they go through a square root. They stop when
// the game stops setting them (menus that never do), the controller stops counting (see above), or the game ends.
std::atomic<uint32_t> g_rumble{ 0 };   // Vibration on << 16 | small << 8 | big
std::atomic<ULONGLONG> g_rumbleAt{ 0 }; // when it was set
std::atomic<ULONGLONG> g_impactRumbleAt{ 0 }; // a car-damage hit's kick (gt4_impact_rumble)
std::atomic<int> g_impactRumble{ 0 };         // its strength 0-255
std::mutex g_rumbleLock; // the two below
int g_rumbleUser = -1;
XINPUT_VIBRATION g_rumbleWant{};
std::mutex g_rumbleSend;
HANDLE g_rumbleWake = nullptr;
void SendRumble()
{
    using SetState = DWORD(WINAPI*)(DWORD, XINPUT_VIBRATION*);
    static const SetState set = [] { return reinterpret_cast<SetState>(XInputProc("XInputSetState")); }();
    static int lastUser = -1;
    static XINPUT_VIBRATION last{};
    std::lock_guard sending(g_rumbleSend); // (what is wanted is read inside: the last one asked for is the last one sent)
    int user;
    XINPUT_VIBRATION v;
    {
        std::lock_guard lock(g_rumbleLock);
        user = g_rumbleUser, v = g_rumbleWant;
    }
    if (!set || user < 0 || (user == lastUser && !memcmp(&v, &last, sizeof v)))
        return;
    if (set(DWORD(user), &v) == ERROR_SUCCESS)
        lastUser = user, last = v;
}
// The game does not wait for the driver: a thread sends it (now: this one, as the game ends)
void Rumble(int user, WORD left, WORD right, bool now = false)
{
    {
        std::lock_guard lock(g_rumbleLock);
        const XINPUT_VIBRATION v{ left, right };
        if (!now && user == g_rumbleUser && !memcmp(&v, &g_rumbleWant, sizeof v))
            return;
        g_rumbleUser = user, g_rumbleWant = v;
    }
    if (now)
        return SendRumble();
    if (user < 0)
        return;
    if (!g_rumbleWake)
    {
        g_rumbleWake = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        std::thread([] {
            SetThreadDescription(GetCurrentThread(), L"gt4 rumble");
            for (;;)
                WaitForSingleObject(g_rumbleWake, INFINITE), SendRumble();
        }).detach();
    }
    SetEvent(g_rumbleWake);
}

// A DualSense's triggers in a race (gt4_pad_feel): on the triggers GT4's controller set-up gives the brake
// and the throttle, while the car is driven, with GT4's Vibration on and trigger_effects not off.
std::atomic<uint32_t> g_triggerUse{ 0 };                                   // what L2 and R2 do (GT4's function ids): L2 << 8 | R2
std::atomic<float> g_feelSpeed{ 0 }, g_feelAbs{ 0 }, g_feelTraction{ 0 }, g_feelLoose{ 0 }, g_feelSnow{ 0 };
std::atomic<ULONGLONG> g_feelAt{ 0 };
void UpdateTriggers(bool on)
{
    if (!on || !GetSettings().triggerEffects || GetTickCount64() - g_feelAt.load() >= 200)
        return PsPadDriveStop();
    const uint32_t use = g_triggerUse;
    const int l2 = int(use >> 8 & 0xFF), r2 = int(use & 0xFF);
    const auto side = [&](int id) { return l2 == id ? 0 : r2 == id ? 1 : -1; };
    PsPadDrive({ g_feelSpeed, g_feelAbs, g_feelTraction, g_feelLoose, g_feelSnow }, side(5), side(4)); // (ids: func_0043CF90's override)
}
void UpdateRumble(bool padIn)
{
    const uint32_t m = g_rumble.load();
    const bool live = padIn && GetTickCount64() - g_rumbleAt.load() < 200;
    const ULONGLONG kickAge = GetTickCount64() - g_impactRumbleAt.load();
    const bool kick = padIn && kickAge < 250;
    const int kickBig = kick ? int(g_impactRumble.load() * (1.0 - kickAge / 250.0)) : 0;
    const int big = std::max(live ? int(m & 0xFF) : 0, kickBig), small = live ? int(m >> 8 & 0xFF) : (kick && g_impactRumble.load() > 120 ? 1 : 0);
    // a wet or white road under the car (gt4_pad_feel): water hums in the small motor, snow rolls in the big one
    double hum = 0, roll = 0;
    if (live && (m >> 16 & 1) && GetTickCount64() - g_feelAt.load() < 200)
    {
        const double speed = std::clamp(g_feelSpeed * 3.6 / 120.0, 0.0, 1.0), snow = g_feelSnow, wet = std::max(g_feelLoose - snow, 0.0);
        hum = std::round(wet * speed * 0.35 * 32) / 32, roll = std::round(snow * std::sqrt(speed) * 0.35 * 32) / 32; // (in steps: each is a report)
    }
    const double left = std::max(big ? std::sqrt(big / 255.0) : 0.0, roll), right = small ? 0.75 : hum;
    const bool ps = g_source == Source::Ps;
    Rumble(g_xuser, WORD(ps ? 0 : std::lround(65535.0 * left)), WORD(ps ? 0 : std::lround(65535.0 * right)));
    PsPadRumble(uint8_t(ps ? std::lround(255.0 * left) : 0), uint8_t(ps ? std::lround(255.0 * right) : 0));
    UpdateTriggers(live && ps && (m >> 16 & 1));
}
struct RumbleOff
{
    ~RumbleOff() { Rumble(g_xuser, 0, 0, true); }
} g_rumbleOff;

// func_0043CF90's override: whether pressures count linearly over their whole range (1, the
// default: PC triggers) or as on the PS2, full at a fifth to a third of it (GT4_PS2_PRESSURE=1)
extern "C" int GT4_GAME_ABI gt4_pad_pressure_linear(void)
{
    static const int linear = [] {
        const char* e = getenv("GT4_PS2_PRESSURE");
        return e && e[0] == '1' ? 0 : 1;
    }();
    return linear;
}

// The race camera's look (the race override of func_0033EAB8 turns the view with it, as GT3 and
// Forza do): port 0's right stick as the report has it (the controller's, or a scripted push), or
// while driving the keys J/L (left/right) and I/K (ahead/behind). While driving, the right stick
// is then taken off the report, so GT4's right-stick throttle/brake option does not brake when
// you look back; look_camera = false in gt4.ini gives it back to the game.
extern "C" int gt4_look_camera(void); // host/settings.cpp
std::atomic<uint32_t> g_look{ 0 }; // x and y in 1/32767 (int16 each), y towards the player
std::atomic<unsigned> g_lookClicks{ 0 }; // port 0's right stick, clicked in (R3) this many times
extern "C" unsigned gt4_pad_look_clicks(void)
{
    return g_lookClicks.load(std::memory_order_relaxed);
}
void NoteLook(uint8_t rx, uint8_t ry)
{
    const auto axis = [](uint8_t b) { return b == 0x80 ? 0.0 : std::clamp((double(b) - 127.5) / 127.5, -1.0, 1.0); };
    double x = axis(rx), y = axis(ry);
    if (Driving())
    {
        const auto down = [](int vk) { return KeyHeld(vk); };
        const int kx = int(down('L')) - int(down('J')), ky = int(down('K')) - int(down('I'));
        if (kx || ky)
            x = kx, y = ky;
    }
    const auto q = [](double v) { return uint32_t(uint16_t(int16_t(std::lround(v * 32767.0)))); };
    g_look.store(q(x) | (q(y) << 16), std::memory_order_relaxed);
}

// stick_shift: while driving, the right stick up or down is a shift lever, one gear a push (func_0043CF90's
// override gives it as GT4's own shift function, whatever its buttons are set to). The vertical is taken off the
// stick, and the sideways too while shifting, so a push does not turn the view.
std::atomic<int> g_stickShift{ -1 };
extern "C" int GT4_GAME_ABI gt4_stick_shift(void) // GT4's function id: 3 shift up, 2 shift down, -1 none
{
    return g_stickShift.load(std::memory_order_relaxed);
}
void StickShift(uint8_t sticks[4])
{
    static int held = -1;
    if (!GetSettings().stickShift || !Driving())
    {
        g_stickShift = held = -1;
        return;
    }
    const double x = (sticks[0] - 127.5) / 127.5, y = (sticks[1] - 127.5) / 127.5;
    if (held >= 0 ? (held == 3 ? y > -0.4 : y < 0.4) : true)
        held = std::fabs(y) > 0.6 && std::fabs(y) > std::fabs(x) ? (y < 0 ? 3 : 2) : -1;
    if (g_stickShift.exchange(held) != held && held >= 0)
        Log("pad: stick shift %s", held == 3 ? "up" : "down");
    sticks[1] = 0x80;
    if (held >= 0)
        sticks[0] = 0x80;
}

// The look as NoteLook last saw it, -1..1 each (x right, y towards the player)
extern "C" void gt4_pad_look(float* x, float* y)
{
    const uint32_t v = g_look.load(std::memory_order_relaxed);
    *x = float(int16_t(uint16_t(v))) / 32767.0f;
    *y = float(int16_t(uint16_t(v >> 16))) / 32767.0f;
}

// The player's view number while driving (func_0033EAB8's override, once a picture), and when it came
std::atomic<int> g_raceView{ -1 };
std::atomic<uint64_t> g_raceViewAt{ 0 };
extern "C" void GT4_GAME_ABI gt4_race_view(int view)
{
    if (g_raceView.exchange(view) != view)
        Log("pad: race view %d", view);
    g_raceViewAt = GetTickCount64();
}

// The view cycle's trims (gt4.ini race_view_*): while driving, a view switched off gets a Select press
// of its own, short and spaced so the game sees each, until an allowed one is up. GT4's chase view off
// with Ultracam on: Ultracam comes up in its place instead. Nothing when every view is off.
void SkipViews(uint16_t& pressed)
{
    static int pressFor = 0;
    static bool releasing = false; // the player's Select masked for a poll first, so the game sees a new press
    static uint64_t nextAt = 0;
    static int leaving = -1, lastView = -1; // the view the player's last Select press left
    static bool selectWas = false;
    const int view = g_raceView.load();
    if (view != lastView)
        leaving = -1, lastView = view;
    if ((pressed & 1) && !selectWas)
        leaving = view;
    selectWas = pressed & 1;
    if (releasing)
    {
        pressed &= uint16_t(~1u), releasing = false, pressFor = 2;
        return;
    }
    if (pressFor > 0)
    {
        pressed |= 1, pressFor--;
        return;
    }
    const auto& s = GetSettings();
    const uint64_t now = GetTickCount64();
    // a run's race from the car only: the views up the chase camera's way are out, and the bonnet is in whatever is set
    const bool inside = Driving() && hal::RunRule() == RUN_RULE_BONNET;
    if (inside && ChaseActive())
        ChaseLeave();
    const bool allowed[] = { s.raceViews[0], s.raceViews[1] || (inside && !s.raceViews[0]), s.raceViews[2] && !inside };
    const bool chase = s.chase.inCycle && !inside;
    if (!Driving() || ChaseActive() || view < 0 || view > 2 || allowed[view] || now - g_raceViewAt.load() > 300 || view == leaving)
        return;
    if (!allowed[0] && !allowed[1] && !allowed[2] && !chase)
        return;
    if (view == 2 && chase)
    {
        if (ChaseSelectPressed())
            Log("pad: the chase view is off: Ultracam in its place");
        return;
    }
    if (now < nextAt)
        return;
    nextAt = now + 250;
    Log("pad: race view %d is off: on to the next", view);
    pressed &= uint16_t(~1u), releasing = true;
}

// The chase camera (chase_camera.cpp): Select while driving with GT4's chase view up turns it on (the
// game does not see that press); Select in the race pause menu opens its settings page, which then
// takes the pad (the game sees nothing pressed until every button is let go after it shuts).
// True while the report is emptied.
bool ChaseInput(uint16_t& pressed, uint8_t sticks[4])
{
    static bool selectHeld = false, swallowSelect = false, swallowAll = false;
    const bool select = pressed & 1;
    bool empty = false;
    if (ChasePageOpen())
    {
        ChasePageInput(pressed, sticks[2], sticks[3]);
        swallowAll = true, empty = true;
    }
    else if (SeatPageOpen()) // (the cockpit view's: cockpit_seat.h)
    {
        SeatPageInput(pressed, sticks[2], sticks[3]);
        swallowAll = true, empty = true;
    }
    else if (swallowAll)
    {
        if (pressed)
            empty = true;
        else
            swallowAll = false;
    }
    else
    {
        if (select && !selectHeld)
        {
            if (Driving())
                swallowSelect = ChaseSelectPressed();
            else if (PresenterRaceMenuUp() && (SeatViewShown() || !hal::PauseCameraMenuReady())) // (the pause menu has its own page for the chase camera then)
                SeatViewShown() ? SeatPageShow() : ChasePageShow(), swallowAll = true, empty = true;
        }
        if (swallowSelect)
            pressed &= uint16_t(~1u);
    }
    selectHeld = select;
    if (!select)
        swallowSelect = false;
    if (empty)
        pressed = 0, sticks[0] = sticks[1] = sticks[2] = sticks[3] = 0x80;
    return empty;
}

// The triple screen layout's page (triple.h): F7 while triple screen is on opens and shuts it; open, it
// takes the keyboard (arrows / WASD move, Enter / Space pick, F undoes a row, Esc / Backspace shut) and the
// controller, and the game sees nothing pressed (nor after it shuts, until every button is let go).
// True while the report is emptied.
bool TripleInput(uint16_t& pressed, uint8_t sticks[4], uint16_t padButtons)
{
    static bool f7Held = false, swallow = false;
    const auto key = [](int vk) { return KeyHeld(vk); };
    const bool f7 = key(VK_F7);
    if (f7 && !f7Held && TripleOn())
        TriplePageToggle();
    else if (f7 && !f7Held && (MultiviewVr() || VrHudAdjustOpen()))
        VrHudAdjustToggle();
    f7Held = f7;
    bool empty = false;
    if (TriplePageOpen() || VrHudAdjustOpen())
    {
        uint16_t held = padButtons;
        if (key(VK_UP) || key('W'))
            held |= 1u << 4;
        if (key(VK_DOWN) || key('S'))
            held |= 1u << 6;
        if (key(VK_LEFT) || key('A'))
            held |= 1u << 7;
        if (key(VK_RIGHT) || key('D'))
            held |= 1u << 5;
        if (key(VK_RETURN) || key(VK_SPACE))
            held |= 1u << 14;
        if (key('F'))
            held |= 1u << 15;
        if (key(VK_ESCAPE) || key(VK_BACK))
            held |= 1u << 13;
        if (VrHudAdjustOpen())
            VrHudAdjustInput(held, sticks[2], sticks[3]);
        else
            TriplePageInput(held, sticks[2], sticks[3]);
        swallow = empty = true;
    }
    else if (swallow)
    {
        if (pressed)
            empty = true;
        else
            swallow = false;
    }
    if (empty)
        pressed = 0, sticks[0] = sticks[1] = sticks[2] = sticks[3] = 0x80;
    return empty;
}

// The livery editor (host/livery.h): F4 opens and shuts it; open, it takes the keyboard (arrows / WASD, Enter / Space
// pick, Esc shuts), the controller and the mouse (a click puts the decal there, the wheel sizes it, Shift+wheel turns
// it), and the game sees nothing pressed (nor after it shuts, until every button is let go). True while the report
// is emptied.
bool LiveryInput(uint16_t& pressed, uint8_t sticks[4], uint16_t padButtons)
{
    static bool f4Held = false, swallow = false;
    const bool focused = Focused();
    const auto key = [&](int vk) { return (focused && (GetAsyncKeyState(vk) & 0x8000)) || ScriptedKey(vk); };
    const bool f4 = key(VK_F4) && !key(VK_MENU);
    if (f4 && !f4Held)
        livery::EditorToggle();
    f4Held = f4;
    bool empty = false;
    if (livery::EditorOpen())
    {
        uint16_t held = padButtons;
        if (key(VK_UP) || key('W'))
            held |= 1u << 4;
        if (key(VK_DOWN) || key('S'))
            held |= 1u << 6;
        if (key(VK_LEFT) || key('A'))
            held |= 1u << 7;
        if (key(VK_RIGHT) || key('D'))
            held |= 1u << 5;
        if (key(VK_RETURN) || key(VK_SPACE))
            held |= 1u << 14;
        if (key(VK_ESCAPE) || (padButtons & (1u << 13)))
            livery::EditorToggle();
        float u = -1, v = -1; // (the mouse's messages come only to the window it is over: scripted ones, hidden, too)
        if (!PresenterMousePicture(u, v))
            u = v = -1;
        const int wheel = PresenterTakeWheel(false), turn = -PresenterTakeWheel(true);
        livery::EditorInput(held, u, v, PresenterMouseRaw(), turn ? turn : wheel, turn != 0);
        swallow = empty = true;
    }
    else if (swallow)
    {
        if (pressed)
            empty = true;
        else
            swallow = false;
    }
    if (empty)
        pressed = 0, sticks[0] = sticks[1] = sticks[2] = sticks[3] = 0x80;
    return empty;
}

// Rygar Edition: a circuit's trial starts again as a button is held (src/game/runtime/rygar_circuit.c), which the game does
// not see then. rygar_restart_button, rygar_restart_key
std::atomic<bool> g_restartHeld{ false };
std::atomic<double> g_restartAsked{ -1 }; // a trial runs: asked each step of it
extern "C" int GT4_GAME_ABI gt4_rygar_ce_restart(void)
{
    g_restartAsked = hal::FrameSeconds();
    return g_restartHeld.load(std::memory_order_relaxed);
}
void RestartInput(uint16_t& pressed)
{
    static const uint16_t kButtons[] = { 1u << 1, 1u << 2, 1u << 6, 1u << 0 };
    static const int kKeys[] = { VK_BACK, 'T', 'G', 'X', 'F', 'Z' };
    const int button = std::clamp(int(hal::ModuleOptionValue("rygar", "restart_button")), 0, 3), key = std::clamp(int(hal::ModuleOptionValue("rygar", "restart_key")), 0, 5);
    if (const double asked = g_restartAsked; asked < 0 || hal::FrameSeconds() > asked + 8 / 59.94)
    {
        g_restartHeld = false;
        return;
    }
    g_restartHeld = (pressed & kButtons[button]) || KeyHeld(kKeys[key]);
    pressed &= uint16_t(~kButtons[button]);
}

bool ReportUsed()
{
#if GT4_SPECII
    return true; // (the Online beta's own code: not known)
#else
    const bool driving = Driving(), read = g_reportRead.exchange(false), stepped = g_reportStepped.exchange(false);
    return driving ? stepped : read;
#endif
}

// Write a fresh report into the socket's DMA slot: 2 button bytes and 4 stick bytes, then the 5-byte field map (fields 0-15
// buttons, 16-19 sticks), and its stamp.
// The library has two slots, which on a PS2 the IOP fills in turn, each with a new stamp. Each VBLANK it looks for a stamp
// it has not had: if there is one it takes that report as it is, else it asks for one (ReceiveData), which is written here.
// So a report with a new stamp was read twice, the second time a frame old, and the game saw the player's inputs only
// every other frame. With the stamp always the same it asks every time, and each frame has the inputs of that moment.
// Only port 0 has a controller: port 1's report would take the taps that are the player's (host/pad_latch.h).
void WriteReport(uint32_t socket)
{
    if (socket != 0 || !g_socketBuf[socket])
        return;
#if GT4_SPECII
    uint8_t* slot = hal::Ptr(g_socketBuf[socket]) + ((g_stamp & 1) ? 0x80 : 0); // (the Online beta's library is another one)
    const uint32_t stamp = ++g_stamp;
#else
    uint8_t* slot = hal::Ptr(g_socketBuf[socket]);
    constexpr uint32_t stamp = 1;
#endif
    g_reportUsed = ReportUsed();
    TakeKeys();
    int steer = 0;
    uint16_t pressed = KeyboardButtons(steer);
    uint8_t sticks[4] = { 0x80, 0x80, 0x80, 0x80 }; // right x, right y, left x, left y
    // the controller (in the background too, unless controller_background is off): its buttons with the keyboard's, its
    // sticks unless a key or a scripted push says otherwise
    XPad pad;
    const bool padThere = AnyPad(pad); // (asked also when it doesn't count: what was pressed then is not kept for later)
    const bool padIn = padThere && (GetSettings().controllerBackground || Focused() || PsPadTest());
    if (!padIn)
        pad = {};
    if (socket == 0)
        UpdateRumble(padIn);
    if (padIn)
    {
        static uint16_t lastPad = 0;
        if (pad.buttons & ~lastPad)
            PresenterKeyInput(); // (as a key press: the menu pointer follows the focus again)
        lastPad = pad.buttons;
        pressed |= pad.buttons;
        memcpy(sticks, pad.sticks, sizeof sticks);
    }
    if (steer)
        sticks[2] = steer < 0 ? 0x00 : 0xFF;
    const uint32_t pushes = Scripted() >> 16;
    for (int axis = 0; axis < 4; axis++)
        if (pushes & (1u << (axis * 2)))
            sticks[axis] = 0x00;
        else if (pushes & (2u << (axis * 2)))
            sticks[axis] = 0xFF;
        else
            ScriptedStick(axis, sticks[axis]);
    // Live automation pad override (host/automation.h): works unfocused, hidden, or headless.
    uint16_t autoButtons = 0;
    uint8_t autoSticks[4] = { 0x80, 0x80, 0x80, 0x80 };
    uint8_t autoL2 = 0, autoR2 = 0;
    bool autoReplace = false;
    const bool hasAutoPad = (socket == 0) && host::AutomationPadOverride(autoButtons, autoSticks, autoL2, autoR2, autoReplace);
    if (hasAutoPad)
    {
        if (autoReplace)
        {
            pressed = autoButtons;
            memcpy(sticks, autoSticks, 4);
            pad.l2 = autoL2;
            pad.r2 = autoR2;
        }
        else
        {
            pressed |= autoButtons;
            for (int axis = 0; axis < 4; axis++)
                if (autoSticks[axis] != 0x80)
                    sticks[axis] = autoSticks[axis];
            if (autoL2) pad.l2 = autoL2;
            if (autoR2) pad.r2 = autoR2;
        }
    }
    if (socket == 0)
        pressed |= CoopFriendButtons();
    if (socket == 0)
        RestartInput(pressed);
    if (socket == 0 && CoopInput(pressed))
        pressed = 0, sticks[0] = sticks[1] = sticks[2] = sticks[3] = 0x80;
    else if (socket == 0 && LiveryInput(pressed, sticks, padIn ? pad.buttons : 0))
        pad.l2 = pad.r2 = 0;
    else if (socket == 0 && TripleInput(pressed, sticks, padIn ? pad.buttons : 0))
        pad.l2 = pad.r2 = 0;
    else if (socket == 0 && ChaseInput(pressed, sticks))
        pad.l2 = pad.r2 = 0;
    if (socket == 0)
        SkipViews(pressed);
    if (socket == 0)
    {
        g_lastPressed = pressed, g_lastRightY = sticks[1];
        // GT4 also cycles menu icons on L1/R1. Scrolling the qualifying grid must
        // leave the chosen action alone, regardless of how many buttons are shown.
        if (g_listOwnsShoulders && ListShown())
            pressed &= uint16_t(~((1u << 10) | (1u << 11)));
        // the results table scrolls by these: not GT4's look back nor the look camera as well
        if (g_resultsAt >= 0 && ScriptNow() < g_resultsAt + 0.25)
            pressed &= uint16_t(~((1u << 10) | (1u << 11))), sticks[0] = sticks[1] = 0x80;
    }
    if (pressed || std::any_of(sticks, sticks + 4, [](uint8_t s) { return s < 0x60 || s > 0xA0; }))
        GpuWarmTouched();
    const uint16_t buttons = uint16_t(~pressed); // (the report's bits are set when released)
    if (socket == 0)
    {
        static bool r3 = false;
        const bool r3Now = (pressed >> 2) & 1;
        if (r3Now && !r3)
            g_lookClicks.fetch_add(1, std::memory_order_relaxed);
        r3 = r3Now;
        StickShift(sticks);
        NoteLook(sticks[0], sticks[1]);
        if (gt4_look_camera() && Driving())
            sticks[0] = sticks[1] = 0x80; // the look's alone (not GT4's right-stick throttle as well)
    }
    // The DualShock 2's pressure bytes, in its order: Right, Left, Up, Down, Triangle, Circle,
    // Cross, Square, L1, R1, L2, R2 (as the report's bits). A pressed key or button is pressed
    // fully; the controller's triggers give their own pressure unless a key presses them too.
    static const uint8_t kPressureBits[12] = { 5, 7, 4, 6, 12, 13, 14, 15, 10, 11, 8, 9 };
    uint8_t payload[18] = { uint8_t(buttons), uint8_t(buttons >> 8), sticks[0], sticks[1], sticks[2], sticks[3] };
    const uint16_t others = padIn ? uint16_t(pressed & ~pad.buttons) : pressed; // (pressed by something else as well)
    for (int k = 0; k < 12; k++)
    {
        const int bit = kPressureBits[k];
        uint8_t v = (pressed >> bit) & 1 ? 0xFF : 0x00;
        if (hasAutoPad && (bit == 8 || bit == 9) && (bit == 8 ? autoL2 : autoR2))
            v = bit == 8 ? autoL2 : autoR2;
        else if (padIn && !((others >> bit) & 1) && (bit == 8 || bit == 9))
            v = bit == 8 ? pad.l2 : pad.r2;
        payload[6 + k] = v;
    }
    // fields 0-15 buttons, 16-19 the analog sticks, 20-31 the pressures: mask 0xFFFFFFFF, which the
    // game's input bridge (0x551ED0) identifies as a DualShock 2 (pad type 5, the PS2 pad's own
    // pressure mode; 0xFFFFF, a DualShock without pressures, is type 2)
    const uint8_t fields[5] = { 0xFF, 0xFF, 0xFF, 0xFF, 0x00 };
    memset(slot, 0, 0x80);
    slot[0] = 1;                  // connected
    slot[2] = sizeof payload;
    slot[3] = sizeof fields;
    const uint32_t status = 1;
    memcpy(slot + 4, &status, 4);
    memcpy(slot + 0x1C, payload, sizeof payload);
    memcpy(slot + 0x1C + sizeof payload, fields, sizeof fields);
    if (socket == 0)
        PadLog('w', sticks[2], pressed);
    memcpy(slot + 0x7C, &stamp, 4);
}

int Main(uint32_t fno, void* send, uint32_t ssize, void* recv, uint32_t rsize)
{
    // send and receive share the RPC buffer: copy the request before the reply clears it
    uint32_t req[0x90 / 4] = {};
    if (send)
        memcpy(req, send, ssize < sizeof req ? ssize : sizeof req);
    const uint32_t* in = send ? req : nullptr;
#if GT4_SPECII
    constexpr uint32_t kPadVersion = 0x320u; // the Online beta's library (Spec II) wants (version >> 4) == 0x32
#else
    constexpr uint32_t kPadVersion = 0x310u;
#endif
    Answer(0x80001300, fno, recv, rsize, fno == 0x80001363 ? kPadVersion : 1u);
    if (fno == 0x80001304 && in && ssize >= 8)
    {
        g_connTable = in[1];
        Log("pad: connection table at %08X", g_connTable);
    }
    if (fno == 0x80001301 && recv && rsize >= 0x28)
    {
        // CreateSocket: the socket id comes back at +0x24; ports 0 and 1 get sockets 0 and 1
        const uint32_t socket = g_nextSocket++;
        memcpy(static_cast<uint8_t*>(recv) + 0x24, &socket, 4);
        Log("pad: socket %u (buffer %08X)", socket, in && ssize >= 0x2C ? in[0x28 / 4] : 0);
        if (socket < 16 && in)
            g_socketBuf[socket] = in[0x28 / 4];
        if (g_connTable && socket < 16 && socket < 1) // one controller, in port 0
            reinterpret_cast<uint32_t*>(hal::Ptr(g_connTable))[socket] = 1;
        if (socket < 1)
            WriteReport(socket);
    }
    if (fno == 0x8000131A && recv && rsize >= 0x90 && in)
    {
        // ReceiveData {socket, request, count}: answers the connected byte (buf[0] = 1, count 1,
        // result 0) and refreshes the DMA slot the poll reads next
        const uint32_t socket = in[0];
        uint8_t* r = static_cast<uint8_t*>(recv);
        memset(r, 0, 0x90);
        const uint32_t count = 1;
        memcpy(r + 8, &count, 4);
        r[0x0C] = socket < 1 ? 1 : 0;
        WriteReport(socket);
    }
    return 0;
}
int Ctrl(uint32_t fno, void*, uint32_t, void* recv, uint32_t rsize)
{
    Answer(0x8000131C, fno, recv, rsize, 1);
    return 0;
}
int Port0(uint32_t fno, void*, uint32_t, void* recv, uint32_t rsize)
{
    Answer(0x8000131E, fno, recv, rsize, 1);
    return 0;
}
int Port1(uint32_t fno, void*, uint32_t, void* recv, uint32_t rsize)
{
    Answer(0x8000131F, fno, recv, rsize, 1);
    return 0;
}
}

// Driving(), for other threads (the presenter), and quietly
// a race (driven or a replay) has stepped in the last half second of game frames (any thread)
bool RaceRunning()
{
    const double at = g_raceStepAt;
    return at >= 0 && hal::FrameSeconds() < at + 0.5;
}
// seconds of game frames since the race's steps started (or started again after a pause); -1 when none run
double RaceRunningFor() { return RaceRunning() ? hal::FrameSeconds() - g_raceSince : -1.0; }

bool DrivingNow()
{
    const double at = g_drivenAt;
    return at >= 0 && hal::FrameSeconds() < at + 8 / 59.94;
}

// the wheel's keyboard bindings in scripted runs (src/host/wheel.cpp)
bool gt4_scripted_key(int vk) { return ScriptedKey(vk); }

namespace hal
{
void PadInit()
{
    RegisterRpcServer(0x80001300, Main);
    RegisterRpcServer(0x8000131C, Ctrl);
    RegisterRpcServer(0x8000131E, Port0);
    RegisterRpcServer(0x8000131F, Port1);
}

void PadStop()
{
    Rumble(g_xuser, 0, 0, true);
    PsPadStop();
}
}

// GT4's report as a race step reads it (func_0043CF90's override; GT4_PADLOG)
extern "C" int GT4_GAME_ABI gt4_pad_log_on(void) { return PadLogOn(); }
extern "C" void GT4_GAME_ABI gt4_pad_used(int leftX, int pressures) { PadLog('u', leftX, unsigned(pressures)); }

// What a pad's L2 and R2 do in GT4's controller set-up (func_0043CF90's override): 4 accelerate, 5 brake
extern "C" void GT4_GAME_ABI gt4_pad_trigger_use(int l2, int r2) { g_triggerUse = uint32_t((l2 & 0xFF) << 8 | (r2 & 0xFF)); }

// The player's car this simulation step (src/game/runtime/pad_feel.c): m/s, and 0..1 the ABS at work and
// the driven wheels' slip. Both flicker from step to step at the limit, and every start of an effect moves
// the trigger, so the finger gets them eased: the ABS at once, gone in 0.15 s; the slip in over 0.1 s, out
// over 0.25 s, held for 0.3 s once begun. loose, snow: the road (gt4_rygar_weather_loose).
// The road's looseness while a car is driven: a wheel's forces ease with it (host/wheel.cpp)
extern "C" float gt4_pad_loose() { return GetTickCount64() - g_feelAt.load() < 200 ? g_feelLoose.load() : 0.0f; }
extern "C" void GT4_GAME_ABI gt4_pad_feel(float speed, float abs, float traction, float loose, float snow)
{
    constexpr float dt = 1 / 60.0f, kFloor = 0.125f;
    static float a = 0, t = 0, hold = 0;
    if (GetTickCount64() - g_feelAt.load() > 500)
    {
        a = t = hold = 0, g_feelLoose = loose, g_feelSnow = snow; // another race, or back from the pause
        hal::spu2::SetRoom(1); // the menus' MIDI songs have more echo
    }
    a = std::max(std::clamp(abs, 0.0f, 1.0f), a - dt / 0.15f);
    traction = std::clamp(traction, 0.0f, 1.0f);
    t = traction > t ? std::min(traction, t + dt / 0.1f) : std::max(traction, t - dt / 0.25f);
    hold = traction > 0 ? 0.3f : std::max(hold - dt, 0.0f);
    g_feelLoose = g_feelLoose + (loose - g_feelLoose) * 0.1f, g_feelSnow = g_feelSnow + (snow - g_feelSnow) * 0.1f;
    g_feelSpeed = speed, g_feelAbs = std::max(a, 0.0f);
    g_feelTraction = hold > 0 && t >= kFloor / 2 ? std::max(t, kFloor) : t < kFloor ? 0.0f : t;
    g_feelAt = GetTickCount64();
    static const bool logged = getenv("GT4_PSPAD_LOG") != nullptr; // test runs: four times a second
    static unsigned n = 0;
    if (logged && ++n % 15 == 0)
    {
        const PsPadFeel feel{ g_feelSpeed, g_feelAbs, g_feelTraction, g_feelLoose, g_feelSnow };
        const pspad::Effect b = pspad::BrakeEffect(feel), g = pspad::ThrottleEffect(feel);
        Log("pad: feel %.0f km/h, abs %.2f (%.2f), slip %.2f (%.2f), road %.2f snow %.2f, L2 %d R2 %d: brake %d %d %d, throttle %d %d %d", speed * 3.6f, abs, g_feelAbs.load(), traction, g_feelTraction.load(),
            loose, snow, int(g_triggerUse >> 8 & 0xFF), int(g_triggerUse & 0xFF), b[0], b[1], b[2], g[0], g[1], g[2]);
    }
}

// GT4's DualShock 2 motors (func_0043D520): on: the Options' Vibration; small on/off, big 0-255
extern "C" void GT4_GAME_ABI gt4_pad_rumble(int on, int small, int big)
{
    const uint32_t m = uint32_t((on ? 1 : 0) << 16 | (small ? 1 : 0) << 8 | (big & 0xFF));
    static const bool logged = getenv("GT4_RUMBLE_LOG") != nullptr; // test runs: each change
    if (logged && m != g_rumble.load())
        Log("pad: rumble small %d big %d", small ? 1 : 0, big & 0xFF);
    g_rumble = m;
    g_rumbleAt = GetTickCount64();
}

extern "C" void gt4_impact_rumble(float amount)
{
    g_impactRumble = int(std::clamp(amount * 255.0f, 80.0f, 255.0f));
    g_impactRumbleAt = GetTickCount64();
}

extern "C" void GT4_GAME_ABI gt4_pad_tap_cross()
{
    g_crossTapFrom = ScriptNow();
}
