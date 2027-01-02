// The Mac's window, keyboard, mouse, sound and controllers, through SDL3 (docs/MACOS-PLAN.md, phase 5).
//
// - The window: an SDL3 window, its events pumped on the main thread (PresenterPump). Keys go to the Win32
//   stand-in's key table (GetAsyncKeyState, src/platform/macos/win32.cpp) as Windows virtual-key codes, so the
//   pad code (src/hal/iop_pad.cpp) reads the keyboard as it does on Windows. Nothing is drawn yet: the
//   renderer comes in phase 6, so the window shows black.
// - Sound: an SDL3 audio stream pulls the SPU2 mix at 48 kHz, as audio.cpp does WASAPI's buffer. Without a
//   device (GT4_AUDIO=0, hidden runs) the mix runs on the clock: the game reads the voices' envelopes back.
// - Controllers: SDL3 gamepads. Xbox-style pads answer XInputGetState/SetState (iop_pad.cpp asks XInput);
//   the DualShock 4 and DualSense answer PsPadRead (ps_pad.h) as Windows' HID reader does, and the
//   DualSense's adaptive triggers get the same effect blocks (pspad::Build) through SDL_SendGamepadEffect.
#include <SDL3/SDL.h>
#include <CoreVideo/CoreVideo.h>
#include <mach/mach_time.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <thread>
#include <vector>

#include <xinput.h>

#include "hal/coop.h"
#include "hal/game_abi.h"
#include "hal/spu2.h"
#include "host/perf_overlay.h"
#include "host/audio.h"
#include "host/livery.h"
#include "host/log.h"
#include "host/pad_latch.h"
#include "host/presenter.h"
#include "host/ps_pad.h"
#include "host/settings.h"

