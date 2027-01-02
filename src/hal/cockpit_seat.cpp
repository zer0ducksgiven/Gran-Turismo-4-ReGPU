// The cockpit view's seat (cockpit_seat.h). GT4's own camera stays at the car's seat (src/game/runtime/cockpit.c); the race
// draw (src/game/override/race/RaceBGMPS2_RacePS2Base/func_0033EAB8.cpp) hands each picture's view here: moved in the
// car's frame before the look stick turns it, tilted after (so the horizon stays level to the side), before triple
// screens and VR place their views about it. In VR the tilt and the field of view are the headset's.
#include "hal/game_abi.h"
#include "cockpit_seat.h"
#include "low_memory.h"

#include <windows.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <mutex>
#include <utility>
#include <vector>

#include "chase_camera.h"
#include "cockpit_head.h"
#include "host/cockpit_dash.h"
#include "host/cockpit_fit.h"
#include "host/cockpit_wheel.h"
#include "host/livery.h"
#include "host/log.h"
#include "host/settings.h"
#include "triple.h"
#include "vspec_features.h"

namespace
{
constexpr double kPi = 3.14159265358979323846;
constexpr int kMount = 21; // the cockpit's place in GT4's table of cameras (src/game/include/cockpit.h)

struct Field
{
    const char *label, *key;
    float SeatSettings::*at;
    float lo, hi, step;
};
const Field kFields[] = {
    { "Height", "cockpit_height", &SeatSettings::up, -0.30f, 0.30f, 0.01f },
    { "Forward / back", "cockpit_forward", &SeatSettings::ahead, -0.25f, 0.40f, 0.01f }, // (further back is the seat's own back)
    { "Left / right", "cockpit_right", &SeatSettings::right, -0.30f, 0.30f, 0.01f },
    { "Tilt", "cockpit_tilt", &SeatSettings::tilt, -20.0f, 20.0f, 0.5f },
    { "Field of view", "cockpit_fov", &SeatSettings::fov, -30.0f, 40.0f, 1.0f },
    { "Turn", "cockpit_turn", &SeatSettings::turn, -30.0f, 30.0f, 0.5f }, // (last: cars' keys written before it have five numbers)
};
constexpr int kFieldCount = int(sizeof kFields / sizeof kFields[0]);
// the page's rows: which cars, (triple screens) where they stand, the fields, reset
enum { kRowWho, kRowField, kRowReset = kRowField + kFieldCount, kRowFraming, kRowScreens, kRowDash, kRowWheel, kRowFit, kMaxRows };
constexpr char kCarKey[] = "cockpit_car_"; // + the car's name: its numbers, in kFields' order

std::mutex g_lock; // the settings
SeatSettings g_all;
std::map<std::string, SeatSettings> g_cars;

// The framings: what is seen from top to bottom, how far the eye is from the steering wheel, how it looks down. Measured on
// pictures of Gran Turismo 7, Forza Horizon 5 and Driveclub (docs/COCKPIT.md): the wheel a third of the picture wide or more, the
// dashboard's edge at three fifths of its height, little of the roof. (fov 0: GT4's lens, from the car's own seat)
struct Framing { float fov, wheel, tilt; };
constexpr Framing kFraming[kFramings] = { { 60, 0.50f, -3 }, { 46, 0.48f, -3 }, { 0, 0, 0 } };
constexpr float kFramedBack = -0.08f, kFramedAhead = 0.15f; // (how far that takes the eye from the seat's, at most)
std::atomic<int> g_framing{ kFramingStandard };

// where triple screens stand (cockpit_screens): the car's seat as it is, just past its steering wheel, at the windscreen's
// foot
enum { kOwnSeat, kAtWheel, kAtWindscreen };
const char* const kScreens[3] = { "seat", "wheel", "windscreen" };
std::atomic<int> g_screens{ kOwnSeat };
constexpr float kPastWheel = 0.08f; // (metres: room for it)
struct Car // what is known of the car, from its own seat's eye
{
    float wheel = 0;             // its steering wheel, metres ahead
    float under = 0;             // and below
    bool measured = false;       // its windscreen looked for
    float level = 0, foot = 0;   // it, metres ahead (0: none)
    ULONGLONG asked = 0;         // when it was first looked for
    ULONGLONG since = 0;         // as it has been found, the same each time (a race's first pictures have the car elsewhere)
};
std::map<std::array<float, 6>, Car> g_known; // by its seat and wheel
std::array<float, 6> g_car{};
float g_drawn[3] = {};       // the eye from the seat in the pictures drawn now
ULONGLONG g_drawnAt = 0;     // since when
float g_eye[3] = {};         // the seat's eye in the car
bool g_eyeKnown = false;

bool RealScreens() { return TripleOn() && GetSettings().triple.physical; }

// the field of view is the screens' or the headset's
bool OwnScreens()
{
    const TripleSettings& t = GetSettings().triple;
    return MultiviewVr() || (TripleOn() && (t.physical || t.fov > 1.0f));
}

const Framing& FramedAs()
{
    static constexpr Framing none{};
    return OwnScreens() ? none : kFraming[g_framing.load()];
}

// the seat moved ahead for the framing. Under g_lock
float ForFraming()
{
    const Framing& as = FramedAs();
    const auto it = g_known.find(g_car);
    return as.wheel > 0 && it != g_known.end() && it->second.wheel > 0 ? std::clamp(it->second.wheel - as.wheel, kFramedBack, kFramedAhead) : 0.0f;
}

// how it looks down (degrees, up +): further in a car one sits upright in, its wheel low before one (vans, the Midget), or the
// wheel and the hands on it would be out of the picture. Under g_lock
float FramedTilt()
{
    const Framing& as = FramedAs();
    const auto it = g_known.find(g_car);
    if (!(as.wheel > 0) || it == g_known.end() || !(it->second.wheel > 0))
        return as.tilt;
    const float below = float(std::atan2(it->second.under, std::max(it->second.wheel - ForFraming(), 0.2f)) * 180 / kPi);
    return as.tilt - std::clamp((below - 27) * 0.7f, 0.0f, 6.0f);
}

// the seat moved ahead for the screens to stand there. Under g_lock
float ForScreens()
{
    const int where = g_screens.load();
    if (where == kOwnSeat || !RealScreens())
        return 0;
    const auto it = g_known.find(g_car);
    if (it == g_known.end())
        return 0;
    const Car& c = it->second;
    const float away = GetSettings().triple.dist / 100;
    if (where == kAtWheel)
        return c.wheel > 0 ? std::clamp(c.wheel + kPastWheel - away, -0.25f, 0.40f) : 0;
    if (c.measured && !(c.foot > 0) && c.wheel > 0) // (no windscreen before the driver's eyes: as far past the wheel as one is)
        return std::clamp(c.wheel + 0.25f - away, -0.25f, std::max(c.wheel - 0.20f, 0.0f));
    if (!c.measured || !(c.foot > 0))
        return 0;
    return std::clamp(c.foot - away, -0.25f, std::max(c.level - 0.30f, 0.0f)); // (the eye 30 cm from the glass at least)
}

std::atomic<bool> g_shown{ false }, g_back{ false };
std::atomic<ULONGLONG> g_shownAt{ 0 };
std::atomic<float> g_ownFov{ 0 }; // GT4's camera's, degrees
std::atomic<float> g_near{ 1 };   // how much narrower than that the picture is (its tangent)
const bool g_measure = std::getenv("GT4_GLASS_LOG") != nullptr; // (tests: the windscreen measured whatever the settings, for cockpit_cars.inl)
const bool g_trace = std::getenv("GT4_SEATLOG") != nullptr;

// the car's name as a key: small letters, digits and _
std::string CarKey()
{
    std::string o;
    for (const char ch : livery::PlayerCar())
        if (isalnum((unsigned char)ch) && !(ch & 0x80))
            o += char(tolower((unsigned char)ch));
        else if (!o.empty() && o.back() != '_')
            o += '_';
    while (!o.empty() && o.back() == '_')
        o.pop_back();
    return o;
}

float Clamp(const Field& f, float v) { return std::clamp(v, f.lo, f.hi); }

// GT4's lens or the framing's, before the seat's setting
float BaseFov() { const float f = FramedAs().fov; return f > 0 ? f : g_ownFov.load(); }

// the head's movement as it is seen: what is far more so through a narrower lens, so as much less of it
HeadPose HeadSeen()
{
    HeadPose h = HeadNow();
    const float k = g_near.load();
    h.right *= k, h.up *= k, h.ahead *= k, h.yaw *= k, h.pitch *= k;
    h.yaw += h.look;
    return h;
}

// what the picture is drawn with: every car's and this one's together
SeatSettings Now()
{
    std::lock_guard lock(g_lock);
    SeatSettings s = g_all;
    if (float turn, tilt, fov; fit::TourView(turn, tilt, fov)) // (tests)
    {
        s.turn += turn, s.tilt += tilt;
        if (fov > 0)
            return s.turn = turn, s.tilt = tilt, s.fov = fov - BaseFov(), s;
    }
    if (g_cars.empty())
        return s;
    if (const auto car = g_cars.find(CarKey()); car != g_cars.end())
        for (const Field& f : kFields)
            s.*f.at = Clamp(f, s.*f.at + car->second.*f.at);
    return s;
}

// --- the page
std::atomic<bool> g_open{ false };
std::atomic<int> g_row{ 1 };
std::atomic<bool> g_thisCar{ false };
std::atomic<bool> g_wheelPage{ false }; // the steering wheel's rows in place of the seat's
std::atomic<bool> g_fitPage{ false };   // (with it: the interior's, host/cockpit_fit.h)
std::atomic<int> g_wheelRow{ 0 };
std::atomic<uint32_t> g_version{ 1 };
bool g_changed = false;
uint16_t g_lastHeld = 0xFFFF; // (the press that opened the page counts as held)
int g_repeatDir = 0;
ULONGLONG g_repeatAt = 0;

int RowList(int* rows)
{
    int n = 0;
    rows[n++] = kRowWho;
    if (!MultiviewVr())
        rows[n++] = kRowFraming;
    if (TripleOn())
        rows[n++] = kRowScreens;
    for (int k = 0; k < kFieldCount; k++)
        rows[n++] = kRowField + k;
    rows[n++] = kRowDash;
    rows[n++] = kRowFit;
    rows[n++] = kRowWheel;
    rows[n++] = kRowReset;
    return n;
}

// the settings being changed. Under g_lock
SeatSettings& Edited()
{
    if (g_thisCar.load())
        if (const std::string car = CarKey(); !car.empty())
            return g_cars[car];
    return g_all;
}

void Adjust(int row, int dir)
{
    if (row == kRowScreens)
    {
        const int to = std::clamp(g_screens.load() + dir, 0, 2);
        if (RealScreens() && to != g_screens.load())
            g_screens = to, g_changed = true, g_version++;
        return;
    }
    if (row == kRowFraming)
    {
        const int to = std::clamp(g_framing.load() + dir, 0, kFramings - 1);
        if (to != g_framing.load())
            g_framing = to, g_changed = true, g_version++;
        return;
    }
    if (row == kRowDash)
    {
        static const int order[4] = { dash::kFull, dash::kDials, dash::kWheelOnly, dash::kOff };
        const int at = int(std::find(order, order + 4, dash::Mode()) - order);
        dash::SetMode(order[(at + dir + 4) % 4]), g_changed = true, g_version++;
        return;
    }
    if (row == kRowWho)
    {
        if (g_thisCar.exchange(dir > 0) != (dir > 0))
            g_version++;
        return;
    }
    if (row < kRowField || row >= kRowReset)
        return;
    const Field& f = kFields[row - kRowField];
    std::lock_guard lock(g_lock);
    float& v = Edited().*f.at;
    const float n = Clamp(f, float(std::lround(v / f.step) + dir) * f.step);
    if (n != v)
        v = n, g_changed = true, g_version++;
}

std::string Number(float v)
{
    char t[32];
    snprintf(t, sizeof t, "%.2f", double(v));
    return t;
}

std::string Whole(float v) { return std::to_string(std::lround(v)); }

void Save()
{
    std::vector<std::pair<std::string, std::string>> want;
    {
        std::lock_guard lock(g_lock);
        for (const Field& f : kFields)
            want.emplace_back(f.key, Number(g_all.*f.at));
        want.emplace_back("cockpit_framing", kFramingNames[g_framing.load()]);
        want.emplace_back("cockpit_screens", kScreens[g_screens.load()]);
        want.emplace_back("cockpit_dash", dash::kModes[dash::Mode()]);
        const Settings& all = GetSettings();
        want.emplace_back("cockpit_head", Whole(all.cockpitHead));
        want.emplace_back("cockpit_look", Whole(all.cockpitLook));
        want.emplace_back("cockpit_level", Whole(all.cockpitLevel));
        want.emplace_back("cockpit_speed_fov", Whole(all.cockpitSpeedFov));
        want.emplace_back("cockpit_mirrors", all.cockpitMirrors == 2 ? "follow" : all.cockpitMirrors ? "on" : "off");
        ownwheel::SettingsWanted(want), fit::SettingsWanted(want);
        for (const auto& [car, s] : g_cars)
        {
            std::string v;
            for (const Field& f : kFields)
                v += (v.empty() ? "" : " ") + Number(s.*f.at);
            want.emplace_back(kCarKey + car, v);
        }
    }
    SaveSettings(want, "# the cockpit view's seat, from each car's own (its page: the race pause menu, Select / Tab)");
}

void Close()
{
    g_open = false, g_wheelPage = false, g_fitPage = false;
    g_version++;
    if (g_changed)
        Save();
    g_changed = false;
    Log("cockpit seat: page closed");
}
}

