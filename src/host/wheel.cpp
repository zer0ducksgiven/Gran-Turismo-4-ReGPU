// A steering wheel on the PC through DirectInput 8 (see wheel.h and docs/WHEELS.md). Every wheel maker's
// PC driver (Logitech, Thrustmaster, Fanatec, Simagic, Moza, Simucube, ...) presents its wheel this way,
// with force feedback through the HID PID effects; Wine and Proton do too.
//
// A thread opens the wheel named by gt4.ini (wheel = auto: the first DirectInput lists as a driving
// device), polls it about 500 times a second and keeps the latest sample for the game's reads
// (src/hal/iop_lgdev.cpp, the virtual Driving Force Pro). GT4's force effects (liblgdev descriptors:
// a constant force, a damper and a centring spring) are mapped onto DirectInput effects of the same
// kinds and applied on this thread, so the game never waits for the wheel's driver.
//
// GT4_WHEEL_FAKE = "t:steer,throttle,brake;..." scripts a wheel instead (from t seconds after the first
// read; steer -1..1, pedals 0..1) and logs the effects GT4 sends, for tests without one (GT4_WHEEL_TRACE=1:
// every update).
#define DIRECTINPUT_VERSION 0x0800
#include <windows.h>
#include <dinput.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "host/log.h"
#include "host/presenter.h"
#include "host/settings.h"
#include "host/wheel.h"

namespace
{
// liblgdev effect types (the first byte of a descriptor), as GT4 creates them
constexpr int kConstant = 0, kSpring = 7, kDamper = 0x10;
constexpr int kMaxEffects = 32;

struct Effect
{
    bool used = false;
    int type = -1;
    int32_t w[15] = {}; // the descriptor's words: [0] type, [1] duration, [2] delay, [3..8] parameters
    bool dirty = false, run = false;
    // the log: what GT4 sends (first updates, then a summary of the range)
    uint32_t updates = 0;
    int32_t lo[6] = {}, hi[6] = {};
    std::chrono::steady_clock::time_point summarised{};
};

struct Axis
{
    int offset = -1; // into DIJOYSTATE2
    int sign = 0;    // +1 / -1: the way pressed; 0: away from the rest
    bool rested = false;
    int32_t rest = 0;
};

struct Fake
{
    double t;
    float steer, throttle, brake;
};

struct Wheel
{
    std::mutex lock;
    bool started = false, present = false, fake = false;
    std::vector<Fake> script;
    std::chrono::steady_clock::time_point fakeStart{};
    bool fakeStarted = false;
    WheelInput latest;
    Effect effects[kMaxEffects];
    // DirectInput (the wheel thread's)
    IDirectInput8W* di = nullptr;
    IDirectInputDevice8W* dev = nullptr;
    bool ffb = false, acquired = false;
    Axis steer, throttle, brake, clutch;
    // the wheel thread's own: the DirectInput effect behind each of GT4's
    struct Fx
    {
        IDirectInputEffect* di = nullptr;
        int type = -1;
        bool running = false;
    } fx[kMaxEffects];
    std::string name;
    uint16_t vid = 0;
} g;

int AxisOffset(const std::string& name)
{
    if (name == "x") return DIJOFS_X;
    if (name == "y") return DIJOFS_Y;
    if (name == "z") return DIJOFS_Z;
    if (name == "rx") return DIJOFS_RX;
    if (name == "ry") return DIJOFS_RY;
    if (name == "rz") return DIJOFS_RZ;
    if (name == "s0") return DIJOFS_SLIDER(0);
    if (name == "s1") return DIJOFS_SLIDER(1);
    return -1;
}

Axis ParseAxis(std::string spec, const char* fallback)
{
    std::transform(spec.begin(), spec.end(), spec.begin(), [](unsigned char c) { return char(std::tolower(c)); });
    if (spec.empty())
        spec = fallback;
    Axis a;
    if (!spec.empty() && (spec[0] == '+' || spec[0] == '-'))
        a.sign = spec[0] == '+' ? 1 : -1, spec.erase(0, 1);
    a.offset = AxisOffset(spec);
    if (a.offset < 0 && !spec.empty() && spec != "none")
        Log("wheel: unknown axis '%s' (x y z rx ry rz s0 s1)", spec.c_str());
    return a;
}

int32_t AxisValue(const DIJOYSTATE2& s, const Axis& a)
{
    return a.offset < 0 ? 0 : *reinterpret_cast<const LONG*>(reinterpret_cast<const uint8_t*>(&s) + a.offset);
}

// a pedal 0..65535 pressed: from where it rested at the first sample towards the far end, or the way
// its sign says
uint16_t Pedal(const DIJOYSTATE2& s, Axis& a)
{
    if (a.offset < 0)
        return 0;
    const int32_t v = AxisValue(s, a);
    if (!a.rested)
        a.rest = v, a.rested = true;
    float f;
    if (a.sign)
        f = (float(v) * a.sign + 32768.0f) / 65535.0f;
    else
    {
        const bool down = a.rest > 0; // resting high: pressing lowers it
        const float from = float(a.rest), to = down ? -32768.0f : 32767.0f;
        f = std::fabs(to - from) < 1.0f ? 0.0f : (float(v) - from) / (to - from);
    }
    return uint16_t(std::clamp(f, 0.0f, 1.0f) * 65535.0f + 0.5f);
}

BOOL CALLBACK OnDevice(LPCDIDEVICEINSTANCEW inst, void* ctx)
{
    static_cast<std::vector<DIDEVICEINSTANCEW>*>(ctx)->push_back(*inst);
    return DIENUM_CONTINUE;
}

std::string Narrow(const wchar_t* w)
{
    char buf[260];
    const int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, buf, sizeof buf, nullptr, nullptr);
    return n > 0 ? std::string(buf, size_t(n - 1)) : std::string();
}