namespace
{
// ---- controllers --------------------------------------------------------------------------------------------
std::mutex g_padLock; // the open gamepads (opened and closed on the main thread, read from the game's)
std::vector<SDL_Gamepad*> g_pads;
std::atomic<bool> g_padsOn{ false };
// A PlayStation pad's presses between two looks of the game (host/pad_latch.h), noted from SDL's events (g_padLock)
ButtonLatch<uint16_t> g_psButtons;
TravelLatch g_psTravel[2];
uint16_t g_psHeld = 0; // the buttons as the events have them
// the DualShock 2's order: Select, L3, R3, Start, Up, Right, Down, Left, L2, R2, L1, R1, Triangle, Circle, Cross, Square
constexpr SDL_GamepadButton kPsBits[16] = {
    SDL_GAMEPAD_BUTTON_BACK, SDL_GAMEPAD_BUTTON_LEFT_STICK, SDL_GAMEPAD_BUTTON_RIGHT_STICK, SDL_GAMEPAD_BUTTON_START,
    SDL_GAMEPAD_BUTTON_DPAD_UP, SDL_GAMEPAD_BUTTON_DPAD_RIGHT, SDL_GAMEPAD_BUTTON_DPAD_DOWN, SDL_GAMEPAD_BUTTON_DPAD_LEFT,
    SDL_GAMEPAD_BUTTON_INVALID, SDL_GAMEPAD_BUTTON_INVALID, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER,
    SDL_GAMEPAD_BUTTON_NORTH, SDL_GAMEPAD_BUTTON_EAST, SDL_GAMEPAD_BUTTON_SOUTH, SDL_GAMEPAD_BUTTON_WEST,
};
// How long ago an event happened, in milliseconds: it may have waited for the pump
uint32_t EventAge(uint64_t timestamp)
{
    const uint64_t now = SDL_GetTicksNS();
    return now > timestamp ? uint32_t((now - timestamp) / 1000000) : 0;
}

bool IsPlayStation(SDL_Gamepad* g)
{
    const SDL_GamepadType t = SDL_GetGamepadType(g);
    return t == SDL_GAMEPAD_TYPE_PS4 || t == SDL_GAMEPAD_TYPE_PS5;
}

void PadAdded(SDL_JoystickID id)
{
    if (!SDL_IsGamepad(id))
        return;
    SDL_Gamepad* g = SDL_OpenGamepad(id);
    if (!g)
        return;
    std::lock_guard lk(g_padLock);
    g_pads.push_back(g);
    Log("pad: %s connected (%s)", SDL_GetGamepadName(g), IsPlayStation(g) ? "PlayStation" : "XInput-style");
}

void PadRemoved(SDL_JoystickID id)
{
    std::lock_guard lk(g_padLock);
    for (auto it = g_pads.begin(); it != g_pads.end(); ++it)
        if (SDL_GetGamepadID(*it) == id)
        {
            Log("pad: %s disconnected", SDL_GetGamepadName(*it));
            SDL_CloseGamepad(*it);
            g_pads.erase(it);
            g_psButtons = {}, g_psTravel[0] = g_psTravel[1] = {}, g_psHeld = 0;
            return;
        }
}

// The n-th pad of one kind (g_padLock held)
SDL_Gamepad* Pad(bool playStation, int n)
{
    for (SDL_Gamepad* g : g_pads)
        if (IsPlayStation(g) == playStation && n-- == 0)
            return g;
    return nullptr;
}

uint8_t StickByte(int16_t v) { return uint8_t(std::clamp((int(v) + 32768) >> 8, 0, 255)); }
uint8_t TriggerByte(int16_t v) { return uint8_t(std::clamp(int(v) * 255 / 32767, 0, 255)); }

// A button's or a trigger's event of the first PlayStation pad
void NotePs(const SDL_Event& e)
{
    std::lock_guard lk(g_padLock);
    const bool axis = e.type == SDL_EVENT_GAMEPAD_AXIS_MOTION;
    SDL_Gamepad* g = Pad(true, 0);
    if (!g || SDL_GetGamepadID(g) != (axis ? e.gaxis.which : e.gbutton.which))
        return;
    const uint32_t at = PressClock() - EventAge(e.common.timestamp);
    if (axis)
    {
        if (e.gaxis.axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER || e.gaxis.axis == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER)
            g_psTravel[e.gaxis.axis == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER].Note(TriggerByte(e.gaxis.value), at);
        return;
    }
    for (int b = 0; b < 16; b++)
        if (kPsBits[b] != SDL_GAMEPAD_BUTTON_INVALID && kPsBits[b] == SDL_GamepadButton(e.gbutton.button))
            g_psHeld = uint16_t(e.gbutton.down ? g_psHeld | 1u << b : g_psHeld & ~(1u << b));
    g_psButtons.Note(g_psHeld, at);
}

// ---- the DualSense's output (ps_pad.h) ----------------------------------------------------------------------
pspad::Output g_want, g_sent;
bool g_haveSent = false;
uint64_t g_rumbleAt = 0; // when the motors were last set (SDL's rumble runs out after its duration)

// what g_want says, sent if it changed (g_padLock held)
void SendOutput(SDL_Gamepad* g, bool force)
{
    if (!g)
        return;
    const uint64_t now = SDL_GetTicks();
    if (!force && g_haveSent && g_want == g_sent && now - g_rumbleAt < 20000)
        return;
    if (SDL_GetGamepadType(g) == SDL_GAMEPAD_TYPE_PS5)
    {
        // the USB output report without its id: SDL_SendGamepadEffect takes the DualSense's effect block and
        // frames it for USB or Bluetooth itself
        uint8_t report[80]{};
        const size_t n = pspad::Build(pspad::Kind{ true, false, false, false }, g_want, 0, report);
        if (n > 1)
            SDL_SendGamepadEffect(g, report + 1, int(n - 1));
    }
    SDL_RumbleGamepad(g, uint16_t(g_want.big * 257), uint16_t(g_want.small * 257), 30000);
    g_sent = g_want, g_haveSent = true, g_rumbleAt = now;
}

// ---- the window ---------------------------------------------------------------------------------------------
SDL_Window* g_window = nullptr;
std::atomic<int> g_wheelV{ 0 }, g_wheelH{ 0 };
std::atomic<unsigned> g_mouseButtons{ 0 };
std::atomic<float> g_mouseX{ -1.0f }, g_mouseY{ -1.0f }; // the mouse over the window, in its pixels
std::atomic<bool> g_fullscreenWanted{ false }, g_fullscreen{ false };
uint32_t g_width = 640, g_height = 448;

// A key's Windows virtual-key code, by its position on a US keyboard (0: none)
int VirtualKey(SDL_Scancode s)
{
    if (s >= SDL_SCANCODE_A && s <= SDL_SCANCODE_Z)
        return 'A' + (s - SDL_SCANCODE_A);
    if (s >= SDL_SCANCODE_1 && s <= SDL_SCANCODE_9)
        return '1' + (s - SDL_SCANCODE_1);
    if (s >= SDL_SCANCODE_F1 && s <= SDL_SCANCODE_F12)
        return 0x70 + (s - SDL_SCANCODE_F1);
    if (s >= SDL_SCANCODE_KP_1 && s <= SDL_SCANCODE_KP_9)
        return 0x61 + (s - SDL_SCANCODE_KP_1);
    switch (s)
    {
    case SDL_SCANCODE_0: return '0';
    case SDL_SCANCODE_KP_0: return 0x60;
    case SDL_SCANCODE_RETURN: case SDL_SCANCODE_KP_ENTER: return 0x0D;
    case SDL_SCANCODE_ESCAPE: return 0x1B;
    case SDL_SCANCODE_BACKSPACE: return 0x08;
    case SDL_SCANCODE_TAB: return 0x09;
    case SDL_SCANCODE_SPACE: return 0x20;
    case SDL_SCANCODE_LEFT: return 0x25;
    case SDL_SCANCODE_UP: return 0x26;
    case SDL_SCANCODE_RIGHT: return 0x27;
    case SDL_SCANCODE_DOWN: return 0x28;
    case SDL_SCANCODE_PAGEUP: return 0x21;
    case SDL_SCANCODE_PAGEDOWN: return 0x22;
    case SDL_SCANCODE_END: return 0x23;
    case SDL_SCANCODE_HOME: return 0x24;
    case SDL_SCANCODE_INSERT: return 0x2D;
    case SDL_SCANCODE_DELETE: return 0x2E;
    case SDL_SCANCODE_LSHIFT: return 0xA0;
    case SDL_SCANCODE_RSHIFT: return 0xA1;
    case SDL_SCANCODE_LCTRL: return 0xA2;
    case SDL_SCANCODE_RCTRL: return 0xA3;
    case SDL_SCANCODE_LALT: return 0xA4;
    case SDL_SCANCODE_RALT: return 0xA5;
    case SDL_SCANCODE_SEMICOLON: return 0xBA;
    case SDL_SCANCODE_EQUALS: return 0xBB;
    case SDL_SCANCODE_COMMA: return 0xBC;
    case SDL_SCANCODE_MINUS: return 0xBD;
    case SDL_SCANCODE_PERIOD: return 0xBE;
    case SDL_SCANCODE_SLASH: return 0xBF;
    case SDL_SCANCODE_GRAVE: return 0xC0;
    case SDL_SCANCODE_LEFTBRACKET: return 0xDB;
    case SDL_SCANCODE_BACKSLASH: return 0xDC;
    case SDL_SCANCODE_RIGHTBRACKET: return 0xDD;
    case SDL_SCANCODE_APOSTROPHE: return 0xDE;
    default: return 0;
    }
}

std::atomic<uint32_t> g_keyPressed[256][4]{}; // PresenterTakeKeyPress

// at: when it was pressed (GetTickCount's clock), 0 for a repeat or a key let go
void Key(SDL_Scancode s, bool down, uint32_t at)
{
    const int vk = VirtualKey(s);
    if (!vk)
        return;
    if (at)
    {
        const int any = vk == 0xA0 || vk == 0xA1 ? 0x10 : vk == 0xA2 || vk == 0xA3 ? 0x11 : vk == 0xA4 || vk == 0xA5 ? 0x12 : vk;
        for (auto& press : g_keyPressed[any]) // (before the key's state: a look must not see it held first)
            if (uint32_t none = 0; press.compare_exchange_strong(none, at))
                break;
    }
    gt4_mac_key(vk, down);
    // the either-side codes (VK_SHIFT, VK_CONTROL, VK_MENU) follow the sided ones
    const auto both = [](int l, int r, int any) {
        gt4_mac_key(any, (GetAsyncKeyState(l) | GetAsyncKeyState(r)) & 0x8000);
    };
    both(0xA0, 0xA1, 0x10);
    both(0xA2, 0xA3, 0x11);
    both(0xA4, 0xA5, 0x12);
    if (down)
        PresenterKeyInput();
}

void AllKeysUp()
{
    for (int vk = 0; vk < 256; vk++)
        gt4_mac_key(vk, false);
}

// ---- sound --------------------------------------------------------------------------------------------------
std::thread g_audioThread;
std::atomic<bool> g_audioStop{ false };
std::atomic<bool> g_audioReady{ false }; // the device is open (its callback mixes from then on)
SDL_AudioStream* g_stream = nullptr;

struct Wav
{
    FILE* f = nullptr;
    uint32_t bytes = 0;
    std::mutex lock;
    void Open(const char* path)
    {
        if ((f = fopen(path, "wb")))
        {
            uint8_t h[44]{};
            fwrite(h, 1, 44, f);
        }
    }
    void Add(const int16_t* s, uint32_t frames)
    {
        std::lock_guard lk(lock);
        if (f)
            fwrite(s, 4, frames, f), bytes += frames * 4;
    }
    void Close()
    {
        std::lock_guard lk(lock);
        if (!f)
            return;
        struct
        {
            char riff[4]; uint32_t size; char wave[4]; char fmt[4]; uint32_t fmtSize; uint16_t format, channels;
            uint32_t rate, byteRate; uint16_t align, bits; char data[4]; uint32_t dataSize;
        } h{ { 'R', 'I', 'F', 'F' }, 36 + bytes, { 'W', 'A', 'V', 'E' }, { 'f', 'm', 't', ' ' }, 16, 1, 2, 48000, 48000 * 4, 4, 16,
            { 'd', 'a', 't', 'a' }, bytes };
        fseek(f, 0, SEEK_SET);
        fwrite(&h, 1, 44, f);
        fclose(f);
        f = nullptr;
    }
} g_wav;

// SDL asks for more of the stream: mix that much (in 10 ms pieces at most)
void SDLCALL AudioMore(void*, SDL_AudioStream* stream, int additional, int)
{
    // GT4_SDL_PERF=1: the frames mixed a second and the time it took
    static const bool perfOn = getenv("GT4_SDL_PERF") != nullptr;
    static uint64_t mixed = 0, calls = 0, ns = 0;
    static auto since = std::chrono::steady_clock::now();
    const auto t0 = std::chrono::steady_clock::now();
    struct Done { std::chrono::steady_clock::time_point t0; ~Done() {
        if (!perfOn) return;
        const auto now = std::chrono::steady_clock::now();
        ns += uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(now - t0).count()), calls++;
        if (now - since >= std::chrono::seconds(5))
        {
            const double sec = std::chrono::duration<double>(now - since).count();
            Log("sdl perf: audio %.0f frames/s mixed in %.0f calls/s, %.1f%% of a core", mixed / sec, calls / sec, ns / sec / 1e7);
            mixed = calls = ns = 0, since = now;
        } } } done{ t0 };
    mixed += uint64_t(std::max(additional, 0) / 4);
    int16_t buf[480 * 2];
    for (int frames = additional / 4; frames > 0;)
    {
        const uint32_t n = uint32_t(std::min(frames, 480));
        hal::spu2::Mix(buf, n);
        g_wav.Add(buf, n);
        SDL_PutAudioStreamData(stream, buf, int(n * 4));
        frames -= int(n);
    }
}
}

