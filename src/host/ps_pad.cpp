// PlayStation controllers (ps_pad.h). The report layouts are as the Linux kernel's hid-playstation driver
// documents them; what the DualSense's triggers do, and their levels, follow GT3 Revisited's
// (third_party/gt3-revisited, MIT).
#include "host/ps_pad.h"

#if !GT4_MACOS // (the Mac reads these pads through SDL3: src/platform/macos/sdl_host.cpp; the reports below are shared)
#include <windows.h>
#include <hidsdi.h>
#include <setupapi.h>
#endif

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "host/log.h"
#include "host/pad_latch.h"

#if !GT4_MACOS
#pragma comment(lib, "hid.lib")
#pragma comment(lib, "setupapi.lib")
#endif

namespace pspad
{
namespace
{
uint32_t Crc32(uint8_t seed, const uint8_t* p, size_t n) // a Bluetooth report's, over the seed byte and the report
{
    uint32_t c = ~0u;
    const auto add = [&c](uint8_t b) {
        c ^= b;
        for (int i = 0; i < 8; i++)
            c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1)));
    };
    add(seed);
    for (size_t i = 0; i < n; i++)
        add(p[i]);
    return ~c;
}

// Both controllers' first two button bytes are alike: d-pad and face buttons, then shoulders and the rest
uint16_t Buttons(uint8_t b0, uint8_t b1)
{
    static const uint8_t kHat[8] = { 1, 3, 2, 6, 4, 12, 8, 9 }; // up, up-right ...: bits up 1, right 2, down 4, left 8
    uint16_t out = 0;
    if ((b0 & 15) < 8)
        out |= uint16_t(kHat[b0 & 15] << 4);
    static const struct { int byte, from, to; } kMap[] = {
        { 0, 4, 15 }, { 0, 5, 14 }, { 0, 6, 13 }, { 0, 7, 12 },                             // square, cross, circle, triangle
        { 1, 0, 10 }, { 1, 1, 11 }, { 1, 4, 0 }, { 1, 5, 3 }, { 1, 6, 1 }, { 1, 7, 2 },     // L1, R1, share, options, L3, R3
    };
    for (const auto& m : kMap)
        if (((m.byte ? b1 : b0) >> m.from) & 1)
            out |= uint16_t(1u << m.to);
    return out; // (L2 and R2 are pressed by their travel: iop_pad.cpp)
}
}

bool Parse(const Kind& kind, const uint8_t* r, size_t n, PsPadInput& in)
{
    if (n < 10)
        return false;
    const uint8_t* p = nullptr;
    bool sense = kind.dualsense; // the DualSense's order: sticks, triggers, a counter, buttons
    if (r[0] == 0x01)
    {
        p = r + 1;
        if (kind.bluetooth)
            sense = false; // the short report either sends before it is asked for more: the DualShock 4's order
        else if (kind.dongle && n > 31 && (r[31] & 4))
            return false;
    }
    else if (kind.bluetooth && kind.dualsense && r[0] == 0x31 && n >= 12)
        p = r + 2;
    else if (kind.bluetooth && !kind.dualsense && r[0] == 0x11 && n >= 12)
        p = r + 3;
    if (!p)
        return false;
    in.lx = p[0], in.ly = p[1], in.rx = p[2], in.ry = p[3];
    if (sense)
        in.l2 = p[4], in.r2 = p[5], in.buttons = Buttons(p[7], p[8]);
    else
        in.buttons = Buttons(p[4], p[5]), in.l2 = p[7], in.r2 = p[8];
    return true;
}

size_t Build(const Kind& kind, const Output& out, uint8_t sequence, uint8_t* r)
{
    const size_t size = kind.bluetooth ? 78 : kind.dualsense ? 48 : 32;
    memset(r, 0, size);
    if (kind.dualsense)
    {
        uint8_t* c = r + 1;
        r[0] = 0x02;
        if (kind.bluetooth)
            r[0] = 0x31, r[1] = uint8_t(sequence << 4), r[2] = 0x10, c = r + 3;
        c[0] = 0x02 | 0x04 | 0x08; // the motors (not the audio haptics), both triggers; the lights stay as they are
        if (kind.newVibration)
            c[38] = 0x04;
        else
            c[0] |= 0x01;
        c[2] = out.small, c[3] = out.big;
        memcpy(c + 10, out.right.data(), out.right.size());
        memcpy(c + 21, out.left.data(), out.left.size());
    }
    else
    {
        uint8_t* c = r + 1;
        r[0] = 0x05;
        if (kind.bluetooth)
            r[0] = 0x11, r[1] = 0xC0, c = r + 3;
        c[0] = 0x01; // the motors alone: the light bar stays as it is
        c[3] = out.small, c[4] = out.big;
    }
    if (kind.bluetooth)
    {
        const uint32_t crc = Crc32(0xA2, r, size - 4);
        memcpy(r + size - 4, &crc, 4);
    }
    return size;
}