std::vector<DIDEVICEINSTANCEW> Enumerate(IDirectInput8W* di, DWORD flags)
{
    std::vector<DIDEVICEINSTANCEW> list;
    di->EnumDevices(DI8DEVCLASS_GAMECTRL, OnDevice, &list, DIEDFL_ATTACHEDONLY | flags);
    return list;
}

bool IsXInput(const DIDEVICEINSTANCEW& d) { return LOWORD(d.guidProduct.Data1) == 0x045E; } // Microsoft's pads

// the wheel gt4.ini names: auto = the first driving device, else the first one with force feedback
bool Open()
{
    const WheelSettings& ws = GetSettings().wheel;
    std::string want = ws.device;
    std::transform(want.begin(), want.end(), want.begin(), [](unsigned char c) { return char(std::tolower(c)); });
    if (want == "off" || want == "none")
        return false;
    if (FAILED(DirectInput8Create(GetModuleHandleW(nullptr), DIRECTINPUT_VERSION, IID_IDirectInput8W, reinterpret_cast<void**>(&g.di), nullptr)))
    {
        Log("wheel: DirectInput is not available");
        return false;
    }
    const auto all = Enumerate(g.di, 0), withFfb = Enumerate(g.di, DIEDFL_FORCEFEEDBACK);
    auto hasFfb = [&](const DIDEVICEINSTANCEW& d) {
        return std::any_of(withFfb.begin(), withFfb.end(), [&](const DIDEVICEINSTANCEW& f) { return f.guidInstance == d.guidInstance; });
    };
    const DIDEVICEINSTANCEW* pick = nullptr;
    for (const auto& d : all)
    {
        const bool driving = GET_DIDEVICE_TYPE(d.dwDevType) == DI8DEVTYPE_DRIVING;
        Log("wheel: found '%s' (%04X:%04X)%s%s", Narrow(d.tszProductName).c_str(), LOWORD(d.guidProduct.Data1), HIWORD(d.guidProduct.Data1), driving ? ", a wheel" : "",
            hasFfb(d) ? ", force feedback" : "");
        std::string name = Narrow(d.tszProductName);
        std::transform(name.begin(), name.end(), name.begin(), [](unsigned char c) { return char(std::tolower(c)); });
        if (pick)
            continue;
        if (want == "auto" ? driving : name.find(want) != std::string::npos)
            pick = &d;
    }
    if (!pick && want == "auto")
        for (const auto& d : all)
            if (hasFfb(d) && !IsXInput(d))
            {
                pick = &d;
                break;
            }
    if (!pick)
    {
        Log(want == "auto" ? "wheel: no wheel connected" : "wheel: no device matches wheel = %s", ws.device.c_str());
        return false;
    }
    if (FAILED(g.di->CreateDevice(pick->guidInstance, &g.dev, nullptr)) || FAILED(g.dev->SetDataFormat(&c_dfDIJoystick2)))
    {
        Log("wheel: could not open '%s'", Narrow(pick->tszProductName).c_str());
        return false;
    }
    g.name = Narrow(pick->tszProductName);
    g.vid = LOWORD(pick->guidProduct.Data1);
    g.ffb = hasFfb(*pick);
    // every axis -32768..32767, no driver deadzone
    DIPROPRANGE range{ { sizeof(DIPROPRANGE), sizeof(DIPROPHEADER), 0, DIPH_DEVICE }, -32768, 32767 };
    g.dev->SetProperty(DIPROP_RANGE, &range.diph);
    DIPROPDWORD dz{ { sizeof(DIPROPDWORD), sizeof(DIPROPHEADER), 0, DIPH_DEVICE }, 0 };
    g.dev->SetProperty(DIPROP_DEADZONE, &dz.diph);
    g.steer = ParseAxis(ws.steer, "x");
    g.throttle = ParseAxis(ws.throttle, "y");
    g.brake = ParseAxis(ws.brake, "rz");
    g.clutch = ParseAxis(ws.clutch, "s0");
    Log("wheel: using '%s'%s, rotation %.0f, force feedback gain %.0f %% (spring %.0f, damper %.0f, constant %.0f)", g.name.c_str(), g.ffb ? " with force feedback" : "", ws.rotation,
        ws.gain, ws.spring, ws.damper, ws.constant);
    return true;
}

