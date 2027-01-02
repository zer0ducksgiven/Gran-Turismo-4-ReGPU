// How far away is what a point of a cockpit mirror's glass shows (cockpit_mirrors.inl). The world behind is drawn once for all the
// mirrors, from the driver's eyes and not from the glass, so where in that picture a glass finds what it reflects depends on how far
// off that is. The road's distance is known for each ray, and what stands far away hardly cares; but a car close behind was taken for
// the road up to its bumper and for something 14 m away from there on: it leant over, a pointed corner at its nose and its roof
// beside it. So the cars behind are looked for (renderer/dash.inl) and each is given its own distance, by the shape of its side.
// Metres, the car's space: x right, y up, z back.
#pragma once
#include <algorithm>
#include <cmath>

namespace mirror_reach
{
constexpr float kFar = 1 / 14.0f;                      // (1 / metres, as all here) what is nothing else
constexpr float kHalfWide = 1.00f, kHalfLong = 2.15f;  // a car with all that stands out from it
constexpr float kNose = 0.60f, kRise = 0.375f, kRoof = 2.0f; // its nose stands up to here, then it goes back and up to its roof
struct Car { float at[3]; float back[2]; };            // its middle on the road; the way along it (x, z; of length 1)
struct Ray { float p[3], r[3]; };                      // from this point of the glass; r[2] is 1

// Where the picture drawn from eye has what lies 1 / inv along the ray (tangents)
inline void Seen(const Ray& ray, const float eye[3], float inv, float out[2])
{
    const float z = std::max((ray.p[2] - eye[2]) * inv + 1, 0.05f);
    for (int c = 0; c < 2; c++)
        out[c] = ((ray.p[c] - eye[c]) * inv + ray.r[c]) / z;
}
// The nearest a car may be taken to be so that this ray still ends in the picture, which goes as far as tanX to each side
inline float Most(const Ray& ray, const float eye[3], float tanX)
{
    const float x = ray.p[0] - eye[0], z = ray.p[2] - eye[2];
    if (x * ray.r[0] <= 0)
        return 0.4f;
    return std::clamp((tanX - std::fabs(ray.r[0])) / std::max(std::fabs(x) - tanX * z, 0.05f), kFar, 0.4f);
}
// Whether any mirror can have it nearer than what is nothing else, or still has it at all
inline bool Near(const Car& car) { return car.at[2] > -kHalfLong - 1 && car.at[2] < 1 / kFar + kHalfLong + 1; }
// 1 / the distance of what this ray meets. most: the least of Most over the glass
inline float Inverse(const Ray& ray, const float eye[3], const Car* cars, int count, float most)
{
    const float *p = ray.p, *r = ray.r;
    float road = r[1] < -1e-3f ? std::max(kFar, -r[1] / std::max(p[1], 0.3f)) : kFar, best = kFar;
    // Beside a car it goes back to the rest's. On the one side the picture has more than the glass should show, the car hides it:
    // that is soon passed over. On the other what was behind the car is not in the picture: there it goes back little by little, no
    // faster than that the picture still goes one way along the glass, else a part of the car would be seen twice
    const float moves = p[0] - eye[0] - r[0] * (p[2] - eye[2]), slow = 0.6f / std::max(std::fabs(moves), 0.05f);
    for (int n = 0; n < count; n++)
    {
        const Car& car = cars[n];
        if (!Near(car))
            continue;
        float lo = 1e9f, hi = -1e9f, z[4];
        for (int k = 0; k < 4; k++)
        {
            const float a = k & 1 ? kHalfLong : -kHalfLong, b = k & 2 ? kHalfWide : -kHalfWide;
            const float x = car.at[0] + car.back[0] * a + car.back[1] * b - p[0];
            z[k] = car.at[2] + car.back[1] * a - car.back[0] * b - p[2];
            const float tan = x / std::max(z[k], 1.0f);
            lo = std::min(lo, tan), hi = std::max(hi, tan);
        }
        std::sort(z, z + 4);
        const float nose = (z[0] + z[1]) * 0.5f, there = std::clamp((z[3] - 0.5f) / 1.5f, 0.0f, 1.0f); // (gone past: no longer in it)
        if (nose >= 1 / kFar || there <= 0)
            continue;
        const float up = kRise - r[1], meets = up > 1e-3f ? (p[1] - car.at[1] - kNose + kRise * nose) / up : 1e9f;
        const float far_ = std::max(std::clamp(meets, nose, nose + kRoof), 0.5f);
        const float left = lo - r[0], right = r[0] - hi; // (how far beside it)
        const float beside = slow * std::max(moves < 0 ? std::max(left, 2.5f * right) : std::max(2.5f * left, right), 0.0f);
        // (beside it alike for every height: what stands upright there stays so)
        const float inv = std::min(std::min(1 / far_, most), std::min(1 / std::max(nose, 0.5f), most) - beside);
        const float shown = there * there * (3 - 2 * there);
        best = std::max(best, kFar + (inv - kFar) * shown);
        // (nearer than the picture reaches, the road before it keeps to the car's distance as well, or its nose leant; here the sides
        // are the other way round, as this goes up again beside the car)
        const float clear = slow * std::max(moves < 0 ? std::max(2.5f * left, right) : std::max(left, 2.5f * right), 0.0f);
        const float over = std::clamp((1 / std::max(nose, 0.5f) - most) / (0.25f * most), 0.0f, 1.0f) * shown;
        road = std::min(road, most + (1 - over) + clear);
    }
    return std::max(best, road);
}
}