// ---- XInput (src/platform/macos/include/xinput.h): the Xbox-style pads, slot n = the n-th of them ----------
DWORD XInputGetState(DWORD user, XINPUT_STATE* state)
{
    std::lock_guard lk(g_padLock);
    SDL_Gamepad* g = Pad(false, int(user));
    if (!g)
        return ERROR_DEVICE_NOT_CONNECTED;
    static const struct { SDL_GamepadButton b; WORD x; } kMap[] = {
        { SDL_GAMEPAD_BUTTON_DPAD_UP, XINPUT_GAMEPAD_DPAD_UP }, { SDL_GAMEPAD_BUTTON_DPAD_DOWN, XINPUT_GAMEPAD_DPAD_DOWN },
        { SDL_GAMEPAD_BUTTON_DPAD_LEFT, XINPUT_GAMEPAD_DPAD_LEFT }, { SDL_GAMEPAD_BUTTON_DPAD_RIGHT, XINPUT_GAMEPAD_DPAD_RIGHT },
        { SDL_GAMEPAD_BUTTON_START, XINPUT_GAMEPAD_START }, { SDL_GAMEPAD_BUTTON_BACK, XINPUT_GAMEPAD_BACK },
        { SDL_GAMEPAD_BUTTON_LEFT_STICK, XINPUT_GAMEPAD_LEFT_THUMB }, { SDL_GAMEPAD_BUTTON_RIGHT_STICK, XINPUT_GAMEPAD_RIGHT_THUMB },
        { SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, XINPUT_GAMEPAD_LEFT_SHOULDER }, { SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, XINPUT_GAMEPAD_RIGHT_SHOULDER },
        { SDL_GAMEPAD_BUTTON_SOUTH, XINPUT_GAMEPAD_A }, { SDL_GAMEPAD_BUTTON_EAST, XINPUT_GAMEPAD_B },
        { SDL_GAMEPAD_BUTTON_WEST, XINPUT_GAMEPAD_X }, { SDL_GAMEPAD_BUTTON_NORTH, XINPUT_GAMEPAD_Y },
    };
    XINPUT_STATE s{};
    for (const auto& m : kMap)
        if (SDL_GetGamepadButton(g, m.b))
            s.Gamepad.wButtons |= m.x;
    s.Gamepad.bLeftTrigger = TriggerByte(SDL_GetGamepadAxis(g, SDL_GAMEPAD_AXIS_LEFT_TRIGGER));
    s.Gamepad.bRightTrigger = TriggerByte(SDL_GetGamepadAxis(g, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER));
    // XInput's sticks are up-positive; SDL's are down-positive
    const auto up = [](int16_t v) { return int16_t(std::clamp(-int(v), -32768, 32767)); };
    s.Gamepad.sThumbLX = SDL_GetGamepadAxis(g, SDL_GAMEPAD_AXIS_LEFTX);
    s.Gamepad.sThumbLY = up(SDL_GetGamepadAxis(g, SDL_GAMEPAD_AXIS_LEFTY));
    s.Gamepad.sThumbRX = SDL_GetGamepadAxis(g, SDL_GAMEPAD_AXIS_RIGHTX);
    s.Gamepad.sThumbRY = up(SDL_GetGamepadAxis(g, SDL_GAMEPAD_AXIS_RIGHTY));
    static DWORD packet = 0;
    s.dwPacketNumber = ++packet;
    *state = s;
    return 0;
}