// exclusive (force feedback needs it) and in the background, once the game window exists
bool Acquire()
{
    if (g.acquired)
        return true;
    static bool levelSet = false;
    if (!levelSet)
    {
        HWND hwnd = static_cast<HWND>(PresenterWindow());
        if (!hwnd)
            return false;
        if (FAILED(g.dev->SetCooperativeLevel(hwnd, (g.ffb ? DISCL_EXCLUSIVE : DISCL_NONEXCLUSIVE) | DISCL_BACKGROUND)))
            g.dev->SetCooperativeLevel(hwnd, DISCL_NONEXCLUSIVE | DISCL_BACKGROUND), g.ffb = false;
        levelSet = true;
        if (g.ffb)
        {
            DIPROPDWORD off{ { sizeof(DIPROPDWORD), sizeof(DIPROPHEADER), 0, DIPH_DEVICE }, DIPROPAUTOCENTER_OFF }; // GT4 centres it itself
            g.dev->SetProperty(DIPROP_AUTOCENTER, &off.diph);
            DIPROPDWORD gain{ { sizeof(DIPROPDWORD), sizeof(DIPROPHEADER), 0, DIPH_DEVICE }, DWORD(GetSettings().wheel.gain * 100.0f) };
            g.dev->SetProperty(DIPROP_FFGAIN, &gain.diph);
        }
    }
    if (FAILED(g.dev->Acquire()))
        return false;
    g.acquired = true;
    // effects do not survive losing the device: send them again
    for (Wheel::Fx& f : g.fx)
        if (f.di)
        {
            f.di->Download();
            if (f.running)
                f.di->Start(1, 0);
        }
    return true;
}