const char* const kFramingNames[kFramings] = { "standard", "close", "wide" };
int SeatFraming() { return g_framing.load(); }
void SetSeatFraming(int framing) { g_framing = std::clamp(framing, 0, kFramings - 1), g_version++; }

bool SeatKey(const std::string& key, const std::string& value)
{
    std::lock_guard lock(g_lock);
    const auto num = [](const char* at, char** end) { const double v = std::strtod(at, end); return std::isfinite(v) ? float(v) : 0.0f; };
    for (const Field& f : kFields)
        if (key == f.key)
        {
            g_all.*f.at = Clamp(f, num(value.c_str(), nullptr));
            return true;
        }
    if (key == "cockpit_framing")
    {
        for (int k = 0; k < kFramings; k++)
            if (value == kFramingNames[k])
                g_framing = k;
        return true;
    }
    if (key == "cockpit_screens")
    {
        for (int k = 0; k < 3; k++)
            if (value == kScreens[k])
                g_screens = k;
        return true;
    }
    if (key.rfind(kCarKey, 0) != 0)
        return false;
    SeatSettings s;
    const char* at = value.c_str();
    for (const Field& f : kFields)
    {
        char* end = nullptr;
        s.*f.at = Clamp(f, num(at, &end));
        at = end;
    }
    g_cars[key.substr(sizeof kCarKey - 1)] = s;
    return true;
}