DWORD XInputSetState(DWORD user, XINPUT_VIBRATION* v)
{
    std::lock_guard lk(g_padLock);
    SDL_Gamepad* g = Pad(false, int(user));
    if (!g)
        return ERROR_DEVICE_NOT_CONNECTED;
    SDL_RumbleGamepad(g, v->wLeftMotorSpeed, v->wRightMotorSpeed, v->wLeftMotorSpeed || v->wRightMotorSpeed ? 30000 : 0);
    return 0;
}

DWORD XInputGetCapabilities(DWORD user, DWORD, XINPUT_CAPABILITIES* caps)
{
    std::lock_guard lk(g_padLock);
    if (!Pad(false, int(user)))
        return ERROR_DEVICE_NOT_CONNECTED;
    *caps = {};
    caps->Type = 1; // XINPUT_DEVTYPE_GAMEPAD
    return 0;
}

HMODULE gt4_mac_xinput_module();
FARPROC GetProcAddress(HMODULE module, LPCSTR name)
{
    if (module != gt4_mac_xinput_module() || !name)
        return nullptr;
    if (!strcmp(name, "XInputGetState"))
        return reinterpret_cast<FARPROC>(&XInputGetState);
    if (!strcmp(name, "XInputSetState"))
        return reinterpret_cast<FARPROC>(&XInputSetState);
    if (!strcmp(name, "XInputGetCapabilities"))
        return reinterpret_cast<FARPROC>(&XInputGetCapabilities);
    return nullptr;
}

// ---- PlayStation pads (ps_pad.h) ----------------------------------------------------------------------------
bool PsPadTest()
{
    static const bool test = [] { const char* e = getenv("GT4_PSPAD_TEST"); return e && e[0] == '1'; }();
    return test;
}

bool PsPadRead(PsPadInput& in, bool used)
{
    const char* e = getenv("GT4_PSPAD");
    if (!g_padsOn || (e && e[0] == '0'))
        return false;
    std::lock_guard lk(g_padLock);
    SDL_Gamepad* g = Pad(true, 0);
    if (!g)
        return false;
    PsPadInput p;
    const uint32_t now = PressClock();
    p.buttons = g_psButtons.Take(now, used); // (NotePs)
    p.lx = StickByte(SDL_GetGamepadAxis(g, SDL_GAMEPAD_AXIS_LEFTX));
    p.ly = StickByte(SDL_GetGamepadAxis(g, SDL_GAMEPAD_AXIS_LEFTY));
    p.rx = StickByte(SDL_GetGamepadAxis(g, SDL_GAMEPAD_AXIS_RIGHTX));
    p.ry = StickByte(SDL_GetGamepadAxis(g, SDL_GAMEPAD_AXIS_RIGHTY));
    p.l2 = g_psTravel[0].Take(kPadTriggerRest, now, used), p.r2 = g_psTravel[1].Take(kPadTriggerRest, now, used);
    in = p;
    SendOutput(g, false); // (keeps the motors going past SDL's rumble duration)
    return true;
}

void PsPadRumble(uint8_t big, uint8_t small)
{
    std::lock_guard lk(g_padLock);
    g_want.big = big, g_want.small = small;
    SendOutput(Pad(true, 0), false);
}

void PsPadDrive(const PsPadFeel& feel, int brake, int throttle)
{
    std::lock_guard lk(g_padLock);
    const auto effect = [&](int side) {
        return side == brake ? pspad::BrakeEffect(feel) : side == throttle ? pspad::ThrottleEffect(feel) : pspad::Output{}.left;
    };
    const pspad::Output before = g_want;
    g_want.left = effect(0), g_want.right = effect(1);
    static const bool logged = getenv("GT4_PSPAD_LOG") != nullptr; // test runs
    if (logged && !(g_want == before))
        Log("pad: triggers L2 %d (%d %d %d), R2 %d (%d %d %d)", g_want.left[0], g_want.left[1], g_want.left[2], g_want.left[3],
            g_want.right[0], g_want.right[1], g_want.right[2], g_want.right[3]);
    SendOutput(Pad(true, 0), false);
}

void PsPadDriveStop()
{
    std::lock_guard lk(g_padLock);
    g_want.left = g_want.right = pspad::Output{}.left;
    SendOutput(Pad(true, 0), false);
}

void PsPadStop()
{
    std::lock_guard lk(g_padLock);
    g_want = {};
    SendOutput(Pad(true, 0), true);
    for (SDL_Gamepad* g : g_pads)
        SDL_RumbleGamepad(g, 0, 0, 0);
}

// GT4_PADLOG (ps_pad.h)
bool PadLogOn()
{
    static const bool on = getenv("GT4_PADLOG") != nullptr;
    return on;
}