LONG Scale(int32_t v, int32_t full, float pct = 100.0f)
{
    return LONG(std::clamp(double(v) * 10000.0 / full * pct / 100.0, -10000.0, 10000.0));
}

// a liblgdev descriptor as DirectInput parameters; false: a type GT4 is not known to send
bool Params(const Effect& e, GUID& guid, DICONSTANTFORCE& cf, DICONDITION& cond, DIEFFECT& de)
{
    const WheelSettings& ws = GetSettings().wheel;
    const int32_t* p = e.w + 3;
    const LONG steerSign = g.steer.sign < 0 ? -1 : 1; // wheel_steer = -x: the forces turn round too
    std::memset(&cond, 0, sizeof cond);
    if (e.type == kConstant)
    {
        // +-255, positive pushing the wheel left (the DFP's way: lgdev gives the effect direction 90, and
        // GT4's force while steering left is negative, centring it); DirectInput's positive is right
        guid = GUID_ConstantForce;
        cf.lMagnitude = -Scale(p[0], 255, ws.constant) * steerSign;
        de.cbTypeSpecificParams = sizeof cf, de.lpvTypeSpecificParams = &cf;
        return true;
    }
    if (e.type == kSpring || e.type == kDamper)
    {
        // offset +-0x7FFF, deadband 0..0x10000, coefficients and saturations 0..255 (lgdev.irx clamps)
        const float pct = e.type == kSpring ? ws.spring : ws.damper;
        guid = e.type == kSpring ? GUID_Spring : GUID_Damper;
        cond.lOffset = Scale(p[0], 32767) * steerSign;
        cond.lDeadBand = Scale(std::clamp(p[1], 0, 65536), 65536);
        cond.lPositiveCoefficient = Scale(std::clamp(p[2], 0, 255), 255, pct);
        cond.lNegativeCoefficient = Scale(std::clamp(p[3], 0, 255), 255, pct);
        cond.dwPositiveSaturation = DWORD(Scale(std::clamp(p[4], 0, 255), 255));
        cond.dwNegativeSaturation = DWORD(Scale(std::clamp(p[5], 0, 255), 255));
        de.cbTypeSpecificParams = sizeof cond, de.lpvTypeSpecificParams = &cond;
        return true;
    }
    return false;
}

// GT4's effects as they stand, taken under the lock; the DirectInput calls (which can wait on the
// wheel's USB) happen after, on this thread only
void ApplyEffects()
{
    if (!g.ffb || !g.acquired)
        return;
    Effect snap[kMaxEffects];
    {
        std::lock_guard<std::mutex> l(g.lock);
        for (int i = 0; i < kMaxEffects; i++)
            snap[i] = g.effects[i], g.effects[i].dirty = false;
    }
    for (int i = 0; i < kMaxEffects; i++)
    {
        const Effect& e = snap[i];
        Wheel::Fx& f = g.fx[i];
        if (f.di && (!e.used || f.type != e.type))
            f.di->Stop(), f.di->Release(), f = Wheel::Fx{};
        if (!e.used || (!e.dirty && e.run == f.running && f.di))
            continue;
        GUID guid;
        DICONSTANTFORCE cf{};
        DICONDITION cond{};
        DWORD axes[1] = { DWORD(g.steer.offset < 0 ? DIJOFS_X : g.steer.offset) };
        LONG dir[1] = { 1 }; // along +X: a positive force pushes the wheel right
        DIEFFECT de{ sizeof(DIEFFECT) };
        de.dwFlags = DIEFF_CARTESIAN | DIEFF_OBJECTOFFSETS;
        de.dwDuration = INFINITE;
        de.dwGain = DI_FFNOMINALMAX;
        de.dwTriggerButton = DIEB_NOTRIGGER;
        de.cAxes = 1, de.rgdwAxes = axes, de.rglDirection = dir;
        if (!Params(e, guid, cf, cond, de))
            continue;
        if (!f.di)
        {
            if (FAILED(g.dev->CreateEffect(guid, &de, &f.di, nullptr)))
            {
                static int told;
                if (told++ < 4)
                    Log("wheel: the wheel refused a type %d effect", e.type);
                f.di = nullptr;
                continue;
            }
            f.type = e.type;
        }
        else if (e.dirty)
            f.di->SetParameters(&de, DIEP_TYPESPECIFICPARAMS);
        if (e.run != f.running)
            e.run ? f.di->Start(1, 0) : f.di->Stop();
        f.running = e.run;
    }
}