namespace
{
constexpr Effect kOff{ 0x05 };
// in steps, so that a level that wavers does not send a report every time
float Step(float v, float step) { return std::round(std::clamp(v, 0.0f, 1.0f) / step) * step; }
Effect Vibration(int hz, float amplitude) // past a tenth of the travel
{
    const int a = int(std::lround(amplitude * 63.0f));
    return a > 0 ? Effect{ 0x06, uint8_t(hz), uint8_t(a), 26 } : kOff;
}
}

// The brake: firm past a fifth of its travel, lighter at low speed; the ABS throbs under the finger. The looser the road, the longer
// and softer the pedal and the slower the throb
Effect BrakeEffect(const PsPadFeel& f)
{
    const float loose = Step(f.loose, 0.125f), snow = Step(f.snow, 0.25f);
    if (const float a = Step(f.abs, 0.125f); a > 0)
        return Vibration(int(18 - 8 * snow), std::min(a * (1 + 0.5f * loose), 1.0f));
    const float speed = std::clamp(f.speed * 3.6f / 60.0f, 0.3f, 1.0f);
    return { 0x01, uint8_t(51 + 70 * loose), uint8_t(std::lround(Step(0.6f * speed * (1 - 0.75f * loose), 1 / 16.0f) * 255.0f)) };
}

// The throttle: a buzz as the driven wheels go past their best grip. On a loose road they do for much of its travel, so it is lighter
// there: the finger must be able to hold any point of it. Before it comes a faint grain: snow crunches, standing water flutters at
// speed, with the buzz's own beat (a change of beat jolts the trigger)
Effect ThrottleEffect(const PsPadFeel& f)
{
    const float loose = Step(f.loose, 0.125f), snow = Step(f.snow, 0.25f), kmh = f.speed * 3.6f;
    if (const float t = Step(f.traction, 0.125f); t > 0)
        return Vibration(int(60 - 15 * snow), t * (0.5f - 0.35f * loose));
    const float grain = snow > 0 ? 0.12f * snow * Step(kmh / 40, 0.25f) : 0.1f * loose * Step((kmh - 50) / 70, 0.25f);
    return Vibration(int(snow > 0 ? 15 + 15 * Step(kmh / 120, 0.25f) : 60), grain);
}
}

#if !GT4_MACOS
namespace
{
using namespace pspad;

std::mutex g_mutex; // the seven below
PsPadInput g_input;
ButtonLatch<uint16_t> g_buttons;
TravelLatch g_travel[2];
bool g_present = false;
Output g_want;
bool g_stop = false, g_stopped = false;
HANDLE g_wake = nullptr; // something to send, or the end

struct Device
{
    // Several reads wait at the driver, so that a report is always expected: with one, each report cost a round trip to the
    // driver (on Wine to another process) before the next could come, and on a busy computer the reports queued up behind
    // it: the player's inputs came a third of a second late, and the oldest never.
    static constexpr int kReads = 16;
    struct Read
    {
        OVERLAPPED ov{};
        std::vector<uint8_t> in;
    };
    HANDLE file = INVALID_HANDLE_VALUE;
    HANDLE direct = INVALID_HANDLE_VALUE; // the kernel's own device, on Wine (OpenDirect): read instead of `file`
    std::vector<uint8_t> report;          // from it
    Kind kind;
    std::string name;
    Read reads[kReads];
    int next = 0; // the oldest read: reports come in the order of the reads
    std::vector<uint8_t> out;
    HANDLE wrote = nullptr;
    uint8_t sequence = 0;

