#include "hal/rygar/circuit_map.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>

namespace
{
using hal::rygar::MapPoint;
template <class T> bool Get(std::span<const uint8_t> d, size_t at, T& to)
{
    if (at > d.size() || d.size() - at < sizeof to)
        return false;
    memcpy(&to, &d[at], sizeof to);
    return true;
}
// A curve through the points, a point every few metres: a course's checkpoints are far apart in its bends
std::vector<MapPoint> Smooth(const std::vector<MapPoint>& p, float length)
{
    std::vector<MapPoint> all;
    const size_t n = p.size();
    for (size_t i = 0; i < n; i++)
    {
        const MapPoint &a = p[(i + n - 1) % n], &b = p[i], &c = p[(i + 1) % n], &d = p[(i + 2) % n];
        const float run = std::hypot(c.x - b.x, c.y - b.y);
        const float end = i + 1 < n ? c.at : length + c.at; // (the last one goes over the line)
        const int steps = std::clamp(int(run / 6), 1, 64);
        for (int s = 0; s < steps; s++)
        {
            const float t = float(s) / float(steps), t2 = t * t, t3 = t2 * t;
            const auto on = [&](float A, float B, float C, float D) { return 0.5f * (2 * B + (C - A) * t + (2 * A - 5 * B + 4 * C - D) * t2 + (3 * B - A - 3 * C + D) * t3); };
            all.push_back({ on(a.x, b.x, c.x, d.x), on(a.y, b.y, c.y, d.y), b.at + (end - b.at) * t });
        }
    }
    return all;
}
struct Canvas
{
    mods::Image image;
    std::vector<float> near; // how far each pixel is from what is being drawn
    Canvas(uint32_t w, uint32_t h) : image{ w, h, mods::Bytes(size_t(w) * h * 4) }, near(size_t(w) * h) {}
    void Clear() { std::fill(near.begin(), near.end(), 1e9f); }
    void Line(float ax, float ay, float bx, float by, float reach)
    {
        const int w = int(image.w), h = int(image.h);
        const float dx = bx - ax, dy = by - ay, len = dx * dx + dy * dy;
        for (int y = std::max(0, int(std::min(ay, by) - reach)); y <= std::min(h - 1, int(std::max(ay, by) + reach + 1)); y++)
            for (int x = std::max(0, int(std::min(ax, bx) - reach)); x <= std::min(w - 1, int(std::max(ax, bx) + reach + 1)); x++)
            {
                const float px = float(x) + 0.5f - ax, py = float(y) + 0.5f - ay, t = len > 0 ? std::clamp((px * dx + py * dy) / len, 0.f, 1.f) : 0;
                float& n = near[size_t(y) * size_t(w) + size_t(x)];
                n = std::min(n, std::hypot(px - t * dx, py - t * dy));
            }
    }
    void Put(size_t i, const uint8_t (&c)[3], float cover) // over what is there
    {
        uint8_t* p = &image.rgba[i * 4];
        const float a = std::clamp(cover, 0.f, 1.f), was = float(p[3]) / 255, now = a + was * (1 - a);
        for (int k = 0; k < 3 && now > 0; k++)
            p[k] = uint8_t(std::lround((float(c[k]) * a + float(p[k]) * was * (1 - a)) / now));
        p[3] = uint8_t(std::lround(now * 255));
    }
    void Stroke(float half, const uint8_t (&c)[3], float opacity = 1) // everything nearer than half to the lines since Clear
    {
        for (size_t i = 0; i < near.size(); i++)
            if (near[i] < half + 1)
                Put(i, c, std::clamp(half + 0.5f - near[i], 0.f, 1.f) * opacity);
    }
};
}

std::vector<hal::rygar::MapPoint> hal::rygar::CourseLine(std::span<const uint8_t> file, float& length)
{
    static constexpr char kTag[] = "RNW4";
    const auto at = std::search(file.begin(), file.end(), kTag, kTag + 4);
    const std::span<const uint8_t> d = file.subspan(size_t(at - file.begin()));
    uint16_t n = 0;
    uint32_t points = 0;
    std::vector<MapPoint> line;
    if (!Get(d, 0x14, length) || !Get(d, 0x3C, n) || !Get(d, 0x60, points) || n < 4 || !(length > 100 && length < 1e5f))
        return line;
    for (uint32_t i = 0; i < n; i++)
    {
        float p[10]; // a checkpoint across the road: its left, middle and right, and how far round it is
        if (!Get(d, points + sizeof p * i, p) || !std::isfinite(p[3]) || !std::isfinite(p[5]) || !(p[9] >= 0 && p[9] <= length))
            return {};
        line.push_back({ p[3], p[5], p[9] });
    }
    const auto before = [](const MapPoint& a, const MapPoint& b) { return a.at < b.at; };
    std::rotate(line.begin(), std::min_element(line.begin(), line.end(), before), line.end()); // (the file begins anywhere round the lap)
    return std::is_sorted(line.begin(), line.end(), before) ? Smooth(line, length) : std::vector<MapPoint>();
}

