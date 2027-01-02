// The cockpit view's dashboard (cockpit_dash.h).
#include "hal/game_abi.h"
#include "cockpit_dash.h"

#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <thread>
#include <unordered_map>
#include <utility>

#include "cockpit_cabin.h"
#include "cockpit_wheel.h"
#include "hal/cockpit_head.h"
#include "hal/cockpit_seat.h"
#include "hal/kernel.h"
#include "hal/mirrors.h"
#include "hal/triple.h"
#include "log.h"
#include "settings.h"
#include "wheel.h"

#if GT4_MACOS
// `s` in white, its middle in the middle of w x h bytes of cover, `size` high (src/platform/macos/boot_screen_mac.cpp)
void gt4_mac_text(const char* s, double size, int w, int h, uint8_t* cover);
constexpr int FW_NORMAL = 400, FW_SEMIBOLD = 600; // (one weight here)
#endif

namespace
{
constexpr float kPi = 3.14159265f;
struct V3
{
    float x = 0, y = 0, z = 0;
    V3 operator+(V3 b) const { return { x + b.x, y + b.y, z + b.z }; }
    V3 operator-(V3 b) const { return { x - b.x, y - b.y, z - b.z }; }
    V3 operator*(float s) const { return { x * s, y * s, z * s }; }
};
float Dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
V3 Cross(V3 a, V3 b) { return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; }
V3 Unit(V3 a)
{
    const float l = std::sqrt(Dot(a, a));
    return l > 1e-9f ? a * (1 / l) : V3{ 0, 1, 0 };
}

std::mutex g_lock;
struct Car { V3 wheel, normal, eye; float radius = 0; bool known = false; } g_car;
struct Scale // as the race's own panel marks the car's dials
{
    bool miles = false;
    int speed = 0, red = 0, revs = 0;
    bool operator==(const Scale&) const = default;
    int RevStep() const { return revs > 10000 ? 2000 : 1000; }
    int RevTop() const { return (revs + RevStep() - 1) / RevStep() * RevStep(); }
    int SpeedStep() const { return miles ? (speed > 160 ? 20 : 10) : speed > 240 ? 40 : 20; }
    int SpeedTop() const { return (speed + SpeedStep() - 1) / SpeedStep() * SpeedStep(); }
} g_scale;
float g_rpm = 0, g_speed = 0, g_steer = 0, g_boost = 0;
float g_along = 0, g_aside = 0; // how the car speeds up and is pushed sideways, as the race has it (a cup's water)
int g_gear = 0;                    // 0 reverse, -1 none (Rygar Edition's real gearboxes)
float g_clutch = -1;               // the driver's own clutch pedal, with those; -1: GT4 works it
float g_throttle = 0, g_brake = 0; // the pedals', 0 to 1
bool g_between = false;            // between two gears
std::atomic<ULONGLONG> g_ownAt{ 0 }, g_valuesAt{ 0 }, g_carAt{ 0 };
std::atomic<int> g_mode{ dash::kFull };
std::atomic<bool> g_shown{ false };
std::vector<dash::CarPiece> g_ownCar;
std::vector<mirror_reach::Car> g_behind; // (OwnCar)
uint32_t g_ownTold = 0, g_ownShape = 0; // how often OwnCar has told it, and the last time its shape was another
std::vector<uint8_t> g_figure; // the driver's arms this picture (cockpit_arms.inl), for the last 4 MB of the meshes
std::atomic<ULONGLONG> g_armsAt{ 0 }; // the driver's arms of ours drawn in the cockpit view
std::atomic<ULONGLONG> g_insteadAt{ 0 }; // a wheel of ours drawn in an open car, in place of its own and its driver

// --- the meshes. A part's own space: x right, y up, z towards the driver
enum { kRim, kSpokes, kHub, kColumn, kFace, kHood, kNeedle, kCap, kGear, kBody = kGear + 16, // the driver (cockpit_arms.inl):
       kHandL = kBody, kHandR = kHandL + 3, kClothPlain = kHandR + 3, kClothStripe, kGauntlet, kStrap, kKnit, kBootMesh, kSole, kTrunkMesh, kBelt, kMeshes };
constexpr float kUpperLong = 0.295f, kForeLong = 0.262f, kThighLong = 0.42f, kShinLong = 0.41f; // a driver's bones (metres)
struct Range { uint32_t mesh, index, verts, indices, shine = 0; } g_range[kMeshes];
std::vector<uint8_t> g_bytes;
uint32_t g_made = 0;
size_t g_builtIn = 0; // the bytes of g_bytes that are ours; after them the player's wheel's
std::shared_ptr<const ownwheel::Model> g_own;
std::vector<Range> g_ownRange;
std::shared_ptr<const cabin::Cabin> g_cabin; // whose meshes are in g_bytes, after the wheel's
std::vector<Range> g_cabinRange;
// other cars' cabins (seen from outside: OthersWanted), after the player's
struct Other { std::shared_ptr<const cabin::Cabin> c; std::vector<Range> ranges; };
std::vector<Other> g_others;

struct Vertex { V3 p; float u, v; V3 n; };
struct Mesh
{
    std::vector<Vertex> v;
    std::vector<uint16_t> i;
    void Grid(int across, int along, bool closed) // the last across * along vertices joined up
    {
        const int from = int(v.size()) - across * along;
        for (int a = 0; a + (closed ? 0 : 1) < along; a++)
            for (int c = 0; c + 1 < across; c++)
            {
                const int b = (a + 1) % along, q[4] = { from + a * across + c, from + a * across + c + 1, from + b * across + c, from + b * across + c + 1 };
                for (const int k : { q[0], q[1], q[2], q[1], q[3], q[2] })
                    i.push_back(uint16_t(k));
            }
    }
    // a tube round a line: `wide` half across in the line's plane (z its normal), `deep` half along z
    template <class P> void Tube(int steps, bool closed, P&& path, float wide, float deep, float widen = 0)
    {
        constexpr int kRound = 13;
        for (int s = 0; s < steps; s++)
        {
            const float t = float(s) / float(closed ? steps : steps - 1), e = 1e-3f;
            const V3 p = path(t), dir = Unit(path(t + e) - path(t - e)), side = Unit(Cross(dir, { 0, 0, 1 })), up = Cross(side, dir);
            const float w = wide * (1 + widen * (1 - t));
            for (int k = 0; k < kRound; k++)
            {
                const float a = 2 * kPi * float(k) / (kRound - 1), c = std::cos(a), z = std::sin(a);
                v.push_back({ p + side * (c * w) + up * (z * deep), 0, 0, Unit(side * (c / w) + up * (z / deep)) });
            }
        }
        Grid(kRound, steps, closed);
    }
    // a shape turned round z: its outline's radius and height, from the middle out
    void Turned(const std::vector<std::pair<float, float>>& line, int steps)
    {
        for (int s = 0; s <= steps; s++)
            for (size_t k = 0; k < line.size(); k++)
            {
                const auto& a = line[k ? k - 1 : 0];
                const auto& b = line[k + 1 < line.size() ? k + 1 : k];
                const float t = 2 * kPi * float(s) / float(steps), c = std::cos(t), d = std::sin(t), nr = -(b.second - a.second), nz = b.first - a.first;
                v.push_back({ { c * line[k].first, d * line[k].first, line[k].second }, 0, 0, Unit({ c * nr, d * nr, nz }) });
            }
        Grid(int(line.size()), steps + 1, false);
    }
    void Quad(float x0, float y0, float x1, float y1, float u0, float v0, float u1, float v1)
    {
        for (int k = 0; k < 4; k++)
            v.push_back({ { k & 1 ? x1 : x0, k & 2 ? y1 : y0, 0 }, k & 1 ? u1 : u0, k & 2 ? v1 : v0, { 0, 0, 1 } });
        Grid(2, 2, false);
    }
};

// The face: its picture's shape and the dials' places on it (its height is 1, its middle 0)
constexpr int kFaceW = 1024, kFaceH = 512, kCellW = 64, kCellH = 64, kCells = 16; // (powers of two, as the GS has its textures)
constexpr float kWide = float(kFaceW) / kFaceH, kDialX = 0.53f, kDialR = 0.42f, kSweep = 120; // (degrees each side of straight up)

void Keep(int n, const Mesh& m)
{
    const bool own = n == kFace || n == kNeedle || (n >= kGear && n < kBody); // (a colour, whole numbers, where the lit ones have a normal)
    const int32_t full[4] = { 128, 128, 128, 128 }, red[4] = { 235, 62, 22, 128 };
    Range& r = g_range[n];
    r.verts = uint32_t(m.v.size()), r.indices = uint32_t(m.i.size()), r.mesh = uint32_t(g_bytes.size());
    for (const Vertex& v : m.v)
    {
        const float uv[3] = { v.u, v.v, 1 }, normal[4] = { v.n.x, v.n.y, v.n.z, 0 };
        uint8_t b[40];
        memcpy(b, &v.p, 12), memcpy(b + 12, uv, 12);
        memcpy(b + 24, !own ? static_cast<const void*>(normal) : n == kNeedle ? red : full, 16);
        g_bytes.insert(g_bytes.end(), b, b + 40);
    }
    r.index = uint32_t(g_bytes.size());
    const uint8_t* at = reinterpret_cast<const uint8_t*>(m.i.data());
    g_bytes.insert(g_bytes.end(), at, at + m.i.size() * 2);
    g_bytes.resize((g_bytes.size() + 15) & ~size_t(15));
}

// The way the car's wheel faces (towards the driver), upright; and its gear lever's foot (false: not known, or none)
static V3 WheelFaces()
{
    const V3 n = g_car.normal;
    const V3 faces = n.z > 0.2f ? Unit({ 0, n.y, n.z }) : Unit({ 0, 0.27f, 0.96f });
    if (!g_cabin || !g_cabin->wheelAt.set || g_cabin->wheelTilt == 0)
        return faces;
    const float a = std::min(std::atan2(faces.y, faces.z) + g_cabin->wheelTilt * 3.14159265f / 180, 1.3f); // (leaned further where the cabin says so)
    return { 0, std::sin(a), std::cos(a) };
}
static bool LeverFoot(V3& at);
constexpr int kOurPictures = 2, kCabinPictures = 256; // (from there on the 3D dashboard's)
#include "cockpit_shift.inl"
#include "cockpit_body.inl"
#include "cockpit_grip.inl"
#include "cockpit_arms.inl"

void MakeMeshes()
{
    g_bytes.clear();
    // the wheel, its rim's radius 1
    Mesh rim;
    rim.Tube(72, true, [](float t) { return V3{ std::cos(2 * kPi * t), std::sin(2 * kPi * t), 0 }; }, 0.085f, 0.085f);
    Keep(kRim, rim);
    Mesh spokes;
    for (const float a : { -4.0f, 184.0f, 270.0f })
    {
        const float c = std::cos(a * kPi / 180), s = std::sin(a * kPi / 180);
        // (the hub lies deeper than the rim)
        spokes.Tube(10, false, [&](float t) { const float r = 0.16f + 0.83f * t; return V3{ c * r, s * r, -0.14f * (1 - t) * (1 - t) }; }, 0.075f, 0.024f, 0.6f);
    }
    Keep(kSpokes, spokes);
    Mesh hub;
    hub.Turned({ { 0.0f, -0.05f }, { 0.10f, -0.053f }, { 0.17f, -0.065f }, { 0.215f, -0.095f }, { 0.23f, -0.15f }, { 0.23f, -0.26f } }, 40);
    Keep(kHub, hub);
    Mesh column;
    column.Turned({ { 0.16f, -0.22f }, { 0.20f, -0.50f }, { 0.24f, -1.2f } }, 24);
    Keep(kColumn, column);
    Mesh face;
    face.Quad(-kWide / 2, -0.5f, kWide / 2, 0.5f, 0, 1, 1, 0);
    Keep(kFace, face);
    // the hood over the dials: an arch with a rolled lip; its section from the face's edge out and towards the driver
    Mesh hood;
    constexpr int kAlong = 49;
    const float line[][2] = { { 0.00f, -0.02f }, { 0.02f, 0.28f }, { 0.035f, 0.325f }, { 0.06f, 0.34f }, { 0.085f, 0.325f }, { 0.10f, 0.28f }, { 0.12f, -0.30f } };
    constexpr int kAcross = int(std::size(line));
    const auto edge = [](float t, float out) { // up the left side, over, down the right
        const float a = kPi * (1.06f - 1.12f * t), c = std::cos(a), s = std::sin(a), p = 0.4f;
        return V3{ std::copysign(std::pow(std::fabs(c), p), c) * (kWide / 2 + out), std::copysign(std::pow(std::fabs(s), p), s) * (0.5f + out), 0 };
    };
    for (int s = 0; s < kAlong; s++)
        for (int k = 0; k < kAcross; k++)
        {
            const float t = float(s) / (kAlong - 1);
            const V3 p = edge(t, line[k][0]), along = Unit(edge(t + 0.01f, line[k][0]) - edge(t - 0.01f, line[k][0]));
            const float* a = line[k ? k - 1 : 0];
            const float* b = line[k + 1 < kAcross ? k + 1 : k];
            const V3 out = Unit(Cross(along, { 0, 0, -1 })), section = Unit(out * (b[0] - a[0]) + V3{ 0, 0, b[1] - a[1] });
            // (outwards at the outer side, towards the driver at the lip, inwards inside)
            hood.v.push_back({ { p.x, p.y, line[k][1] }, 0, 0, Unit(Cross(section, along)) });
        }
    hood.Grid(kAcross, kAlong, false);
    Keep(kHood, hood);
    // a needle, pointing up, the dial's radius 1; and its middle's cap
    Mesh needle;
    for (const auto& [x, y] : { std::pair{ -0.030f, -0.16f }, { 0.030f, -0.16f }, { -0.010f, 0.84f }, { 0.010f, 0.84f } })
        needle.v.push_back({ { x, y, 0 }, 0, 0, { 0, 0, 1 } });
    needle.Grid(2, 2, false);
    Keep(kNeedle, needle);
    Mesh cap;
    cap.Turned({ { 0, 0.045f }, { 0.09f, 0.04f }, { 0.12f, 0.02f }, { 0.125f, 0 } }, 24);
    Keep(kCap, cap);
    for (int k = 0; k < kCells; k++) // the gear: R, 1, 2 ... N (its picture's cells)
    {
        Mesh m;
        m.Quad(-0.5f * kCellW / kCellH, -0.5f, 0.5f * kCellW / kCellH, 0.5f, float(k) / kCells, 1, float(k + 1) / kCells, 0);
        Keep(kGear + k, m);
    }
    MakeArmMeshes();
    g_builtIn = g_bytes.size();
    g_made++;
}

// The player's own wheel's after them, and the car's 3D dashboard's
void Take(const ownwheel::Model* m, std::vector<Range>& ranges, const char* what, const std::vector<cabin::Live>* live = nullptr)
{
    ranges.clear();
    if (m)
        for (const ownwheel::Piece& p : m->pieces)
        {
            Range r{ uint32_t(g_bytes.size()), 0, uint32_t(p.vertices.size()), uint32_t(p.indices.size()) };
            if (g_bytes.size() + p.vertices.size() * 40 + p.indices.size() * 2 + 16 > dash::kBytes - (4u << 20)) // (the last 4 MB: the drivers' arms, renderer/driver.inl)
            {
                Log("%s: %s: too large, some of it left out", what, m->file.c_str());
                break;
            }
            for (const ownwheel::Vertex& v : p.vertices)
            {
                const float uv[3] = { v.uv[0], v.uv[1], 1 }, normal[4] = { v.n[0], v.n[1], v.n[2], 0 };
                // (a picture's as it is at 128, a colour of its own up to 255)
                const float most = p.picture >= 0 ? 128.0f : 255.0f;
                const int32_t full[4] = { int32_t(p.color[0] * most), int32_t(p.color[1] * most), int32_t(p.color[2] * most), 128 };
                uint8_t b[40];
                memcpy(b, v.p, 12), memcpy(b + 12, uv, 12), memcpy(b + 24, p.flat ? static_cast<const void*>(full) : normal, 16);
                g_bytes.insert(g_bytes.end(), b, b + 40);
            }
            r.index = uint32_t(g_bytes.size());
            const uint8_t* at = reinterpret_cast<const uint8_t*>(p.indices.data());
            g_bytes.insert(g_bytes.end(), at, at + p.indices.size() * 2);
            g_bytes.resize((g_bytes.size() + 15) & ~size_t(15));
            const size_t k = ranges.size();
            if (live && k < live->size() && (*live)[k].body && !p.flat && g_bytes.size() + p.vertices.size() * 40 + 16 < dash::kBytes - (4u << 20))
            {
                r.shine = uint32_t(g_bytes.size());
                for (const ownwheel::Vertex& v : p.vertices) // (the light a point gets is in its direction's length)
                {
                    const float l = std::max(std::sqrt(v.n[0] * v.n[0] + v.n[1] * v.n[1] + v.n[2] * v.n[2]), 1e-6f), n[3] = { v.n[0] / l, v.n[1] / l, v.n[2] / l };
                    const int32_t open = int32_t(128 * std::min(l, 1.0f)), c[4] = { open, open, open, 128 };
                    uint8_t b[40];
                    memcpy(b, v.p, 12), memcpy(b + 12, n, 12), memcpy(b + 24, c, 16);
                    g_bytes.insert(g_bytes.end(), b, b + 40);
                }
                g_bytes.resize((g_bytes.size() + 15) & ~size_t(15));
            }
            ranges.push_back(r);
        }
}
void Retake()
{
    g_bytes.resize(g_builtIn);
    Take(g_own.get(), g_ownRange, "steering wheel");
    Take(g_cabin ? &g_cabin->model : nullptr, g_cabinRange, "cabin", g_cabin ? &g_cabin->live : nullptr);
    for (Other& o : g_others)
        Take(&o.c->model, o.ranges, "another car's cabin");
    g_made++;
}
// An open car's cabin, once its driver can sit in it: what cabin::Now gives, then that with GT4's wheel's place (made on a thread of
// its own)
struct Seating
{
    std::shared_ptr<const cabin::Cabin> of, made; // made: null till then
    V3 wheel;
    bool making = false;
    V3 lever;                 // its gear lever's foot, as the renderer saw it
    float turn = 0;           // GT4's own wheel's turn (radians, + left)
    ULONGLONG leverAt = 0, turnAt = 0;
} g_seating;
static bool LeverFoot(V3& at)
{
    if (g_cabin->leverAt.set)
        return at = { g_cabin->leverAt.at[0], g_cabin->leverAt.at[1], g_cabin->leverAt.at[2] }, true;
    return at = g_seating.lever, g_seating.leverAt != 0;
}
std::shared_ptr<const cabin::Cabin> SeatedNow(const std::shared_ptr<const cabin::Cabin>& c)
{
    Seating& s = g_seating;
    if (!c || c->wheelAt.set || c->arms.off || !GetSettings().driverArms)
        return c;
    if (s.of != c)
        s = {}, s.of = c;
    const bool known = g_car.known && g_car.radius > 0.1f;
    const V3 off = g_car.wheel - s.wheel;
    if (known && !s.making && (!s.made || Dot(off, off) > 0.01f * 0.01f))
    {
        s.making = true, s.wheel = g_car.wheel;
        std::thread([c, w = g_car.wheel, r = g_car.radius] {
            const float at[3] = { w.x, w.y, w.z };
            auto made = cabin::Seated(c, at, r);
            std::lock_guard lock(g_lock);
            if (g_seating.of == c)
                g_seating.made = std::move(made), g_seating.making = false;
        }).detach();
    }
    return s.made ? s.made : c;
}
void TakeOwn()
{
    const auto m = ownwheel::Chosen();
    const auto c = SeatedNow(cabin::Now());
    if (m == g_own && c == g_cabin)
        return;
    g_own = m, g_cabin = c;
    Retake();
}

// --- the pictures
struct Canvas
{
    int w, h;
    std::vector<float> c; // red, green, blue
    Canvas(int w_, int h_) : w(w_), h(h_), c(size_t(w_) * size_t(h_) * 3) {}
    void Mix(int x, int y, const float* rgb, float a)
    {
        if (a <= 0 || x < 0 || y < 0 || x >= w || y >= h)
            return;
        float* p = &c[(size_t(y) * size_t(w) + size_t(x)) * 3];
        for (int k = 0; k < 3; k++)
            p[k] += (rgb[k] - p[k]) * std::min(a, 1.0f);
    }
    // text with its middle at x, y, `size` high: drawn four times as large by Windows (or macOS), averaged
    void Text(const std::string& s, float x, float y, float size, const float* rgb, int weight = FW_SEMIBOLD)
    {
        constexpr int K = 4;
        const int tw = (int(size * float(s.size())) + 8) * K, th = int(size * 1.6f) * K;
        const int x0 = int(std::lround(x)) - tw / K / 2, y0 = int(std::lround(y)) - th / K / 2;
#if GT4_MACOS
        std::vector<uint8_t> cover(size_t(tw) * size_t(th));
        gt4_mac_text(s.c_str(), size * K, tw, th, cover.data());
        for (int j = 0; j < th / K; j++)
            for (int i = 0; i < tw / K; i++)
            {
                int sum = 0;
                for (int b = 0; b < K; b++)
                    for (int a = 0; a < K; a++)
                        sum += cover[size_t(j * K + b) * size_t(tw) + size_t(i * K + a)];
                Mix(x0 + i, y0 + j, rgb, float(sum) / (255.0f * K * K));
            }
#else
        BITMAPINFO bi{};
        bi.bmiHeader.biSize = sizeof bi.bmiHeader, bi.bmiHeader.biWidth = tw, bi.bmiHeader.biHeight = -th;
        bi.bmiHeader.biPlanes = 1, bi.bmiHeader.biBitCount = 32, bi.bmiHeader.biCompression = BI_RGB;
        void* bits = nullptr;
        const HDC dc = CreateCompatibleDC(nullptr);
        const HBITMAP bmp = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
        const HFONT font = CreateFontA(-int(size * K), 0, 0, 0, weight, 0, 0, 0, ANSI_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, "Bahnschrift");
        if (dc && bmp && font && bits)
        {
            const HGDIOBJ ob = SelectObject(dc, bmp), of = SelectObject(dc, font);
            SetBkMode(dc, TRANSPARENT), SetTextColor(dc, RGB(255, 255, 255));
            RECT r{ 0, 0, tw, th };
            DrawTextA(dc, s.c_str(), int(s.size()), &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOCLIP);
            GdiFlush();
            const uint8_t* px = static_cast<const uint8_t*>(bits);
            for (int j = 0; j < th / K; j++)
                for (int i = 0; i < tw / K; i++)
                {
                    int sum = 0;
                    for (int b = 0; b < K; b++)
                        for (int a = 0; a < K; a++)
                            sum += px[(size_t(j * K + b) * size_t(tw) + size_t(i * K + a)) * 4 + 1];
                    Mix(x0 + i, y0 + j, rgb, float(sum) / (255.0f * K * K));
                }
            SelectObject(dc, ob), SelectObject(dc, of);
        }
        DeleteObject(font), DeleteObject(bmp), DeleteDC(dc);
#endif
    }
    std::shared_ptr<const hal::GsTexture> Out(uint64_t hash) const
    {
        auto t = std::make_shared<hal::GsTexture>();
        t->w = uint32_t(w), t->h = uint32_t(h), t->hash = hash, t->pixels.resize(size_t(w) * size_t(h));
        for (size_t i = 0; i < t->pixels.size(); i++)
        {
            uint32_t p = 0xFF000000u;
            for (size_t k = 0; k < 3; k++)
                p |= uint32_t(std::clamp(c[i * 3 + k], 0.0f, 1.0f) * 255 + 0.5f) << (8 * k);
            t->pixels[i] = p;
        }
        return t;
    }
};
constexpr int kOtherPictures = 4096, kOtherEach = 256; // (other cars' cabins': each so many)
std::shared_ptr<const hal::GsTexture> g_picture[kOurPictures];
Scale g_pictured;

constexpr float kWhite[3] = { 0.93f, 0.94f, 0.92f }, kRed[3] = { 0.90f, 0.11f, 0.06f }, kGrey[3] = { 0.55f, 0.57f, 0.58f };

void Dial(Canvas& c, float cx, float cy, float r, int top, int each, int parts, float red, int divide, const char* unit)
{
    const float steps = float(top) / float(each), fine = steps * float(parts);
    for (int y = int(cy - r - 8); y <= int(cy + r + 8); y++)
        for (int x = int(cx - r - 8); x <= int(cx + r + 8); x++)
        {
            const float dx = float(x) + 0.5f - cx, dy = cy - float(y) - 0.5f, d = std::sqrt(dx * dx + dy * dy), a = std::atan2(dx, dy) * 180 / kPi;
            const float ground = 0.030f + 0.025f * std::clamp(dy / r, -1.0f, 1.0f), g[3] = { ground, ground, ground * 1.08f };
            c.Mix(x, y, g, r - d + 0.5f);
            const float lit = 0.26f + 0.18f * (dx * -0.4f + dy) / (d + 1), m[3] = { lit, lit, lit * 1.03f };
            c.Mix(x, y, m, 4.5f - std::fabs(d - r - 2)); // (the ring)
            if (a < -kSweep - 3 || a > kSweep + 3)
                continue;
            // the nearest mark, and how far from it
            const float at = (a + kSweep) / (2 * kSweep) * fine, n = std::round(at), off = std::fabs(at - n) / fine * 2 * kSweep * kPi / 180 * d;
            const bool big = int(n) % parts == 0, half = parts % 2 == 0 && int(n) % (parts / 2) == 0;
            const float value = n / fine * float(top), in = r * (big ? 0.79f : half ? 0.84f : 0.87f), wide = r * (big ? 0.016f : 0.009f);
            c.Mix(x, y, red > 0 && value >= red - 1 ? kRed : kWhite, std::min({ wide - off + 0.5f, d - in + 0.5f, r * 0.94f - d + 0.5f }));
            if (red > 0 && a >= red / float(top) * 2 * kSweep - kSweep && a <= kSweep)
                c.Mix(x, y, kRed, std::min(d - r * 0.90f + 0.5f, r * 0.94f - d + 0.5f));
        }
    for (int k = 0; k <= int(steps); k++)
    {
        const float a = (float(k) / steps * 2 * kSweep - kSweep) * kPi / 180;
        c.Text(std::to_string(k * each / divide), cx + std::sin(a) * r * 0.64f, cy - std::cos(a) * r * 0.64f, r * (steps > 10 ? 0.16f : 0.20f), red > 0 && float(k * each) >= red ? kRed : kWhite);
    }
    c.Text(unit, cx, cy + r * 0.34f, r * 0.125f, kGrey, FW_NORMAL);
}

void MakePictures(const Scale& s)
{
    const ULONGLONG t0 = GetTickCount64();
    Canvas c(kFaceW, kFaceH);
    for (int y = 0; y < kFaceH; y++)
        for (int x = 0; x < kFaceW; x++)
        {
            const float g = 0.020f + 0.012f * (1 - float(y) / kFaceH), p[3] = { g, g, g };
            c.Mix(x, y, p, 1);
        }
    const float r = kDialR * kFaceH;
    Dial(c, kFaceW * 0.5f - kDialX * kFaceH, kFaceH * 0.5f, r, s.RevTop(), s.RevStep(), 4, float(s.red), 1000, "x1000 rpm");
    Dial(c, kFaceW * 0.5f + kDialX * kFaceH, kFaceH * 0.5f, r, s.SpeedTop(), s.SpeedStep(), s.SpeedStep() == 40 ? 4 : 2, 0, 1, s.miles ? "mph" : "km/h");
    constexpr uint64_t kMixed = 0x9E3779B97F4A7C15ull;
    g_picture[0] = c.Out((0xDA5B0A2D00000000ull ^ (uint64_t(s.miles) << 44) ^ (uint64_t(s.speed) << 24) ^ (uint64_t(s.red / 100) << 12) ^ uint64_t(s.revs / 100)) * kMixed);
    if (!g_picture[1])
    {
        Canvas g(kCellW * kCells, kCellH);
        std::fill(g.c.begin(), g.c.end(), 0.028f);
        for (int k = 0; k < 10; k++)
            g.Text(k ? std::to_string(k) : "R", (float(k) + 0.5f) * kCellW, kCellH * 0.5f, kCellH * 0.85f, kWhite);
        g.Text("N", (float(kCells) - 0.5f) * kCellW, kCellH * 0.5f, kCellH * 0.85f, kWhite);
        g_picture[1] = g.Out(0xDA5B0A2D6EA20001ull * kMixed);
    }
    g_pictured = s;
    Log("cockpit dashboard: dials to %d rpm (red from %d) and %d %s, drawn in %llu ms", s.revs, s.red, s.speed, s.miles ? "mph" : "km/h", GetTickCount64() - t0);
}
}

