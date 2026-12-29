// dial_art.h: the race gauges' pictures. Everything is in the HUD's units (640 x 480), from the dial's centre.
#include "hal/game_abi.h"
#include "hal/dial_art.h"
#include "hal/backfire.h"
#include "hal/hud_art.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <map>
#include <mutex>
#include <string>
#include <string_view>
#include <thread>

#include "hal/coop.h"
#include "hal/kernel.h"
#include "host/log.h"
#include "host/gs_renderer.h"
#include "host/settings.h"

// texels a HUD unit: the renderer's pixels, up to 4 (the widest picture, 208 units, is then 832 of its 1024 texels)
extern "C" float GT4_GAME_ABI gt4_dial_px(void)
{
    static const float v = std::clamp(GetSettings().renderScale > 0.0f ? std::round(GetSettings().renderScale) : float(GsRendererScale()), 1.0f, 4.0f);
    return v;
}

namespace
{
using hal::GsTexture;
constexpr float kPi = 3.14159265f;

// GT4's own lettering, drawn as shapes (hud_art.h): how much of each finer texel it covers
constexpr int kMask = int(hal::kHudArtScale);
struct Glyph
{
    int tw = 0, th = 0; // texels
    float left = 0, ink = 0; // where its ink begins, and how wide it is
    std::vector<float> m;
    explicit operator bool() const { return !m.empty(); }
};
Glyph Letter(int font, char ch)
{
    Glyph g;
    g.m = hal::HudArtLetter(font, ch, g.tw, g.th);
    int x0 = g.tw * kMask, x1 = 0;
    for (size_t i = 0; i < g.m.size(); i++)
        if (g.m[i] > 0.5f)
            x0 = std::min(x0, int(i) % (g.tw * kMask)), x1 = std::max(x1, int(i) % (g.tw * kMask) + 1);
    g.left = float(x0) / kMask, g.ink = float(x1 - x0) / kMask;
    return g;
}

// ---- drawing
struct Col { float r, g, b, a; };
constexpr Col Hex(uint32_t c, float a = 1) { return { float(c >> 16 & 255) / 255, float(c >> 8 & 255) / 255, float(c & 255) / 255, a }; }
Col Mix(Col a, Col b, float t)
{
    t = std::clamp(t, 0.0f, 1.0f);
    return { a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t, a.a + (b.a - a.a) * t };
}
struct V2 { float x, y; };
struct Canvas
{
    float ox, oy, s; // the unit at the first pixel's corner, pixels a unit
    int w, h;
    std::vector<Col> px; // premultiplied
    Canvas(float x0, float y0, float x1, float y1, float scale) : ox(x0), oy(y0), s(scale), w(int(std::lround((x1 - x0) * scale))), h(int(std::lround((y1 - y0) * scale)))
    {
        px.assign(size_t(w) * h, Col{});
    }
    // cov(x, y): 0..1 at a unit position; col(x, y): its colour. Within x0..x1, y0..y1
    template <class Cov, class Colour>
    void Fill(float x0, float y0, float x1, float y1, Cov&& cov, Colour&& col)
    {
        const int px0 = std::max(0, int((x0 - ox) * s) - 1), px1 = std::min(w, int((x1 - ox) * s) + 2);
        const int py0 = std::max(0, int((y0 - oy) * s) - 1), py1 = std::min(h, int((y1 - oy) * s) + 2);
        for (int y = py0; y < py1; y++)
            for (int x = px0; x < px1; x++)
            {
                const float ux = ox + (float(x) + 0.5f) / s, uy = oy + (float(y) + 0.5f) / s;
                const float k = cov(ux, uy);
                if (k <= 0) continue;
                Col c = col(ux, uy);
                const float a = c.a * std::min(k, 1.0f);
                Col& d = px[size_t(y) * w + x];
                d = { c.r * a + d.r * (1 - a), c.g * a + d.g * (1 - a), c.b * a + d.b * (1 - a), a + d.a * (1 - a) };
            }
    }
    template <class Dist, class Colour>
    void Shape(float x0, float y0, float x1, float y1, Dist&& dist, Colour&& col, float soft = 0)
    {
        const float edge = std::max(soft, 1 / s); // the width an edge fades over
        Fill(x0 - edge, y0 - edge, x1 + edge, y1 + edge, [&](float x, float y) {
            const float k = std::clamp(0.5f - dist(x, y) / edge, 0.0f, 1.0f);
            return soft > 0 ? k * k * (3 - 2 * k) : k;
        }, col);
    }
    template <class Dist>
    void Shape(float x0, float y0, float x1, float y1, Dist&& dist, Col c) { Shape(x0, y0, x1, y1, dist, [=](float, float) { return c; }); }