bool Cockpits()
{
    static const char* const forced = getenv("GT4_COCKPIT");
    return forced ? forced[0] != '0' : hal::VspecFeature("cockpits");
}
extern "C" int GT4_GAME_ABI gt4_cockpits(void) { return Cockpits(); }
bool SeatViewShown() { return g_shown.load() && GetTickCount64() - g_shownAt.load() < 1000; }
bool SeatLooksBack() { return g_back.load() && SeatViewShown(); }
extern "C" int GT4_GAME_ABI gt4_seat_back() { return SeatLooksBack(); }
bool SeatEye(float eye[3])
{
    const HeadPose head = SeatLooksBack() ? HeadPose{} : HeadSeen();
    std::lock_guard lock(g_lock);
    if (!g_eyeKnown)
        return false;
    eye[0] = g_eye[0] + g_drawn[0] + head.right, eye[1] = g_eye[1] + g_drawn[1] + head.up, eye[2] = g_eye[2] - g_drawn[2] - head.ahead;
    return true;
}
static std::atomic<bool> g_ghosts{ false };
void SeatRaceMode(const char* mode) { g_ghosts = mode && (!strcmp(mode, "freerun") || !strcmp(mode, "time_trial") || !strcmp(mode, "practice")); }
bool SeatGhosts()
{
    static const bool test = getenv("GT4_TEST_GHOSTS") != nullptr; // (tests: a race's cars taken for ghosts)
    return test || g_ghosts.load();
}
void SeatMoved(float moved[3])
{
    std::lock_guard lock(g_lock);
    for (int k = 0; k < 3; k++)
        moved[k] = g_drawn[k];
}
bool SeatWheelPage() { return g_wheelPage.load() && !g_fitPage.load(); }
bool SeatFitPage() { return g_wheelPage.load() && g_fitPage.load(); }
bool SeatPageOpen() { return g_open.load(std::memory_order_relaxed); }