namespace dash
{
const char* const kModes[4] = { "off", "dials", "full", "wheel" };
int Mode() { return g_mode.load(); }
void SetMode(int mode) { g_mode = std::clamp(mode, 0, 3); }
bool SettingsKey(const std::string& key, const std::string& value)
{
    if (key != "cockpit_dash")
        return false;
    g_mode = value == "dials" ? kDials : value == "wheel" ? kWheelOnly : value == "off" || value == "false" || value == "0" || value == "no" ? kOff : kFull;
    return true;
}

bool Meshes(std::vector<uint8_t>& out, uint32_t& seen)
{
    std::lock_guard lock(g_lock);
    if (g_made == seen || g_bytes.empty())
        return false;
    seen = g_made, out = g_bytes;
    return true;
}
bool Shown() { return g_shown.load(); }
bool OursShown() { return GetTickCount64() - g_armsAt.load() < 500; }
void MakeHands() { HandOf(); }
bool OwnFigure() { return GetTickCount64() - g_ownAt.load() < 1000; }
std::shared_ptr<const hal::GsTexture> Picture(int n)
{
    std::lock_guard lock(g_lock);
    if (n < kOurPictures)
        return n >= 0 ? g_picture[n] : nullptr;
    if (n >= kOtherPictures)
    {
        const size_t o = size_t(n - kOtherPictures) / kOtherEach, k = size_t(n - kOtherPictures) % kOtherEach;
        return o < g_others.size() && k < g_others[o].c->model.pictures.size() ? g_others[o].c->model.pictures[k] : nullptr;
    }
    if (n >= kCabinPictures)
        return g_cabin && size_t(n - kCabinPictures) < g_cabin->model.pictures.size() ? g_cabin->model.pictures[size_t(n - kCabinPictures)] : nullptr;
    return g_own && size_t(n - kOurPictures) < g_own->pictures.size() ? g_own->pictures[size_t(n - kOurPictures)] : nullptr;
}
bool CabinThere()
{
    std::lock_guard lock(g_lock);
    return SeatViewShown() && g_cabin && cabin::On() && !g_cabinRange.empty();
}
static std::atomic<bool> g_dented{ false }; // the player's car has dents (RoomPart)
bool Hides(uint64_t texture, uint32_t triangles, uint32_t points, const float* first, std::vector<std::pair<uint32_t, uint32_t>>* only)
{
    std::lock_guard lock(g_lock);
    if (!SeatViewShown() || !g_cabin || !cabin::On() || g_cabinRange.empty())
        return false;
    bool any = false;
    std::vector<std::pair<uint32_t, uint32_t>> runs; // (of all the lists' entries for it: a piece may hold both door mirrors)
    for (const auto* list : { &g_cabin->hidden, &g_cabin->doorMirrors })
      for (const cabin::Cabin::Hidden& h : *list)
        if ((h.texture == texture || h.texture == ~0ull) && (!h.triangles || h.triangles == triangles) && (!h.points || h.points == points) &&
            (!h.placed || (first && std::fabs(first[0] - h.at[0]) + std::fabs(first[1] - h.at[1]) + std::fabs(first[2] - h.at[2]) < 0.015f)))
        {
            any = true;
            if (h.only.empty()) // (all of it)
            {
                if (only)
                    only->clear();
                return true;
            }
            runs.insert(runs.end(), h.only.begin(), h.only.end());
        }
    // (a dent moves a piece's first point up to 45 cm, never up or down: GT4's own mirror stood before ours from the first hit that
    // did. The nearest entry for a piece just like it, at its height)
    if (!any && first && g_dented)
    {
        const cabin::Cabin::Hidden* nearest = nullptr;
        float least = 0.5f;
        const auto bent = [&](const cabin::Cabin::Hidden& h) {
            return h.placed && (h.texture == texture || h.texture == ~0ull) && h.triangles && h.triangles == triangles && h.points && h.points == points && std::fabs(first[1] - h.at[1]) < 0.015f;
        };
        for (const auto* list : { &g_cabin->hidden, &g_cabin->doorMirrors })
            for (const cabin::Cabin::Hidden& h : *list)
                if (const float off = std::hypot(first[0] - h.at[0], first[2] - h.at[2]); bent(h) && off < least)
                    least = off, nearest = &h;
        for (const auto* list : { &g_cabin->hidden, &g_cabin->doorMirrors })
            for (const cabin::Cabin::Hidden& h : *list)
                if (nearest && bent(h) && std::hypot(nearest->at[0] - h.at[0], nearest->at[2] - h.at[2]) < 0.015f)
                {
                    any = true;
                    if (h.only.empty())
                    {
                        if (only)
                            only->clear();
                        return true;
                    }
                    runs.insert(runs.end(), h.only.begin(), h.only.end());
                }
    }
    if (any && only)
    {
        std::sort(runs.begin(), runs.end());
        only->clear();
        for (const auto& r : runs)
            if (!only->empty() && r.first <= only->back().second + 1)
                only->back().second = std::max(only->back().second, r.second);
            else
                only->push_back(r);
    }
    return any;
}
bool DoorMirrorsAt(float at[4])
{
    std::lock_guard lock(g_lock);
    static std::weak_ptr<const cabin::Cabin> of;
    static float is[4];
    static bool any = false;
    if (g_cabin && of.lock() != g_cabin)
    {
        of = g_cabin, any = false;
        float lo[3] = { 1e30f, 1e30f, 1e30f }, hi[3] = { -1e30f, -1e30f, -1e30f };
        for (size_t k = 0; k < g_cabin->model.pieces.size(); k++)
            if (g_cabin->live[k].door)
                for (const auto& v : g_cabin->model.pieces[k].vertices)
                {
                    const float p[3] = { std::fabs(v.p[0]), v.p[1], v.p[2] };
                    for (int c = 0; c < 3; c++)
                        lo[c] = std::min(lo[c], p[c]), hi[c] = std::max(hi[c], p[c]);
                    any = true;
                }
        is[0] = lo[0] + 0.3f * (hi[0] - lo[0]), is[1] = (lo[1] + hi[1]) / 2, is[2] = (lo[2] + hi[2]) / 2;
        is[3] = std::min(std::max(hi[1] - lo[1], hi[2] - lo[2]) / 2 + 0.03f, 0.25f);
    }
    std::copy(is, is + 4, at);
    return g_cabin && any;
}
int MirrorPaint(uint32_t& triangles, uint32_t& points, float at[3], float uv[7][2])
{
    std::lock_guard lock(g_lock);
    if (!g_cabin)
        return 0;
    const auto& q = g_cabin->paintAt;
    triangles = q.triangles, points = q.points, std::copy(q.at, q.at + 3, at), std::memcpy(uv, q.uv, sizeof q.uv);
    return q.many;
}
void OwnCar(std::vector<CarPiece>&& pieces, std::vector<mirror_reach::Car>&& behind)
{
    std::lock_guard lock(g_lock);
    g_behind = std::move(behind);
    // The body stands still in the car and only its light changes: a piece where it was (within a millimetre: its place is worked
    // out from what GT4 draws with) keeps its points and its number, and what is made of its shape is kept too (FlankParts)
    static uint32_t shapes = 0;
    const auto same = [](const CarPiece& a, const CarPiece& b) {
        if (a.points.size() != b.points.size() || a.order != b.order || a.oneSided != b.oneSided || a.over != b.over)
            return false;
        for (size_t i = 0; i < a.points.size(); i++)
            for (int c = 0; c < 3; c++)
                if (!(std::fabs(a.points[i].p[c] - b.points[i].p[c]) < 0.001f))
                    return false;
        return true;
    };
    bool other = pieces.size() != g_ownCar.size();
    for (size_t k = 0; k < pieces.size(); k++)
    {
        CarPiece& now = pieces[k];
        const CarPiece* was = k < g_ownCar.size() && same(now, g_ownCar[k]) ? &g_ownCar[k] : nullptr;
        if (!was)
        {
            other = true;
            for (const CarPiece& q : g_ownCar)
                if (same(now, q))
                {
                    was = &q;
                    break;
                }
        }
        now.shape = was ? was->shape : ++shapes;
        for (size_t i = 0; was && i < now.points.size(); i++)
            std::copy_n(was->points[i].p, 3, now.points[i].p), std::copy_n(was->points[i].n, 3, now.points[i].n);
    }
    g_ownTold++, g_ownShape += other;
    g_ownCar = std::move(pieces);
}
bool WantsWheel(float at[3])
{
    std::lock_guard lock(g_lock);
    at[0] = g_car.wheel.x, at[1] = g_car.wheel.y, at[2] = g_car.wheel.z;
    return SeatViewShown() && g_cabin && g_cabin->gt4s;
}
void WheelIs(const double x[3])
{
    std::lock_guard lock(g_lock);
    const V3 n = WheelFaces(), right{ 1, 0, 0 }, up = Unit(Cross(n, right)), way{ float(x[0]), float(x[1]), float(x[2]) };
    const float turn = std::atan2(Dot(way, up), Dot(way, right)), was = std::remainder(g_seating.turn, 2 * kPi);
    g_seating.turn += std::remainder(turn - was, 2 * kPi), g_seating.turnAt = GetTickCount64(); // (more than half round, too)
    if (std::fabs(g_steer) < 0.02f && std::fabs(g_seating.turn) > kPi)
        g_seating.turn = turn;
}
void LeverIs(const double at[3])
{
    std::lock_guard lock(g_lock);
    g_seating.lever = { float(at[0]), float(at[1]), float(at[2]) }, g_seating.leverAt = GetTickCount64();
}
uint64_t Lever()
{
    std::lock_guard lock(g_lock);
    return SeatViewShown() && g_cabin && cabin::On() && !g_cabinRange.empty() ? g_cabin->lever : 0;
}
void TakeFigure(std::vector<uint8_t>& into)
{
    std::lock_guard lock(g_lock);
    into.clear(), into.swap(g_figure);
}
bool Replacing() { return GetTickCount64() - g_insteadAt.load() < 500; }
uint64_t Wheel()
{
    std::lock_guard lock(g_lock);
    return SeatViewShown() && g_cabin && cabin::On() && !g_cabinRange.empty() && !Replacing() ? g_cabin->wheel : 0;
}
bool WheelStands(float at[3])
{
    std::lock_guard lock(g_lock);
    at[0] = g_car.wheel.x, at[1] = g_car.wheel.y, at[2] = g_car.wheel.z;
    return SeatViewShown() && g_cabin && cabin::On() && !g_cabinRange.empty() && !g_cabin->gt4s;
}
bool Replaced(const float at[3])
{
    std::lock_guard lock(g_lock);
    const V3 d = V3{ at[0], at[1], at[2] } - g_car.wheel;
    return Dot(d, d) < 0.09f * 0.09f;
}

bool CabinEye(float at[3])
{
    std::lock_guard lock(g_lock);
    at[0] = at[1] = at[2] = 0;
    if (!g_cabin || !cabin::On() || g_cabinRange.empty())
        return false;
    at[0] = g_cabin->eye[0], at[1] = g_cabin->eye[1], at[2] = g_cabin->eye[2];
    return true;
}

bool SeatEye(float at[3])
{
    static float last[3] = {};
    static bool known = false;
    if (std::unique_lock lock(g_lock, std::try_to_lock); lock)
        if (known = g_cabin && g_car.known; known)
            last[0] = g_car.eye.x + g_cabin->eye[2], last[1] = g_car.eye.y + g_cabin->eye[0], last[2] = g_car.eye.z - g_cabin->eye[1];
    std::copy(last, last + 3, at);
    return known;
}

// How the steering wheel is turned now (radians, to the left +): as the player's own wheel is, or as the car steers. A GT wheel
// (Cabin::shaped) turns 120 degrees each way and no further
constexpr float kGtLock = 120 * kPi / 180;
static float WheelTurn(const ownwheel::Settings& set)
{
    const bool gt = g_cabin && g_cabin->shaped && !g_own;
    if (g_cabin && g_cabin->gt4s) // (GT4 turns it: the hands go with it)
        return g_seating.turn;
    // GT4_TURN_TEST=<degrees>[,<degrees a second>] (tests): to and fro this far each way, from 15 s in
    static const char* const test = std::getenv("GT4_TURN_TEST");
    if (test)
    {
        const char* rate = strchr(test, ',');
        if (rate && atof(rate + 1) == 0) // (a rate of 0: there, and held)
            return float(std::copysign(std::min({ std::fabs(atof(test)), std::max(hal::GameSeconds() - 15.0, 0.0) * 300, gt ? 120.0 : 1e9 }), atof(test))) * kPi / 180;
        const double most = gt ? std::min(atof(test), 120.0) : atof(test), t = std::max(hal::GameSeconds() - 15.0, 0.0) * (rate ? atof(rate + 1) : 180.0) / std::max(most, 1.0);
        const double w = std::fmod(t + 1, 4.0); // (0 to 1, back through 0 to -1, and up again)
        return float((w < 2 ? w - 1 : 3 - w) * most) * kPi / 180;
    }
    if (WheelInput in; !set.withCar && WheelRead(in))
    {
        const float turn = -float(in.steer) / 32767.0f * 450.0f * kPi / 180; // (900 degrees from end to end: wheel.h)
        // (a GT wheel goes with the player's for the first 60 degrees, then less and less, up to its lock)
        constexpr float kWith = kGtLock / 2;
        if (const float far2 = std::fabs(turn) - kWith; gt && far2 > 0)
            return std::copysign(kWith + (kGtLock - kWith) * (1 - std::exp(-far2 / (kGtLock - kWith))), turn);
        return turn;
    }
    // (the steering is told once a race step, and jumps: led there by the clock, once a picture)
    static WheelEase ease;
    static ULONGLONG of = 0;
    static LARGE_INTEGER last{};
    static float at = 0;
    LARGE_INTEGER now, f;
    QueryPerformanceCounter(&now), QueryPerformanceFrequency(&f);
    const float dt = float(double(now.QuadPart - last.QuadPart) / double(f.QuadPart));
    if (const ULONGLONG car = g_carAt.load(); of != car)
        of = car, ease.Reset();
    else if (dt < 0.0005f) // (the same picture's: the wheel, then the hands on it)
        return at;
    last = now;
    static const bool raw = std::getenv("GT4_WHEEL_RAW") != nullptr; // (tests: as it was)
    // (a corner taken with a tenth of the lock is a quarter of a turn or so for the hands, as in a real car)
    return at = raw ? -g_steer * 2.1f : ease.To(-(gt ? kGtLock : 2.6f) * g_steer * (1.7f - 0.7f * std::fabs(g_steer)), dt);
}
static void Rows(float (&at)[3][4], V3 x, V3 y, V3 z, const float* place)
{
    const float rows[3][4] = { { x.x, y.x, z.x, place[0] }, { x.y, y.y, z.y, place[1] }, { x.z, y.z, z.z, place[2] } };
    std::memcpy(at, rows, sizeof rows);
}
#include "cockpit_mirrors.inl"
// A cup's water: how its surface leans (rises to the right, x; to the back, z), a sloshing spring pushed by how the car speeds
// up, brakes and turns. Once a frame.
static void Slosh(float (&slope)[2], float radius, float rim)
{
    static float s[2] = {}, v[2] = {};
    static LARGE_INTEGER last{};
    LARGE_INTEGER now, f;
    QueryPerformanceCounter(&now), QueryPerformanceFrequency(&f);
    float dt = last.QuadPart ? float(double(now.QuadPart - last.QuadPart) / double(f.QuadPart)) : 0.0f;
    last = now;
    dt = std::min(dt, 0.1f);
    const bool racing = GetTickCount64() - g_valuesAt.load() < 300; // (paused or between races: it settles)
    const float g = 9.81f, want[2] = { racing ? std::clamp(-g_aside / g, -1.5f, 1.5f) : 0.0f, racing ? std::clamp(g_along / g, -1.5f, 1.5f) : 0.0f };
    const float w = std::sqrt(g * 1.841f / radius), damp = 0.06f, most = std::max(rim / radius, 0.05f); // (a round cup's first sloshing mode, deep water; most: at the rim)
    for (int k = 0; k < 2; k++)
        for (float t = 0; t < dt; t += 0.002f)
        {
            const float h = std::min(0.002f, dt - t);
            v[k] += (w * w * (want[k] - s[k]) - 2 * damp * w * v[k]) * h, s[k] += v[k] * h;
            if (std::fabs(s[k]) > most) // (it would spill: it climbs the side and falls back)
                s[k] = std::copysign(most, s[k]), v[k] *= -0.3f;
        }
    // the road's small shakes on top, the faster the more
    static float clock = 0;
    clock += dt;
    const float shake = racing ? 0.012f * std::clamp(std::fabs(g_speed) / 120.0f, 0.0f, 1.0f) : 0.0f;
    slope[0] = s[0] + shake * std::sin(clock * 2 * kPi * 7.3f), slope[1] = s[1] + shake * std::sin(clock * 2 * kPi * 9.1f + 1.3f);
    static const bool trace = std::getenv("GT4_DASH_LOG") != nullptr;
    if (static ULONGLONG at = 0; trace && racing && GetTickCount64() - at > 500)
        at = GetTickCount64(), Log("cockpit water: along %.2f aside %.2f, slope %.3f %.3f", g_along, g_aside, slope[0], slope[1]);
}

// The car's 3D dashboard, where it stands in the car; what it shows live as the race has it
static bool Turned(const float eye[3]) // (g_lock held)
{
    return std::fabs(-eye[0] - g_car.eye.x) + std::fabs(-eye[2] - g_car.eye.z) < std::fabs(eye[0] - g_car.eye.x) + std::fabs(eye[2] - g_car.eye.z);
}
bool LooksTurned(const float eye[3])
{
    std::lock_guard lock(g_lock);
    return SeatViewShown() && g_car.known && Turned(eye);
}
static float g_lining[4] = {}; // the lining as the last Parts lit it (Lining), 1 once it is known, 2 in the body's paint
bool Lining(float out[3], bool& painted)
{
    painted = g_lining[3] > 1;
    std::copy_n(g_lining, 3, out);
    return g_lining[3] > 0;
}
static float BlackLift(const ownwheel::Piece& from, float tone);
static float g_deckLight = 0; // (how light the last Parts were)
bool Deck(DeckTop& out)
{
    static std::weak_ptr<const cabin::Cabin> of;
    static DeckTop top;
    std::lock_guard lock(g_lock);
    if (!g_cabin || !g_cabin->wheelIs.set)
        return false;
    if (of.lock() != g_cabin)
    {
        of = g_cabin, top = {};
        // (what faces up ahead of the steering wheel, about as high as its upper half. The height most of it has, and the whole of it
        // as seen from above: a picture of its colours in full light, with their soft shadows)
        constexpr int kW = 256, kH = 128;
        const float* wheel = g_cabin->wheelIs.at;
        struct Bit { float p[3][3], uv[3][2], open[3], colour[3], area; const hal::GsTexture* t; };
        std::vector<Bit> bits;
        double all = 0;
        const auto& pictures = g_cabin->model.pictures;
        for (size_t k = 0; k < g_cabin->model.pieces.size(); k++)
        {
            const ownwheel::Piece& p = g_cabin->model.pieces[k];
            const cabin::Live& live = g_cabin->live[k];
            if (p.blend || p.cut || live.glow || live.wheel || live.lever || live.head || live.kind != cabin::Live::kAlways)
                continue;
            const hal::GsTexture* t = p.picture >= 0 && size_t(p.picture) < pictures.size() ? pictures[size_t(p.picture)].get() : nullptr;
            const float most = (p.picture >= 0 ? 0.55f * 255 / 128 : 1.0f) * (g_cabin->closed ? 1.0f : 0.62f) * live.tone * BlackLift(p, live.tone);
            for (size_t i = 0; i + 2 < p.indices.size(); i += 3)
            {
                const ownwheel::Vertex* v[3] = { &p.vertices[p.indices[i]], &p.vertices[p.indices[i + 1]], &p.vertices[p.indices[i + 2]] };
                float at[3], n[3];
                for (int c = 0; c < 3; c++)
                    at[c] = (v[0]->p[c] + v[1]->p[c] + v[2]->p[c]) / 3, n[c] = v[0]->n[c] + v[1]->n[c] + v[2]->n[c];
                if (std::fabs(at[0]) > 0.85f || at[2] > wheel[2] - 0.06f || at[2] < wheel[2] - 1.2f || at[1] < wheel[1] - 0.08f || at[1] > wheel[1] + 0.35f || n[1] <= 0.05f)
                    continue;
                const float up = n[1] / std::max(std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]), 1e-6f);
                Bit b;
                b.t = t && !t->pixels.empty() && t->w > 0 && t->h > 0 ? t : nullptr;
                for (int q = 0; q < 3; q++)
                {
                    const float* m = v[q]->n;
                    const float l = std::max(std::sqrt(m[0] * m[0] + m[1] * m[1] + m[2] * m[2]), 1e-6f);
                    std::copy_n(v[q]->p, 3, b.p[q]), std::copy_n(v[q]->uv, 2, b.uv[q]);
                    b.open[q] = std::clamp(l, 0.1f, 1.0f) * (0.45f + 0.55f * std::clamp(m[1] / l, 0.0f, 1.0f));
                }
                b.area = std::fabs((b.p[1][0] - b.p[0][0]) * (b.p[2][2] - b.p[0][2]) - (b.p[2][0] - b.p[0][0]) * (b.p[1][2] - b.p[0][2])) / 2;
                for (int c = 0; c < 3; c++)
                    b.colour[c] = 212.0f / 255 * most * p.color[c];
                if (up > 0.6f)
                    all += b.area;
                else
                    b.area = -1; // (seen, but none of its height)
                bits.push_back(b);
            }
        }
        if (all <= 0.03) // (square metres; none known: glass with nothing in it)
        {
            auto t = std::make_shared<hal::GsTexture>();
            t->w = t->h = 8, t->pixels.assign(64, 0xFF000000u), t->hash = 0x676C617373ull;
            top.y = wheel[1] + 0.05f, top.front = wheel[2] - 0.9f, top.back = wheel[2] - 0.3f, top.picture = t;
            Log("glass: no dashboard's top (%zu bits, %.3f, wheel %.2f %.2f; %s)", bits.size(), all, wheel[1], wheel[2], g_cabin->name.c_str());
        }
        else
        {
            const auto part = [&](int axis, double of) { // (this much of the area is not beyond there)
                std::sort(bits.begin(), bits.end(), [&](const Bit& a, const Bit& b) { return a.p[0][axis] < b.p[0][axis]; });
                double upTo = 0;
                for (const Bit& b : bits)
                    if (b.area > 0 && (upTo += b.area) >= all * of)
                        return b.p[0][axis];
                return bits.back().p[0][axis];
            };
            top.y = part(1, 0.6), top.front = part(2, 0.01) - 0.03f, top.back = part(2, 0.98) + 0.03f;
            std::vector<float> height(kW * kH, -1e9f), light(kW * kH * 3, 0.0f), soft;
            const float wide = (top.back - top.front) / kH;
            for (const Bit& b : bits)
            {
                float x[3], z[3];
                for (int q = 0; q < 3; q++)
                    x[q] = (b.p[q][0] + 0.8f) / 1.6f * kW - 0.5f, z[q] = (b.p[q][2] - top.front) / wide - 0.5f;
                const float det = (x[1] - x[0]) * (z[2] - z[0]) - (x[2] - x[0]) * (z[1] - z[0]);
                if (std::fabs(det) < 1e-6f)
                    continue;
                const int x0 = std::max(int(std::ceil(std::min({ x[0], x[1], x[2] }))), 0), x1 = std::min(int(std::floor(std::max({ x[0], x[1], x[2] }))), kW - 1);
                const int z0 = std::max(int(std::ceil(std::min({ z[0], z[1], z[2] }))), 0), z1 = std::min(int(std::floor(std::max({ z[0], z[1], z[2] }))), kH - 1);
                for (int j = z0; j <= z1; j++)
                    for (int i = x0; i <= x1; i++)
                    {
                        const float u = ((float(i) - x[0]) * (z[2] - z[0]) - (x[2] - x[0]) * (float(j) - z[0])) / det, w = ((x[1] - x[0]) * (float(j) - z[0]) - (float(i) - x[0]) * (z[1] - z[0])) / det;
                        if (u < -0.001f || w < -0.001f || u + w > 1.001f)
                            continue;
                        const float y = b.p[0][1] + u * (b.p[1][1] - b.p[0][1]) + w * (b.p[2][1] - b.p[0][1]);
                        if (y > height[size_t(j * kW + i)])
                        {
                            height[size_t(j * kW + i)] = y;
                            const float open = b.open[0] + u * (b.open[1] - b.open[0]) + w * (b.open[2] - b.open[0]);
                            uint32_t texel = 0xFFFFFFFFu;
                            if (b.t)
                            {
                                const auto place = [&](int c, uint32_t size) {
                                    const float s = b.uv[0][c] + u * (b.uv[1][c] - b.uv[0][c]) + w * (b.uv[2][c] - b.uv[0][c]);
                                    return std::min(size_t((s - std::floor(s)) * float(size)), size_t(size) - 1);
                                };
                                texel = b.t->pixels[place(1, b.t->h) * b.t->w + place(0, b.t->w)];
                            }
                            for (size_t c = 0; c < 3; c++)
                                light[size_t(j * kW + i) * 3 + c] = std::min(b.colour[c] * open * float(texel >> (8 * c) & 255) / 255, 1.0f);
                        }
                    }
            }
            for (int pass = 0; pass < 16; pass++) // (glass is not a mirror's silver, and there are two sides of it: a little soft)
            {
                soft = light;
                for (int j = 0; j < kH; j++)
                    for (int i = 0; i < kW; i++)
                        for (int c = 0; c < 3; c++)
                        {
                            const int di = pass & 1 ? 0 : 1, dj = 1 - di;
                            const auto of = [&](int a, int b) { return a < 0 || b < 0 || a >= kW || b >= kH ? 0.0f : soft[size_t(b * kW + a) * 3 + size_t(c)]; };
                            light[size_t(j * kW + i) * 3 + size_t(c)] = (of(i - di, j - dj) + 2 * of(i, j) + of(i + di, j + dj)) / 4;
                        }
            }
            auto t = std::make_shared<hal::GsTexture>();
            t->w = kW, t->h = kH, t->pixels.resize(kW * kH), t->hash = 0xCBF29CE484222325ull;
            double mean = 0;
            for (size_t i = 0; i < t->pixels.size(); i++)
            {
                uint32_t p = 0xFF000000u;
                for (size_t c = 0; c < 3; c++)
                    p |= uint32_t(std::clamp(light[i * 3 + c], 0.0f, 1.0f) * 255 + 0.5f) << (8 * c), mean += light[i * 3 + c] / 3 / float(t->pixels.size());
                t->pixels[i] = p, t->hash = (t->hash ^ p) * 0x100000001B3ull;
            }
            top.picture = t;
            Log("glass: the dashboard's top is %.2f high, %.2f .. %.2f, %.2f light (%s)", top.y, top.front, top.back, mean, g_cabin->name.c_str());
        }
    }
    out = top, out.light = g_deckLight;
    return top.picture != nullptr;
}
static std::atomic<int> g_room[8]; // (RoomPart)
bool Dented() { return g_dented; }
int RoomPart(int which)
{
    if (which == 8 || which == 9)
        return g_dented = which == 9, 0;
    static const bool off = getenv("GT4_INSIDE_ROOM") && !atoi(getenv("GT4_INSIDE_ROOM"));
    return off ? 0 : g_room[which & 7].load();
}
bool Room(float out[3], bool turned)
{
    float mirrors[4];
    const bool has = DoorMirrorsAt(mirrors);
    for (int c = 0; c < 4; c++)
        g_room[4 + c] = has ? int(std::lround(mirrors[c] * 10000)) : 0;
    static std::weak_ptr<const cabin::Cabin> of;
    static float room[3] = {};
    std::lock_guard lock(g_lock);
    if (!g_cabin || !g_cabin->wheelIs.set)
        return g_room[0] = 0, false;
    if (of.lock() != g_cabin)
    {
        of = g_cabin, room[0] = 0;
        const float* wheel = g_cabin->wheelIs.at;
        // (the door trims' plane: the middle one of the places where rays to either side meet them, beside the driver. A race car
        // has none: its outermost panels, a little nearer)
        for (const bool trims : { true, false })
        {
            std::vector<const float*> tri;
            for (const ownwheel::Piece& p : g_cabin->model.pieces)
            {
                if (trims ? !p.material.starts_with("card") && !p.material.starts_with("doorskin") : p.material.find(':') != std::string::npos)
                    continue;
                for (size_t t = 0; t + 2 < p.indices.size(); t += 3)
                {
                    const float *q[3] = { p.vertices[p.indices[t]].p, p.vertices[p.indices[t + 1]].p, p.vertices[p.indices[t + 2]].p };
                    if (std::min({ std::fabs(q[0][0]), std::fabs(q[1][0]), std::fabs(q[2][0]) }) > 0.3f && std::max({ q[0][2], q[1][2], q[2][2] }) > wheel[2] && std::min({ q[0][2], q[1][2], q[2][2] }) < wheel[2] + 0.65f)
                        tri.insert(tri.end(), q, q + 3);
                }
            }
            std::vector<float> tops, sides;
            const auto middle = [](std::vector<float>& v) { std::nth_element(v.begin(), v.begin() + v.size() / 2, v.end()); return v[v.size() / 2]; };
            float top = wheel[1] + 0.09f;
            if (trims)
            {
                for (int a = 0; a < 13; a++)
                    for (const bool right : { false, true })
                    {
                        const float z = wheel[2] + 0.01f + float(a) * 0.05f;
                        float high = -9;
                        for (size_t t = 0; t < tri.size(); t += 3)
                            if ((tri[t][0] > 0) == right && std::min({ tri[t][2], tri[t + 1][2], tri[t + 2][2] }) < z && std::max({ tri[t][2], tri[t + 1][2], tri[t + 2][2] }) > z)
                                high = std::max({ high, tri[t][1], tri[t + 1][1], tri[t + 2][1] });
                        if (high > -9)
                            tops.push_back(high);
                    }
                if (tops.size() < 8)
                    continue;
                top = middle(tops);
            }
            for (int a = 0; a < 13; a++)
                for (int b = 0; b < 6; b++)
                    for (const bool right : { false, true })
                    {
                        const float z = wheel[2] + 0.01f + float(a) * 0.05f, y = top - 0.06f - float(b) * 0.05f;
                        float at = -1;
                        for (size_t t = 0; t < tri.size(); t += 3)
                        {
                            const float *A = tri[t], *B = tri[t + 1], *C = tri[t + 2];
                            const float d = (B[1] - C[1]) * (A[2] - C[2]) + (C[2] - B[2]) * (A[1] - C[1]);
                            if ((A[0] > 0) != right || std::fabs(d) < 1e-9f)
                                continue;
                            const float u = ((B[1] - C[1]) * (z - C[2]) + (C[2] - B[2]) * (y - C[1])) / d, v = ((C[1] - A[1]) * (z - C[2]) + (A[2] - C[2]) * (y - C[1])) / d;
                            if (u < 0 || v < 0 || u + v > 1)
                                continue;
                            const float x = std::fabs(u * A[0] + v * B[0] + (1 - u - v) * C[0]);
                            at = at < 0 ? x : trims ? std::min(at, x) : std::max(at, x);
                        }
                        if (at > 0)
                            sides.push_back(at);
                    }
            if (sides.size() < 20)
                continue;
            room[0] = middle(sides) + (trims ? 0.02f : -0.03f), room[1] = top, room[2] = wheel[2] - 0.22f;
            Log("cabin: %s: the room inside it is %.2f m to either side, up to %.2f, from %.2f back%s", g_cabin->name.c_str(), room[0], room[1], room[2], trims ? "" : " (no door trims)");
            break;
        }
    }
    for (int c = 0; c < 3; c++)
        g_room[c] = int(std::lround(room[c] * 10000));
    g_room[3] = turned;
    std::copy_n(room, 3, out);
    return room[0] > 0;
}
// A piece's picture, all of it mixed (1 without one), as the shader takes it times a colour
// How much lighter a plain black part is drawn: most were modelled so dark that they came out as nothing at all, a belt across a
// window or a cage's padding a hole in the picture (what is meant to be a hole stays one)
static float BlackLift(const ownwheel::Piece& from, float tone)
{
    const float most = std::max({ from.color[0], from.color[1], from.color[2] }) * tone;
    const auto is = [&](const char* s) { return from.material.rfind(s, 0) == 0; };
    if (from.picture >= 0 || from.blend || most <= 0 || from.material.find("hole") != std::string::npos || is("pit") || is("mirror") || is("lamp") || is("wheel"))
        return 1.0f;
    const float least = is("belt") || is("strap") || is("pad") ? 0.12f : 0.06f;
    return std::max(1.0f, least / most);
}
static void LiningMean(const ownwheel::Piece& from, float mean[3])
{
    static const hal::GsTexture* of = nullptr;
    static uint64_t hash = 0;
    static float is[3] = {};
    const auto& all = g_cabin->model.pictures;
    const hal::GsTexture* t = from.picture >= 0 && size_t(from.picture) < all.size() ? all[size_t(from.picture)].get() : nullptr;
    mean[0] = mean[1] = mean[2] = 1;
    if (!t || t->pixels.empty())
        return;
    if (t != of || t->hash != hash)
    {
        double sum[3] = {};
        for (const uint32_t p : t->pixels)
            for (int c = 0; c < 3; c++)
                sum[c] += p >> (8 * c) & 255;
        for (int c = 0; c < 3; c++)
            is[c] = float(sum[c] / double(t->pixels.size()) / 128);
        of = t, hash = t->hash;
    }
    std::copy_n(is, 3, mean);
}
static void CabinParts(std::vector<Part>& out, const float eyeNow[3], float light, bool& turned, bool outside = false)
{
    std::lock_guard lock(g_lock);
    if (!g_made)
        MakeMeshes();
    TakeOwn();
    if (!g_cabin)
        return;
    turned = Turned(eyeNow);
    const float day = std::clamp(light, 0.0f, 1.0f), b = 0.10f + 0.90f * day;
    g_deckLight = b;
    const int speed = std::clamp(int(std::fabs(g_speed) + 0.5f), 0, 999);
    const ownwheel::Settings set = ownwheel::Get();
    const bool wheelShown = (g_mode.load() == kFull || g_mode.load() == kWheelOnly) && !g_own && !set.fixed;
    float slope[2] = {};
    bool sloshed = false;
    // (g_figure: a frame can hold more than one picture, each with its own; TakeFigure empties it)
    // whether the driver is there to be seen, and so works the lever and the pedals
    const bool driver = wheelShown && g_cabin->wheelIs.set && g_cabin->rim > 0 && !g_cabin->arms.off && GetSettings().driverArms && (g_cabin->wheelAt.set || !outside) &&
        (!g_cabin->gt4s || GetTickCount64() - g_seating.turnAt < 300);
    StepDriver(driver);
    const bool mirrorsOn = GetSettings().cockpitMirrors && SeatViewShown() && !SeatLooksBack();
    TurnMirrors(eyeNow, turned, mirrorsOn);
    for (size_t k = 0; k < g_cabinRange.size(); k++)
    {
        const ownwheel::Piece& from = g_cabin->model.pieces[k];
        const cabin::Live& live = g_cabin->live[k];
        uint32_t indices = g_cabinRange[k].indices;
        switch (live.kind)
        {
        case cabin::Live::kRevs:
            indices = uint32_t(std::clamp(std::lround((g_rpm - live.from) / std::max(live.to - live.from, 1.0f) * float(indices / 6)), 0L, long(indices / 6))) * 6;
            break;
        case cabin::Live::kSpeed:
            if ((live.place > 1 && speed < live.place) || speed / std::max(live.place, 1) % 10 != live.figure)
                indices = 0;
            break;
        case cabin::Live::kGear:
            if (live.figure != g_gear)
                indices = 0;
            break;
        case cabin::Live::kUnit:
            if ((live.figure != 0) != g_scale.miles)
                indices = 0;
            break;
        default:;
        }
        if (live.mine && !MultiviewVr()) // (in VR one sits in it)
            indices = 0;
        if (!indices)
            continue;
        Part p;
        p.mesh = g_cabinRange[k].mesh, p.index = g_cabinRange[k].index, p.verts = g_cabinRange[k].verts, p.indices = indices;
        p.at[0][0] = p.at[1][1] = p.at[2][2] = 1;
        p.cabin = true, p.lever = live.lever, p.wheel = live.wheel, p.paint = live.paint, p.body = live.body, p.coat = g_cabinRange[k].shine;
        if (live.wheel && (g_cabin->wheelAt.set || driver || (!outside && !OwnFigure()))) // (roof up: GT4 has no wheel to go by)
        {
            if (!wheelShown)
                continue;
            const V3 n = WheelFaces(), x{ 1, 0, 0 }, up = Unit(Cross(n, x));
            const float turn = WheelTurn(set), c = std::cos(turn), d = std::sin(turn);
            Rows(p.at, x * c + up * d, up * c - x * d, n, g_cabin->wheelIs.at), p.wheel = false;
            p.sun = g_cabin->wheelAt.set ? 1.0f : 0.4f; // (an open car's is in full sun all day: bright spokes would be plain white)
        }
        if (V3 foot; live.lever && (g_cabin->leverAt.set || driver) && LeverFoot(foot))
        {
            V3 x, y, z;
            LeverWays(x, y, z);
            const float at[3] = { foot.x, foot.y, foot.z };
            Rows(p.at, x, y, z, at), p.lever = false;
        }
        if (live.pedal)
            PedalWays(p.at, live.pedal);
        if (live.kind == cabin::Live::kNeedle)
        {
            const float now = live.shows == cabin::Live::kOfBoost ? g_boost : live.shows == cabin::Live::kOfRevs ? g_rpm : std::fabs(g_speed) * ((live.shows == cabin::Live::kOfMph) == g_scale.miles ? 1.0f : g_scale.miles ? 1.609344f : 0.621371f);
            const float share = std::clamp((now - live.from) / (live.to - live.from != 0 ? live.to - live.from : 1.0f), -0.01f, 1.04f);
            const float a = (live.angle[0] + (live.angle[1] - live.angle[0]) * share) * kPi / 180, l = live.lean * kPi / 180;
            const float c = std::cos(a), d = std::sin(a), e = std::cos(l), g = std::sin(l);
            const float rows[3][4] = { { c, d, 0, live.at[0] }, { -d * e, c * e, g, live.at[1] }, { d * g, -c * g, e, live.at[2] } }; // (turned, then leant back)
            std::memcpy(p.at, rows, sizeof rows);
            if (live.yaw != 0) // (its dial is turned to the driver)
                for (int k = 0; k < 3; k++)
                {
                    const float s = std::sin(live.yaw), q = std::cos(live.yaw);
                    p.at[0][k] = q * rows[0][k] + s * rows[2][k], p.at[2][k] = q * rows[2][k] - s * rows[0][k];
                }
        }
        if (live.kind == cabin::Live::kWater) // (sheared, not turned: its edge stays on the cup's wall)
        {
            if (!sloshed)
                Slosh(slope, live.lean, live.from), sloshed = true;
            const float rows[3][4] = { { 1, 0, 0, live.at[0] }, { slope[0], 1, slope[1], live.at[1] }, { 0, 0, 1, live.at[2] } };
            std::memcpy(p.at, rows, sizeof rows);
        }
        p.picture = from.picture >= 0 ? kCabinPictures + from.picture : -1, p.blend = from.blend, p.cut = from.cut, p.repeat = from.repeat;
        p.door = live.door, p.stuff = live.stuff, p.gloss = live.shine;
        if (live.head)
        {
            const MirrorTurn& t = TurnOf(live.head);
            if (t.set)
                std::memcpy(p.at, t.at, sizeof p.at);
            if (mirrorsOn && from.material.rfind("mirror", 0) == 0 && GlassPart(out, from, t))
                continue;
        }
        if (live.glow)
        {
            p.own = 0.24f + 0.26f * day; // (seen by day, not dazzling at night)
            const std::string& m = from.material;
            if (live.litPicture >= 0)
                p.nightPicture = kCabinPictures + live.litPicture;
            const bool needle = live.kind == cabin::Live::kNeedle, radio = m.rfind("glow:radio", 0) == 0 || m.rfind("glow:screen", 0) == 0;
            const bool face = m.rfind("glow:dials", 0) == 0 || m.rfind("glow:gauge", 0) == 0 || m.rfind("glow:keys", 0) == 0;
            for (int c = 0; c < 3; c++)
                p.night[c] = live.litPicture == -2 ? 0 : live.litPicture >= 0 ? 1 : needle ? g_cabin->needleLight[c] : face ? g_cabin->dialLight[c] : radio ? 0.45f : 0.75f;
        }
        else
        {
            // (an open car's stands under the whole sky: as bright as a closed one's, black vinyl would be a plain grey)
            const float most = (from.picture >= 0 ? 0.55f : 1.0f) * (g_cabin->closed ? 1.0f : 0.62f) * b; // (as the own wheel's)
            if (!g_cabin->closed)
                p.sun = 0.40f;
            if (!g_lining[3] && from.material == "lining")
            {
                float mean[3];
                LiningMean(from, mean);
                for (int c = 0; c < 3; c++)
                    g_lining[c] = 150 * most * live.tone * from.color[c] * mean[c] / 255; // (as the shader has a lit colour)
                g_lining[3] = live.body ? 2.0f : 1.0f;
            }
            const float tone = live.tone * BlackLift(from, live.tone);
            for (int c = 0; c < 3; c++)
                p.dark[c] = 30 * most * tone * from.color[c], p.key[c] = 150 * most * tone * from.color[c], p.fill[c] = 62 * most * tone * from.color[c], p.shine[c] = 9 * most * live.shine;
            // (a mirror that shows nothing: pale silver, whichever way it faces; lit as the cabin is, it was a black hole)
            if (!mirrorsOn && live.head && from.material.rfind("mirror", 0) == 0)
                for (int c = 0; c < 3; c++)
                    p.dark[c] = (live.door ? 0.45f : 1.0f) * (58.0f + 6.0f * float(c)) * b, p.key[c] = p.fill[c] = (live.door ? 6.0f : 14.0f) * b, p.shine[c] = 0; // (a door's glass has brighter points)
        }
        out.push_back(p);
    }
    if (mirrorsOn)
        for (const char door : { 'l', 'r' })
            FlankParts(out, TurnOf(door));
    // the driver, holding the cabin's own wheel or its gear lever
    if (driver)
    {
        LegParts(out, light);
        const V3 n = WheelFaces(), x{ 1, 0, 0 }, up = Unit(Cross(n, x));
        const V3 c{ g_cabin->wheelIs.at[0], g_cabin->wheelIs.at[1], g_cabin->wheelIs.at[2] };
        static const bool timed = std::getenv("GT4_HAND_LOG") != nullptr;
        LARGE_INTEGER t0{}, t1{}, hz{};
        if (timed)
            QueryPerformanceCounter(&t0);
        ArmParts(out, c + n * g_cabin->rimAt, x, up, n, WheelTurn(set), g_cabin->rim, g_car.eye + V3{ g_cabin->eye[2], g_cabin->eye[0], -g_cabin->eye[1] }, g_cabin->arms, light);
        if (static double sum = 0; timed)
        {
            static int pictures = 0;
            QueryPerformanceCounter(&t1), QueryPerformanceFrequency(&hz);
            sum += double(t1.QuadPart - t0.QuadPart) * 1e6 / double(hz.QuadPart);
            if (++pictures == 500)
                Log("hands: %.0f microseconds a picture", sum / pictures), sum = 0, pictures = 0;
        }
    }
}