    void Disc(float cx, float cy, float r, Col c) { Shape(cx - r, cy - r, cx + r, cy + r, [=](float x, float y) { return std::hypot(x - cx, y - cy) - r; }, c); }
    template <class Colour>
    void Ring(float cx, float cy, float r, float width, Colour&& col)
    {
        const float o = r + width;
        Shape(cx - o, cy - o, cx + o, cy + o, [=](float x, float y) { return std::fabs(std::hypot(x - cx, y - cy) - r) - width / 2; }, col);
    }
    template <class Colour>
    void Box(float x0, float y0, float x1, float y1, float r, Colour&& col) { Shape(x0, y0, x1, y1, [=](float x, float y) { return BoxDist(x, y, x0, y0, x1, y1, r); }, col); }
    static float BoxDist(float x, float y, float x0, float y0, float x1, float y1, float r)
    {
        const float qx = std::fabs(x - (x0 + x1) / 2) - (x1 - x0) / 2 + r, qy = std::fabs(y - (y0 + y1) / 2) - (y1 - y0) / 2 + r;
        return std::hypot(std::max(qx, 0.0f), std::max(qy, 0.0f)) + std::min(std::max(qx, qy), 0.0f) - r;
    }
    void Line(V2 a, V2 b, float width, Col c)
    {
        const float len = std::hypot(b.x - a.x, b.y - a.y), dx = (b.x - a.x) / len, dy = (b.y - a.y) / len, m = width;
        Shape(std::min(a.x, b.x) - m, std::min(a.y, b.y) - m, std::max(a.x, b.x) + m, std::max(a.y, b.y) + m, [=](float x, float y) {
            const float t = (x - a.x) * dx + (y - a.y) * dy, n = std::fabs((x - a.x) * dy - (y - a.y) * dx);
            return std::max(n - width / 2, std::max(-t, t - len));
        }, c);
    }
    // an arc band round (0, 0), degrees
    void Band(float r0, float r1, float a0, float a1, Col c)
    {
        float x0 = r1, y0 = r1, x1 = -r1, y1 = -r1; // (its box: points along both edges, and what the arc bulges between)
        for (int i = 0; i <= 16; i++)
            for (const float r : { r0, r1 })
            {
                const float a = (a0 + (a1 - a0) * float(i) / 16) * kPi / 180, x = r * std::cos(a), y = r * std::sin(a);
                x0 = std::min(x0, x), x1 = std::max(x1, x), y0 = std::min(y0, y), y1 = std::max(y1, y);
            }
        const float bulge = r1 * (1 - std::cos((a1 - a0) / 32 * kPi / 180));
        Shape(x0 - bulge, y0 - bulge, x1 + bulge, y1 + bulge, [=](float x, float y) {
            const float r = std::sqrt(x * x + y * y);
            const float off = AngleFrom(x, y, (a0 + a1) / 2), half = (a1 - a0) / 2;
            return std::max(std::max(r0 - r, r - r1), (std::fabs(off) - half) * kPi / 180 * r);
        }, c);
    }
    // the angle from `mid` to (x, y), -180..180
    static float AngleFrom(float x, float y, float mid)
    {
        float a = std::atan2(y, x) * 180 / kPi - mid;
        return a - 360 * std::floor((a + 180) / 360);
    }
    // a glyph, its texel (0, 0) at x, y, texels sx by sy units
    void Draw(const Glyph& g, float x, float y, float sx, float sy, Col c)
    {
        if (!g) return;
        const float gx = x, gy = y;
        const float fx = kMask / (sx * s), fy = kMask / (sy * s); // mask pixels under one of ours
        const int nx = std::max(1, int(fx + 0.5f)), ny = std::max(1, int(fy + 0.5f));
        Fill(gx, gy, gx + g.tw * sx, gy + g.th * sy, [&](float ux, float uy) {
            const float mx = (ux - gx) / sx * kMask, my = (uy - gy) / sy * kMask;
            float k = 0;
            for (int j = 0; j < ny; j++)
                for (int i = 0; i < nx; i++)
                {
                    const float px_ = mx + (float(i) - float(nx - 1) / 2) * fx / float(nx) - 0.5f, py_ = my + (float(j) - float(ny - 1) / 2) * fy / float(ny) - 0.5f;
                    const int x0 = int(std::floor(px_)), y0 = int(std::floor(py_));
                    const float tx = px_ - float(x0), ty = py_ - float(y0);
                    auto at = [&](int xx, int yy) { return xx < 0 || yy < 0 || xx >= g.tw * kMask || yy >= g.th * kMask ? 0.0f : g.m[size_t(yy) * g.tw * kMask + xx]; };
                    k += (at(x0, y0) * (1 - tx) + at(x0 + 1, y0) * tx) * (1 - ty) + (at(x0, y0 + 1) * (1 - tx) + at(x0 + 1, y0 + 1) * tx) * ty;
                }
            return k / float(nx * ny);
        }, [=](float, float) { return c; });
    }
    std::shared_ptr<GsTexture> Texture(Col under) const
    {
        auto t = std::make_shared<GsTexture>();
        t->w = 1024, t->h = 512; // (as the TEX0 says)
        t->pixels.assign(size_t(1024) * 512, 0);
        for (size_t i = 0; i < px.size(); i++)
        {
            const Col& c = px[i];
            const float a = c.a, k = a > 0 ? 1 / a : 0; // (where nothing is drawn, the colour a filtered edge fades to)
            const Col o = a > 0 ? Col{ c.r * k, c.g * k, c.b * k, a } : Col{ under.r, under.g, under.b, 0 };
            auto b = [](float v) { return uint32_t(std::clamp(v, 0.0f, 1.0f) * 255 + 0.5f); };
            t->pixels[i / size_t(w) * 1024 + i % size_t(w)] = b(o.r) | b(o.g) << 8 | b(o.b) << 16 | b(o.a) << 24;
        }
        hal::HashTexture(*t);
        return t;
    }
};

// ---- the four gauges (dial_hud.c has the same centres, regions and angles): Open arc is the race display's own fuel
// blocks bent round, Sweep the bar tachometer of a late 90s digital dash, Heritage a mechanical clock, Gear ring the
// gear with a line round it for the revs
constexpr Col kRed = Hex(0xb8201c), kInk = Hex(0x0f1012), kLilac = Hex(0xd0cee0), kBlue = Hex(0xa6b8ec), kDark = Hex(0x161619), kHot = Hex(0xe0281f), kAmber = Hex(0xf2a13a), kCream = Hex(0xe9e1cb);
struct Style { float x0, y0, x1, y1, a0, sweep; int segs; };
constexpr Style kStyles[4] = { { -56, -56, 56, 50, 150, 240, 40 }, { -86, -86, 86, 8, 183, 174, 48 }, { -90, -64, 64, 64, 140, 260, 0 }, { -74, -38, 38, 38, 135, 270, 999 } };
constexpr const char* kNames[4] = { "Open arc", "Sweep", "Heritage", "Gear ring" };
constexpr int kMax[9] = { 4, 5, 6, 7, 8, 9, 10, 12, 18 };

V2 At(float r, float deg) { return { r * std::cos(deg * kPi / 180), r * std::sin(deg * kPi / 180) }; }

float ToLine(const std::vector<V2>& p, float x, float y)
{
    float best = 1e9f;
    for (size_t i = 0; i + 1 < p.size(); i++)
    {
        const V2 a = p[i], b = p[i + 1];
        const float ex = b.x - a.x, ey = b.y - a.y, len = ex * ex + ey * ey;
        const float t = len > 0 ? std::clamp(((x - a.x) * ex + (y - a.y) * ey) / len, 0.0f, 1.0f) : 0;
        const float px_ = x - a.x - t * ex, py_ = y - a.y - t * ey;
        best = std::min(best, px_ * px_ + py_ * py_);
    }
    return std::sqrt(best);
}

// Engraved lettering: one round-ended pen, as on an instrument's face. In a box 6 wide and 10 high
struct Pen
{
    std::vector<std::vector<V2>> lines;
    Pen& M(float x, float y) { lines.push_back({ { x, y } }); return *this; }
    Pen& L(float x, float y) { lines.back().push_back({ x, y }); return *this; }
    Pen& A(float cx, float cy, float rx, float ry, float a0, float a1) // (on from where the pen is)
    {
        for (int i = 0; i <= 20; i++)
        {
            const float a = (a0 + (a1 - a0) * float(i) / 20) * kPi / 180;
            L(cx + rx * std::cos(a), cy + ry * std::sin(a));
        }
        return *this;
    }
    Pen& O(float cx, float cy, float rx, float ry) { M(cx + rx, cy); return A(cx, cy, rx, ry, 0, 360); }
};
Pen Engraved(char ch)
{
    Pen p;
    switch (ch)
    {
    case '0': p.M(0, 7).L(0, 3).A(3, 3, 3, 3, 180, 360).L(6, 7).A(3, 7, 3, 3, 0, 180); break;
    case '1': p.M(1.2f, 2).L(3.6f, 0).L(3.6f, 10); break;
    case '2': p.M(0.1f, 2.6f).A(3, 2.9f, 2.9f, 2.9f, 190, 385).L(0, 10).L(6, 10); break;
    case '3': p.M(0.5f, 1.7f).A(3, 2.5f, 2.6f, 2.5f, 200, 450).M(3, 5).A(3, 7.5f, 3, 2.5f, -90, 160); break;
    case '4': p.M(3.8f, 0).L(0, 7.2f).L(6, 7.2f).M(4.6f, 4.4f).L(4.6f, 10); break;
    case '5': p.M(5.5f, 0).L(1, 0).L(0.6f, 4.7f).A(3, 6.8f, 3, 3.2f, 222, 510); break;
    case '6': p.O(3, 6.9f, 3, 3.1f).M(4.6f, 0).L(0.4f, 5.4f); break;
    case '7': p.M(0, 0).L(6, 0).L(2, 10); break;
    case '8': p.O(3, 2.45f, 2.5f, 2.45f).O(3, 7.45f, 3, 2.55f); break;
    case '9': p.O(3, 3.1f, 3, 3.1f).M(1.4f, 10).L(5.6f, 4.6f); break;
    case 'R': p.M(0, 10).L(0, 0).L(3, 0).A(3, 2.6f, 2.8f, 2.6f, -90, 90).L(0, 5.2f).M(3, 5.2f).L(6, 10); break;
    case 'N': p.M(0, 10).L(0, 0).L(6, 10).L(6, 0); break;
    case 'M': p.M(0, 10).L(0, 0).L(3, 6).L(6, 0).L(6, 10); break;
    case 'P': p.M(0, 10).L(0, 0).L(3, 0).A(3, 2.7f, 2.9f, 2.7f, -90, 90).L(0, 5.4f); break;
    case 'H': p.M(0, 0).L(0, 10).M(6, 0).L(6, 10).M(0, 5).L(6, 5); break;
    case 'K': p.M(0, 0).L(0, 10).M(5.8f, 0).L(0, 6.2f).M(1.9f, 4.3f).L(6, 10); break;
    case 'X': p.M(0.2f, 0).L(5.8f, 10).M(5.8f, 0).L(0.2f, 10); break;
    case '/': p.M(5, -0.6f).L(0.6f, 10.6f); break;
    }
    return p;
}
// one letter, w x h, its box's corner at x, y
void Engrave(Canvas& c, char ch, float x, float y, float w, float h, float pen, Col col)
{
    Pen p = Engraved(ch);
    for (auto& l : p.lines)
        for (V2& v : l)
            v = { x + pen / 2 + v.x / 6 * (w - pen), y + pen / 2 + v.y / 10 * (h - pen) };
    c.Shape(x - 1, y - 1, x + w + 1, y + h + 1, [&](float ux, float uy) {
        float d = 1e9f;
        for (const auto& l : p.lines)
            d = std::min(d, ToLine(l, ux, uy));
        return d - pen / 2;
    }, col);
}
void EngraveText(Canvas& c, std::string_view s, float cx, float cy, float h, float pen, float space, Col col)
{
    const float w = h * 0.62f, step = w + space;
    float x = cx - (step * float(s.size()) - space) / 2;
    for (const char ch : s)
        Engrave(c, ch, x, cy - h / 2, w, h, pen, col), x += step;
}

// A liquid crystal's character: seven bars, leaning, in a box w x h. bars: bit 0 the top one, then clockwise, 6 the middle
int Bars(char ch)
{
    static const int k[10] = { 0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F };
    return ch == 'R' ? 0x50 : ch == 'N' ? 0x54 : k[ch - '0'];
}
void Crystal(Canvas& c, int bars, float x, float y, float w, float h, float thick, Col col)
{
    const float lean = 0.09f, in = w - lean * h, t = thick / 2, m = h / 2, gap = 0.14f * thick;
    const V2 at[6] = { { t, t }, { in - t, t }, { in - t, m }, { in - t, h - t }, { t, h - t }, { t, m } };
    static const int kEnds[7][2] = { { 0, 1 }, { 1, 2 }, { 2, 3 }, { 4, 3 }, { 5, 4 }, { 0, 5 }, { 5, 2 } };
    c.Shape(x, y, x + w, y + h, [=](float ux, float uy) {
        const float py = uy - y, px_ = ux - x - lean * (h - py);
        float d = 1e9f;
        for (int i = 0; i < 7; i++)
        {
            if (!(bars >> i & 1)) continue;
            const V2 a = at[kEnds[i][0]], b = at[kEnds[i][1]];
            const bool flat = a.y == b.y;
            const float along = std::fabs(flat ? px_ - (a.x + b.x) / 2 : py - (a.y + b.y) / 2), across = std::fabs(flat ? py - a.y : px_ - a.x);
            const float half = (flat ? b.x - a.x : b.y - a.y) / 2 - gap;
            d = std::min(d, std::max(across - t, (along + across - half) * 0.7071f));
        }
        return d;
    }, col);
}

// GT4's own lettering, at any size (hud_art.h)
// (with a dark edge r texels wide, as the display's other figures have where no panel is behind them)
void Edged(Canvas& c, const Glyph& g, float x, float y, float k, float r, Col col)
{
    const int pad = int(std::ceil(r)), w = g.tw * kMask, h = g.th * kMask, reach = int(r * kMask + 0.5f);
    Glyph o;
    o.tw = g.tw + 2 * pad, o.th = g.th + 2 * pad;
    const int ow = o.tw * kMask;
    o.m.assign(size_t(ow) * o.th * kMask, 0.0f);
    for (int yy = 0; yy < h; yy++)
        for (int xx = 0; xx < w; xx++)
        {
            const float v = g.m[size_t(yy) * w + xx];
            if (v <= 0) continue;
            for (int dy = -reach; dy <= reach; dy++)
                for (int dx = -reach; dx <= reach; dx++)
                    if (dx * dx + dy * dy <= reach * reach)
                    {
                        float& d = o.m[size_t(yy + pad * kMask + dy) * ow + xx + pad * kMask + dx];
                        d = std::max(d, v);
                    }
        }
    c.Draw(o, x - float(pad) * k, y - float(pad) * k, k, k, Col{ kDark.r, kDark.g, kDark.b, 0.8f });
    c.Draw(g, x, y, k, k, col);
}
void Unit(Canvas& c, bool miles, float x, float y, float k, Col col)
{
    const Glyph g = Letter(hal::kLetterUnit, miles ? 'm' : 'k');
    Edged(c, g, x - g.tw * k / 2, y - g.th * k / 2, k, 1, col);
}
void Numeral(Canvas& c, int n, V2 p, float h, Col col)
{
    const float u = h / 6.07f, apart = 0.6f * u;
    const Glyph g[2] = { Letter(hal::kLetterDial, char('0' + (n >= 10 ? n / 10 : n))), n >= 10 ? Letter(hal::kLetterDial, char('0' + n % 10)) : Glyph{} };
    float w = -apart;
    for (const Glyph& l : g)
        if (l) w += l.ink * u + apart;
    float x = p.x - w / 2;
    for (const Glyph& l : g)
        if (l) c.Draw(l, x - l.left * u, p.y - (1 + 3.18f) * u, u, u, col), x += l.ink * u + apart;
}

void Ticks(Canvas& c, float r, const Style& st, int mx, int sub, float major, float half, float minor, float mw, float nw, Col col)
{
    for (int i = 0; i <= mx * sub; i++)
    {
        const bool whole = i % sub == 0, mid = i % sub * 2 == sub;
        const float a = st.a0 + st.sweep * float(i) / float(mx * sub);
        c.Line(At(r, a), At(r - (whole ? major : mid ? half : minor), a), whole ? mw : nw, col);
    }
}

// The revs' bar, lit or not (Sweep's thickens towards the top of the scale)
void Bar(Canvas& c, int style, int mx, float red, bool lit)
{
    const Style& st = kStyles[style];
    if (style == 3)
    {
        const float end = st.a0 + st.sweep, at = std::min(st.a0 + st.sweep * red / float(mx), end);
        c.Band(30.4f, 33.9f, st.a0, at - (at < end ? 0.8f : 0), lit ? kBlue : Col{ kLilac.r, kLilac.g, kLilac.b, 0.24f });
        if (at < end)
            c.Band(30.4f, 33.9f, at + 0.8f, end, Col{ kHot.r, kHot.g, kHot.b, lit ? 1 : 0.6f });
        return;
    }
    for (int i = 0; i < st.segs; i++)
    {
        const float k = float(i) / float(st.segs), b0 = st.a0 + st.sweep * k + 0.45f, b1 = st.a0 + st.sweep * float(i + 1) / float(st.segs) - 0.45f;
        const bool hot = (float(i) + 0.5f) / float(st.segs) * float(mx) >= red;
        if (style == 0)
        {
            c.Band(46.2f, 52, b0 + 0.45f, b1 - 0.45f, hot ? Col{ kHot.r, kHot.g, kHot.b, lit ? 1 : 0.6f } : lit ? kBlue : Col{ kLilac.r, kLilac.g, kLilac.b, 0.2f });
            continue;
        }
        c.Band(66 - 6.5f * k, 71, b0, b1, lit ? (hot ? Hex(0xe8362a) : kAmber) : hot ? Hex(0xe8362a, 0.3f) : Hex(0xf2a13a, 0.13f));
    }
}

// A bezel turned from metal: its outer slope catches the light from the upper left, its inner one from the lower right
void Bezel(Canvas& c, float cx, float cy, float r)
{
    auto slope = [=](float turn) { return [=](float x, float y) {
        const float l = 0.5f + 0.5f * std::cos(std::atan2(y - cy, x - cx) - turn);
        return Mix(Hex(0x4c4d4e), Hex(0xd9d8d2), l * l);
    }; };
    c.Ring(cx, cy, r + 0.3f, 1, [](float, float) { return Hex(0x0b0b0b); });
    c.Ring(cx, cy, r - 1.0f, 1.9f, slope(-125 * kPi / 180));
    c.Ring(cx, cy, r - 2.5f, 1.2f, slope(55 * kPi / 180));
    c.Ring(cx, cy, r - 3.4f, 0.8f, [](float, float) { return Hex(0x050505); });
}

void Face(Canvas& c, int style, int mx, float red, bool miles)
{
    const Style& st = kStyles[style];
    const int step = mx > 10 ? 2 : 1;
    auto angle = [&](float v) { return st.a0 + st.sweep * v / float(mx); };
    if (style == 0)
    {
        c.Band(30, 54.5f, st.a0 - 7, st.a0 + st.sweep + 7, Col{ kDark.r, kDark.g, kDark.b, 0.62f });
        Bar(c, 0, mx, red, false);
        for (int i = 0; i <= mx; i += step)
            Numeral(c, i, At(38.5f, angle(float(i))), mx >= 10 ? 5.8f : 6.2f, float(i) >= red ? Hex(0xec5a50) : kLilac);
        Unit(c, miles, 21, 42, 0.72f, kLilac);
    }
    else if (style == 1)
    {
        c.Shape(-84, -84, 84, 6, [](float x, float y) { return y < 0 ? std::hypot(x, y) - 84 : std::max(std::fabs(x) - 84, y - 6); }, Hex(0x0c0b0a, 0.66f));
        Bar(c, 1, mx, red, false);
        for (int i = 0; i <= mx; i += step)
        {
            const V2 p = At(77.3f, angle(float(i)));
            EngraveText(c, std::to_string(i), p.x, p.y, 6.6f, 0.95f, 0.9f, float(i) >= red ? Hex(0xe8362a) : kCream);
        }
        for (int i = 0; i < 3; i++) // the speed's bars at rest
            Crystal(c, 0x7F, 35 - 21.0f - float(i) * 24.4f, -32, 21, 28, 3.5f, Hex(0xf2a13a, 0.07f));
        EngraveText(c, miles ? "MPH" : "KM/H", 47.5f, -6.4f, 4.8f, 0.75f, 0.9f, kAmber);
    }
    else if (style == 2)
    {
        constexpr float R = 62;
        c.Disc(0, 0, R - 2, Hex(0x161615, 0.96f));
        if (red < float(mx))
            c.Band(54.2f, 57, angle(red), angle(float(mx)), kRed);
        Ticks(c, 53.6f, st, mx, mx > 10 ? 2 : 5, 8, 4, 4, 1.5f, 0.6f, kCream);
        for (int i = 0; i <= mx; i += step)
        {
            const V2 p = At(38, angle(float(i)));
            EngraveText(c, std::to_string(i), p.x, p.y, mx >= 10 ? 8.4f : 10, mx >= 10 ? 1.15f : 1.35f, 0.9f, kCream);
        }
        EngraveText(c, "RPM", 0, -20.5f, 4, 0.6f, 1, kCream);
        EngraveText(c, "X1000", 0, -14.4f, 3, 0.45f, 0.8f, Hex(0xe9e1cb, 0.75f));
        c.Box(-19, 17.6f, 19, 34.4f, 0.8f, [](float, float) { return Hex(0x050505); });
        for (int i = -1; i <= 1; i++) // the counter's drums, dark where they turn away
            c.Box(float(i) * 12 - 5.7f, 18.4f, float(i) * 12 + 5.7f, 33.6f, 0, [](float, float y) { const float v = (y - 26) / 7.6f; return Mix(Hex(0x34332f), Hex(0x0b0b0a), v * v); });
        EngraveText(c, miles ? "MPH" : "KM/H", 0, 40.5f, 4, 0.6f, 1, kCream);
        Bezel(c, 0, 0, R);
        c.Disc(-73, 45, 14.5f, Hex(0x161615, 0.96f));
        Bezel(c, -73, 45, 16);
    }
    if (style == 3)
    {
        c.Disc(0, 0, 37, Col{ kDark.r, kDark.g, kDark.b, 0.66f });
        Bar(c, 3, mx, red, false);
        Unit(c, miles, -54, 30, 0.76f, kLilac);
    }
}

// The moving parts. Needle: along x from (4, 6), 0 at its tail; hub round (104, 11); lamp round (128, 11); the numerals
// 0-9 R N in 17 x 22 cells from (0, 24), each 12 x 16 and two units in.
constexpr float kSpriteW = 208, kSpriteH = 46;
void Sprites(Canvas& c, int style)
{
    if (style == 2)
    {
        const float len = 67, w0 = 1.7f, w1 = 0.45f;
        c.Shape(4, 0, len + 4, 12, [=](float x, float y) { return std::max(std::max(4 - x, x - 4 - len), std::fabs(y - 6) - (w0 + (w1 - w0) * (x - 4) / len)); }, kCream);
        c.Disc(104, 11, 7.5f, Hex(0x0a0a0a));
        c.Ring(104, 11, 7.1f, 0.8f, [](float x, float y) { return Mix(Hex(0x1c1c1b), Hex(0x77756f), 0.5f - ((x - 104) * 0.57f + (y - 11) * 0.82f) / 14.2f); });
    }
    if (style == 3) // (its needle is the mark at the line's end)
        c.Box(4, 5, 14, 7, 0, [](float, float) { return Hex(0xfafafc); });
    c.Disc(128, 11, 3.2f, Hex(0xff2a22));
    static const char kChars[] = "0123456789RN";
    for (int i = 0; i < 12; i++)
    {
        const float x = float(i) * 17 + 2, y = 26;
        if (style == 0 || style == 3)
            Edged(c, Letter(hal::kLetterRace, kChars[i]), x - 1, y - 1, 1, 1, Hex(0xffffff));
        else if (style == 1)
            Crystal(c, Bars(kChars[i]), x, y, 12, 16, 2, Hex(0xffffff));
        else
            Engrave(c, kChars[i], x + 1.2f, y, 9.6f, 16, 2, Hex(0xffffff));
    }
}
}

