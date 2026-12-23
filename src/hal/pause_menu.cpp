// The race pause menu's Camera Settings: menu/common/pause.strb, the game's own pause movie, made over at start-up
// from the disc's (or a mod's): a fourth button under Screen Setting, and a page of the Ultracam's settings drawn with
// the movie's own slider. The sliders call CAMTEXT and CAMSTEP, which RacePause__callFunction hands to
// gt4_cam_text / gt4_cam_step (chase_camera.cpp).
//
// The movie is a memory image: every pointer in it is a file offset, made absolute once loaded by a walk over its
// records (func_00473CC0). So records may sit anywhere, and a table may move to the end of the file, but no record
// may be reached twice (two sprites sharing a tracks array): its pointers would be moved twice.
//
// Layout (docs/STROBE-FORMAT.md): header, 18 (offset, count) tables at 0x30: 0 sprites (36 bytes: tracks, frame actions,
// labels, -, frames), 6 text fields (52), 14 buttons (20), 15 scripts (8: code, size). A track (40) places a shape,
// sprite, text or button from frame to frame, with keys (36: angle, skew, scale x, y, x, y, colour, -, -).
#include "pause_menu.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstring>
#include <string>
#include <vector>

#include "host/log.h"

namespace
{
const char* const kRows[] = { "In view cycle", "Orbit point", "Field of view", "Keep car size", "Distance", "Height", "Tilt",
                              "Orbit swing", "Orbit lag", "Look ahead", "Speed FOV", "Speed pull-back", "Camera shake" };
constexpr int kRowCount = int(sizeof kRows / sizeof kRows[0]);

using Bytes = std::vector<uint8_t>;
using Track = std::array<uint8_t, 40>;
using Key = std::array<uint8_t, 36>;

struct Movie
{
    Bytes d;
    uint32_t U32(size_t o) const { uint32_t v; memcpy(&v, &d[o], 4); return v; }
    int16_t S16(size_t o) const { int16_t v; memcpy(&v, &d[o], 2); return v; }
    void Put32(size_t o, uint32_t v) { memcpy(&d[o], &v, 4); }
    uint32_t Base(int i) const { return U32(0x30 + 8 * i); }
    uint32_t Count(int i) const { return U32(0x34 + 8 * i); }
    uint32_t Append(const void* p, size_t n, size_t align = 4)
    {
        while (d.size() % align)
            d.push_back(0);
        const uint32_t o = uint32_t(d.size());
        d.insert(d.end(), static_cast<const uint8_t*>(p), static_cast<const uint8_t*>(p) + n);
        return o;
    }
    uint32_t Append(const Bytes& b) { return Append(b.data(), b.size()); }
    std::pair<uint32_t, uint32_t> String(const std::string& s) { return { Append(s.c_str(), s.size() + 1, 1), uint32_t(s.size() + 1) }; }
};

template <class T> void Set(uint8_t* p, T v) { memcpy(p, &v, sizeof v); }
template <class T> T Get(const uint8_t* p) { T v; memcpy(&v, p, sizeof v); return v; }

// ---- scripts (Flash's AVM1, as the movie's interpreter reads them)
struct Code
{
    Bytes b;
    Code& Op(uint8_t o) { b.push_back(o); return *this; }
    Code& Raw(const Bytes& x) { b.insert(b.end(), x.begin(), x.end()); return *this; }
};
enum : uint8_t { kEnd = 0, kStop = 7, kNot = 0x12, kPop = 0x17, kGetVariable = 0x1C, kGetProperty = 0x22, kCallFunction = 0x3D,
                 kSetMember = 0x4F, kCallMethod = 0x52 };
struct Item
{
    char type; // s string, i int, d double, c constant
    std::string s;
    int i;
};
Bytes Push(std::initializer_list<Item> items)
{
    Bytes p;
    for (const Item& it : items)
    {
        if (it.type == 's')
            p.push_back(0), p.insert(p.end(), it.s.begin(), it.s.end()), p.push_back(0);
        else if (it.type == 'i')
            p.push_back(7), p.resize(p.size() + 4), Set<int32_t>(&p[p.size() - 4], it.i);
        else if (it.type == 'd') // (its halves swapped)
        {
            const double v = it.i;
            uint8_t x[8];
            memcpy(x, &v, 8);
            p.push_back(6), p.insert(p.end(), x + 4, x + 8), p.insert(p.end(), x, x + 4);
        }
        else
            p.push_back(8), p.push_back(uint8_t(it.i));
    }
    Bytes o = { 0x96, uint8_t(p.size()), uint8_t(p.size() >> 8) };
    o.insert(o.end(), p.begin(), p.end());
    return o;
}
Bytes Pool(const std::vector<std::string>& names)
{
    Bytes p = { uint8_t(names.size()), uint8_t(names.size() >> 8) };
    for (const std::string& n : names)
        p.insert(p.end(), n.begin(), n.end()), p.push_back(0);
    Bytes o = { 0x88, uint8_t(p.size()), uint8_t(p.size() >> 8) };
    o.insert(o.end(), p.begin(), p.end());
    return o;
}
Bytes Function(const std::string& name, const Bytes& body)
{
    Bytes p(name.begin(), name.end());
    p.push_back(0);
    p.insert(p.end(), { 0, 0, uint8_t(body.size()), uint8_t(body.size() >> 8) });
    Bytes o = { 0x9B, uint8_t(p.size()), uint8_t(p.size() >> 8) };
    o.insert(o.end(), p.begin(), p.end());
    o.insert(o.end(), body.begin(), body.end());
    return o;
}
Bytes Branch(uint8_t op, int16_t off) { return { op, 2, 0, uint8_t(off), uint8_t(uint16_t(off) >> 8) }; }

// the slider's frame-0 script: settext() shows CAMTEXT(name); inc() and dec() step with CAMSTEP(dir, name)
Bytes SliderScript()
{
    enum { cText, cCamText, cCamStep, cRa, cLa, cPlay, cSetText, cCursor, cDisable, cPlaySound, cEmpty };
    const Bytes name = Code().Raw(Push({ { 'c', "", cEmpty }, { 'i', "", 13 } })).Op(kGetProperty).b; // this._name
    const Bytes settext = Code()
                              .Raw(Push({ { 'c', "", cText } }))
                              .Op(kGetVariable)
                              .Raw(Push({ { 'c', "", cText } }))
                              .Raw(name)
                              .Raw(Push({ { 'i', "", 1 }, { 'c', "", cCamText } }))
                              .Op(kCallFunction)
                              .Op(kSetMember)
                              .b;
    const auto step = [&](int dir, int arrow) {
        const Bytes ok = Code()
                             .Raw(Push({ { 'd', "", 0 }, { 'c', "", arrow } }))
                             .Op(kGetVariable)
                             .Raw(Push({ { 'c', "", cPlay } }))
                             .Op(kCallMethod)
                             .Op(kPop)
                             .Raw(Push({ { 'd', "", 0 }, { 'c', "", cSetText } }))
                             .Op(kCallFunction)
                             .Op(kPop)
                             .Raw(Push({ { 'c', "", cCursor }, { 'i', "", 1 }, { 'c', "", cPlaySound } }))
                             .Op(kCallFunction)
                             .Op(kPop)
                             .b;
        const Bytes bad = Code().Raw(Push({ { 'c', "", cDisable }, { 'i', "", 1 }, { 'c', "", cPlaySound } })).Op(kCallFunction).Op(kPop).b;
        const Bytes okJump = Code().Raw(ok).Raw(Branch(0x99, int16_t(bad.size()))).b;
        return Code()
            .Raw(Push({ { 'i', "", dir } }))
            .Raw(name)
            .Raw(Push({ { 'i', "", 2 }, { 'c', "", cCamStep } }))
            .Op(kCallFunction)
            .Op(kNot)
            .Raw(Branch(0x9D, int16_t(okJump.size())))
            .Raw(okJump)
            .Raw(bad)
            .b;
    };
    return Code()
        .Raw(Pool({ "text", "CAMTEXT", "CAMSTEP", "ra", "la", "play", "settext", "cursor", "disable", "play_sound", "" }))
        .Raw(Function("settext", settext))
        .Raw(Function("inc", step(1, cRa)))
        .Raw(Function("dec", step(-1, cLa)))
        .Raw(Push({ { 'd', "", 0 }, { 'c', "", cSetText } }))
        .Op(kCallFunction)
        .Op(kPop)
        .Op(kStop)
        .Op(kEnd)
        .b;
}

// the disc's movie, as these edits expect it (US 1.01's menu/common/pause.strb)
bool Expected(const Movie& m)
{
    const Bytes& d = m.d;
    if (d.size() < 0xC0 || memcmp(d.data(), "STRB", 4) || m.U32(8) != d.size())
        return false;
    const uint32_t want[18] = { 51, 21, 0, 0, 3, 0, 14, 33, 0, 3, 0, 0, 0, 27, 6, 53, 14, 0 };
    for (int i = 0; i < 18; i++)
        if (m.Count(i) != want[i])
            return false;
    for (int i = 0; i < 18; i++)
        if (m.Base(i) > d.size())
            return false;
    const uint8_t* root = &d[m.Base(0)];
    return Get<uint32_t>(root + 4) == 37 && Get<uint32_t>(root + 0x14) == 6 && Get<uint32_t>(root + 0x20) == 99 &&
           Get<uint32_t>(root) + 37 * 40 <= d.size();
}
}

