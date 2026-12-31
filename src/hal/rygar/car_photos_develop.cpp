// A car's photo out of its two pictures (car_photos.h). On its own, for tests/rygar/test_car_photo_unit.cpp
#include <algorithm>
#include <cmath>
#include <cstring>

#include "hal/rygar/car_photos.h"

namespace
{
struct Plane // premultiplied: r, g, b, a, each 0 to 1
{
    int w = 0, h = 0;
    std::vector<float> v;
    float* at(int x, int y) { return &v[(size_t(y) * w + x) * 4]; }
    const float* at(int x, int y) const { return &v[(size_t(y) * w + x) * 4]; }
};

float Lanczos(float x)
{
    x = std::fabs(x);
    if (x < 1e-4f)
        return 1.0f;
    if (x >= 3.0f)
        return 0.0f;
    const float p = 3.14159265f * x;
    return 3.0f * std::sin(p) * std::sin(p / 3.0f) / (p * p);
}

// along x, n wide: pixel i's middle lies at from + (i + 0.5) * step of the source; the other axis comes out as x (twice: both)
Plane Along(const Plane& s, int n, float from, float step)
{
    Plane d{ s.h, n, std::vector<float>(size_t(s.h) * n * 4) };
    const float wide = std::max(step, 1.0f), reach = 3.0f * wide;
    for (int i = 0; i < n; i++)
    {
        const float c = from + (float(i) + 0.5f) * step;
        const int a = int(std::floor(c - reach)), b = int(std::ceil(c + reach));
        std::vector<float> k;
        float sum = 0;
        for (int x = a; x <= b; x++)
            k.push_back(Lanczos((float(x) + 0.5f - c) / wide)), sum += k.back();
        for (int y = 0; y < s.h; y++)
        {
            float t[4] = {};
            for (int x = std::max(a, 0); x <= std::min(b, s.w - 1); x++)
            {
                const float *p = s.at(x, y), f = k[size_t(x - a)] / sum;
                for (int q = 0; q < 4; q++)
                    t[q] += p[q] * f;
            }
            memcpy(d.at(y, i), t, sizeof t);
        }
    }
    return d;
}
}

std::vector<uint8_t> hal::rygar::DevelopPhoto(uint32_t w, uint32_t h, const uint8_t* black, const uint8_t* white)
{
    Plane p{ int(w), int(h), std::vector<float>(size_t(w) * h * 4) };
    // on black a pixel is c, on white c + (1 - a)
    for (size_t i = 0; i < size_t(w) * h; i++)
    {
        const uint8_t *b = black + i * 4, *o = white + i * 4;
        const float through = float((o[0] - b[0]) + (o[1] - b[1]) + (o[2] - b[2])) / 765.0f;
        float a = std::clamp(1.0f - through, 0.0f, 1.0f);
        a = a < 0.012f ? 0.0f : a > 0.988f ? 1.0f : a; // (dithered)
        float* q = &p.v[i * 4];
        for (int k = 0; k < 3; k++)
            q[k] = a > 0 ? std::min(float(b[k]) / 255.0f, a) : 0.0f;
        q[3] = a;
    }
    // the car's body: solid, its shadow is not. Rows and columns with next to nothing (an aerial) don't frame
    std::vector<int> cols(w), rows(h);
    for (uint32_t y = 0; y < h; y++)
        for (uint32_t x = 0; x < w; x++)
            if (p.at(int(x), int(y))[3] > 0.9f)
                cols[x]++, rows[y]++;
    const auto ends = [](const std::vector<int>& n, int least, int& a, int& b) {
        a = 0, b = int(n.size());
        while (a < b && n[size_t(a)] < least) a++;
        while (b > a && n[size_t(b) - 1] < least) b--;
        return b > a;
    };
    int x0, x1, y0, y1;
    if (!ends(cols, std::max(2, int(h) / 80), x0, x1) || !ends(rows, std::max(2, int(w) / 80), y0, y1))
        return {};
    // in the layout's units (640 x 480 over the picture) as large as fits in 112 x 64, its middle at 82, its foot at 81 of 160 x 100
    const float ux = float(w) / 640.0f, uy = float(h) / 480.0f;
    const float bw = float(x1 - x0) / ux, bh = float(y1 - y0) / uy, fit = std::min(112.0f / bw, 64.0f / bh), k = float(kPhotoW) / 160.0f;
    const float stepX = ux / (fit * k), stepY = uy / (fit * k); // source samples a pixel of the photo
    const Plane t = Along(p, kPhotoW, float(x0 + x1) * 0.5f - 82.0f * k * stepX, stepX);
    const Plane d = Along(t, kPhotoH, float(y1) - 81.0f * k * stepY, stepY);
    // straight colours, and what is clear with the colours beside it: the renderer's filter mixes them in
    std::vector<Plane> levels{ d };
    while (levels.back().w > 1 || levels.back().h > 1)
    {
        const Plane& s = levels.back();
        Plane n{ std::max(1, (s.w + 1) / 2), std::max(1, (s.h + 1) / 2), {} };
        n.v.resize(size_t(n.w) * n.h * 4);
        for (int y = 0; y < s.h; y++)
            for (int x = 0; x < s.w; x++)
                for (int q = 0; q < 4; q++)
                    n.at(x / 2, y / 2)[q] += std::max(0.0f, s.at(x, y)[q]);
        levels.push_back(std::move(n));
    }
    std::vector<uint8_t> out(size_t(kPhotoW) * kPhotoH * 4);
    for (int y = 0; y < kPhotoH; y++)
        for (int x = 0; x < kPhotoW; x++)
        {
            const float a = std::clamp(d.at(x, y)[3], 0.0f, 1.0f);
            size_t l = 0;
            while (l + 1 < levels.size() && levels[l].at(x >> l, y >> l)[3] < 0.004f)
                l++;
            const float* c = levels[l].at(x >> l, y >> l);
            uint8_t* o = &out[(size_t(y) * kPhotoW + x) * 4];
            for (int q = 0; q < 3; q++)
                o[q] = uint8_t(std::lround(std::clamp(c[3] > 0 ? c[q] / c[3] : 0.0f, 0.0f, 1.0f) * 255.0f));
            o[3] = uint8_t(std::lround(a * 128.0f));
        }
    return out;
}