namespace hal
{
std::shared_ptr<const GsTexture> DialTexture(uint64_t tex0)
{
    if ((tex0 & 7) == kFlameWhat) // (an exhaust flame's)
        return FlameTexture(tex0);
    const uint32_t lo = uint32_t(tex0), what = lo & 7, style = (lo >> 3) & 3, scale = (lo >> 5) & 15, red50 = uint32_t(tex0 >> 37) & 0x3FFF;
    if (what == kDialName)
        return CoopNameTexture(red50);
    const bool miles = lo >> 9 & 1;
    static const std::shared_ptr<const GsTexture> none = [] { // (nothing, until a picture is made)
        auto t = std::make_shared<GsTexture>();
        t->w = t->h = 4;
        t->pixels.assign(16, 0);
        HashTexture(*t);
        return t;
    }();
    if (scale > 8 || what > kDialSprites)
        return none;
    static std::mutex mu;
    static std::map<uint64_t, std::shared_ptr<const GsTexture>> made;
    std::lock_guard lock(mu);
    const auto it = made.find(tex0);
    if (it != made.end())
        return it->second ? it->second : none;
    // Made on a thread of its own (a face takes over 100 ms, and this one draws the race); nothing shows until then
    made[tex0] = nullptr;
    std::thread([=] {
        hal::BackgroundThread();
        const auto t0 = std::chrono::steady_clock::now();
        const float s = gt4_dial_px();
        std::shared_ptr<GsTexture> t;
        if (what == kDialSprites)
        {
            Canvas c(0, 0, kSpriteW, kSpriteH, s);
            Sprites(c, int(style));
            t = c.Texture(Hex(0xffffff));
        }
        else
        {
            const Style& st = kStyles[style];
            Canvas c(st.x0, st.y0, st.x1, st.y1, s);
            const float red = red50 ? float(red50) / 20 : 99.0f;
            if (what == kDialFace)
                Face(c, int(style), kMax[scale], red, miles);
            else
                Bar(c, int(style), kMax[scale], red, true);
            t = c.Texture(what == kDialFace ? kInk : style == 1 ? kAmber : kBlue);
        }
        Log("race gauge: picture %u of %s made, %.0f ms", what, kNames[style],
            std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
        std::lock_guard done(mu);
        made[tex0] = t;
    }).detach();
    return none;
}
}

// gt4.ini race_gauge (GT4_RACE_GAUGE over it): 0 the game's own readout, 1 Open arc, 2 Sweep, 3 Heritage, 4 Gear ring
extern "C" int GT4_GAME_ABI gt4_dial_style(void)
{
    static const int forced = [] {
        const char* e = getenv("GT4_RACE_GAUGE");
        return e ? int(ParseRaceGauge(e)) : -1;
    }();
    return forced >= 0 ? forced : int(GetSettings().raceGauge);
}
