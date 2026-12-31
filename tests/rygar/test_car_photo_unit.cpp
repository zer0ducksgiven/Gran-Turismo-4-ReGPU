// A car's photo out of its two pictures (src/hal/rygar/car_photos_develop.cpp), without the game. run_unit.sh builds and runs it.
#include "hal/rygar/car_photos.h"

#include <cmath>
#include <cstdio>

static int g_bad = 0, g_done = 0;
#define CHECK(x) (g_done++, (x) ? void() : (void)(g_bad++, printf("%s:%d: %s\n", __FILE__, __LINE__, #x)))
#define NEAR(a, b, by) (g_done++, std::fabs(double(a) - double(b)) <= double(by) ? void() : (void)(g_bad++, printf("%s:%d: %s is %g, not %g +- %g\n", __FILE__, __LINE__, #a, double(a), double(b), double(by))))

using hal::rygar::kPhotoH, hal::rygar::kPhotoW;
constexpr uint32_t W = 1280, H = 896;
struct Shot
{
    std::vector<uint8_t> black = std::vector<uint8_t>(size_t(W) * H * 4), white = std::vector<uint8_t>(size_t(W) * H * 4, 255);
    void put(uint32_t x, uint32_t y, float r, float g, float b, float a) // straight colours, over what is there
    {
        const float c[3] = { r, g, b };
        for (auto* v : { &black, &white })
            for (int k = 0; k < 3; k++)
            {
                uint8_t& o = (*v)[(size_t(y) * W + x) * 4 + k];
                o = uint8_t(std::lround(c[k] * a * 255 + float(o) * (1 - a)));
            }
    }
    void box(uint32_t x0, uint32_t y0, uint32_t x1, uint32_t y1, float r, float g, float b, float a)
    {
        for (uint32_t y = y0; y < y1; y++)
            for (uint32_t x = x0; x < x1; x++)
                put(x, y, r, g, b, a);
    }
};

int main()
{
    // a "car" 640 x 300 of the layout's 640 x 480 wide, with fine stripes, over a shadow that goes out beside it
    Shot s;
    s.box(200, 500, 1080, 720, 0, 0, 0, 0.5f);
    s.box(240, 300, 1040, 700, 0.8f, 0.1f, 0.2f, 1);
    for (uint32_t x = 600; x < 700; x += 8)
        s.box(x, 400, x + 4, 500, 1, 1, 1, 1);
    const std::vector<uint8_t> photo = hal::rygar::DevelopPhoto(W, H, s.black.data(), s.white.data());
    CHECK(photo.size() == size_t(kPhotoW) * kPhotoH * 4);
    if (photo.empty())
        return 1;
    const auto at = [&](int x, int y) { return &photo[(size_t(y) * kPhotoW + x) * 4]; };
    // the disc's framing: as large as fits in 112 x 64 of 160 x 100, its middle at 82, its foot at 81
    int x0 = kPhotoW, x1 = 0, y0 = kPhotoH, y1 = 0;
    for (int y = 0; y < kPhotoH; y++)
        for (int x = 0; x < kPhotoW; x++)
            if (at(x, y)[3] > 120)
                x0 = std::min(x0, x), x1 = std::max(x1, x + 1), y0 = std::min(y0, y), y1 = std::max(y1, y + 1);
    const double k = kPhotoW / 160.0;
    CHECK(std::fabs((x1 - x0) - 112 * k) < 3 || std::fabs((y1 - y0) - 64 * k) < 3);
    CHECK(x1 - x0 < 112 * k + 3 && y1 - y0 < 64 * k + 3);
    NEAR((x0 + x1) / 2.0, 82 * k, 2);
    NEAR(y1, 81 * k, 2);
    // cut out: solid in its own colour, its shadow half as dark as black, nothing around it
    const uint8_t* body = at(x0 + 60, (y0 + y1) / 2);
    NEAR(body[0], 204, 2), NEAR(body[1], 26, 2), NEAR(body[2], 51, 2), CHECK(body[3] == 128);
    const uint8_t* shade = at((x0 + x1) / 2, y1 + 5);
    NEAR(shade[3], 64, 2), NEAR(shade[0], 0, 2);
    CHECK(at(0, 0)[3] == 0 && at(kPhotoW - 1, 0)[3] == 0 && at(0, kPhotoH - 1)[3] == 0);
    // (what is clear has the colours beside it, or the car would get a dark rim)
    CHECK(at((x0 + x1) / 2, y0 - 3)[3] == 0 && at((x0 + x1) / 2, y0 - 3)[0] > 180);
    // sharp: the stripes are there, from side to side
    int least = 255, most = 0;
    for (int x = x0 + int((x1 - x0) * 0.47); x < x0 + int((x1 - x0) * 0.55); x++)
        least = std::min(least, int(at(x, y0 + int((y1 - y0) * 0.37))[1])), most = std::max(most, int(at(x, y0 + int((y1 - y0) * 0.37))[1]));
    CHECK(most - least > 150);
    // no car: no photo, whatever there is of a shadow
    Shot none;
    CHECK(hal::rygar::DevelopPhoto(W, H, none.black.data(), none.white.data()).empty());
    none.box(200, 500, 1080, 720, 0, 0, 0, 0.5f);
    CHECK(hal::rygar::DevelopPhoto(W, H, none.black.data(), none.white.data()).empty());
    printf("car photo: %d checks, %d failed\n", g_done, g_bad);
    return g_bad != 0;
}