void PadLog(char what, int leftX, unsigned buttons)
{
    if (!PadLogOn())
        return;
    static std::mutex mutex;
    static FILE* const f = fopen(getenv("GT4_PADLOG"), "w");
    const auto now = std::chrono::steady_clock::now().time_since_epoch();
    std::lock_guard lock(mutex);
    if (f)
        fprintf(f, "%lld %c %d %x\n", (long long)std::chrono::duration_cast<std::chrono::microseconds>(now).count(), what, leftX, buttons), fflush(f);
}

// ---- the window (presenter.h) -------------------------------------------------------------------------------
bool PresenterInit()
{
    // GT4_HIDDEN=1 (the launcher's garage picture, tests): a window nobody sees, no Dock icon, and the front app stays in front
    const char* hide = getenv("GT4_HIDDEN");
    const bool hidden = hide && atoi(hide) != 0;
    if (hidden)
        SDL_SetHint(SDL_HINT_MAC_BACKGROUND_APP, "1");
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1"); // (iop_pad.cpp asks controller_background itself)
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD))
    {
        Log("presenter: SDL could not start (%s)", SDL_GetError());
        return false;
    }
    const Settings& s = GetSettings();
    // The settings' size is in the screen's pixels, SDL's in points (half as many each way on a Retina screen); and never
    // larger than the desktop has room for, in the same shape.
    double ww = std::max(s.width, 640u), wh = std::max(s.height, 448u);
    const SDL_DisplayID display = SDL_GetPrimaryDisplay();
    if (const SDL_DisplayMode* mode = SDL_GetDesktopDisplayMode(display); mode && mode->pixel_density > 0)
        ww /= mode->pixel_density, wh /= mode->pixel_density;
    if (SDL_Rect room; !hidden && SDL_GetDisplayUsableBounds(display, &room) && room.w > 0 && room.h > 40)
        if (const double fit = std::min(room.w / ww, (room.h - 32) / wh); fit < 1) // (32: the title bar)
            ww *= fit, wh *= fit;
    g_window = SDL_CreateWindow("Gran Turismo 4", int(ww), int(wh), SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY | (hidden ? SDL_WINDOW_HIDDEN : 0));
    if (!g_window)
    {
        Log("presenter: no window (%s)", SDL_GetError());
        return false;
    }
    if (s.fullscreen && !hidden)
        g_fullscreenWanted = true;
    int w = 0, h = 0;
    SDL_GetWindowSizeInPixels(g_window, &w, &h);
    g_width = uint32_t(w), g_height = uint32_t(h);
    gt4_mac_window_set(reinterpret_cast<HWND>(g_window), true);
    // controllers already plugged in arrive as SDL_EVENT_GAMEPAD_ADDED on the first pump
    g_padsOn = true;
    Log("presenter: SDL %d.%d.%d window %ux%u pixels", SDL_MAJOR_VERSION, SDL_MINOR_VERSION, SDL_MICRO_VERSION, g_width, g_height);
    // the GPU device, the window claimed for it (sdl_presenter.cpp)
    if (!RenderDevice())
        Log("presenter: no GPU device: nothing will be drawn");
    return true;
}

// The Mac's arrow over the game hides once the mouse has rested for 2 s with the game in front, as on Windows
// (presenter.cpp, RestingPointer); it draws nothing here that needs one.
void RestingPointer()
{
    static float restX = -1e9f, restY = 0;
    static uint64_t since = 0;
    static bool hidden = false;
    float x = 0, y = 0;
    SDL_GetGlobalMouseState(&x, &y);
    const uint64_t now = SDL_GetTicks();
    if (std::abs(x - restX) > 3 || std::abs(y - restY) > 3)
        restX = x, restY = y, since = now;
    const bool hide = now - since >= 2000 && (SDL_GetWindowFlags(g_window) & SDL_WINDOW_INPUT_FOCUS);
    if (hide != hidden)
        (hidden = hide) ? SDL_HideCursor() : SDL_ShowCursor();
}