    void Close()
    {
        if (file != INVALID_HANDLE_VALUE)
        {
            CancelIoEx(file, nullptr);
            for (Read& r : reads)
            {
                DWORD n;
                if (r.ov.hEvent && !HasOverlappedIoCompleted(&r.ov))
                    GetOverlappedResult(file, &r.ov, &n, TRUE); // (the buffer is the driver's until then)
            }
            CloseHandle(file);
        }
        file = INVALID_HANDLE_VALUE;
        if (direct != INVALID_HANDLE_VALUE)
            CloseHandle(direct);
        direct = INVALID_HANDLE_VALUE;
        for (Read& r : reads)
        {
            if (r.ov.hEvent)
                CloseHandle(r.ov.hEvent);
            r.ov = {};
        }
        if (wrote)
            CloseHandle(wrote);
        wrote = nullptr, next = 0;
    }
    bool StartRead(Read& r)
    {
        const HANDLE event = r.ov.hEvent;
        r.ov = {}, r.ov.hEvent = event;
        ResetEvent(event);
        return ReadFile(file, r.in.data(), DWORD(r.in.size()), nullptr, &r.ov) || GetLastError() == ERROR_IO_PENDING;
    }
    bool StartReads(size_t size)
    {
        for (Read& r : reads)
        {
            r.in.assign(size, 0);
            r.ov.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
            if (!StartRead(r))
                return false;
        }
        return true;
    }
    bool Send(const Output& o)
    {
        std::fill(out.begin(), out.end(), uint8_t(0));
        Build(kind, o, sequence++ & 15, out.data());
        OVERLAPPED ov{};
        ov.hEvent = wrote;
        ResetEvent(wrote);
        if (!WriteFile(file, out.data(), DWORD(out.size()), nullptr, &ov) && GetLastError() != ERROR_IO_PENDING)
            return false;
        DWORD n = 0;
        if (WaitForSingleObject(wrote, 250) != WAIT_OBJECT_0)
            CancelIoEx(file, &ov);
        return GetOverlappedResult(file, &ov, &n, TRUE) != 0;
    }
};

std::mutex g_sending;               // held while a report is sent: the controller is opened and closed only without it
Device g_device;                    // opened, read and closed by ReadLoop
std::atomic<bool> g_fresh{ false }; // just opened: what it was left doing is not known
std::atomic<bool> g_lost{ false };  // a send failed
std::atomic<ULONGLONG> g_heardAt{ 0 }; // its last report

struct Model
{
    uint16_t pid;
    const char* name;
    bool dualsense, dongle;
};
constexpr Model kModels[] = {
    { 0x05C4, "DualShock 4", false, false },
    { 0x09CC, "DualShock 4", false, false },
    { 0x0BA0, "DualShock 4 (USB adapter)", false, true },
    { 0x0CE6, "DualSense", true, false },
    { 0x0DF2, "DualSense Edge", true, false },
};

std::string ReadText(const wchar_t* path)
{
    char b[1024];
    DWORD n = 0;
    const HANDLE f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE)
        return {};
    if (!ReadFile(f, b, sizeof b, &n, nullptr))
        n = 0;
    CloseHandle(f);
    return std::string(b, n);
}

// On Linux a report comes to a Windows program through a process of Wine's and its server, some eight threads waking one after
// the other. With other programs busy that takes longer than the controller takes to send the next: the reports queue up, a
// third of a second of them (100 at 250 a second), and past that they are lost. The kernel gives the same reports to whoever
// opens its device (Wine does too, as the same user), so the game reads them there: one thread wakes, this one. The rest
// (finding it, its features, the motors) stays with Wine. GT4_HIDRAW=0: the reports by Wine as well.
void OpenDirect(Device& d, uint16_t vid, uint16_t pid)
{
    static const bool wine = GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "wine_get_version") != nullptr;
    const char* e = getenv("GT4_HIDRAW");
    if (!wine || (e && e[0] == '0'))
        return;
    // which one: the same maker, model and address (HID_UNIQ, Wine's serial number); without an address the only one of its model
    char id[32];
    snprintf(id, sizeof id, ":%08X:%08X", vid, pid);
    wchar_t serial[128] = {};
    std::string address;
    if (HidD_GetSerialNumberString(d.file, serial, sizeof serial - sizeof *serial))
        for (const wchar_t* c = serial; *c; c++)
            address += char(*c);
    int found = -1, same = 0;
    for (int k = 0; k < 64; k++)
    {
        const std::string about = ReadText((L"\\\\?\\unix\\sys\\class\\hidraw\\hidraw" + std::to_wstring(k) + L"\\device\\uevent").c_str());
        if (about.find(id) == std::string::npos)
            continue;
        if (!address.empty() && about.find("HID_UNIQ=" + address + "\n") != std::string::npos)
        {
            found = k, same = 1;
            break;
        }
        found = k, same++;
    }
    if (same != 1)
        return;
    d.direct = CreateFileW((L"\\\\?\\unix\\dev\\hidraw" + std::to_wstring(found)).c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (d.direct == INVALID_HANDLE_VALUE)
        Log("pad: /dev/hidraw%d could not be opened (error %lu): its reports come through Wine", found, GetLastError());
    else
        Log("pad: its reports are read from /dev/hidraw%d", found);
}