void SeatPageShow()
{
    if (g_open.exchange(true))
        return;
    g_lastHeld = 0xFFFF, g_repeatDir = 0;
    g_version++;
    Log("cockpit seat: page opened (%s)", CarKey().c_str());
}

void SeatPageInput(uint16_t held, uint8_t lx, uint8_t ly)
{
    // the left stick as the d-pad
    if (ly < 0x30)
        held |= 1u << 4;
    if (ly > 0xD0)
        held |= 1u << 6;
    if (lx < 0x30)
        held |= 1u << 7;
    if (lx > 0xD0)
        held |= 1u << 5;
    const uint16_t pressed = uint16_t(held & ~g_lastHeld);
    g_lastHeld = held;
    const auto down = [&](int bit) { return (pressed >> bit) & 1; };
    if (g_wheelPage.load())
    {
        ChasePageRow rows[16];
        const bool fits = g_fitPage.load();
        const auto adjust = fits ? fit::PageAdjust : ownwheel::PageAdjust;
        const int n = std::max(fits ? fit::PageRows(rows, 16) : ownwheel::PageRows(rows, 16), 1);
        int at = std::clamp(g_wheelRow.load(), 0, n - 1);
        if (down(4))
            at = (at + n - 1) % n, g_version++;
        if (down(6))
            at = (at + 1) % n, g_version++;
        g_wheelRow = at;
        const int dir = ((held >> 5) & 1) - ((held >> 7) & 1);
        const ULONGLONG now = GetTickCount64();
        ownwheel::Did did = ownwheel::Did::Nothing;
        if (dir == 0)
            g_repeatDir = 0;
        else if (dir != g_repeatDir)
            g_repeatDir = dir, g_repeatAt = now + 350, did = adjust(at, dir);
        else if (now >= g_repeatAt && !fits && ownwheel::PageRepeats(at))
            g_repeatAt = now + 60, did = adjust(at, dir);
        if (down(14))
            did = adjust(at, 0);
        if (down(15))
            did = fits ? fit::PageReset(at) : ownwheel::PageReset(at);
        if (did == ownwheel::Did::Changed)
            g_changed = true, g_version++;
        if (did == ownwheel::Did::Leave || down(12) || down(13) || down(0))
            g_wheelPage = false, g_version++;
        if (down(3))
            Close();
        return;
    }
    int list[kMaxRows];
    const int n = RowList(list);
    int at = std::clamp(g_row.load(), 0, n - 1);
    if (down(4))
        at = (at + n - 1) % n, g_version++;
    if (down(6))
        at = (at + 1) % n, g_version++;
    g_row = at;
    const int row = list[at];
    // left / right: a step, then repeats while held
    const int dir = ((held >> 5) & 1) - ((held >> 7) & 1);
    const ULONGLONG now = GetTickCount64();
    if (dir == 0)
        g_repeatDir = 0;
    else if (dir != g_repeatDir)
        g_repeatDir = dir, g_repeatAt = now + 350, Adjust(row, dir);
    else if (now >= g_repeatAt && row != kRowWho && row != kRowFraming && row != kRowScreens && row != kRowDash)
        g_repeatAt = now + 60, Adjust(row, dir);
    // Cross: the other choice, or the reset; Square: this row back to none
    if (down(14) && row == kRowScreens)
        Adjust(row, g_screens.load() == 2 ? -2 : 1);
    if (down(14) && row == kRowFraming)
        Adjust(row, g_framing.load() == kFramings - 1 ? 1 - kFramings : 1);
    if (down(14) && row == kRowDash)
        Adjust(row, 1);
    if (down(14) && row == kRowWheel)
    {
        ownwheel::PageOpens();
        g_wheelRow = 0, g_fitPage = false, g_wheelPage = true, g_version++;
        return;
    }
    if (down(14) && row == kRowFit)
    {
        g_wheelRow = 1, g_fitPage = true, g_wheelPage = true, g_version++;
        return;
    }
    if (down(14) && row == kRowWho)
        Adjust(0, g_thisCar.load() ? -1 : 1);
    if (down(14) && row == kRowReset)
    {
        std::lock_guard lock(g_lock);
        Edited() = SeatSettings{};
        g_changed = true, g_version++;
    }
    if (down(15) && row >= kRowField && row < kRowReset)
    {
        std::lock_guard lock(g_lock);
        Edited().*kFields[row - kRowField].at = 0;
        g_changed = true, g_version++;
    }
    // Triangle, Circle, Select or Start: back to the pause menu
    if (down(12) || down(13) || down(0) || down(3))
        Close();
}

