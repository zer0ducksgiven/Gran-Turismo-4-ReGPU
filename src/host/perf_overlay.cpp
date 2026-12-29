// The frame rate overlay (perf_overlay.h)
#include "host/perf_overlay.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>

#include "host/log.h"
#include "host/settings.h"

namespace
{
std::atomic<int> g_toggled{ -1 }; // -1: as the settings say
std::mutex g_lock;
constexpr int kHistory = 240;     // frame times in the graph
double g_ms[kHistory]{};
int g_head = 0, g_count = 0;
std::chrono::steady_clock::time_point g_last{};
std::chrono::steady_clock::time_point g_times[512]{}; // the last pictures' times, for frames a second
int g_tHead = 0, g_tCount = 0;

// 5 x 7 glyphs, one byte a row (bit 4 = leftmost)
struct Glyph { char c; uint8_t rows[7]; };
constexpr Glyph kFont[] = {
    { '0', { 0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E } }, { '1', { 0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E } },
    { '2', { 0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F } }, { '3', { 0x1F, 0x02, 0x04, 0x02, 0x01, 0x11, 0x0E } },
    { '4', { 0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02 } }, { '5', { 0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E } },
    { '6', { 0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E } }, { '7', { 0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08 } },
    { '8', { 0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E } }, { '9', { 0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C } },
    { '.', { 0x00, 0x00, 0x00, 0x00, 0x00, 0x0C, 0x0C } }, { '%', { 0x18, 0x19, 0x02, 0x04, 0x08, 0x13, 0x03 } },
    { ':', { 0x00, 0x0C, 0x0C, 0x00, 0x0C, 0x0C, 0x00 } }, { '-', { 0x00, 0x00, 0x00, 0x1F, 0x00, 0x00, 0x00 } },
    { 'A', { 0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11 } }, { 'F', { 0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10 } },
    { 'G', { 0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0F } }, { 'L', { 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F } },
    { 'M', { 0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11 } }, { 'O', { 0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E } },
    { 'P', { 0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10 } }, { 'S', { 0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E } },
    { 'V', { 0x11, 0x11, 0x11, 0x11, 0x11, 0x0A, 0x04 } }, { 'W', { 0x11, 0x11, 0x11, 0x15, 0x15, 0x15, 0x0A } },
    { 'X', { 0x11, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x11 } },
};

struct Canvas
{
    uint32_t w, h;
    std::vector<uint8_t>& px;
    void Fill(int x0, int y0, int x1, int y1, uint32_t rgb)
    {
        x0 = std::max(x0, 0), y0 = std::max(y0, 0), x1 = std::min(x1, int(w)), y1 = std::min(y1, int(h));
        for (int y = y0; y < y1; y++)
            for (int x = x0; x < x1; x++)
            {
                uint8_t* p = &px[(size_t(y) * w + x) * 4];
                p[0] = uint8_t(rgb >> 16), p[1] = uint8_t(rgb >> 8), p[2] = uint8_t(rgb), p[3] = 255;
            }
    }
    // text with f-pixel glyph pixels; returns the x after it
    int Text(const char* s, int x, int y, int f, uint32_t rgb)
    {
        for (; *s; s++, x += 6 * f)
            for (const Glyph& g : kFont)
                if (g.c == *s)
                {
                    for (int r = 0; r < 7; r++)
                        for (int c = 0; c < 5; c++)
                            if (g.rows[r] & (0x10 >> c))
                                Fill(x + c * f, y + r * f, x + (c + 1) * f, y + (r + 1) * f, rgb);
                    break;
                }
        return x;
    }
};

uint32_t MsColour(double ms)
{
    return ms <= 17.5 ? 0x4CC060 : ms <= 34.0 ? 0xE0B030 : 0xE04040;
}
}

bool PerfOverlayOn()
{
    const int t = g_toggled.load(std::memory_order_relaxed);
    if (t >= 0)
        return t != 0;
    static const bool env = [] { const char* e = getenv("GT4_PERF_OVERLAY"); return e && *e && *e != '0'; }();
    return env || GetSettings().perfOverlay;
}

void PerfOverlayToggle()
{
    const bool on = !PerfOverlayOn();
    g_toggled.store(on ? 1 : 0, std::memory_order_relaxed);
    Log("perf overlay %s (F8)", on ? "on" : "off");
}