void OthersWanted(const std::vector<std::shared_ptr<const cabin::Cabin>>& want)
{
    std::lock_guard lock(g_lock);
    if (!g_made)
        MakeMeshes();
    bool added = false;
    for (const auto& c : want)
        if (c && c != g_cabin && std::none_of(g_others.begin(), g_others.end(), [&](const Other& o) { return o.c == c; }))
            g_others.push_back({ c, {} }), added = true;
    if (!added)
        return;
    if (g_others.size() > 8) // (those not wanted now go first)
        std::erase_if(g_others, [&](const Other& o) { return std::find(want.begin(), want.end(), o.c) == want.end(); });
    while (g_others.size() > 8)
        g_others.erase(g_others.begin());
    Retake();
    // (too many bytes: the last ones go without meshes; drop those)
    std::erase_if(g_others, [](const Other& o) { return o.ranges.size() < o.c->model.pieces.size(); });
}

bool OtherParts(const cabin::Cabin* c, std::vector<Part>& out, float light)
{
    out.clear();
    std::lock_guard lock(g_lock);
    const auto o = std::find_if(g_others.begin(), g_others.end(), [&](const Other& x) { return x.c.get() == c; });
    if (o == g_others.end() || o->ranges.empty())
        return false;
    const float day = std::clamp(light, 0.0f, 1.0f), b = 0.10f + 0.90f * day;
    const int base = kOtherPictures + int(o - g_others.begin()) * kOtherEach;
    for (size_t k = 0; k < o->ranges.size(); k++)
    {
        const ownwheel::Piece& from = c->model.pieces[k];
        const cabin::Live& live = c->live[k];
        if ((live.wheel && !c->wheelAt.set) || (live.lever && !c->leverAt.set)) // (GT4's own are there)
            continue;
        if (live.kind == cabin::Live::kRevs || live.kind == cabin::Live::kSpeed || live.kind == cabin::Live::kUnit || live.kind == cabin::Live::kGear) // (its dials at rest)
            continue;
        Part p;
        p.mesh = o->ranges[k].mesh, p.index = o->ranges[k].index, p.verts = o->ranges[k].verts, p.indices = o->ranges[k].indices;
        p.at[0][0] = p.at[1][1] = p.at[2][2] = 1;
        p.cabin = true, p.paint = live.paint, p.body = live.body;
        const float* place = live.wheel ? c->wheelAt.at : live.lever ? c->leverAt.at : nullptr; // (a closed car's own: where they stand, still)
        if (place)
        {
            if (live.wheel)
            {
                const V3 n = Unit({ 0, 0.27f, 0.96f }), x{ 1, 0, 0 }, up = Unit(Cross(n, x));
                Rows(p.at, x, up, n, place);
            }
            else
                Rows(p.at, { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 }, place);
        }
        if (live.kind == cabin::Live::kNeedle)
        {
            const float a = live.angle[0] * kPi / 180, l = live.lean * kPi / 180;
            const float cs = std::cos(a), d = std::sin(a), e = std::cos(l), g = std::sin(l);
            const float rows[3][4] = { { cs, d, 0, live.at[0] }, { -d * e, cs * e, g, live.at[1] }, { d * g, -cs * g, e, live.at[2] } };
            std::memcpy(p.at, rows, sizeof rows);
        }
        if (live.kind == cabin::Live::kWater)
        {
            const float rows[3][4] = { { 1, 0, 0, live.at[0] }, { 0, 1, 0, live.at[1] }, { 0, 0, 1, live.at[2] } };
            std::memcpy(p.at, rows, sizeof rows);
        }
        p.picture = from.picture >= 0 && from.picture < kOtherEach ? base + from.picture : -1, p.blend = from.blend, p.cut = from.cut, p.repeat = from.repeat;
        if (live.glow)
            p.own = 0.24f + 0.26f * day;
        else
        {
            const float most = (from.picture >= 0 ? 0.55f : 1.0f) * b;
            for (int q = 0; q < 3; q++)
                p.dark[q] = 30 * most * live.tone * from.color[q], p.key[q] = 150 * most * live.tone * from.color[q], p.fill[q] = 62 * most * live.tone * from.color[q], p.shine[q] = 9 * most * live.shine;
        }
        out.push_back(p);
    }
    return true;
}