void Poll()
{
    if (!Acquire())
        return;
    g.dev->Poll();
    DIJOYSTATE2 s{};
    const HRESULT hr = g.dev->GetDeviceState(sizeof s, &s);
    if (hr == DIERR_INPUTLOST || hr == DIERR_NOTACQUIRED)
    {
        g.acquired = false;
        return;
    }
    if (FAILED(hr))
        return;
    const WheelSettings& ws = GetSettings().wheel;
    WheelInput in;
    float steer = float(AxisValue(s, g.steer)) / 32767.0f * (g.steer.sign < 0 ? -1.0f : 1.0f);
    const float dz = ws.deadzone / 100.0f;
    steer = std::fabs(steer) <= dz ? 0.0f : std::copysign((std::fabs(steer) - dz) / (1.0f - dz), steer);
    steer *= ws.rotation / 900.0f; // the driver's lock onto the Driving Force Pro's 900 degrees
    in.steer = int16_t(std::lround(std::clamp(steer, -1.0f, 1.0f) * 32767.0f));
    in.throttle = Pedal(s, g.throttle);
    in.brake = Pedal(s, g.brake);
    in.clutch = Pedal(s, g.clutch);
    const DWORD pov = s.rgdwPOV[0];
    in.hat = LOWORD(pov) == 0xFFFF ? 8 : uint8_t(((pov + 2250) / 4500) % 8);
    for (int i = 0; i < 32; i++)
        if (s.rgbButtons[i] & 0x80)
            in.buttons |= 1u << i;
    {
        std::lock_guard<std::mutex> l(g.lock);
        g.latest = in;
    }
    ApplyEffects();
}

void Thread()
{
    for (;;)
    {
        Poll();
        Sleep(2);
    }
}

// GT4_WHEEL_FAKE: "t:steer,throttle,brake;..."
bool StartFake(const char* spec)
{
    for (const char* c = spec; *c;)
    {
        Fake f{};
        char* end;
        f.t = std::strtod(c, &end);
        if (*end != ':')
            break;
        f.steer = float(std::strtod(end + 1, &end));
        if (*end == ',') f.throttle = float(std::strtod(end + 1, &end));
        if (*end == ',') f.brake = float(std::strtod(end + 1, &end));
        g.script.push_back(f);
        c = *end == ';' ? end + 1 : end;
        if (*end != ';')
            break;
    }
    Log("wheel: a scripted wheel (GT4_WHEEL_FAKE, %zu steps)", g.script.size());
    return !g.script.empty();
}

void Start()
{
    g.started = true;
    if (const char* fake = getenv("GT4_WHEEL_FAKE"); fake && *fake)
    {
        g.present = g.fake = StartFake(fake);
        return;
    }
    if (!Open())
        return;
    g.present = true;
    std::thread(Thread).detach();
}

