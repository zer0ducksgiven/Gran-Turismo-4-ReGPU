// How far it is to the nearest of a steering wheel's surfaces, in the wheel's own space (metres): what the driver's fingers close
// on (cockpit_grip.inl). Made once, as its cabin is read.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace grip
{
struct Field
{
    static constexpr float kCell = 0.003f, kFar = 0.0165f; // (further than kFar: kFar)
    float lo[3] = {};
    int n[3] = {};
    std::vector<uint8_t> d; // 255: kFar

    // rim: its radius, at: how far its middle is from the wheel's towards the driver. Only what is near the rim is taken
    void Begin(float rim, float at)
    {
        const float half[3] = { rim + 0.055f, rim + 0.055f, 0.075f };
        for (int k = 0; k < 3; k++)
            lo[k] = (k == 2 ? at : 0) - half[k], n[k] = int(half[k] * 2 / kCell) + 2;
        near2 = std::max(rim - 0.105f, 0.0f), near2 *= near2;
        d.assign(size_t(n[0]) * n[1] * n[2], 255);
        seen.assign(size_t(n[0] * 2) * (n[1] * 2) * (n[2] * 2) / 8 + 1, 0);
    }
    void Triangle(const float* a, const float* b, const float* c)
    {
        const auto apart = [](const float* p, const float* q) { return std::sqrt((p[0] - q[0]) * (p[0] - q[0]) + (p[1] - q[1]) * (p[1] - q[1]) + (p[2] - q[2]) * (p[2] - q[2])); };
        const float l = std::max({ apart(a, b), apart(b, c), apart(c, a) });
        const int m = std::clamp(int(std::ceil(l / 0.0024f)), 1, 400);
        for (int i = 0; i <= m; i++)
            for (int j = 0; j <= m - i; j++)
            {
                const float s = float(i) / float(m), t = float(j) / float(m);
                Point(a[0] + (b[0] - a[0]) * s + (c[0] - a[0]) * t, a[1] + (b[1] - a[1]) * s + (c[1] - a[1]) * t, a[2] + (b[2] - a[2]) * s + (c[2] - a[2]) * t);
            }
    }
    void End() { seen = {}; }
    float At(float x, float y, float z) const
    {
        const float p[3] = { (x - lo[0]) / kCell, (y - lo[1]) / kCell, (z - lo[2]) / kCell };
        int i[3];
        float t[3];
        for (int k = 0; k < 3; k++)
        {
            if (!(p[k] >= 0 && p[k] < float(n[k] - 1)))
                return kFar;
            i[k] = int(p[k]), t[k] = p[k] - float(i[k]);
        }
        const uint8_t* q = d.data() + (size_t(i[2]) * n[1] + i[1]) * n[0] + i[0];
        const size_t sy = size_t(n[0]), sz = sy * n[1];
        const auto row = [&](size_t o) { return float(q[o]) + (float(q[o + 1]) - float(q[o])) * t[0]; };
        const float e = row(0) + (row(sy) - row(0)) * t[1], f = row(sz) + (row(sz + sy) - row(sz)) * t[1];
        return (e + (f - e) * t[2]) * (kFar / 255);
    }

private:
    float near2 = 0;
    std::vector<uint8_t> seen; // (half a cell's: one point in each does)
    void Point(float x, float y, float z)
    {
        if (x * x + y * y < near2)
            return;
        const float p[3] = { (x - lo[0]) / kCell, (y - lo[1]) / kCell, (z - lo[2]) / kCell };
        for (int k = 0; k < 3; k++)
            if (!(p[k] >= 0 && p[k] < float(n[k] - 1)))
                return;
        const size_t s = (size_t(p[2] * 2) * (n[1] * 2) + size_t(p[1] * 2)) * (n[0] * 2) + size_t(p[0] * 2);
        if (seen[s / 8] >> (s % 8) & 1)
            return;
        seen[s / 8] |= uint8_t(1 << (s % 8));
        constexpr int kReach = int(kFar / kCell) + 1;
        int from[3], to[3];
        for (int k = 0; k < 3; k++)
            from[k] = std::max(int(p[k]) - kReach + 1, 0), to[k] = std::min(int(p[k]) + kReach, n[k] - 1);
        for (int c = from[2]; c <= to[2]; c++)
            for (int b = from[1]; b <= to[1]; b++)
            {
                uint8_t* q = d.data() + (size_t(c) * n[1] + b) * n[0];
                const float yz = (float(b) - p[1]) * (float(b) - p[1]) + (float(c) - p[2]) * (float(c) - p[2]);
                for (int a = from[0]; a <= to[0]; a++)
                {
                    const float v = std::sqrt((float(a) - p[0]) * (float(a) - p[0]) + yz) * (kCell / kFar * 255);
                    if (v < float(q[a]))
                        q[a] = uint8_t(v);
                }
            }
    }
};
}
