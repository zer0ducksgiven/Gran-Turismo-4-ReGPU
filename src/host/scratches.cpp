#include "host/scratches.h"
#include "hal/game_abi.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <mutex>

namespace scratches
{
namespace
{
struct Cell { float worn; uint8_t by; };
struct Car { Cell cell[kFaces][kRows][kCols]; uint32_t version; bool any; };
std::mutex g_m;
Car g_car[kCars];
float g_paint[kCars][4];
uint32_t g_paintVersion = 1;
std::atomic<uint32_t> g_any{ 0 }, g_race{ 1 }; // (g_any: a bit a car)
}

bool Any() { return g_any.load(std::memory_order_relaxed) != 0; }
bool Has(int car) { return car >= 0 && car < kCars && (g_any.load(std::memory_order_relaxed) >> car & 1); }
uint32_t Race() { return g_race.load(std::memory_order_relaxed); }

void SetPaint(int car, const float rgb[3])
{
    if (car < 0 || car >= kCars)
        return;
    std::lock_guard lock(g_m);
    if (memcmp(g_paint[car], rgb, 12) != 0)
        memcpy(g_paint[car], rgb, 12), g_paint[car][3] = 1, g_paintVersion++;
}

bool Take(int car, uint32_t& seen, uint8_t* out)
{
    std::lock_guard lock(g_m);
    const Car& c = g_car[car];
    if (c.version == seen)
        return false;
    seen = c.version;
    uint32_t* to = reinterpret_cast<uint32_t*>(out);
    for (const auto& face : c.cell)
        for (const auto& row : face)
            for (const Cell& x : row)
                *to++ = uint32_t(std::clamp(x.worn, 0.0f, 1.0f) * 255.0f + 0.5f) | uint32_t(x.by) << 8;
    return true;
}

bool Cells(int car, WornCells& out)
{
    if (car < 0 || car >= kCars)
        return false;
    static WornCells known[kCars];
    static uint32_t of[kCars];
    static bool made[kCars];
    std::lock_guard lock(g_m);
    const Car& c = g_car[car];
    if (!made[car] || of[car] != c.version)
    {
        made[car] = true, of[car] = c.version, known[car] = {};
        for (uint32_t face = 0; face < kFaces; face++)
            for (uint32_t row = 0; row < kRows; row++)
                for (uint32_t col = 0; col < kCols; col++)
                    known[car].row[face][row] |= uint64_t(c.cell[face][row][col].worn > 0) << col;
    }
    out = known[car];
    return true;
}

// (gs.hlsl's Scratches, its limits taken wide: a place is read up to 30 cm along the face from where it is, and a corner's
// scratches run on round it, as far as it is from the one face no more than some 80 cm further in than from the other)
bool Reaches(const WornCells& cells, const float lo[3], const float hi[3], const float half[3])
{
    const float top = hi[1] + half[1], low = lo[1] + half[1];
    const int r0 = std::clamp(int(std::floor(low / kRowMetres - 0.5f)), 0, int(kRows) - 1), r1 = std::clamp(int(std::floor(top / kRowMetres - 0.5f)) + 1, 0, int(kRows) - 1);
    float least[2], most[2]; // (how far in from the side, from the end)
    for (int k = 0; k < 2; k++)
    {
        const int a = k * 2;
        const float far_ = std::max(std::fabs(lo[a]), std::fabs(hi[a])), near_ = lo[a] <= 0 && hi[a] >= 0 ? 0.0f : std::min(std::fabs(lo[a]), std::fabs(hi[a]));
        least[k] = std::max(half[a] - far_, 0.0f), most[k] = std::max(half[a] - near_, 0.0f);
    }
    for (uint32_t face = 0; face < kFaces; face++)
    {
        const int out = face < 2 ? 0 : 2, along = 2 - out, k = out / 2; // (the axis the face looks along, and the one it lies along)
        // (faces: left and right by x; back and front by z, which runs the other way: GT4's cars face -z)
        const bool here = face == 0 ? lo[0] <= 0 : face == 1 ? hi[0] >= 0 : face == 2 ? hi[2] >= 0 : lo[2] <= 0;
        if (!here || least[k] - most[1 - k] > 0.85f || half[along] <= 0)
            continue;
        float from = lo[along], to = hi[along];
        if (along == 2)
            from = -hi[2], to = -lo[2];
        const auto column = [&](float at) { return std::clamp((std::clamp(at / half[along], -2.0f, 2.0f) * 0.5f + 0.5f) * kCols - 0.5f, 0.0f, float(kCols - 1)); };
        const int c0 = int(column(from - 0.32f)), c1 = std::min(int(column(to + 0.32f)) + 1, int(kCols) - 1);
        const uint64_t mask = (c1 - c0 >= 63 ? ~0ull : (1ull << (c1 - c0 + 1)) - 1) << c0;
        for (int row = r0; row <= r1; row++)
            if (cells.row[face][row] & mask)
                return true;
    }
    return false;
}

bool TakeHead(uint32_t& seen, uint8_t* out)
{
    std::lock_guard lock(g_m);
    if (seen == g_paintVersion)
        return false;
    seen = g_paintVersion, memcpy(out, g_paint, kHeadBytes);
    return true;
}

static void Reset()
{
    std::lock_guard lock(g_m);
    for (Car& c : g_car)
        if (c.any)
            memset(c.cell, 0, sizeof c.cell), c.any = false, c.version++;
    g_any = 0, g_race++;
    // GT4_SCRATCH_TEST=1 (tests): every car worn on all four faces, not at all at the back (or the left) to wholly at the front; 2: at its
    // left back corner alone, as a knock leaves it
    if (static const int test = getenv("GT4_SCRATCH_TEST") ? atoi(getenv("GT4_SCRATCH_TEST")) : 0; test)
        for (int car = 0; car < kCars; car++)
        {
            for (uint32_t face = 0; face < kFaces; face++)
                for (uint32_t row = 1; row < 8; row++)
                    for (uint32_t col = 0; col < kCols; col++)
                        if (test == 2)
                            g_car[car].cell[face][row][col] = { face == 0 && col < 14 ? 0.7f : face == 2 && col < 24 ? 0.7f : 0.0f, 0 };
                        else
                            g_car[car].cell[face][row][col] = { float(col) / float(kCols - 1), uint8_t(car & 1 ? 1 + (car ^ 1) : 0) };
            g_car[car].any = true, g_car[car].version++, g_any |= 1u << car;
        }
}

static void Heal(int car, float keep)
{
    if (!Has(car))
        return;
    std::lock_guard lock(g_m);
    Car& c = g_car[car];
    bool left = false;
    for (auto& face : c.cell)
        for (auto& row : face)
            for (Cell& x : row)
                x.worn = x.worn * keep < 0.02f ? 0.0f : x.worn * keep, left |= x.worn > 0;
    c.version++, c.any = left;
    if (!left)
        g_any &= ~(1u << car);
}

// at: how far along the face the touch is and how far along the rubbing reaches from there (-1..1), its lowest and
// highest (metres above the body's lowest point), how much it wears there, and the most it can (0..1)
static void Rub(int car, int by, int face, const float* at)
{
    if (car < 0 || car >= kCars || face < 0 || face >= int(kFaces))
        return;
    for (int i = 0; i < 6; i++)
        if (!std::isfinite(at[i]))
            return;
    const float from = (std::clamp(at[0], -1.0f, 1.0f) * 0.5f + 0.5f) * kCols, to = (std::clamp(at[1], -1.0f, 1.0f) * 0.5f + 0.5f) * kCols;
    const float lo = std::min(from, to) - 4.0f, hi = std::max(from, to) + 4.0f, reach = std::max(std::fabs(to - from), 1.0f);
    std::lock_guard lock(g_m);
    Car& c = g_car[car];
    for (uint32_t col = 0; col < kCols; col++)
    {
        const float x = float(col) + 0.5f;
        const float in = std::clamp((std::min(x - lo, hi - x) + 0.5f) / 8.0f, 0.0f, 1.0f); // (soft over eight cells, half a metre)
        if (in <= 0)
            continue;
        const float along = in * (1.0f - 0.55f * std::min(std::fabs(x - from) / reach, 1.0f)); // (hardest where it touches)
        for (uint32_t row = 0; row < kRows; row++)
        {
            const float y = (float(row) + 0.5f) * kRowMetres;
            const float up = std::clamp(std::min(y - at[2], at[3] - y) / (2.0f * kRowMetres) + 0.5f, 0.0f, 1.0f);
            if (up <= 0)
                continue;
            Cell& cell = c.cell[face][row][col];
            const float most = at[5] * std::min(along * 1.8f, 1.0f) * up;
            if (cell.worn < most)
                cell.worn = std::min(cell.worn + (1.0f - cell.worn) * (1.0f - std::exp(-at[4] * along * up)), most), cell.by = uint8_t(by);
        }
    }
    c.version++, c.any = true;
    g_any |= 1u << car;
}
} // namespace scratches

// --- from the game's code (src/game/runtime/damage.c)
extern "C" void GT4_GAME_ABI gt4_scratch_reset(void) { scratches::Reset(); }
extern "C" void GT4_GAME_ABI gt4_scratch_heal(int car, const float* keep) { scratches::Heal(car, *keep); }
extern "C" void GT4_GAME_ABI gt4_scratch_rub(int car, int by, int face, const float* at) { scratches::Rub(car, by, face, at); }
