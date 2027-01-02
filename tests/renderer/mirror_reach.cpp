// A cockpit mirror shows a car close behind as a mirror would, though the world behind is drawn from the driver's eyes
// (host/mirror_reach.h): its nose upright, its roof over it, at its place, and once. Each point of a car is looked for along the glass
// by what the glass shows there, and by where a mirror has it.
#include "host/mirror_reach.h"

#include <array>
#include <cstdio>

namespace
{
using V = std::array<float, 3>;
constexpr float kTanX = 0.985f * 0.80f, kEye[3] = { 0.300f, 0.814f, 0.421f }; // (hal/mirrors.h; the RX-7 LM race car's driver)
struct Glass { const char* name; V middle, normal; float bend, halfWide, halfHigh; };
const Glass kGlasses[] = {
    { "inner", { -0.001f, 0.925f, 0.017f }, { 0.2842f, -0.1141f, 0.9519f }, 0, 0.125f, 0.035f },
    { "left", { -0.814f, 0.720f, -0.105f }, { 0.4071f, 0.0203f, 0.9132f }, 1 / 1.3f, 0.080f, 0.045f },
    { "right", { 0.808f, 0.740f, -0.169f }, { -0.1897f, 0.0269f, 0.9815f }, 1 / 1.3f, 0.080f, 0.045f },
};
float Dot(const V& a, const V& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
V Unit(V a)
{
    const float l = std::sqrt(Dot(a, a));
    return { a[0] / l, a[1] / l, a[2] / l };
}
mirror_reach::Ray RayAt(const Glass& g, float x, float y)
{
    const V n = Unit(g.normal), a = Unit({ 1 - n[0] * n[0], -n[1] * n[0], -n[2] * n[0] });
    const V u{ n[1] * a[2] - n[2] * a[1], n[2] * a[0] - n[0] * a[2], n[0] * a[1] - n[1] * a[0] };
    mirror_reach::Ray ray{};
    V way, bent;
    for (size_t c = 0; c < 3; c++)
        ray.p[c] = g.middle[c] + a[c] * x + u[c] * y, way[c] = ray.p[c] - kEye[c], bent[c] = n[c] + (a[c] * x + u[c] * y) * g.bend;
    way = Unit(way), bent = Unit(bent);
    const float twice = 2 * Dot(way, bent);
    for (size_t c = 0; c < 3; c++)
        ray.r[c] = way[c] - bent[c] * twice;
    ray.r[0] /= ray.r[2], ray.r[1] /= ray.r[2], ray.r[2] = 1;
    return ray;
}
float MostOf(const Glass& g)
{
    float most = 1;
    for (const float x : { -g.halfWide, g.halfWide })
        for (const float y : { -g.halfHigh, 0.0f, g.halfHigh })
            most = std::min(most, mirror_reach::Most(RayAt(g, x, y), kEye, kTanX));
    return most;
}
// Where on the glass f(x, y) is to (Newton's steps, no longer than 3 cm)
template <class F>
std::array<float, 2> Find(const F& f, const std::array<float, 2>& to)
{
    std::array<double, 2> at{};
    for (int step = 0; step < 200; step++)
    {
        constexpr float h = 1e-3f;
        const auto o = f(float(at[0]), float(at[1])), dx = f(float(at[0]) + h, float(at[1])), dy = f(float(at[0]), float(at[1]) + h);
        const double a = (dx[0] - o[0]) / h, b = (dy[0] - o[0]) / h, c = (dx[1] - o[1]) / h, d = (dy[1] - o[1]) / h, det = a * d - b * c;
        if (std::fabs(det) < 1e-9)
            break;
        const double ex = o[0] - to[0], ey = o[1] - to[1];
        at[0] -= std::clamp((d * ex - b * ey) / det, -0.03, 0.03), at[1] -= std::clamp((a * ey - c * ex) / det, -0.03, 0.03);
    }
    return { float(at[0]), float(at[1]) };
}
std::array<float, 2> Mirrored(const Glass& g, const V& point) // by the law of reflection alone
{
    return Find([&](float x, float y) {
        const mirror_reach::Ray ray = RayAt(g, x, y);
        const float far_ = point[2] - ray.p[2];
        return std::array<float, 2>{ ray.p[0] + ray.r[0] * far_, ray.p[1] + ray.r[1] * far_ };
    }, { point[0], point[1] });
}
std::array<float, 2> Shown(const Glass& g, const V& point, const mirror_reach::Car* cars, int count)
{
    const float most = MostOf(g), back = point[2] - kEye[2];
    return Find([&](float x, float y) {
        const mirror_reach::Ray ray = RayAt(g, x, y);
        float seen[2];
        mirror_reach::Seen(ray, kEye, mirror_reach::Inverse(ray, kEye, cars, count, most), seen);
        return std::array<float, 2>{ seen[0], seen[1] };
    }, { (point[0] - kEye[0]) / back, (point[1] - kEye[1]) / back });
}
int g_bad = 0;
void Check(bool ok, const char* what, const Glass& g, float side, float nose, float is)
{
    if (!ok)
        g_bad++, std::printf("%s: %s mirror, a car %.1f m to the side, its nose at %.1f m: %.1f\n", what, g.name, double(side), double(nose), double(is));
}
}

int main()
{
    for (const Glass& g : kGlasses)
    {
        const float away = g.middle[0] < -0.5f ? -2.6f : g.middle[0] > 0.5f ? 2.6f : 0.4f;
        for (const float nose : { 5.7f, 6.5f, 8.0f, 11.0f, 13.0f })
        {
            const mirror_reach::Car car{ { away, 0, nose + mirror_reach::kHalfLong }, { 0, 1 } };
            float before = 0;
            for (const float x : { -0.8f, 0.8f })
            {
                const V low{ away + x, 0.2f, nose }, high{ away + x, 0.6f, nose }, roof{ away + x * 0.75f, 1.35f, nose + 2 };
                for (const V& point : { low, high, roof })
                {
                    const auto is = Shown(g, point, &car, 1), should = Mirrored(g, point);
                    const float off = std::hypot(is[0] - should[0], is[1] - should[1]) * 1000;
                    Check(off < 3, "off its place by mm", g, away, nose, off);
                }
                Check(std::fabs(Shown(g, high, &car, 1)[0] - Shown(g, low, &car, 1)[0]) < 0.003f, "its nose leans", g, away, nose, (Shown(g, high, &car, 1)[0] - Shown(g, low, &car, 1)[0]) * 1000);
                before = std::max(before, std::fabs(Shown(g, high, nullptr, 0)[0] - Shown(g, low, nullptr, 0)[0]) * 1000);
            }
            if (nose < 6) // (what it was like for a car that is not known of: this test sees it)
                Check(before > 10, "no lean without the car", g, away, nose, before);
        }
        // never the same twice along the glass, wherever a car is, and nothing that is not a number
        const float most = MostOf(g);
        for (float side = -6; side <= 6; side += 0.5f)
            for (float middle = -3; middle < 18; middle += 0.5f)
                for (const float turn : { -0.5f, 0.0f, 0.5f })
                {
                    const mirror_reach::Car car{ { side, 0, middle }, { std::sin(turn), std::cos(turn) } };
                    for (float y = -g.halfHigh; y <= g.halfHigh; y += g.halfHigh / 4)
                    {
                        float last = -1e9f;
                        for (float x = -g.halfWide; x <= g.halfWide; x += 0.004f)
                        {
                            const mirror_reach::Ray ray = RayAt(g, x, y);
                            float seen[2];
                            mirror_reach::Seen(ray, kEye, mirror_reach::Inverse(ray, kEye, &car, 1, most), seen);
                            Check(std::isfinite(seen[0]) && std::isfinite(seen[1]), "not a number", g, side, middle, seen[0]);
                            Check(seen[0] >= last - 0.002f, "seen twice", g, side, middle, (last - seen[0]) * 1000);
                            last = seen[0];
                        }
                    }
                }
        // no car, or one far away: the road where it is, the rest 14 m off, as ever
        const mirror_reach::Car distant{ { 0, 0, 40 }, { 0, 1 } };
        for (const float y : { -g.halfHigh, 0.0f, g.halfHigh })
        {
            const mirror_reach::Ray ray = RayAt(g, 0, y);
            const float want = std::max(1 / 14.0f, -ray.r[1] / ray.p[1]), is = mirror_reach::Inverse(ray, kEye, &distant, 1, most), none = mirror_reach::Inverse(ray, kEye, nullptr, 0, most);
            Check(std::fabs(is - want) < 1e-5f && std::fabs(none - want) < 1e-5f, "another distance with no car near", g, 0, 40, is);
        }
        if (g_bad > 20)
            break;
    }
    if (!g_bad)
        std::puts("cars close behind stand upright at their places in all three mirrors");
    return g_bad != 0;
}