bool Open(const wchar_t* path, Device& d)
{
    static std::vector<std::wstring> refused; // each logged once
    const auto fail = [&](const char* why) {
        if (std::find(refused.begin(), refused.end(), path) == refused.end())
            refused.push_back(path), Log("pad: a PlayStation controller could not be opened (%s, error %lu)", why, GetLastError());
        d.Close();
        return false;
    };
    d.file = CreateFileW(path, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, nullptr);
    if (d.file == INVALID_HANDLE_VALUE)
        return fail("another program may hold it");
    HIDD_ATTRIBUTES a{};
    a.Size = sizeof a;
    PHIDP_PREPARSED_DATA pre = nullptr;
    HIDP_CAPS caps{};
    if (!HidD_GetAttributes(d.file, &a) || !HidD_GetPreparsedData(d.file, &pre))
        return fail("no HID description");
    const bool described = HidP_GetCaps(pre, &caps) == HIDP_STATUS_SUCCESS;
    HidD_FreePreparsedData(pre);
    const Model* model = nullptr;
    for (const Model& m : kModels)
        if (a.VendorID == 0x054C && a.ProductID == m.pid)
            model = &m;
    if (!described || !model || caps.UsagePage != 1 || caps.Usage != 5 || caps.InputReportByteLength < 10)
    {
        d.Close();
        return false;
    }
    d.kind = { model->dualsense, caps.InputReportByteLength != 64, model->dongle, false };
    d.name = std::string(model->name) + (d.kind.bluetooth ? " by Bluetooth" : " by USB");
    // a report of the length the driver expects, zeros past ours
    d.out.assign(std::max<size_t>(caps.OutputReportByteLength, d.kind.bluetooth ? 78 : d.kind.dualsense ? 48 : 32), 0);
    const auto feature = [&](uint8_t id, size_t size) {
        std::vector<uint8_t> b(std::max<size_t>(caps.FeatureReportByteLength, size), 0);
        b[0] = id;
        if (!HidD_GetFeature(d.file, b.data(), ULONG(b.size())))
            b.clear();
        return b;
    };
    if (d.kind.dualsense)
    {
        const auto firmware = feature(0x20, 64);
        const int version = firmware.empty() ? 0 : firmware[44] | firmware[45] << 8;
        d.kind.newVibration = model->pid == 0x0DF2 || version >= 0x0215; // 2.21
    }
    if (d.kind.bluetooth)
        feature(0x05, 41); // (reading this turns on the full reports, and the motors)
    d.wrote = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    d.sequence = 0;
    Log("pad: %s connected", d.name.c_str());
    d.report.assign(caps.InputReportByteLength, 0);
    OpenDirect(d, a.VendorID, a.ProductID);
    if (d.direct == INVALID_HANDLE_VALUE && !d.StartReads(caps.InputReportByteLength))
        return fail("it cannot be read");
    return true;
}