bool PresenterPump()
{
    if (!g_window)
        return true;
    RestingPointer();
    SDL_Event e;
    while (SDL_PollEvent(&e))
        switch (e.type)
        {
        case SDL_EVENT_QUIT:
        case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
            return false;
        case SDL_EVENT_KEY_DOWN:
        case SDL_EVENT_KEY_UP:
        {
            const bool down = e.type == SDL_EVENT_KEY_DOWN;
            // Alt+Enter and Cmd+Ctrl+F: fullscreen on or off (not passed on as keys)
            if (down && !e.key.repeat &&
                ((e.key.scancode == SDL_SCANCODE_RETURN && (e.key.mod & SDL_KMOD_ALT)) ||
                 (e.key.scancode == SDL_SCANCODE_F && (e.key.mod & SDL_KMOD_GUI) && (e.key.mod & SDL_KMOD_CTRL))))
            {
                g_fullscreenWanted = !g_fullscreen;
                break;
            }
            if (down && !e.key.repeat && e.key.scancode == SDL_SCANCODE_F8) // the frame rate overlay (fn+F8 on a Mac keyboard)
                PerfOverlayToggle();
            if (down) // (co-op's lobby takes a typed name or code: coop_lobby.cpp)
            {
                const bool cmd = e.key.mod & SDL_KMOD_GUI;
                const SDL_Keycode c = SDL_GetKeyFromScancode(e.key.scancode, e.key.mod & ~SDL_KMOD_GUI, false);
                if (cmd && e.key.scancode == SDL_SCANCODE_V)
                    CoopChar(22); // (Ctrl+V)
                else if (!cmd && c < 128)
                    CoopChar(unsigned(c));
            }
            Key(e.key.scancode, down, down && !e.key.repeat ? std::max<uint32_t>(GetTickCount() - EventAge(e.key.timestamp), 1) : 0);
            break;
        }
        case SDL_EVENT_WINDOW_FOCUS_GAINED:
            gt4_mac_window_set(reinterpret_cast<HWND>(g_window), true);
            break;
        case SDL_EVENT_WINDOW_FOCUS_LOST:
            gt4_mac_window_set(reinterpret_cast<HWND>(g_window), false);
            AllKeysUp();
            g_mouseButtons = 0;
            break;
        case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
            g_width = uint32_t(e.window.data1), g_height = uint32_t(e.window.data2);
            break;
        case SDL_EVENT_MOUSE_WHEEL:
            g_wheelV += int(std::lround(e.wheel.y)), g_wheelH += int(std::lround(e.wheel.x));
            break;
        case SDL_EVENT_MOUSE_MOTION:
        {
            const float density = SDL_GetWindowPixelDensity(g_window); // (events are in points)
            g_mouseX = e.motion.x * density, g_mouseY = e.motion.y * density;
            break;
        }
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP:
        {
            const unsigned bit = e.button.button == SDL_BUTTON_LEFT ? 1 : e.button.button == SDL_BUTTON_RIGHT ? 2 : e.button.button == SDL_BUTTON_MIDDLE ? 4 : 0;
            if (e.button.down)
                g_mouseButtons |= bit;
            else
                g_mouseButtons &= ~bit;
            break;
        }
        case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
        case SDL_EVENT_GAMEPAD_BUTTON_UP:
        case SDL_EVENT_GAMEPAD_AXIS_MOTION:
            NotePs(e);
            break;
        case SDL_EVENT_GAMEPAD_ADDED:
            PadAdded(e.gdevice.which);
            break;
        case SDL_EVENT_GAMEPAD_REMOVED:
            PadRemoved(e.gdevice.which);
            break;
        default:
            break;
        }
    // GT4_FULLSCREEN_EVERY=s (a test): full screen on or off every s seconds
    if (static const double every = getenv("GT4_FULLSCREEN_EVERY") ? atof(getenv("GT4_FULLSCREEN_EVERY")) : 0.0; every > 0.0)
    {
        static uint64_t last = SDL_GetTicks();
        if (double(SDL_GetTicks() - last) >= every * 1000.0)
            last = SDL_GetTicks(), g_fullscreenWanted = !g_fullscreen;
    }
    if (g_fullscreenWanted != g_fullscreen)
    {
        g_fullscreen = g_fullscreenWanted.load();
        SDL_SetWindowFullscreen(g_window, g_fullscreen);
    }
    return true;
}

void PresenterOutputSize(uint32_t& width, uint32_t& height) { width = g_width, height = g_height; }
void PresenterDrawTestFrame(uint64_t) {}
void PresenterShutdown()
{
    if (g_window)
        SDL_DestroyWindow(g_window), g_window = nullptr;
}
// How many pictures a step may be made (gs.cpp's gt4_hfr_display_cap: 0 is no limit). The player's settings decide, as on
// Windows: races with vsync off run to max_fps, or as fast as they can with no cap; with vsync on, the window's display's
// refresh over 60 (a 120 Hz ProMotion screen: 2) or max_fps, whichever is less. A cap of 60 is one picture a step on the
// screen lock below. macOS shows at most one picture a refresh, so past the refresh the newest is shown
// (docs/MACOS-PLAN.md, "The launcher's cap decides", has each cap measured).
// Menus keep to the refresh with vsync off too: their in-betweens (InBetweenPlan) are budgeted by the CPU's time, not the
// GPU's, and the car select fell to ~13 fps at native scale.
// GT4_MAC_UNCAPPED=1: menus too have no limit with vsync off; =0: races as well keep to the refresh.
bool RaceRunning(); // (hal/iop_pad.cpp)
unsigned PresenterPicturesPerFrame()
{
    static const int forced = getenv("GT4_MAC_UNCAPPED") ? atoi(getenv("GT4_MAC_UNCAPPED")) : -1;
    if (!g_window || (SDL_GetWindowFlags(g_window) & (SDL_WINDOW_MINIMIZED | SDL_WINDOW_HIDDEN)))
        return 0;
    const auto& s = GetSettings();
    const unsigned capped = s.maxFps ? std::max(1u, s.maxFps / 60u) : 0; // (144: 2; the uncapped loop itself spaces pictures 1/144 s apart)
    if (!s.vsync && (forced == 1 || (forced != 0 && RaceRunning())))
        return capped;
    float hz = 60.0f;
    if (const SDL_DisplayMode* m = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(g_window)); m && m->refresh_rate > 1.0f)
        hz = m->refresh_rate;
    const unsigned shown = std::max(1u, unsigned(hz / 59.94f + 0.05f));
    return capped ? std::min(shown, capped) : shown;
}
// (PresenterGpuBusy, PresenterGpuPending, PresenterGpuBound: sdl_presenter.cpp)