void OutsideParts(std::vector<Part>& out, float light)
{
    out.clear();
    float eye[3];
    {
        std::lock_guard lock(g_lock);
        eye[0] = g_car.eye.x, eye[1] = g_car.eye.y, eye[2] = g_car.eye.z;
    }
    bool turned = false;
    CabinParts(out, eye, light, turned, true);
    std::erase_if(out, [](const Part& p) { return p.lever || p.wheel || p.figure || p.mirror || p.door; });
    std::lock_guard lock(g_lock);
    // (g_figure: a frame can hold more than one picture, each with its own; TakeFigure empties it)
}

void Parts(std::vector<Part>& out, const float eyeNow[3], float light, bool& turned)
{
    out.clear();
    g_lining[3] = 0;
    g_shown = false;
    const ULONGLONG now = GetTickCount64();
    static const bool trace = std::getenv("GT4_DASH_LOG") != nullptr;
    if (static ULONGLONG at = 0; trace && now - at > 2000)
        at = now, Log("cockpit dashboard: on %d, values %lld ms ago, own figure %lld ms ago, car %lld ms ago, known %d, revs %d speed %d, light %.2f, eye %.3f %.3f %.3f, rpm %.0f speed %.1f gear %d steer %.2f", g_mode.load(), now - g_valuesAt.load(),
                      now - g_ownAt.load(), now - g_carAt.load(), int(g_car.known), g_scale.revs, g_scale.speed, light, eyeNow[0], eyeNow[1], eyeNow[2], g_rpm, g_speed, g_gear, g_steer);
    CabinParts(out, eyeNow, light, turned);
    if (std::any_of(out.begin(), out.end(), [](const Part& p) { return p.figure; }))
        g_armsAt = now;
    const int mode = g_mode.load();
    if (mode == kOff || !g_valuesAt.load() || now - g_carAt.load() < 300)
        return;
    const ownwheel::Settings set = ownwheel::Get();
    const bool open = OwnFigure(); // (GT4 has its wheel and dashboard)
    float moved[3];
    SeatMoved(moved);
    std::lock_guard lock(g_lock);
    if (!g_made)
        MakeMeshes();
    TakeOwn();
    // (a 3D cabin with dials, and but for a few open cars' a wheel, of its own. An open car's driver is a flat one with its roof up)
    const bool cabin3d = !open && g_cabin && !g_cabinRange.empty(), whole = cabin3d && (g_cabin->closed || !g_cabin->gt4s);
    const bool dials = mode != kWheelOnly && !open && !cabin3d && g_car.known && g_scale.revs >= 1000 && g_scale.speed >= 20;
    bool steering = mode != kDials && (g_car.known || set.fixed) && (!open || (set.open && (g_own || set.fixed))) && (!whole || g_own || set.fixed);
    if (!dials && !steering)
        return;
    const V3 own = g_car.eye;
    const auto off = [&](float s) { return std::fabs(eyeNow[0] * s - own.x) + std::fabs(eyeNow[2] * s - own.z); };
    turned = off(-1) < off(1);
    const float side = turned ? -1.0f : 1.0f;
    const V3 eye{ side * eyeNow[0], eyeNow[1], side * eyeNow[2] };

    // the car's wheel: where GT4 has it; its rim's top no higher than 8 degrees under the driver's eyes
    const float r = std::clamp(g_car.radius, 0.12f, 0.24f);
    V3 n = g_car.normal.z < 0 ? g_car.normal * -1 : g_car.normal;
    if (!(n.z > 0.2f))
        n = { 0, 0.42f, 0.91f };
    n = Unit({ 0, n.y, n.z });
    const V3 x{ 1, 0, 0 }, up = Unit(Cross(n, x));
    V3 wheel = g_car.wheel;
    if (whole && g_cabin->wheelAt.set)
        wheel = { g_cabin->wheelAt.at[0], g_cabin->wheelAt.at[1], g_cabin->wheelAt.at[2] };
    const V3 rimTop = wheel + up * (r * 1.08f);
    if (!whole)
        wheel.y -= std::max(0.0f, rimTop.y - (own.y - 0.14f * (own.z - rimTop.z)));
    const bool past = (MultiviewVr() ? eye.z : own.z - moved[2]) - rimTop.z < 0.20f; // (a seat moved up to the windscreen; the head's sway is left out)
    if (past && !set.fixed)
        return;

    const float b = 0.10f + 0.90f * std::clamp(light, 0.0f, 1.0f);
    const auto add = [&](const Range& g, V3 ax, V3 ay, V3 az, V3 at, float size) -> Part& {
        Part p;
        p.mesh = g.mesh, p.index = g.index, p.verts = g.verts, p.indices = g.indices;
        const float rows[3][4] = { { ax.x, ay.x, az.x, at.x }, { ax.y, ay.y, az.y, at.y }, { ax.z, ay.z, az.z, at.z } };
        for (int i = 0; i < 3; i++)
            for (int k = 0; k < 4; k++)
                p.at[i][k] = rows[i][k] * (k < 3 ? size : 1.0f);
        out.push_back(p);
        return out.back();
    };
    const auto part = [&](int mesh, V3 ax, V3 ay, V3 az, V3 at, float size) -> Part& { return add(g_range[mesh], ax, ay, az, at, size); };
    const auto lit = [&](Part& p, float dark, float key, float fill, float shine, float blue = 1.04f) {
        for (int k = 0; k < 3; k++)
        {
            const float s = b * (k == 2 ? blue : 1.0f);
            p.dark[k] = dark * s, p.key[k] = key * s, p.fill[k] = fill * s, p.shine[k] = shine * s;
        }
    };
    const float glow = 0.62f + 0.30f * std::clamp(light, 0.0f, 1.0f);
    if (dials && !past)
    {
        if (!g_picture[0] || !(g_pictured == g_scale))
            MakePictures(g_scale);
        // behind the wheel, seen through its upper half and facing the driver
        const V3 hole = wheel + up * (r * 0.585f);
        const float away = std::max(own.z - hole.z, 0.15f), s = (away + 0.15f) / away;
        const V3 face = own + (hole - own) * s, fz = Unit(own - face), fx = Unit(Cross({ 0, 1, 0 }, fz)), fy = Cross(fz, fx);
        const float high = std::min(0.70f * r * s, 0.19f);
        lit(part(kHood, fx, fy, fz, face, high), 3, 20, 6, 10);
        Part& f = part(kFace, fx, fy, fz, face, high);
        f.picture = 0, f.own = glow, f.night[0] = 0.80f, f.night[1] = 0.78f, f.night[2] = 0.66f;
        const auto hand = [&](float to, float share) {
            const float a = (std::clamp(share, -0.01f, 1.03f) * 2 - 1) * kSweep * kPi / 180, c = std::cos(a), d = std::sin(a), size = kDialR * high;
            const V3 at = face + fx * (to * kDialX * high) + fz * (0.030f * high);
            Part& n = part(kNeedle, fx * c - fy * d, fx * d + fy * c, fz, at, size);
            n.own = glow * 1.15f, n.night[0] = n.night[1] = n.night[2] = 0.9f;
            lit(part(kCap, fx, fy, fz, at, size), 5, 26, 8, 20);
        };
        hand(-1, g_rpm / float(g_scale.RevTop()));
        hand(1, std::fabs(g_speed) / float(g_scale.SpeedTop()));
        if (g_gear >= -1 && g_gear < 10)
        {
            Part& g = part(kGear + (g_gear < 0 ? kCells - 1 : g_gear), fx, fy, fz, face + fy * (0.31f * high) + fz * (0.004f * high), 0.24f * high);
            g.picture = 1, g.own = glow, g.night[0] = g.night[1] = g.night[2] = 0.75f;
        }
    }
    g_shown = !open;
    if (!steering)
        return;
    if (open)
        g_insteadAt = now;

    // the wheel's place: the car's, or the same before the driver's eyes in every car, where the player's own is
    V3 at = wheel, wn = n;
    if (set.fixed)
        at = own + V3{ moved[0], moved[1], -moved[2] } + V3{ 0, -ownwheel::kBelow, -ownwheel::kAhead }, wn = { 0, 0.342f, 0.940f };
    at = at + V3{ set.right, set.up, -set.ahead };
    if (const float a = -set.tilt * kPi / 180; a != 0) // (its top towards the driver)
        wn = Unit({ 0, wn.y * std::cos(a) + wn.z * std::sin(a), wn.z * std::cos(a) - wn.y * std::sin(a) });
    const V3 wu = Unit(Cross(wn, x));
    // turned to the right: clockwise as the driver sees it
    const float turn = WheelTurn(set);
    const float c = std::cos(turn), d = std::sin(turn);
    const V3 wx = x * c + wu * d, wy = wu * c - x * d;
    const float outer = r * 1.085f; // (the built-in one's rim and all)
    const float radius = set.size > 0 ? set.size / 2 : g_own && g_own->size > 0 ? g_own->size / 2 : outer;
    if (g_own)
    {
        for (size_t k = 0; k < g_ownRange.size(); k++)
        {
            const ownwheel::Piece& from = g_own->pieces[k];
            Part& p = add(g_ownRange[k], wx, wy, wn, at, radius);
            p.picture = from.picture >= 0 ? kOurPictures + from.picture : -1, p.blend = from.blend, p.cut = from.cut, p.repeat = from.repeat;
            if (from.flat)
            {
                p.own = 0.22f + 0.21f * std::clamp(light, 0.0f, 1.0f); // (GT4's colour curve makes it as bright as the picture, by day)
                continue;
            }
            // (with a picture 128 is as bright as it is, without one 255)
            const float most = (from.picture >= 0 ? 0.55f : 1.0f) * b;
            for (int k2 = 0; k2 < 3; k2++)
                p.dark[k2] = 46 * most * from.color[k2], p.key[k2] = 130 * most * from.color[k2], p.fill[k2] = 62 * most * from.color[k2], p.shine[k2] = 16 * most;
        }
        return;
    }
    const float rim = radius / 1.085f;
    lit(part(kColumn, x, wu, wn, at, rim), 3, 16, 5, 6);
    lit(part(kSpokes, wx, wy, wn, at, rim), 4, 26, 9, 46);
    lit(part(kHub, wx, wy, wn, at, rim), 3, 19, 6, 16);
    lit(part(kRim, wx, wy, wn, at, rim), 2, 20, 6, 26, 1.0f);
}
}