bool Find(Device& d)
{
    GUID hid;
    HidD_GetHidGuid(&hid);
    const HDEVINFO set = SetupDiGetClassDevsW(&hid, nullptr, nullptr, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
    if (set == INVALID_HANDLE_VALUE)
        return false;
    bool found = false;
    SP_DEVICE_INTERFACE_DATA i{};
    i.cbSize = sizeof i;
    for (DWORD k = 0; !found && SetupDiEnumDeviceInterfaces(set, nullptr, &hid, k, &i); k++)
    {
        DWORD need = 0;
        SetupDiGetDeviceInterfaceDetailW(set, &i, nullptr, 0, &need, nullptr);
        if (need < sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W))
            continue;
        std::vector<uint8_t> buf(need);
        auto* detail = reinterpret_cast<SP_DEVICE_INTERFACE_DETAIL_DATA_W*>(buf.data());
        detail->cbSize = sizeof *detail;
        if (!SetupDiGetDeviceInterfaceDetailW(set, &i, detail, need, nullptr, nullptr))
            continue;
        // only Sony's are opened: vid_054c by USB, vid&0002054c by Bluetooth
        std::wstring path = detail->DevicePath;
        std::transform(path.begin(), path.end(), path.begin(), [](wchar_t c) { return c >= L'A' && c <= L'Z' ? wchar_t(c + 32) : c; });
        static const std::wstring only = [] { const char* e = getenv("GT4_PSPAD_PID"); return e ? L"pid_" + std::wstring(e, e + strlen(e)) : std::wstring(); }();
        if (!only.empty() && path.find(only) == std::wstring::npos)
            continue; // (GT4_PSPAD_PID=05c4: test runs with a virtual controller beside a real one)
        if (path.find(L"vid_054c") != std::wstring::npos || path.find(L"vid&0002054c") != std::wstring::npos)
            found = Open(detail->DevicePath, d);
    }
    SetupDiDestroyDeviceInfoList(set);
    return found;
}

void Gone()
{
    std::lock_guard lock(g_mutex);
    g_present = false, g_input = {}, g_buttons = {}, g_travel[0] = g_travel[1] = {};
}

// Reads the controller, and nothing else: whatever else is done with it has a thread of its own (SendLoop)
void ReadLoop()
{
    SetThreadDescription(GetCurrentThread(), L"gt4 pad");
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL); // (asleep but for some microseconds a report)
    Device& d = g_device;
    const auto report = [&d](const uint8_t* r, DWORD n) {
        PsPadInput in;
        if (!Parse(d.kind, r, n, in))
            return;
        PadLog('d', in.lx, in.buttons);
        g_heardAt = GetTickCount64();
        std::lock_guard lock(g_mutex);
        g_input = in, g_present = true;
        const uint32_t now = PressClock();
        g_buttons.Note(in.buttons, now), g_travel[0].Note(in.l2, now), g_travel[1].Note(in.r2, now);
    };
    for (;;)
    {
        if (d.file == INVALID_HANDLE_VALUE)
        {
            bool found;
            {
                std::lock_guard sending(g_sending);
                found = Find(d);
            }
            if (!found)
            {
                Sleep(2000);
                continue;
            }
            g_heardAt = GetTickCount64(), g_lost = false, g_fresh = true;
            SetEvent(g_wake);
        }
        bool lost = false;
        if (d.direct != INVALID_HANDLE_VALUE)
        {
            DWORD n = 0;
            if (ReadFile(d.direct, d.report.data(), DWORD(d.report.size()), &n, nullptr) && n) // (waits for one)
                report(d.report.data(), n);
            else
                lost = true;
        }
        // every report there is, not one a turn: only the last says where the sticks are
        else if (WaitForSingleObject(d.reads[d.next].ov.hEvent, 250) == WAIT_OBJECT_0)
            for (int k = 0; k < Device::kReads && !lost && HasOverlappedIoCompleted(&d.reads[d.next].ov); k++)
            {
                Device::Read& r = d.reads[d.next];
                DWORD n = 0;
                if (GetOverlappedResult(d.file, &r.ov, &n, FALSE))
                    report(r.in.data(), n);
                else
                    lost = true;
                lost = lost || !d.StartRead(r);
                d.next = (d.next + 1) % Device::kReads;
            }
        if (lost || g_lost)
        {
            Gone();
            Log("pad: %s disconnected", d.name.c_str());
            std::lock_guard sending(g_sending);
            d.Close();
        }
    }
}