mods::Image hal::rygar::DrawTrial(const std::vector<MapPoint>& line, float length, float start, float goal, uint32_t w, uint32_t h)
{
    if (line.size() < 4 || w < 64 || h < 64)
        return {};
    float left = 1e9f, top = 1e9f, right = -1e9f, bottom = -1e9f;
    for (const MapPoint& p : line)
        left = std::min(left, p.x), right = std::max(right, p.x), top = std::min(top, p.y), bottom = std::max(bottom, p.y);
    const float unit = float(h) / 165, edge = 16 * unit; // (its size is given for a picture 165 high)
    const float scale = std::min((float(w) - 2 * edge) / std::max(1.f, right - left), (float(h) - 2 * edge) / std::max(1.f, bottom - top));
    const float ox = (float(w) - (right - left) * scale) / 2, oy = (float(h) - (bottom - top) * scale) / 2;
    std::vector<MapPoint> on(line.size());
    for (size_t i = 0; i < line.size(); i++)
        on[i] = { (line[i].x - left) * scale + ox, (line[i].y - top) * scale + oy, line[i].at };
    const auto where = [&](float at) { // on the picture, and which way the road goes there
        at = std::fmod(at + length, length);
        size_t i = 0;
        while (i + 1 < on.size() && on[i + 1].at <= at)
            i++;
        const MapPoint &a = on[i], &b = on[(i + 1) % on.size()];
        const float end = i + 1 < on.size() ? b.at : length, t = end > a.at ? std::clamp((at - a.at) / (end - a.at), 0.f, 1.f) : 0;
        const float run = std::max(1e-3f, std::hypot(b.x - a.x, b.y - a.y));
        return std::array<float, 4>{ a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, (b.x - a.x) / run, (b.y - a.y) / run };
    };
    static constexpr uint8_t kDark[3] = { 24, 26, 32 }, kRoad[3] = { 205, 208, 214 }, kLit[3] = { 242, 140, 24 }, kBlue[3] = { 36, 78, 190 }, kWhite[3] = { 255, 255, 255 };
    Canvas c(w, h);
    c.Clear();
    for (size_t i = 0; i < on.size(); i++)
        c.Line(on[i].x, on[i].y, on[(i + 1) % on.size()].x, on[(i + 1) % on.size()].y, 6 * unit);
    c.Stroke(4 * unit, kDark, 0.75f), c.Stroke(2.3f * unit, kRoad);
    c.Clear();
    for (float at = start, step = std::max(1.f, (goal - start) / 400); at < goal; at += step)
    {
        const auto a = where(at), b = where(std::min(at + step, goal - 0.01f));
        c.Line(a[0], a[1], b[0], b[1], 7 * unit);
    }
    c.Stroke(4.6f * unit, kDark, 0.85f), c.Stroke(3.4f * unit, kLit);
    // where it ends: a chequered flag across the road
    const auto g = where(goal - 0.01f);
    const float cell = 3.2f * unit;
    for (uint32_t y = 0; y < h; y++)
        for (uint32_t x = 0; x < w; x++)
        {
            const float px = float(x) + 0.5f - g[0], py = float(y) + 0.5f - g[1];
            const float along = px * g[2] + py * g[3], over = px * -g[3] + py * g[2]; // (along the road, across it)
            const float in = std::min(cell + 0.5f - std::abs(along), 3 * cell + 0.5f - std::abs(over));
            if (in + unit > 0)
                c.Put(size_t(y) * w + x, kDark, in + unit);
            if (in > 0)
                c.Put(size_t(y) * w + x, (int(std::floor(along / cell)) + int(std::floor(over / cell))) & 1 ? kDark : kWhite, in);
        }
    // where it starts: an arrow the way the lap goes
    const auto s = where(start);
    c.Clear(), c.Line(s[0], s[1], s[0], s[1], 11 * unit);
    c.Stroke(8.6f * unit, kWhite), c.Stroke(7.4f * unit, kBlue);
    c.Clear();
    const auto arrow = [&](float a, float b, float a2, float b2) { c.Line(s[0] + s[2] * a - s[3] * b, s[1] + s[3] * a + s[2] * b, s[0] + s[2] * a2 - s[3] * b2, s[1] + s[3] * a2 + s[2] * b2, 3 * unit); };
    arrow(-4 * unit, 0, 4 * unit, 0), arrow(0.5f * unit, -3.4f * unit, 4 * unit, 0), arrow(0.5f * unit, 3.4f * unit, 4 * unit, 0);
    c.Stroke(1.1f * unit, kWhite);
    return std::move(c.image);
}

mods::Image hal::rygar::ReadPicture(std::span<const uint8_t> d)
{
    uint32_t list = 0, pixels = 0, colours = 0;
    uint8_t kind = 0;
    uint16_t w = 0, h = 0;
    if (d.size() < 4 || memcmp(d.data(), "Tex1", 4) || !Get(d, 0x1C, list) || !Get(d, list, pixels) || !Get(d, list + 7, kind) || !Get(d, list + 8, w) || !Get(d, list + 10, h) || !Get(d, list + 12, colours))
        return {};
    if (kind != 19 || !w || !h || w > 1024 || h > 1024 || pixels > d.size() || d.size() - pixels < size_t(w) * h || colours > d.size() || d.size() - colours < 1024) // (19: a byte a pixel)
        return {};
    mods::Image image{ w, h, mods::Bytes(size_t(w) * h * 4) };
    for (size_t i = 0; i < size_t(w) * h; i++)
    {
        const uint8_t k = d[pixels + i];
        const uint8_t* c = &d[colours + size_t((k & ~0x18) | (k & 8) << 1 | (k & 16) >> 1) * 4]; // (the PS2's order of colours)
        memcpy(&image.rgba[i * 4], c, 3);
        image.rgba[i * 4 + 3] = uint8_t(std::min(255, c[3] * 255 / 128));
    }
    return image;
}

mods::Image hal::rygar::Crop(const mods::Image& from, uint32_t x, uint32_t y, uint32_t w, uint32_t h)
{
    if (from.empty() || x >= from.w || y >= from.h)
        return {};
    w = std::min(w, from.w - x), h = std::min(h, from.h - y);
    mods::Image to{ w, h, mods::Bytes(size_t(w) * h * 4) };
    for (uint32_t row = 0; row < h; row++)
        memcpy(&to.rgba[size_t(row) * w * 4], &from.rgba[(size_t(y + row) * from.w + x) * 4], size_t(w) * 4);
    return to;
}