int SeatPageRows(ChasePageRow* rows, int max, int& selected, uint32_t& version)
{
    if (g_wheelPage.load())
    {
        const int n = g_fitPage.load() ? fit::PageRows(rows, max) : ownwheel::PageRows(rows, max);
        selected = std::clamp(g_wheelRow.load(), 0, std::max(n - 1, 0));
        // (a wheel just read: its name and size)
        static std::string shown;
        const std::string now = n ? std::string(rows[0].value) + rows[1].value : "";
        if (shown != now)
            shown = now, g_version++;
        version = g_version.load();
        return n;
    }
    int list[kMaxRows];
    const int n = RowList(list);
    selected = std::clamp(g_row.load(), 0, n - 1);
    version = g_version.load();
    if (max < n)
        return 0;
    const bool thisCar = g_thisCar.load();
    SeatSettings s;
    {
        std::lock_guard lock(g_lock);
        s = Edited();
    }
    for (int i = 0; i < n; i++)
        rows[i] = ChasePageRow{}, rows[i].fill = -1;
    strncpy_s(rows[0].label, "Change it for", _TRUNCATE);
    rows[0].choices = 2, rows[0].choice = thisCar ? 1 : 0;
    strncpy_s(rows[0].names[0], "All cars", _TRUNCATE);
    strncpy_s(rows[0].names[1], "This car", _TRUNCATE);
    for (int i = 1; i < 3; i++)
    {
        ChasePageRow& r = rows[i];
        if (list[i] == kRowFraming)
        {
            strncpy_s(r.label, "Framing", _TRUNCATE);
            r.choices = kFramings, r.choice = g_framing.load();
            strncpy_s(r.names[0], "Standard", _TRUNCATE);
            strncpy_s(r.names[1], "Close", _TRUNCATE);
            strncpy_s(r.names[2], "Wide", _TRUNCATE);
        }
        else if (list[i] == kRowScreens)
        {
            strncpy_s(r.label, "Screens stand at", _TRUNCATE);
            if (RealScreens())
            {
                r.choices = 3, r.choice = g_screens.load();
                strncpy_s(r.names[0], "Own seat", _TRUNCATE);
                strncpy_s(r.names[1], "Wheel", _TRUNCATE);
                strncpy_s(r.names[2], "Windscreen", _TRUNCATE);
            }
            else
                strncpy_s(r.value, "Set their sizes first (F7)", _TRUNCATE);
        }
    }
    const int fields = n - 4 - kFieldCount;
    const TripleSettings& t = GetSettings().triple;
    const bool vr = MultiviewVr(), screens = !vr && TripleOn() && (t.physical || t.fov > 1.0f);
    for (int k = 0; k < kFieldCount; k++)
    {
        const Field& f = kFields[k];
        ChasePageRow& r = rows[fields + k];
        const float v = s.*f.at;
        strncpy_s(r.label, f.label, _TRUNCATE);
        const bool fov = f.at == &SeatSettings::fov, tilt = f.at == &SeatSettings::tilt || f.at == &SeatSettings::turn;
        if (vr && (fov || tilt))
        {
            strncpy_s(r.value, "Your headset's", _TRUNCATE);
            continue;
        }
        if (fov && screens)
        {
            strncpy_s(r.value, "Set on the F7 page", _TRUNCATE);
            continue;
        }
        if (fov && !thisCar)
            snprintf(r.value, sizeof r.value, "%.0f deg", double(BaseFov() + v));
        else if (fov || tilt)
            snprintf(r.value, sizeof r.value, v == 0 ? "0 deg" : "%+.*f deg", fov ? 0 : 1, double(v));
        else
            snprintf(r.value, sizeof r.value, v == 0 ? "0 cm" : "%+.0f cm", double(v) * 100);
        r.fill = (v - f.lo) / (f.hi - f.lo);
    }
    strncpy_s(rows[n - 4].label, "Wheel and dials", _TRUNCATE);
    const int mode = dash::Mode();
    strncpy_s(rows[n - 4].value, mode == dash::kFull ? "Both" : mode == dash::kDials ? "Dials only" : mode == dash::kWheelOnly ? "Wheel only" : "None", _TRUNCATE);
    strncpy_s(rows[n - 3].label, "Interior ...", _TRUNCATE);
    rows[n - 3].button = true;
    strncpy_s(rows[n - 2].label, "Steering wheel ...", _TRUNCATE);
    rows[n - 2].button = true;
    strncpy_s(rows[n - 1].label, thisCar ? "Reset this car" : "Reset all cars' setting", _TRUNCATE);
    rows[n - 1].button = true;
    return n;
}