void PerfOverlayNote()
{
    const auto now = std::chrono::steady_clock::now();
    std::lock_guard lk(g_lock);
    if (g_last.time_since_epoch().count())
    {
        const double ms = std::chrono::duration<double, std::milli>(now - g_last).count();
        if (ms < 1000.0) // (not the gap after a pause or a load)
        {
            g_ms[g_head] = ms;
            g_head = (g_head + 1) % kHistory;
            g_count = std::min(g_count + 1, kHistory);
        }
    }
    g_last = now;
    g_times[g_tHead] = now;
    g_tHead = (g_tHead + 1) % 512;
    g_tCount = std::min(g_tCount + 1, 512);
}

void PerfOverlayCompose(float scale, uint32_t& w, uint32_t& h, std::vector<uint8_t>& rgba)
{
    const int k = std::max(1, int(std::lround(scale))); // whole pixels: the font stays crisp
    const int f = 2 * k, pad = 6 * k, line = 9 * f;
    const int graphW = kHistory * k, graphH = 64 * k;
    w = uint32_t(graphW + 2 * pad), h = uint32_t(pad + 2 * line + 2 * k + graphH + pad);
    rgba.assign(size_t(w) * h * 4, 0);
    Canvas c{ w, h, rgba };
    c.Fill(0, 0, int(w), int(h), 0x0C0F16);
    c.Fill(0, 0, int(w), k, 0x46505F), c.Fill(0, int(h) - k, int(w), int(h), 0x46505F);
    c.Fill(0, 0, k, int(h), 0x46505F), c.Fill(int(w) - k, 0, int(w), int(h), 0x46505F);

    double ms[kHistory];
    int n;
    double fps = 0;
    {
        std::lock_guard lk(g_lock);
        n = g_count;
        for (int i = 0; i < n; i++)
            ms[i] = g_ms[(g_head - n + i + kHistory) % kHistory]; // oldest first
        // pictures in the last second
        const auto now = std::chrono::steady_clock::now();
        int frames = 0;
        std::chrono::steady_clock::time_point oldest = now;
        for (int i = 0; i < g_tCount; i++)
        {
            const auto t = g_times[(g_tHead - 1 - i + 512) % 512];
            if (now - t > std::chrono::seconds(1))
                break;
            frames++, oldest = t;
        }
        const double span = std::chrono::duration<double>(now - oldest).count();
        fps = frames > 1 && span > 0.25 ? (frames - 1) / span : frames;
    }
    double avg = 0, worst = 0;
    double sorted[kHistory];
    for (int i = 0; i < n; i++)
        avg += ms[i], worst = std::max(worst, ms[i]), sorted[i] = ms[i];
    avg = n ? avg / n : 0;
    std::sort(sorted, sorted + n);
    const double p99 = n ? sorted[std::min(n - 1, int(n * 0.99))] : 0;

    char buf[64];
    int x = pad, y = pad;
    snprintf(buf, sizeof buf, "%.0f", fps);
    x = c.Text(buf, x, y, f, 0xFFFFFF);
    c.Text(" FPS", x, y, f, 0xA0A8B8);
    snprintf(buf, sizeof buf, "%.1f MS", avg);
    c.Text(buf, int(w) - pad - int(strlen(buf)) * 6 * f + f, y, f, MsColour(avg));
    y += line;
    snprintf(buf, sizeof buf, "1%% LOW %.0f", p99 > 0 ? 1000.0 / p99 : 0.0);
    c.Text(buf, pad, y, f, 0xA0A8B8);
    snprintf(buf, sizeof buf, "MAX %.1f", worst);
    c.Text(buf, int(w) - pad - int(strlen(buf)) * 6 * f + f, y, f, MsColour(worst));
    y += line + 2 * k;

    // the graph: 0 to 50 ms upward, lines at 16.7 and 33.3 ms (60 and 30 a second)
    const int gx = pad, gy = y;
    c.Fill(gx, gy, gx + graphW, gy + graphH, 0x161B26);
    const auto yOf = [&](double v) { return gy + graphH - int(std::lround(std::min(v, 50.0) / 50.0 * graphH)); };
    for (const double ref : { 1000.0 / 60.0, 1000.0 / 30.0 })
        c.Fill(gx, yOf(ref), gx + graphW, yOf(ref) + k, 0x39424F);
    for (int i = 0; i < n; i++)
    {
        const int bx = gx + (kHistory - n + i) * k;
        c.Fill(bx, yOf(ms[i]), bx + k, gy + graphH, MsColour(ms[i]));
    }
}
