// The controller service (dbcman/ds2u on the IOP, libdbc on the EE), natively. For now it only
// lets the EE library start: 0x80001300 function 0x80001363 reports the module version the
// library checks for ((version >> 4) == 0x31); every other call answers success and is logged
// once. A controller in port 0 is fed from the keyboard (KeyboardButtons has the key map).
#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <mutex>
#include <set>
#include <string>
#include <vector>

#include "hal/iop.h"
#include "hal/gs.h"
#include "hal/kernel.h"
#include "hal/memory.h"
#include "host/log.h"
#include "host/presenter.h"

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
uint32_t g_stamp = 0;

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

// GT4_INPUT also takes time:#KEY (a PC key through the key maps below, held like a button): a
// letter or digit, or SPACE ENTER ESC BACK TAB SHIFT CTRL UP DOWN LEFT RIGHT. True if it is held now.
bool ScriptedKey(int vk)
{
    struct Press { double at; int vk; double len; };
    static const std::vector<Press> presses = [] {
        static const struct { const char* name; int vk; } names[] = {
            { "SPACE", VK_SPACE }, { "ENTER", VK_RETURN }, { "ESC", VK_ESCAPE }, { "BACK", VK_BACK }, { "TAB", VK_TAB },
            { "SHIFT", VK_SHIFT }, { "CTRL", VK_CONTROL }, { "UP", VK_UP }, { "DOWN", VK_DOWN }, { "LEFT", VK_LEFT },
            { "RIGHT", VK_RIGHT },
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

// GT4_INPUT also takes time:text=CHARS: types the characters one per 0.15 s from that time, as
// key events with the character as the key id (as a USB keyboard's would be)
extern "C" int gt4_scripted_char()
{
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
    return typed[next++].ch;
}

// The mouse wheel as d-pad taps: each notch presses Up/Down (Left/Right for a horizontal wheel or
// Shift+wheel) for 3 frames and releases it for 3, so the game's menus see one step per notch.
// The menu shows a horizontal list with the focus (src/game/runtime/ui_natives.c reports it every
// frame it draws one): the wheel then steps it left/right. Lapses when no such list is drawn.
std::atomic<double> g_wheelHorizontalAt{ -1.0 };
extern "C" void gt4_mouse_wheel_horizontal(int on)
{
    g_wheelHorizontalAt = on ? ScriptNow() : -1.0;
}

uint16_t WheelButtons()
{
    static int pending[2] = {};   // [0] vertical (+ up), [1] horizontal (+ right)
    static int tapBit = -1;
    static double phaseEnd = 0;   // the press, then the release, end here
    static bool pressing = false;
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

// A Cross tap from the menu pointer's click (src/game/runtime/input_natives.c), held 3 frames.
std::atomic<double> g_crossTapFrom{ -1.0 };

// The race tells each simulation step (RaceBase__updateRace): its mode (0x0CC8: below 2 a race
// being driven, 2-3 a replay), or -1 while it stands still. The driving keys apply while steps of
// a driven race keep coming (one within the last 8 game frames); its pause menu and everything
// else get the menu keys.
std::atomic<double> g_drivenAt{ -1.0 };
extern "C" void gt4_pad_race_step(int mode)
{
    static int last = -2;
    if (mode != last)
    {
        Log("pad: race step mode %d (%s keys)", mode, mode >= 0 && mode < 2 ? "driving" : "menu");
        last = mode;
    }
    if (mode >= 0 && mode < 2)
        g_drivenAt = hal::FrameSeconds();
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
// - Driving (a race running, not paused): W/Up accelerate (Cross), S/Down brake (Square), A/D and
//   Left/Right steer (the left stick, full lock), Space handbrake (Circle), E/Shift shift up (R2),
//   Q/Ctrl shift down (L2), R reverse (Triangle), C look back (L1), V/Tab change view (Select),
//   Esc/P/Pause pause (Start).
// The mouse comes from the window's own messages (Windows scrolls the window under the cursor even
// when it is not focused).
struct Key { int vk; int bit; }; // bit 16: steer left, 17: steer right
const Key kMenuKeys[] = {
    { VK_TAB, 0 }, { 'P', 3 }, { VK_PAUSE, 3 },
    { VK_UP, 4 }, { 'W', 4 }, { VK_RIGHT, 5 }, { 'D', 5 }, { VK_DOWN, 6 }, { 'S', 6 }, { VK_LEFT, 7 }, { 'A', 7 },
    { '1', 8 }, { '2', 9 }, { 'Q', 10 }, { 'E', 11 }, { VK_ESCAPE, 12 }, { VK_BACK, 12 },
    { 'X', 13 }, { VK_SPACE, 14 }, { VK_RETURN, 14 }, { 'F', 15 },
};
const Key kDrivingKeys[] = {
    { 'V', 0 }, { VK_TAB, 0 }, { VK_ESCAPE, 3 }, { 'P', 3 }, { VK_PAUSE, 3 },
    { 'Q', 8 }, { VK_CONTROL, 8 }, { 'E', 9 }, { VK_SHIFT, 9 }, { 'C', 10 }, { 'R', 12 },
    { VK_SPACE, 13 }, { 'W', 14 }, { VK_UP, 14 }, { 'S', 15 }, { VK_DOWN, 15 },
    { 'A', 16 }, { VK_LEFT, 16 }, { 'D', 17 }, { VK_RIGHT, 17 },
};

// The buttons pressed (bits as the report's, set = pressed) and the keyboard's steering (-1, 0, 1).
uint16_t KeyboardButtons(int& steer)
{
    uint16_t pressed = uint16_t(Scripted() | WheelButtons() | BootRaceButtons());
    DWORD pid = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &pid);
    const bool driving = Driving();
    const Key* map = driving ? kDrivingKeys : kMenuKeys;
    const size_t count = driving ? std::size(kDrivingKeys) : std::size(kMenuKeys);
    uint32_t keys = 0;
    const bool focused = pid == GetCurrentProcessId();
    for (size_t k = 0; k < count; k++)
        if ((focused && (GetAsyncKeyState(map[k].vk) & 0x8000)) || ScriptedKey(map[k].vk))
            keys |= 1u << map[k].bit;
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

// Write a fresh report into the socket's newer DMA slot: 2 button bytes and 4 stick bytes, then
// the 5-byte field map (fields 0-15 buttons, 16-19 sticks), and a new stamp.
void WriteReport(uint32_t socket)
{
    if (socket >= 16 || !g_socketBuf[socket])
        return;
    uint8_t* slot = hal::Ptr(g_socketBuf[socket]) + ((g_stamp & 1) ? 0x80 : 0);
    int steer = 0;
    const uint16_t buttons = uint16_t(~KeyboardButtons(steer)); // (the report's bits are set when released)
    uint8_t sticks[4] = { 0x80, 0x80, 0x80, 0x80 }; // right x, right y, left x, left y
    if (steer)
        sticks[2] = steer < 0 ? 0x00 : 0xFF;
    const uint32_t pushes = Scripted() >> 16;
    for (int axis = 0; axis < 4; axis++)
        if (pushes & (1u << (axis * 2)))
            sticks[axis] = 0x00;
        else if (pushes & (2u << (axis * 2)))
            sticks[axis] = 0xFF;
    const uint8_t payload[6] = { uint8_t(buttons), uint8_t(buttons >> 8), sticks[0], sticks[1], sticks[2], sticks[3] };
    // fields 0-15 buttons, 16-19 the analog sticks: mask 0xFFFFF, which the game's input bridge
    // (0x551ED0) identifies as a DualShock
    const uint8_t fields[5] = { 0xFF, 0xFF, 0x0F, 0x00, 0x00 };
    memset(slot, 0, 0x80);
    slot[0] = 1;                  // connected
    slot[2] = sizeof payload;
    slot[3] = sizeof fields;
    const uint32_t status = 1;
    memcpy(slot + 4, &status, 4);
    memcpy(slot + 0x1C, payload, sizeof payload);
    memcpy(slot + 0x1C + sizeof payload, fields, sizeof fields);
    const uint32_t stamp = ++g_stamp;
    memcpy(slot + 0x7C, &stamp, 4);
}

int Main(uint32_t fno, void* send, uint32_t ssize, void* recv, uint32_t rsize)
{
    // send and receive share the RPC buffer: copy the request before the reply clears it
    uint32_t req[0x90 / 4] = {};
    if (send)
        memcpy(req, send, ssize < sizeof req ? ssize : sizeof req);
    const uint32_t* in = send ? req : nullptr;
    Answer(0x80001300, fno, recv, rsize, fno == 0x80001363 ? 0x310u : 1u);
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

namespace hal
{
void PadInit()
{
    RegisterRpcServer(0x80001300, Main);
    RegisterRpcServer(0x8000131C, Ctrl);
    RegisterRpcServer(0x8000131E, Port0);
    RegisterRpcServer(0x8000131F, Port1);
}
}

extern "C" void gt4_pad_tap_cross()
{
    g_crossTapFrom = ScriptNow();
}