// --- the race pause menu's own page of it (pause_menu.cpp's kSeatRows, its sliders CKP0.. in this order)
namespace
{
enum { kPWho, kPFraming, kPFov, kPHeight, kPAhead, kPRight, kPTilt, kPTurn, kPSpeedFov, kPHead, kPLook, kPLevel, kPMirrors, kPDash, kPRows };
int PauseRow(const char* name)
{
    if (name && _stricmp(name, "DEFAULT") == 0) // (the first row: the cursor starts on it)
        return 0;
    const int row = name && _strnicmp(name, "CKP", 3) == 0 ? atoi(name + 3) : -1;
    return row > 0 && row < kPRows ? row : -1;
}
const Field* FieldOf(int row) // the seat's setting a row has, or none
{
    static float SeatSettings::* const at[kPRows] = { nullptr, nullptr, &SeatSettings::fov, &SeatSettings::up, &SeatSettings::ahead, &SeatSettings::right, &SeatSettings::tilt, &SeatSettings::turn };
    for (const Field& f : kFields)
        if (at[row] && f.at == at[row])
            return &f;
    return nullptr;
}
const int kHeads[4] = { 0, 50, 100, 150 };
const char* const kHeadNames[4] = { "Off", "Slight", "Normal", "Strong" };
int HeadStep()
{
    int k = 0;
    while (k < 3 && GetSettings().cockpitHead > float(kHeads[k] + kHeads[k + 1]) / 2)
        k++;
    return k;
}
std::string Signed(const char* form, double v)
{
    char t[24];
    snprintf(t, sizeof t, form, std::fabs(v) < 0.005 ? 0.0 : v); // (no -0)
    return t;
}
std::string PauseText(int row)
{
    const Settings& all = GetSettings();
    const bool vr = MultiviewVr();
    const auto percent = [](float v) { return v < 0.5f ? std::string("Off") : Whole(v); }; // (no sign: GT4's text takes one for a code)
    switch (row)
    {
    case kPWho: return g_thisCar.load() ? "This car" : "All cars";
    case kPFraming:
    {
        static const char* const names[kFramings] = { "Standard", "Close", "Wide" };
        return vr ? "Headset" : OwnScreens() ? "F7 page" : names[g_framing.load()];
    }
    case kPHead: return vr ? "Headset" : kHeadNames[HeadStep()];
    case kPLook: return vr ? "Headset" : percent(all.cockpitLook);
    case kPLevel: return vr ? "Headset" : percent(all.cockpitLevel);
    case kPSpeedFov: return vr ? "Headset" : OwnScreens() ? "F7 page" : all.cockpitSpeedFov < 0.5f ? "Off" : "+" + Whole(all.cockpitSpeedFov) + " deg";
    case kPMirrors: return all.cockpitMirrors == 2 ? "Follow" : all.cockpitMirrors ? "On" : "Off";
    case kPDash:
    {
        const int mode = dash::Mode();
        return mode == dash::kFull ? "Both" : mode == dash::kDials ? "Dials only" : mode == dash::kWheelOnly ? "Wheel only" : "None";
    }
    }
    const Field* f = FieldOf(row);
    if (!f)
        return "";
    // (what the picture has: for one car, every car's with its own on top)
    float v;
    {
        std::lock_guard lock(g_lock);
        v = g_all.*f->at;
        if (g_thisCar.load())
            if (const auto car = g_cars.find(CarKey()); car != g_cars.end())
                v = Clamp(*f, v + car->second.*f->at);
    }
    if (row == kPFov)
        return vr ? "Headset" : OwnScreens() ? "F7 page" : Signed("%.0f deg", BaseFov() + v);
    if (row == kPTilt || row == kPTurn)
        return vr ? "Headset" : Signed(std::fabs(v) < 0.005f ? "%.0f deg" : "%+.1f deg", v);
    return Signed(std::fabs(v) < 0.005f ? "%.0f cm" : "%+.0f cm", double(v) * 100);
}
bool PauseStep(int row, int dir)
{
    Settings& all = GetSettings();
    const uint32_t before = g_version.load();
    const auto to = [&](float& v, float lo, float hi, float step) {
        const float n = std::clamp((float(std::lround(v / step)) + dir) * step, lo, hi);
        if (n != v)
            v = n, g_version++;
    };
    switch (row)
    {
    case kPWho:
        if (dir > 0 && CarKey().empty())
            return false;
        Adjust(kRowWho, dir);
        return g_version.load() != before; // (nothing to keep)
    case kPFraming: Adjust(kRowFraming, dir); break;
    case kPHead:
        if (const int n = std::clamp(HeadStep() + dir, 0, 3); float(kHeads[n]) != all.cockpitHead)
            all.cockpitHead = float(kHeads[n]), g_version++;
        break;
    case kPLook: to(all.cockpitLook, 0, 100, 10); break;
    case kPLevel: to(all.cockpitLevel, 0, 100, 10); break;
    case kPSpeedFov: to(all.cockpitSpeedFov, 0, 20, 1); break;
    case kPMirrors:
        if (const uint32_t n = uint32_t(std::clamp(int(all.cockpitMirrors) + dir, 0, MultiviewVr() ? 2 : 1)); n != all.cockpitMirrors)
            all.cockpitMirrors = n, g_version++;
        break;
    case kPDash: Adjust(kRowDash, dir); break;
    default:
        if (const Field* f = FieldOf(row))
            Adjust(kRowField + int(f - kFields), dir);
    }
    if (g_version.load() == before)
        return false;
    Save();
    g_changed = false;
    return true;
}
}