void LogEffect(Effect& e, int id, const char* what)
{
    const int32_t* p = e.w + 3;
    static const bool trace = getenv("GT4_WHEEL_TRACE") != nullptr; // every update, for tuning
    if (e.updates <= 24 || trace)
        Log("wheel: effect %d (type %d) %s: duration %d, delay %d, params %d %d %d %d %d %d", id, e.type, what, e.w[1], e.w[2], p[0], p[1], p[2], p[3], p[4], p[5]);
    const auto now = std::chrono::steady_clock::now();
    if (e.updates > 24 && now - e.summarised > std::chrono::seconds(10))
    {
        e.summarised = now;
        Log("wheel: effect %d (type %d): %u updates; params from %d %d %d %d %d %d to %d %d %d %d %d %d", id, e.type, e.updates, e.lo[0], e.lo[1], e.lo[2], e.lo[3], e.lo[4], e.lo[5], e.hi[0], e.hi[1],
            e.hi[2], e.hi[3], e.hi[4], e.hi[5]);
    }
}
} // namespace

bool WheelPresent()
{
    std::lock_guard<std::mutex> l(g.lock);
    if (!g.started)
        Start();
    return g.present;
}

bool WheelRead(WheelInput& in)
{
    if (!WheelPresent())
        return false;
    std::lock_guard<std::mutex> l(g.lock);
    if (g.fake)
    {
        const auto now = std::chrono::steady_clock::now();
        if (!g.fakeStarted)
            g.fakeStart = now, g.fakeStarted = true;
        const double t = std::chrono::duration<double>(now - g.fakeStart).count();
        Fake f = g.script.front();
        for (const Fake& k : g.script)
            if (k.t <= t)
                f = k;
        g.latest.steer = int16_t(std::lround(std::clamp(f.steer, -1.0f, 1.0f) * 32767.0f));
        g.latest.throttle = uint16_t(std::clamp(f.throttle, 0.0f, 1.0f) * 65535.0f);
        g.latest.brake = uint16_t(std::clamp(f.brake, 0.0f, 1.0f) * 65535.0f);
    }
    in = g.latest;
    return true;
}

void WheelEffectSet(int id, const uint8_t* desc)
{
    if (id < 0 || id >= kMaxEffects)
        return;
    std::lock_guard<std::mutex> l(g.lock);
    Effect& e = g.effects[id];
    int32_t w[15];
    std::memcpy(w, desc, sizeof w);
    const int type = desc[0];
    const bool fresh = !e.used || e.type != type;
    if (fresh)
    {
        e = Effect{};
        e.used = true, e.type = type;
        for (int i = 0; i < 6; i++)
            e.lo[i] = e.hi[i] = w[3 + i];
    }
    const bool changed = fresh || std::memcmp(e.w, w, sizeof w) != 0;
    std::memcpy(e.w, w, sizeof w);
    e.w[0] = type;
    for (int i = 0; i < 6; i++)
        e.lo[i] = std::min(e.lo[i], w[3 + i]), e.hi[i] = std::max(e.hi[i], w[3 + i]);
    if (changed)
    {
        e.updates++;
        e.dirty = true;
        LogEffect(e, id, fresh ? "created" : "updated");
    }
}

void WheelEffectRun(int id, bool on)
{
    if (id < 0 || id >= kMaxEffects)
        return;
    std::lock_guard<std::mutex> l(g.lock);
    Effect& e = g.effects[id];
    if (e.used && e.run != on)
    {
        e.run = on;
        if (e.updates <= 24)
            Log("wheel: effect %d (type %d) %s", id, e.type, on ? "started" : "stopped");
    }
}

void WheelEffectDestroy(int id)
{
    if (id < 0 || id >= kMaxEffects)
        return;
    std::lock_guard<std::mutex> l(g.lock);
    g.effects[id].used = false, g.effects[id].run = false; // the wheel thread releases it
}

