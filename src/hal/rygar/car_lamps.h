#pragma once
// Which shapes of a car's model are its lamps as they shine. GT4 draws a car's lamps in two ways, out and lit: its program asks whether
// the lights are on (7) and whether it brakes (0) and draws one or the other, with pictures of their own. In the same ways are the
// glass before them, the paint's shine and lamps that are out in both: what shines is what has a picture the dark way does not have.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <set>
#include <span>
#include <utility>
#include <vector>

#include "hal/rygar/roofs.h"

namespace hal::rygar
{
inline constexpr uint32_t kAskBrakes = 0, kAskLights = 7; // what the program asks for (its step 6)

// d: the model's file, or with inGame the game's memory; program: where in it a model's draws are; shapeAt: where the shape with a number is, 0: nowhere
// Some cars have their body or a stripe along it in there too: a lamp is in one half of the car, not long and not large. Nor is it on
// the ground: GT4 lays a picture of the headlights' light before a car (the '95 Miata's are small enough for lamps)
// Of each shape that has such pictures their numbers in the model's set
using LitShapeMap = std::map<uint32_t, std::set<uint32_t>>;
template <class ShapeAt> LitShapeMap LitShapes(std::span<const uint8_t> d, size_t program, ShapeAt&& shapeAt, bool inGame = false)
{
    using Texture = std::pair<uint32_t, uint32_t>; // its set and its number in it
    LitShapeMap lit;
    const std::map<size_t, mods::Step> steps = mods::ReadProgram(d, program);
    const auto next = [&](const mods::Step& s, std::vector<size_t>& to) {
        to.insert(to.end(), s.to.begin(), s.to.end());
        if (s.op != 0 && s.op != 8 && s.op != 9)
            to.push_back(s.end);
    };
    std::map<size_t, uint32_t> sets; // the texture set each step is come to with
    for (std::vector<std::pair<size_t, uint32_t>> todo{ { program, ~0u } }; !todo.empty();)
    {
        auto [at, set] = todo.back();
        todo.pop_back();
        const auto it = steps.find(at);
        if (it == steps.end() || !sets.emplace(at, set).second)
            continue;
        if (it->second.op == 0x2B || it->second.op == 0x2C)
            set = it->second.value;
        std::vector<size_t> to;
        next(it->second, to);
        for (const size_t t : to)
            todo.push_back({ t, set });
    }
    const auto textures = [&](size_t at, auto&& each) { // of the shape drawn there, but for what has no place on a picture (the paint's shine)
        const uint32_t shape = shapeAt(steps.at(at).value);
        if (shape)
            roofs::ShapePackets(d, shape, [&](const roofs::Packet& p) { if (p.uv && !p.v.empty()) each(Texture{ sets[at], p.texture & 0x1FF }); }, inGame);
    };
    for (const auto& [at, s] : steps)
    {
        if (s.op != 6 || (s.value != kAskBrakes && s.value != kAskLights) || s.to.size() < 2)
            continue;
        std::vector<std::set<size_t>> way(s.to.size());
        for (size_t w = 0; w < way.size(); w++)
            for (std::vector<size_t> todo{ s.to[w] }; !todo.empty();)
            {
                const size_t p = todo.back();
                todo.pop_back();
                if (const auto it = steps.find(p); it != steps.end() && way[w].insert(p).second)
                    next(it->second, todo);
            }
        const auto draws = [&](size_t w, size_t but, auto&& each) {
            for (const size_t p : way[w])
                if (!way[but].count(p) && (steps.at(p).op == 4 || steps.at(p).op == 5))
                    each(p);
        };
        for (size_t w = 1; w < way.size(); w++)
        {
            std::set<Texture> dark;
            draws(0, w, [&](size_t p) { textures(p, [&](const Texture& t) { dark.insert(t); }); });
            draws(w, 0, [&](size_t p) { textures(p, [&](const Texture& t) { if (!dark.count(t)) lit[steps.at(p).value].insert(t.second); }); });
        }
    }
    for (auto shape = lit.begin(); shape != lit.end();)
    {
        struct Size { float low = 1e9f, high = -1e9f, area = 0, top = 0; };
        std::map<uint32_t, Size> sizes;
        roofs::ShapePackets(d, shapeAt(shape->first), [&](const roofs::Packet& p) {
            Size& s = sizes[p.texture & 0x1FF];
            size_t from = 0;
            for (const size_t n : p.strips)
            {
                for (size_t i = from; i + 2 < std::min(from + n, p.v.size()); i++)
                {
                    const roofs::Point &a = p.v[i], &b = p.v[i + 1], &c = p.v[i + 2];
                    const float ux = b.x - a.x, uy = b.y - a.y, uz = b.z - a.z, vx = c.x - a.x, vy = c.y - a.y, vz = c.z - a.z;
                    const float nx = uy * vz - uz * vy, ny = uz * vx - ux * vz, nz = ux * vy - uy * vx;
                    s.area += std::sqrt(nx * nx + ny * ny + nz * nz) / 2;
                    s.low = std::min({ s.low, a.z, b.z, c.z }), s.high = std::max({ s.high, a.z, b.z, c.z });
                    s.top = std::max({ s.top, std::fabs(a.y), std::fabs(b.y), std::fabs(c.y) });
                }
                from += n;
            }
        }, inGame);
        std::erase_if(shape->second, [&](uint32_t t) { const Size& s = sizes[t]; return !(s.area > 0 && s.top > .15f && s.area < 1.1f && s.high - s.low < 1.3f && (s.low > -.7f || s.high < .7f)); });
        shape = shape->second.empty() ? lit.erase(shape) : std::next(shape);
    }
    return lit;
}
}