extern "C" const char* GT4_GAME_ABI gt4_seat_text(const char* name)
{
    const int row = PauseRow(name);
    return hal::GameString(row < 0 ? "" : PauseText(row).c_str());
}
extern "C" int GT4_GAME_ABI gt4_seat_step(const char* name, int dir)
{
    const int row = PauseRow(name);
    return row >= 0 && dir != 0 && PauseStep(row, dir > 0 ? 1 : -1);
}
// This car's own numbers put away, or for all cars all of the page as it comes
extern "C" void GT4_GAME_ABI gt4_seat_reset()
{
    if (g_thisCar.load())
    {
        std::lock_guard lock(g_lock);
        Edited() = SeatSettings{};
    }
    else
    {
        {
            std::lock_guard lock(g_lock);
            g_all = SeatSettings{};
        }
        const Settings fresh{};
        Settings& all = GetSettings();
        all.cockpitHead = fresh.cockpitHead, all.cockpitLook = fresh.cockpitLook, all.cockpitLevel = fresh.cockpitLevel;
        all.cockpitSpeedFov = fresh.cockpitSpeedFov, all.cockpitMirrors = fresh.cockpitMirrors;
        g_framing = kFramingStandard, dash::SetMode(dash::kFull);
    }
    g_version++;
    Save();
    g_changed = false;
    Log("cockpit seat: reset (%s)", g_thisCar.load() ? CarKey().c_str() : "all cars");
}

bool SeatWantsWindscreen(float moved[3])
{
    if (!g_measure && (g_screens.load() != kAtWindscreen || !RealScreens()))
        return false;
    if (!SeatViewShown())
        return false;
    std::lock_guard lock(g_lock);
    const auto it = g_known.find(g_car);
    if (it == g_known.end() || it->second.measured || GetTickCount64() - g_drawnAt < 150) // (the picture may be from before a move)
        return false;
    for (int k = 0; k < 3; k++)
        moved[k] = g_drawn[k];
    return true;
}

void SeatWindscreen(float level, float foot)
{
    std::lock_guard lock(g_lock);
    Car& c = g_known[g_car];
    const ULONGLONG now = GetTickCount64();
    if (!c.asked)
        c.asked = now;
    if (foot <= 0) // (a side screen's picture has not all of the car: none only when none of them had it)
    {
        if (c.since || now - c.asked < 2000)
            return;
    }
    else if (!c.since || std::fabs(level - c.level) > 0.01f || std::fabs(foot - c.foot) > 0.02f)
    {
        c.since = now, c.level = level, c.foot = foot;
        return;
    }
    else if (now - c.since < 300)
        return;
    c.measured = true;
    Log("cockpit seat: %s: windscreen %.2f m ahead at eye level, %.2f m at its foot, steering wheel %.2f m: seat %+.0f cm", CarKey().c_str(), level, foot, c.wheel, ForScreens() * 100);
}

// from the game, as the cockpit becomes the view: the car's seat and its steering wheel (its space: front at -z) and the
// eye made from them (src/game/runtime/cockpit.c)
extern "C" void GT4_GAME_ABI gt4_seat_car(const float* seat, const float* wheel, const float* eye)
{
    std::lock_guard lock(g_lock);
    g_car = { seat[0], seat[1], seat[2], wheel[0], wheel[1], wheel[2] };
    std::copy_n(eye, 3, g_eye), g_eyeKnown = true;
    HeadReset();
    const float d = eye[2] - wheel[2];
    Car& c = g_known[g_car];
    c.wheel = d > 0.2f && d < 1.1f ? d : 0.0f;
    c.under = eye[1] - wheel[1];
    // (its windscreen as measured beforehand: every car of the game's; another's is looked for in the race)
    static const struct { float seatY, seatZ, wheelY, wheelZ, up, level, foot; } cars[] = {
#define COCKPIT_CAR(...) { __VA_ARGS__ },
#include "game/include/cockpit_cars.inl"
#undef COCKPIT_CAR
    };
    if (!c.measured && !g_measure)
        for (const auto& k : cars)
            if (k.level >= 0 && std::fabs(k.seatY - seat[1]) + std::fabs(k.seatZ - seat[2]) + std::fabs(k.wheelY - wheel[1]) + std::fabs(k.wheelZ - wheel[2]) < 0.002f)
                c.measured = true, c.level = k.level, c.foot = k.foot;
    g_drawnAt = GetTickCount64();
}