// Just-in-time pacing (GT4_MAC_JIT, on by default; =0: off). The game's VBLANK clock ran free at 59.94 Hz against the
// screen's 60, at whatever phase it started: a frame finished anywhere in the refresh, so with vsync off 7-9% of
// refreshes showed a frame twice or skipped one, and with vsync on pictures queued two deep (~85 ms pad to screen).
// The clock is now nudged (at most 0.5 ms a VBLANK) to fall just after each of the screen's refreshes
// (GT4_MAC_JIT_AT ms after it, default 0.5), so a frame closed there has the refresh to be drawn and is shown at the
// next. With vsync on, a lasting wait for a window drawable (a queue in front of the screen) is drained by holding the
// clock back one refresh, a little at a time. The screen's refresh times come from a CVDisplayLink.
namespace screen_lock
{
std::atomic<int64_t> g_vsyncNs{ 0 }, g_periodNs{ 0 };
CVDisplayLinkRef g_link = nullptr;
int64_t SteadyNs() { return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
CVReturn OnRefresh(CVDisplayLinkRef, const CVTimeStamp* inNow, const CVTimeStamp*, CVOptionFlags, CVOptionFlags*, void*)
{
    static mach_timebase_info_data_t tb = [] { mach_timebase_info_data_t t{}; mach_timebase_info(&t); return t; }();
    const uint64_t m = mach_absolute_time();
    const int64_t age = int64_t(m) - int64_t(inNow->hostTime); // (ticks since that refresh; may be < 0)
    g_vsyncNs.store(SteadyNs() - age * int64_t(tb.numer) / int64_t(tb.denom), std::memory_order_release);
    if (inNow->videoRefreshPeriod > 0 && inNow->videoTimeScale > 0)
        g_periodNs.store(int64_t(1e9 * double(inNow->videoRefreshPeriod) / double(inNow->videoTimeScale)), std::memory_order_relaxed);
    return kCVReturnSuccess;
}
void Start()
{
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
    CVDisplayLinkRef link = nullptr;
    if (CVDisplayLinkCreateWithActiveCGDisplays(&link) != kCVReturnSuccess || !link)
        return;
    CVDisplayLinkSetCurrentCGDisplay(link, CGMainDisplayID());
    CVDisplayLinkSetOutputCallback(link, OnRefresh, nullptr);
    if (CVDisplayLinkStart(link) != kCVReturnSuccess)
    {
        CVDisplayLinkRelease(link);
        return;
    }
    g_link = link;
    Log("screen lock: VBLANKs follow the screen's refresh");
#pragma clang diagnostic pop
}
} // namespace screen_lock

bool ScreenLockOn()
{
    static const bool on = !(getenv("GT4_MAC_JIT") && atoi(getenv("GT4_MAC_JIT")) == 0);
    return on;
}
double RecentReadyLagMs(); // (sdl_presenter.cpp)
int64_t PresenterClockNudgeNs(int64_t vblankDueNs)
{
    using namespace screen_lock;
    if (!ScreenLockOn())
        return 0;
    static int tries = 0; // (no active display while it sleeps: try again every 2 s)
    if (!g_link && tries++ % 120 == 0)
        Start();
    const int64_t at = g_vsyncNs.load(std::memory_order_acquire), period = g_periodNs.load(std::memory_order_relaxed);
    if (!at || period < 4'000'000 || period > 40'000'000 || SteadyNs() - at > 200'000'000)
        return 0; // (no refreshes: hidden, asleep)
    // the game's 16.683 ms must be a whole number of the screen's refreshes (60, 120 Hz; not 50, 75 or 144)
    const double ratio = 16'683'350.0 / double(period);
    if (std::fabs(ratio - std::round(ratio)) > 0.02)
        return 0;
    // Where in the refresh: a picture is ready (the GPU done with it) some ms after its VBLANK (RecentReadyLagMs: ~13
    // at scale 2), and the screen takes it at the next refresh. Placed so it is ready mid-refresh, a few ms early or
    // late still lands in the same refresh: measured at Laguna (vsync off), a VBLANK 6-9 ms before the refresh showed
    // 0.4-0.6% of refreshes repeated or skipped against 9.5% unlocked, and 9-13% with the VBLANK just after it or
    // 12 ms before. GT4_MAC_JIT_AT=ms: a fixed point instead (ms after the refresh).
    static const char* fixedAt = getenv("GT4_MAC_JIT_AT");
    // The screen takes a picture ~2.5 ms before its refresh (compositing): best measured with the VBLANK 7.5-9 ms
    // before the refresh and pictures ready ~14.5 ms after their VBLANK, i.e. ready ~6 ms after a refresh.
    const double ready = std::clamp(RecentReadyLagMs() > 0.0 ? RecentReadyLagMs() : 13.0, 2.0, 3.0 * double(period) / 1e6);
    // (vsync on: the ready time includes the wait for a free drawable, a refresh; the vsync-off point holds there too)
    const int64_t lead = fixedAt ? int64_t(atof(fixedAt) * 1e6) : GetSettings().vsync ? -8'000'000 : int64_t((double(period) / 1e6 / 2.0 - ready - 2.5) * 1e6);
    int64_t e = (vblankDueNs - (at + lead)) % period;
    if (e < 0)
        e += period;
    if (e >= period / 2)
        e -= period; // (>0: this VBLANK came late: the next should come sooner, the clock goes ahead)
    int64_t nudge = std::clamp<int64_t>(e * 15 / 100, -500'000, 500'000);
    {
        static int n = 0;
        static int64_t worst = 0;
        worst = std::max<int64_t>(worst, std::llabs(e));
        if (getenv("GT4_MAC_JIT_LOG") && ++n % 300 == 0)
            Log("screen lock: lead %.2f ms, ready %.2f ms, error now %.2f ms, worst %.2f ms (5 s)", double(lead) / 1e6, RecentReadyLagMs(), double(e) / 1e6, double(worst) / 1e6), worst = 0;
    }
    // vsync on: pictures that stay late (1 s with the GPU done over two refreshes and 3 ms after their VBLANK) wait in a
    // queue in front of the screen; hold the clock back a refresh, 0.5 ms a VBLANK, and the screen shows one picture
    // twice (once). GT4_MAC_JIT_DRAIN=0: never.
    static int64_t holdLeft = 0;
    static int calm = 0, waited = 0;
    static unsigned drains = 0;
    if (GetSettings().vsync && !(getenv("GT4_MAC_JIT_DRAIN") && atoi(getenv("GT4_MAC_JIT_DRAIN")) == 0))
    {
        const bool locked = std::llabs(e) < 5'000'000; // (the lock wanders ~±4 ms)
        // (no queue: ready ~20-27 ms, as the picture waits a refresh for the drawable shown before it; one queued: 50+)
        waited = RecentReadyLagMs() > 2.0 * double(period) / 1e6 + 3.0 ? waited + (locked ? 1 : 0) : 0;
        if (holdLeft == 0 && calm <= 0 && waited > 60)
        {
            holdLeft = period, waited = 0, calm = 120;
            if (++drains <= 10)
                Log("screen lock: pictures queued in front of the screen (ready %.1f ms after their VBLANK): held back a refresh (%u)", RecentReadyLagMs(), drains);
        }
        calm--;
    }
    if (holdLeft > 0)
    {
        // (the lock rests meanwhile: it pulled the clock straight back, and the queue never shrank; a whole refresh
        // later the phase is where it was)
        const int64_t h = std::min<int64_t>(holdLeft, 500'000);
        holdLeft -= h, nudge = -h;
    }
    return nudge;
}
int PresenterTakeWheel(bool horizontal) { return (horizontal ? g_wheelH : g_wheelV).exchange(0); }
void* PresenterWindow() { return g_window; }
bool PresenterIsFullscreen() { return g_fullscreen; }
bool FullscreenOrGoing() { return g_fullscreen || g_fullscreenWanted; } // (the drawables: d3d12_sdl.cpp)
void PresenterSetFullscreen(bool on) { g_fullscreenWanted = on; }
extern "C" void GT4_GAME_ABI gt4_quit_game() // the title menu's Quit: as the window's close button (from the game's thread)
{
    SDL_Event e{};
    e.type = SDL_EVENT_QUIT;
    SDL_PushEvent(&e);
}
bool PresenterMouseAt(float& x, float& y) { return x = y = 0, false; } // (the mouse does not drive the menus here)
unsigned PresenterMouseRaw() { return g_mouseButtons; }
unsigned PresenterMouseButtons() { return livery::EditorOpen() ? 0u : g_mouseButtons.load(); } // (the livery editor has the mouse)
bool PresenterMousePicture(float& u, float& v)
{
    const uint32_t width = g_width, height = g_height;
    if (!width || !height)
        return false;
    uint32_t x, y, w, h;
    GetSettings().PictureRect(width, height, x, y, w, h);
    if (!w || !h)
        return false;
    u = (g_mouseX - float(x)) / float(w), v = (g_mouseY - float(y)) / float(h);
    return true;
}
uint32_t PresenterTakeKeyPress(int vk)
{
    for (auto& press : g_keyPressed[vk & 255])
        if (press.load(std::memory_order_relaxed))
            return press.exchange(0);
    return 0;
}
PresenterPerf PresenterGetPerf()
{
    PresenterPerf p;
    p.width = g_width, p.height = g_height;
    return p;
}

// ---- sound (audio.h) ----------------------------------------------------------------------------------------
void AudioStart()
{
    const char* off = getenv("GT4_AUDIO");
    if (const char* wavPath = getenv("GT4_AUDIO_WAV"))
        g_wav.Open(wavPath);
    const bool device = !(off && off[0] == '0') && !getenv("GT4_HIDDEN");
    // The mix runs on the clock from the start: the game reads the voices' envelopes back (SDDRV frees a voice
    // when its ENVX falls to 0), so it must never stop. The device opens on its own thread (Core Audio can take
    // a long while to answer, and the window's events must go on meanwhile); once it is ready the clocked loop
    // stops and the device's callback mixes instead, so the two never mix at once.
    g_audioThread = std::thread([device] {
        std::thread opener;
        if (device)
            opener = std::thread([] {
                const uint64_t t0 = SDL_GetTicks();
                if (!SDL_InitSubSystem(SDL_INIT_AUDIO))
                {
                    Log("audio: SDL audio could not start (%s)", SDL_GetError());
                    return;
                }
                // GT4_AUDIO_DEVICE=name: the first output whose name holds that text, else the system's default (a
                // virtual device can hang in Core Audio: a screen-sharing app's, with nobody connected, never answers)
                SDL_AudioDeviceID id = SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK;
                if (const char* want = getenv("GT4_AUDIO_DEVICE"))
                {
                    int n = 0;
                    SDL_AudioDeviceID* list = SDL_GetAudioPlaybackDevices(&n);
                    for (int i = 0; list && i < n && id == SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK; i++)
                        if (const char* name = SDL_GetAudioDeviceName(list[i]); name && strstr(name, want))
                            id = list[i], Log("audio: output %s (GT4_AUDIO_DEVICE)", name);
                    SDL_free(list);
                }
                const SDL_AudioSpec spec{ SDL_AUDIO_S16LE, 2, 48000 };
                g_stream = SDL_OpenAudioDeviceStream(id, &spec, AudioMore, nullptr);
                if (!g_stream)
                {
                    Log("audio: no output device (%s)", SDL_GetError());
                    return;
                }
                Log("audio: SDL %s 48 kHz stereo (opened in %llu ms)", SDL_GetCurrentAudioDriver(), (unsigned long long)(SDL_GetTicks() - t0));
                g_audioReady = true;
            });
        std::vector<int16_t> buf(480 * 2);
        auto next = std::chrono::steady_clock::now();
        const auto warnAt = next + std::chrono::seconds(5);
        bool warned = false;
        while (!g_audioStop && !g_audioReady)
        {
            if (device && !warned && next >= warnAt)
                warned = true, Log("audio: the output device has not answered in 5 s; silent until it does (GT4_AUDIO_DEVICE picks another)");
            next += std::chrono::milliseconds(10);
            hal::spu2::Mix(buf.data(), 480);
            g_wav.Add(buf.data(), 480);
            std::this_thread::sleep_until(next);
        }
        if (!g_audioReady)
        {
            if (opener.joinable())
                opener.detach(); // (stopping while Core Audio still has not answered: leave it be)
            return;
        }
        opener.join();
        if (!g_audioStop)
            SDL_ResumeAudioStreamDevice(g_stream);
    });
}

void AudioStop()
{
    g_audioStop = true;
    if (g_audioThread.joinable())
        g_audioThread.join();
    if (g_audioReady && g_stream)
        SDL_DestroyAudioStream(g_stream), g_stream = nullptr;
    g_wav.Close();
    if (const char* dump = getenv("GT4_SPU_DUMP"))
    {
        std::vector<uint8_t> ram(2u << 20);
        hal::spu2::ReadRam(0, ram.data(), uint32_t(ram.size()));
        if (FILE* f = fopen(dump, "wb"))
            fwrite(ram.data(), 1, ram.size(), f), fclose(f);
    }
}