// Sends the motors and triggers what they are to do. A send can take a while (by Bluetooth, on a busy computer)
void SendLoop()
{
    SetThreadDescription(GetCurrentThread(), L"gt4 pad out");
    Output sent;
    ULONGLONG sentAt = 0;
    DWORD wait = 500;
    for (;;)
    {
        WaitForSingleObject(g_wake, wait);
        wait = 500;
        if (GetTickCount64() - g_heardAt > 1000)
            Gone(); // (silent: the adapter's controller is off, or out of reach)
        Output want;
        bool stop;
        {
            std::lock_guard lock(g_mutex);
            stop = g_stop;
            want = stop ? Output{} : g_want;
        }
        {
            std::lock_guard sending(g_sending);
            if (g_device.file != INVALID_HANDLE_VALUE && !g_lost)
            {
                if (!g_device.kind.dualsense)
                    want.left = want.right = Output{}.left;
                const ULONGLONG now = GetTickCount64();
                const bool running = want.big || want.small; // (sent again each second: a lost report, a motor's own time-out)
                const bool fresh = g_fresh;
                if (fresh || stop || want != sent || (running && now - sentAt >= 1000))
                {
                    if (fresh || stop || now - sentAt >= 10)
                    {
                        g_fresh = false;
                        if (!g_device.Send(want))
                            g_lost = true;
                        sent = want, sentAt = now;
                    }
                    else
                        wait = 10;
                }
            }
        }
        if (stop)
        {
            std::lock_guard lock(g_mutex);
            g_stopped = true;
            return;
        }
    }
}

bool Start()
{
    static const bool on = [] {
        const char* e = getenv("GT4_PSPAD");
        if ((e && e[0] == '0') || (getenv("GT4_HIDDEN") && !PsPadTest()))
            return false;
        g_wake = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        std::thread(ReadLoop).detach();
        std::thread(SendLoop).detach();
        return true;
    }();
    return on;
}

template <class F> void Want(F change)
{
    if (!g_wake)
        return;
    std::lock_guard lock(g_mutex);
    const Output before = g_want;
    change(g_want);
    if (g_want != before)
        SetEvent(g_wake);
}
}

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
    static const int64_t hz = [] { LARGE_INTEGER v; QueryPerformanceFrequency(&v); return v.QuadPart; }();
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    std::lock_guard lock(mutex);
    if (f)
        fprintf(f, "%lld %c %d %x\n", (long long)(now.QuadPart / hz * 1000000 + now.QuadPart % hz * 1000000 / hz), what, leftX, buttons), fflush(f);
}

bool PsPadTest()
{
    static const bool test = [] { const char* e = getenv("GT4_PSPAD_TEST"); return e && e[0] == '1'; }();
    return test;
}

bool PsPadRead(PsPadInput& in, bool used)
{
    if (!Start())
        return false;
    std::lock_guard lock(g_mutex);
    in = g_input;
    const uint32_t now = PressClock();
    in.buttons = g_buttons.Take(now, used), in.l2 = g_travel[0].Take(kPadTriggerRest, now, used), in.r2 = g_travel[1].Take(kPadTriggerRest, now, used);
    return g_present;
}

void PsPadRumble(uint8_t big, uint8_t small)
{
    Want([&](Output& o) { o.big = big, o.small = small; });
}

void PsPadDrive(const PsPadFeel& feel, int brake, int throttle)
{
    Want([&](Output& o) {
        const auto effect = [&](int side) { return side == brake ? BrakeEffect(feel) : side == throttle ? ThrottleEffect(feel) : Output{}.left; };
        const Output before = o;
        o.left = effect(0), o.right = effect(1);
        static const bool logged = getenv("GT4_PSPAD_LOG") != nullptr; // test runs
        if (logged && o != before)
            Log("pad: triggers L2 %d (%d %d %d), R2 %d (%d %d %d)", o.left[0], o.left[1], o.left[2], o.left[3], o.right[0], o.right[1], o.right[2], o.right[3]);
    });
}

void PsPadDriveStop()
{
    Want([](Output& o) { o.left = o.right = Output{}.left; });
}

void PsPadStop()
{
    if (!g_wake)
        return;
    {
        std::lock_guard lock(g_mutex);
        g_stop = true;
    }
    SetEvent(g_wake);
    for (int i = 0; i < 40; i++)
    {
        {
            std::lock_guard lock(g_mutex);
            if (g_stopped)
                return;
        }
        Sleep(10);
    }
}
#endif // !GT4_MACOS