// --- from the race draw. m: the picture's view (world to camera, row vectors: p.x r0 + p.y r1 + p.z r2 + r3); mount: the
// player's camera's place in GT4's table, -1 not the player's camera; ang: the car's body angles (pitch, roll, heading:
// chase_camera.cpp)
extern "C" void GT4_GAME_ABI gt4_seat_move(float* m, int mount, const float* ang)
{
    g_shown = mount == kMount, g_shownAt = GetTickCount64();
    if (mount != kMount || !ang)
        return;
    // the cockpit's camera is fixed to the car, level in it: its own axes are the car's (camera space: x right, y up,
    // forward -z); looking back (L1) it faces the other way along the car's heading (chase_camera.cpp)
    const double forward = std::sin(double(ang[2])) * m[2] + std::cos(double(ang[2])) * m[10];
    g_back = forward < 0;
    SeatSettings s = Now();
    HeadPose head = HeadSeen();
    float own[3];
    const bool owned = dash::CabinEye(own); // (before the lock: the dashboard's code asks for the seat under its own)
    {
        std::lock_guard lock(g_lock);
        if ((g_measure || (g_screens.load() == kAtWindscreen && RealScreens())) && !g_known[g_car].measured)
            head = HeadPose{}; // (its windscreen is being measured from here)
        s.ahead += ForScreens() + ForFraming();
        if (owned) // (this car's driver sits higher or lower than its figures say)
            s.up += own[0], s.ahead += own[1], s.right += own[2];
        if (dash::OwnFigure() && !dash::OursShown()) // (GT4's own driver in an open car is all there but the head: further back is inside them)
            s.ahead = std::max(s.ahead, -0.08f);
        if (g_drawn[0] != s.right || g_drawn[1] != s.up || g_drawn[2] != s.ahead)
            g_drawn[0] = s.right, g_drawn[1] = s.up, g_drawn[2] = s.ahead, g_drawnAt = GetTickCount64();
    }
    // the head about there (what is told of the eye, g_drawn, is without it)
    s.right += head.right, s.up += head.up, s.ahead += head.ahead;
    if (s.up == 0 && s.ahead == 0 && s.right == 0)
        return;
    const float f = forward < 0 ? -1.0f : 1.0f;
    if (static ULONGLONG at = 0; g_trace && GetTickCount64() - at > 1000)
        at = GetTickCount64(), Log("seat: ang %.3f %.3f %.3f camera's right %.3f %.3f %.3f up %.3f %.3f %.3f facing %.3f", ang[0], ang[1], ang[2], m[0], m[4], m[8], m[1], m[5], m[9], forward);
    m[12] -= f * s.right, m[13] -= s.up, m[14] += f * s.ahead;
}

// after the look: the view turned as the head is, and up by the tilt about its own across axis
extern "C" void GT4_GAME_ABI gt4_seat_tilt(float* m, int mount)
{
    if (mount != kMount || MultiviewVr())
        return;
    const bool back = g_back.load();
    const HeadPose head = back ? HeadPose{} : HeadSeen();
    const SeatSettings s0 = Now();
    float framed = 0;
    if (!back)
    {
        std::lock_guard lock(g_lock);
        framed = FramedTilt();
    }
    const double a = double(s0.tilt + (fit::Aimed() ? 0.0f : framed) + head.pitch) * kPi / 180, turn = double((back ? 0 : s0.turn) + head.yaw) * kPi / 180;
    double lean = double(head.roll) * kPi / 180;
    const double level = std::clamp(double(GetSettings().cockpitLevel), 0.0, 100.0) / 100;
    if (a == 0 && turn == 0 && lean == 0 && level == 0)
        return;
    const double c = std::cos(a), s = std::sin(a), ct = std::cos(turn), st = std::sin(turn);
    if (level > 0) // the world's up (its y axis) as this view has it: leaned back over the picture's own
    {
        const double x = m[4] * ct + m[6] * st, up = m[5] * c + (m[6] * ct - m[4] * st) * s;
        lean += level * std::clamp(std::atan2(up < 0 ? -x : x, std::fabs(up)), -0.35, 0.35);
    }
    const double cl = std::cos(lean), sl = std::sin(lean);
    for (int r = 0; r < 4; r++)
    {
        // (camera space: x right, y up, forward -z)
        const double x = m[r * 4] * ct + m[r * 4 + 2] * st, z = m[r * 4 + 2] * ct - m[r * 4] * st, y = m[r * 4 + 1];
        const double up = y * c + z * s;
        m[r * 4] = float(x * cl - up * sl), m[r * 4 + 1] = float(up * cl + x * sl), m[r * 4 + 2] = float(z * c - y * s);
    }
}

// the projection (gt4_chase_projection has its form), before the window's shape widens it
extern "C" void GT4_GAME_ABI gt4_seat_projection(float* p, int mount)
{
    const double fy = std::fabs(double(p[5]));
    if (mount != kMount || fy <= 0)
        return;
    const double own = 2 * std::atan(1 / fy) * 180 / kPi;
    g_ownFov = float(own);
    if (static bool once = false; g_trace && !once)
        once = true, Log("seat: GT4's own field of view %.2f high (p0 %.4f p5 %.4f)", own, p[0], p[5]);
    const double want = BaseFov() + double(Now().fov) + (OwnScreens() ? 0.0 : double(HeadNow().fast) * GetSettings().cockpitSpeedFov);
    if (want == own)
    {
        g_near = 1;
        return;
    }
    const double k = 1 / (fy * std::tan(std::clamp(want, 15.0, 120.0) * kPi / 360));
    g_near = float(std::min(1 / k, 1.0));
    p[0] = float(p[0] * k), p[1] = float(p[1] * k);
    p[4] = float(p[4] * k), p[5] = float(p[5] * k);
}