std::vector<WheelDeviceInfo> WheelList()
{
    std::vector<WheelDeviceInfo> out;
    IDirectInput8W* di = nullptr;
    if (FAILED(DirectInput8Create(GetModuleHandleW(nullptr), DIRECTINPUT_VERSION, IID_IDirectInput8W, reinterpret_cast<void**>(&di), nullptr)))
        return out;
    const auto all = Enumerate(di, 0), withFfb = Enumerate(di, DIEDFL_FORCEFEEDBACK);
    for (const auto& d : all)
    {
        WheelDeviceInfo w;
        w.name = Narrow(d.tszProductName);
        w.vid = LOWORD(d.guidProduct.Data1), w.pid = HIWORD(d.guidProduct.Data1);
        w.driving = GET_DIDEVICE_TYPE(d.dwDevType) == DI8DEVTYPE_DRIVING;
        w.forceFeedback = std::any_of(withFfb.begin(), withFfb.end(), [&](const DIDEVICEINSTANCEW& f) { return f.guidInstance == d.guidInstance; });
        out.push_back(w);
    }
    di->Release();
    return out;
}

namespace
{
std::string JsonString(const std::string& s)
{
    std::string out = "\"";
    for (unsigned char c : s)
        if (c == '"' || c == '\\') out += '\\', out += char(c);
        else if (c >= 0x20) out += char(c);
    return out + "\"";
}
} // namespace

int WheelProbe(const wchar_t* file, double seconds)
{
    std::string json = "{\"devices\":[";
    bool first = true;
    for (const WheelDeviceInfo& d : WheelList())
    {
        char ids[64];
        wsprintfA(ids, ",\"vid\":%u,\"pid\":%u", d.vid, d.pid);
        json += std::string(first ? "" : ",") + "{\"name\":" + JsonString(d.name) + ids + ",\"wheel\":" + (d.driving ? "true" : "false") +
            ",\"forceFeedback\":" + (d.forceFeedback ? "true" : "false") + "}";
        first = false;
    }
    json += "]";
    if (seconds > 0 && Open())
    {
        // no game window here: a hidden one of our own for DirectInput
        HWND hwnd = CreateWindowExW(0, L"STATIC", L"gt4pc wheel probe", WS_OVERLAPPED, 0, 0, 1, 1, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
        g.dev->SetCooperativeLevel(hwnd, DISCL_NONEXCLUSIVE | DISCL_BACKGROUND);
        g.dev->Acquire();
        static const struct { const char* name; int offset; } kAxes[] = { { "x", DIJOFS_X }, { "y", DIJOFS_Y }, { "z", DIJOFS_Z }, { "rx", DIJOFS_RX },
            { "ry", DIJOFS_RY }, { "rz", DIJOFS_RZ }, { "s0", DIJOFS_SLIDER(0) }, { "s1", DIJOFS_SLIDER(1) } };
        LONG start[8] = {}, best[8] = {};
        bool started = false;
        const auto until = std::chrono::steady_clock::now() + std::chrono::duration<double>(seconds);
        while (std::chrono::steady_clock::now() < until)
        {
            DIJOYSTATE2 s{};
            g.dev->Poll();
            if (SUCCEEDED(g.dev->GetDeviceState(sizeof s, &s)))
                for (int i = 0; i < 8; i++)
                {
                    const LONG v = *reinterpret_cast<const LONG*>(reinterpret_cast<const uint8_t*>(&s) + kAxes[i].offset);
                    if (!started)
                        start[i] = v;
                    else if (std::labs(v - start[i]) > std::labs(best[i]))
                        best[i] = v - start[i];
                }
            started = true;
            MSG m;
            while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE))
                DispatchMessageW(&m);
            Sleep(5);
        }
        int pick = -1;
        for (int i = 0; i < 8; i++)
            if (std::labs(best[i]) >= 16384 && (pick < 0 || std::labs(best[i]) > std::labs(best[pick])))
                pick = i;
        json += ",\"device\":" + JsonString(g.name) + ",\"axis\":" + JsonString(pick < 0 ? "" : std::string(best[pick] > 0 ? "+" : "-") + kAxes[pick].name);
        g.dev->Unacquire();
        DestroyWindow(hwnd);
    }
    json += "}";
    HANDLE h = CreateFileW(file, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE)
        return 1;
    DWORD wrote = 0;
    WriteFile(h, json.data(), DWORD(json.size()), &wrote, nullptr);
    CloseHandle(h);
    return 0;
}