// --- from the game: the car as the cockpit becomes the view (src/game/runtime/cockpit.c)
extern "C" void GT4_GAME_ABI gt4_dash_car(const float* wheel, const float* normal, float radius, const float* eye)
{
    std::lock_guard lock(g_lock);
    g_car.wheel = { wheel[0], wheel[1], wheel[2] }, g_car.normal = { normal[0], normal[1], normal[2] }, g_car.eye = { eye[0], eye[1], eye[2] };
    g_car.radius = radius;
    const float ahead = eye[2] - wheel[2], under = eye[1] - wheel[1];
    g_car.known = ahead > 0.2f && ahead < 1.0f && under > 0.0f && under < 0.7f && std::fabs(eye[0] - wheel[0]) < 0.15f;
    g_carAt = GetTickCount64(), g_valuesAt = 0; // (paused, the race says nothing new: the last stays; but not another car's)
    Log("cockpit dashboard: wheel %.3f %.3f %.3f normal %.2f %.2f %.2f radius %.3f, eye %.3f %.3f %.3f%s", wheel[0], wheel[1], wheel[2], normal[0], normal[1], normal[2], radius, eye[0], eye[1], eye[2],
        g_car.known ? "" : ": none");
}
// its driver's whole figure is being drawn (an open car: GT4 has its wheel and dashboard)
extern "C" void GT4_GAME_ABI gt4_dash_own() { g_ownAt = GetTickCount64(); }
// whether he is to be left out: a wheel of ours is there in place of the one he holds, or arms of ours in place of a closed
// car's flat black figure
extern "C" int GT4_GAME_ABI gt4_dash_instead() { return GetTickCount64() - std::max(g_insteadAt.load(), g_armsAt.load()) < 500; }
// each step of the race (src/game/runtime/telemetry.c)
extern "C" void GT4_GAME_ABI gt4_dash_values(const float* v)
{
    std::lock_guard lock(g_lock);
    g_rpm = v[0], g_speed = v[1], g_gear = int(v[2]), g_steer = std::clamp(v[3], -1.0f, 1.0f);
    g_scale = { v[4] != 0, int(v[5]), int(v[6]), int(v[7]) };
    g_along = std::isfinite(v[8]) ? v[8] : 0.0f, g_aside = std::isfinite(v[9]) ? v[9] : 0.0f;
    const float boost = std::isfinite(v[10]) ? v[10] : 0.0f;
    g_boost += (boost - g_boost) * 0.35f; // (a needle's weight)
    cabin::SetBoostKit(int(v[11]));
    const auto pedal = [](float q) { return std::isfinite(q) ? std::clamp(q, 0.0f, 1.0f) : 0.0f; };
    g_throttle = pedal(v[12]), g_brake = pedal(v[13]), g_between = v[14] != 0;
    g_clutch = v[15] < 0 ? -1.0f : pedal(v[15]);
    g_valuesAt = GetTickCount64();
}
// a test's: GT4_KIT_PART = <table><row, four figures>, hexadecimal: a turbo kit of GT4's (e....) or a supercharger (1c....), put on the player's car before the race is made
extern "C" int GT4_GAME_ABI gt4_dash_kit_part()
{
    static const int is = getenv("GT4_KIT_PART") ? int(strtoul(getenv("GT4_KIT_PART"), nullptr, 16)) : 0;
    return is;
}
// and GT4_BOOST_KIT = 0 none, 1 a turbo kit, 2 a supercharger; -1: as the car is
extern "C" int GT4_GAME_ABI gt4_dash_kit_forced()
{
    static const int is = getenv("GT4_BOOST_KIT") ? atoi(getenv("GT4_BOOST_KIT")) : -1;
    return is;
}