namespace
{
bool g_pauseCameraMenu = false;
}

bool hal::PauseCameraMenuReady() { return g_pauseCameraMenu; }

std::vector<uint8_t> hal::PauseCameraMenu(std::vector<uint8_t> disc)
{
    Movie m{ std::move(disc) };
    if (!Expected(m))
    {
        Log("pause menu: menu/common/pause.strb is not the one expected: no Camera Settings page");
        return {};
    }
    // room for the new records: each grown table moves to the end of the file
    const int kSize[16] = { 36, 24, 0, 0, 0, 0, 52, 0, 0, 0, 0, 0, 0, 0, 20, 8 };
    const std::pair<int, int> grow[] = { { 0, 8 }, { 1, 2 }, { 6, 2 + kRowCount }, { 14, 1 }, { 15, 2 } };
    int orig[16] = {}, used[16] = {};
    for (const auto& [i, n] : grow)
    {
        orig[i] = int(m.Count(i));
        Bytes t(m.d.begin() + m.Base(i), m.d.begin() + m.Base(i) + size_t(kSize[i]) * orig[i]);
        t.resize(t.size() + size_t(kSize[i]) * n);
        const uint32_t at = m.Append(t);
        m.Put32(0x30 + 8 * i, at), m.Put32(0x34 + 8 * i, uint32_t(orig[i] + n));
    }
    const auto record = [&](int i, int k) { return &m.d[m.Base(i) + size_t(kSize[i]) * k]; };
    const auto add = [&](int i, const uint8_t* r) {
        const int k = orig[i] + used[i]++;
        memcpy(record(i, k), r, kSize[i]);
        return k;
    };
    const auto script = [&](const Bytes& code) {
        uint8_t r[8];
        Set<uint32_t>(r, m.Append(code)), Set<uint32_t>(r + 4, uint32_t(code.size()));
        return add(15, r);
    };
    const int aSlider = script(SliderScript());
    const int aGoto = script(Code()
                                 .Raw(Push({ { 's', "camera_setting" }, { 'i', "", 1 }, { 's', "_root" } }))
                                 .Op(kGetVariable)
                                 .Raw(Push({ { 's', "gotoAndPlay" } }))
                                 .Op(kCallMethod)
                                 .Op(kPop)
                                 .Op(kStop)
                                 .Op(kEnd)
                                 .b);
    constexpr int aPage = 12; // Screen Setting's first frame: getsel, NavigateVertical, sel = 0, stop
    // texts: the button's, the page's title, a label a row
    const auto text = [&](int from, const std::string& s, const float* rect) {
        uint8_t r[52];
        memcpy(r, record(6, from), 52);
        const auto [at, n] = m.String(s);
        Set<uint32_t>(r + 0x24, at), Set<uint32_t>(r + 0x2C, at), Set<uint32_t>(r + 0x30, n);
        if (rect)
            memcpy(r, rect, 16);
        return add(6, r);
    };
    const int tButton = text(1, "Ultracam", nullptr), tTitle = text(7, "Ultracam", nullptr);
    int tRows[kRowCount];
    const float labelRect[4] = { 0, -2, 150, 18.25f };
    for (int i = 0; i < kRowCount; i++)
        tRows[i] = text(10, kRows[i], labelRect);

    // sprites: the button's, cloned from Screen Setting's with the new text, and the slider with its own script
    const auto tracksOf = [&](int sprite) {
        const uint8_t* s = record(0, sprite);
        std::vector<Track> t(Get<uint32_t>(s + 4));
        for (size_t k = 0; k < t.size(); k++)
            memcpy(t[k].data(), &m.d[Get<uint32_t>(s) + 40 * k], 40);
        return t;
    };
    const int from[8] = { 2, 5, 6, 7, 28, 29, 30, 25 };
    int id[64] = {};
    for (int k = 0; k < 8; k++)
        id[from[k]] = orig[0] + k;
    const int bNew = orig[14];
    const auto clone = [&](int sprite, std::initializer_list<std::array<int, 3>> swaps, std::vector<uint32_t> actions, bool keepActions) {
        uint8_t r[36];
        memcpy(r, record(0, sprite), 36);
        std::vector<Track> t = tracksOf(sprite);
        for (Track& tr : t)
            for (const auto& [type, was, now] : swaps)
                if (Get<int16_t>(tr.data()) == type && Get<int16_t>(tr.data() + 6) == was)
                    Set<int16_t>(tr.data() + 6, int16_t(now));
        Bytes all(t.size() * 40);
        for (size_t k = 0; k < t.size(); k++)
            memcpy(&all[40 * k], t[k].data(), 40);
        Set<uint32_t>(r, m.Append(all)); // (its own tracks array: a shared one would be moved twice)
        if (!keepActions)
        {
            Bytes fa(actions.size() * 4);
            memcpy(fa.data(), actions.data(), fa.size());
            Set<uint32_t>(r + 8, m.Append(fa)), Set<uint32_t>(r + 12, uint32_t(actions.size()));
        }
        add(0, r);
    };
    clone(2, { { 5, 1, tButton } }, {}, true);
    clone(5, { { 5, 1, tButton } }, {}, true);
    clone(6, { { 2, 5, id[5] } }, {}, true);
    clone(7, { { 6, 0, bNew }, { 2, 6, id[6] } }, { (22u << 16) | 0, (uint32_t(aGoto) << 16) | 14 }, false);
    clone(28, { { 5, 1, tButton } }, {}, true);
    clone(29, { { 2, 2, id[2] } }, {}, true);
    clone(30, { { 5, 1, tButton } }, {}, true);
    clone(25, {}, { (uint32_t(aSlider) << 16) | 0 }, false);
    {
        uint8_t b[20];
        memcpy(b, record(14, 0), 20);
        Set<int16_t>(b, int16_t(id[28])), Set<int16_t>(b + 2, int16_t(id[29])), Set<int16_t>(b + 4, int16_t(id[30])), Set<int16_t>(b + 6, 31);
        add(14, b);
    }

    // the root timeline
    uint8_t root[36];
    memcpy(root, record(0, 0), 36);
    std::vector<Track> tr = tracksOf(0);
    const auto keys = [&](const Track& t) {
        std::vector<Key> k(Get<uint32_t>(t.data() + 0x1C));
        for (size_t j = 0; j < k.size(); j++)
            memcpy(k[j].data(), &m.d[Get<uint32_t>(t.data() + 0x18) + 36 * j], 36);
        return k;
    };
    const auto setKeys = [&](Track& t, const std::vector<Key>& k) {
        Bytes all(k.size() * 36);
        for (size_t j = 0; j < k.size(); j++)
            memcpy(&all[36 * j], k[j].data(), 36);
        Set<uint32_t>(t.data() + 0x18, m.Append(all)), Set<uint32_t>(t.data() + 0x1C, uint32_t(k.size()));
    };
    const auto key = [](float x, float y, float sx = 1, float sy = 1) {
        Key k = {};
        const float f[6] = { 0, 0, sx, sy, x, y };
        memcpy(k.data(), f, 24);
        k[0x18] = k[0x19] = k[0x1A] = k[0x1B] = 0x80;
        return k;
    };
    const auto make = [&](int type, int start, int end, int index, int depth, const std::vector<Key>& k, const char* name = nullptr,
                          const uint8_t* events = nullptr) {
        Track t = {};
        Set<int16_t>(&t[0], int16_t(type)), Set<int16_t>(&t[2], int16_t(start)), Set<int16_t>(&t[4], int16_t(end));
        Set<int16_t>(&t[6], int16_t(index)), Set<uint16_t>(&t[8], uint16_t(depth));
        setKeys(t, k);
        if (name)
        {
            const auto [at, n] = m.String(name);
            Set<uint32_t>(&t[0x20], at), Set<uint32_t>(&t[0x24], n);
        }
        if (events)
            memcpy(&t[0x0C], events, 12);
        return t;
    };
    const auto atY = [](std::vector<Key> k, float y) {
        for (Key& e : k)
            Set<float>(e.data() + 0x14, y);
        return k;
    };
    std::vector<Track> added;
    // MENU_NORMAL (frames 3..19): the button under Screen Setting, the body 30 taller (shape 14)
    added.push_back(make(2, 4, 19, id[7], 16, atY(keys(tr[7]), 288.2f)));
    Set<int16_t>(tr[3].data() + 6, 14);
    // MENU_RETRY (19..35): under Screen Setting, the body stretched from 134 to 164
    added.push_back(make(2, 20, 35, id[7], 16, atY(keys(tr[12]), 318.2f)));
    {
        std::vector<Key> k = keys(tr[10]);
        for (Key& e : k)
            Set<float>(e.data() + 0xC, 164.0f / 134.0f);
        setKeys(tr[10], k);
    }
    for (int c : { 4, 5 }) // the bottom corners (a key a frame from frame 3)
    {
        std::vector<Key> k = keys(tr[c]);
        for (int f = 3; f < 35 && f - 3 < int(k.size()); f++)
            Set<float>(k[f - 3].data() + 0x14, f < 19 ? 308.0f : 338.0f);
        setKeys(tr[c], k);
    }
    // CAMERA_SETTING (99..116): the panel, the title, a label and a slider a row, OK
    constexpr int p0 = 99, p1 = 116;
    constexpr float x0 = 140, w = 360, top = 40, step = 26;
    const float okY = top + 48 + step * (kRowCount - 1) + 34, bottom = okY + 22;
    std::vector<Track> page;
    // A panel shape made over to another size: its outline's far points moved out, not stretched, so its cut corners
    // stay 4 wide for the corner pieces (1, 2, 4, 5: 4 by 4 shaded quarters). Shape: bounds, groups (8: items' array, n)
    // -> (12: style, items, n) -> items (20: style, start x, y, points, n) -> points (20: 0, control x, y, x, y).
    const auto resized = [&](int from, float w0, float h0, float w1, float h1) {
        uint8_t sh[24];
        memcpy(sh, record(1, from), 24);
        const auto mx = [&](float x) { return x > w0 / 2 ? x + (w1 - w0) : x; };
        const auto my = [&](float y) { return y > h0 / 2 ? y + (h1 - h0) : y; };
        Set<float>(sh + 8, mx(Get<float>(sh + 8))), Set<float>(sh + 12, my(Get<float>(sh + 12)));
        Bytes groups(size_t(Get<uint32_t>(sh + 0x14)) * 8);
        memcpy(groups.data(), &m.d[Get<uint32_t>(sh + 0x10)], groups.size());
        for (size_t g = 0; g < groups.size(); g += 8)
        {
            Bytes subs(size_t(Get<uint32_t>(&groups[g + 4])) * 12);
            memcpy(subs.data(), &m.d[Get<uint32_t>(&groups[g])], subs.size());
            for (size_t u = 0; u < subs.size(); u += 12)
            {
                Bytes items(size_t(Get<uint32_t>(&subs[u + 8])) * 20);
                memcpy(items.data(), &m.d[Get<uint32_t>(&subs[u + 4])], items.size());
                for (size_t i = 0; i < items.size(); i += 20)
                {
                    Set<float>(&items[i + 4], mx(Get<float>(&items[i + 4]))), Set<float>(&items[i + 8], my(Get<float>(&items[i + 8])));
                    Bytes pts(size_t(Get<uint32_t>(&items[i + 16])) * 20);
                    memcpy(pts.data(), &m.d[Get<uint32_t>(&items[i + 12])], pts.size());
                    for (size_t q = 0; q < pts.size(); q += 20)
                        for (int c = 4; c < 20; c += 8)
                            Set<float>(&pts[q + c], mx(Get<float>(&pts[q + c]))), Set<float>(&pts[q + c + 4], my(Get<float>(&pts[q + c + 4])));
                    Set<uint32_t>(&items[i + 12], m.Append(pts));
                }
                Set<uint32_t>(&subs[u + 4], m.Append(items));
            }
            Set<uint32_t>(&groups[g], m.Append(subs));
        }
        Set<uint32_t>(sh + 0x10, m.Append(groups));
        return add(1, sh);
    };
    const int bar = resized(0, 192, 20, w, 20), body = resized(14, 192, 134, w, bottom - top - 20);
    const auto like = [&](int track, Key k) { // with the colour the menu's own piece ends on (the corners: a dark shade)
        memcpy(&k[0x18], &keys(tr[track]).back()[0x18], 4);
        return std::vector<Key>{ k };
    };
    page.push_back(make(0, p0, p1, bar, 41, like(0, key(x0, top)))); // the title bar and its corners
    page.push_back(make(0, p0, p1, 1, 42, like(1, key(x0 + w - 4, top))));
    page.push_back(make(0, p0, p1, 2, 43, like(2, key(x0, top))));
    page.push_back(make(0, p0, p1, body, 44, like(25, key(x0, top + 20)))); // the body
    page.push_back(make(0, p0, p1, 4, 45, like(4, key(x0, bottom))));
    page.push_back(make(0, p0, p1, 5, 46, like(5, key(x0 + w - 4, bottom))));
    page.push_back(make(5, p0, p1, tTitle, 47, atY({ keys(tr[26])[0] }, top + 5)));
    { // OK under the sliders (the cursor goes down a column)
        Key ok = keys(tr[27])[0];
        Set<float>(ok.data() + 0x10, x0 + w - 100), Set<float>(ok.data() + 0x14, okY);
        page.push_back(make(2, p0 + 1, p1, 23, 48, { ok }));
    }
    const uint8_t* keyEvents = tr[30].data() + 0x0C; // BRIGHTNESS's keyDown handler: the page's left and right
    const Key slider = keys(tr[28])[0], label = keys(tr[29])[0];
    for (int i = 0; i < kRowCount; i++)
    {
        const float y = top + 48 + step * i;
        Key l = label, s = slider;
        Set<float>(l.data() + 0x10, x0 + 10), Set<float>(l.data() + 0x14, y - 9);
        Set<float>(s.data() + 0x10, x0 + w - 100), Set<float>(s.data() + 0x14, y);
        const int depth = 50 + 2 * (kRowCount - 1 - i); // (the first row on top: the cursor starts there)
        page.push_back(make(5, p0 + 1, p1, tRows[i], depth, { l }));
        const std::string name = i == 0 ? "DEFAULT" : "CAM" + std::to_string(i); // (DEFAULT: where the cursor starts, as CONTINUE's)
        page.push_back(make(2, p0 + 1, p1, id[25], depth + 1, { s }, name.c_str(), i == 0 ? keyEvents : nullptr));
    }
    tr.insert(tr.end(), added.begin(), added.end());
    tr.insert(tr.end(), page.begin(), page.end());
    std::stable_sort(tr.begin(), tr.end(), [](const Track& a, const Track& b) { return Get<int16_t>(&a[2]) < Get<int16_t>(&b[2]); });
    {
        Bytes all(tr.size() * 40);
        for (size_t k = 0; k < tr.size(); k++)
            memcpy(&all[40 * k], tr[k].data(), 40);
        Set<uint32_t>(root, m.Append(all)), Set<uint32_t>(root + 4, uint32_t(tr.size()));
    }
    { // frame actions: the page's first frame as Screen Setting's, then stops
        std::vector<uint32_t> fa(Get<uint32_t>(root + 12));
        memcpy(fa.data(), &m.d[Get<uint32_t>(root + 8)], fa.size() * 4);
        fa.push_back((uint32_t(aPage) << 16) | (p0 + 1)), fa.push_back((13u << 16) | (p0 + 4)), fa.push_back((14u << 16) | (p1 - 1));
        Bytes all(fa.size() * 4);
        memcpy(all.data(), fa.data(), all.size());
        Set<uint32_t>(root + 8, m.Append(all)), Set<uint32_t>(root + 12, uint32_t(fa.size()));
    }
    { // labels, sorted by their names in upper case
        std::vector<std::array<uint8_t, 12>> labels(Get<uint32_t>(root + 0x14));
        for (size_t k = 0; k < labels.size(); k++)
            memcpy(labels[k].data(), &m.d[Get<uint32_t>(root + 0x10) + 12 * k], 12);
        const auto [at, n] = m.String("CAMERA_SETTING");
        std::array<uint8_t, 12> l;
        Set<uint32_t>(&l[0], p0 + 1), Set<uint32_t>(&l[4], at), Set<uint32_t>(&l[8], n);
        labels.push_back(l);
        const auto nameOf = [&](const std::array<uint8_t, 12>& r) {
            std::string s(reinterpret_cast<const char*>(&m.d[Get<uint32_t>(&r[4])]), Get<uint32_t>(&r[8]) - 1);
            for (char& c : s)
                c = char(toupper(uint8_t(c)));
            return s;
        };
        std::sort(labels.begin(), labels.end(), [&](const auto& a, const auto& b) { return nameOf(a) < nameOf(b); });
        Bytes all(labels.size() * 12);
        for (size_t k = 0; k < labels.size(); k++)
            memcpy(&all[12 * k], labels[k].data(), 12);
        Set<uint32_t>(root + 0x10, m.Append(all)), Set<uint32_t>(root + 0x14, uint32_t(labels.size()));
    }
    Set<uint32_t>(root + 0x20, p1);
    memcpy(record(0, 0), root, 36);
    Set<uint16_t>(&m.d[0x20], p1); // the movie's frames
    while (m.d.size() % 4)
        m.d.push_back(0);
    m.Put32(8, uint32_t(m.d.size()));
    m.Put32(0x30 + 8 * 17, uint32_t(m.d.size()));
    g_pauseCameraMenu = true;
    Log("pause menu: Camera Settings added (%zu bytes)", m.d.size());
    return std::move(m.d);
}
