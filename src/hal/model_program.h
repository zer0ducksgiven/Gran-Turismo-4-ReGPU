#pragma once
// The small programs GT4's model sets ("MDLS") are drawn by (ModelSet2::_render, src/game/runtime/model_render.c), read as steps.
#include <cstdint>
#include <map>
#include <span>
#include <vector>

namespace mods
{
// How many bytes follow a step's number; -1: not known
inline int Operands(uint8_t op)
{
    switch (op)
    {
    case 2: case 4: case 0x0E: case 0x19: case 0x1F: case 0x29: case 0x2A: case 0x2F: case 0x2B: case 0x50: case 0x59: case 8: return 1;
    case 3: case 5: case 9: case 0x1C: case 0x20: case 0x2C: case 0x44: case 0x45: case 0x46: case 0x48: case 0x49: case 0x4A: case 0x4B: case 0x4C: case 0x51: case 0x5A: return 2;
    case 0x41: case 0x42: return 3;
    case 0x14: case 0x15: case 0x16: case 0x21: case 0x24: case 0x27: case 0x32: case 0x34: case 0x35: case 0x36: return 4;
    case 0x54: case 0x55: return 8;
    case 0x11: case 0x12: case 0x31: return 12;
    case 0x13: case 0x28: case 0x33: case 0x37: case 0x52: case 0x53: case 0x60: return 16; // (0x60: ours, a pop-up lamp: mod_car4.cpp kHinge)
    case 0x0F: case 0x10: return 64;
    case 0: case 1: case 0x0B: case 0x0C: case 0x0D: case 0x17: case 0x18: case 0x1A: case 0x1B: case 0x1D: case 0x1E: case 0x22: case 0x23: case 0x25: case 0x26:
    case 0x2D: case 0x2E: case 0x30: case 0x43: case 0x47: case 0x4E: case 0x4F: case 0x56: case 0x57: case 0x58: return 0;
    default: return op >= 0x38 && op <= 0x40 ? 0 : -1;
    }
}
struct Step
{
    uint8_t op;
    size_t at, end;
    std::vector<size_t> to; // where a switch or a jump goes
    uint32_t value = 0;     // a shape, a texture set, a callback
};
// a draw program's steps, by place; empty when one is not known
inline std::map<size_t, Step> ReadProgram(std::span<const uint8_t> d, size_t start)
{
    const auto half = [&](size_t at) { return at + 2 <= d.size() ? uint16_t(d[at] | d[at + 1] << 8) : uint16_t(0); };
    const auto byte = [&](size_t at) { return at < d.size() ? int8_t(d[at]) : int8_t(0); };
    std::map<size_t, Step> steps;
    std::vector<size_t> todo{ start };
    while (!todo.empty())
    {
        size_t p = todo.back();
        todo.pop_back();
        while (!steps.count(p))
        {
            if (p >= d.size())
                return {};
            Step s{ d[p], p, p + 1, {} };
            const auto jump = [&](size_t at, bool wide) { return at + (wide ? int16_t(half(at)) : byte(at)); };
            if (s.op == 6 || s.op == 0x4D || s.op == 7)
            {
                s.value = half(p + 1);
                size_t q = p + 1 + (s.op == 7 ? 16 : 2);
                if (q >= d.size()) return {};
                for (int n = d[q++]; n-- > 0; q += 2) s.to.push_back(jump(q, true));
                s.end = q;
                todo.insert(todo.end(), s.to.begin(), s.to.end());
            }
            else if (s.op == 0x0A)
            {
                if (p + 1 >= d.size()) return {};
                const size_t q = p + 2 + 12 * d[p + 1];
                s.to.push_back(jump(q, true)), s.end = q + 2;
                todo.push_back(s.to[0]);
            }
            else
            {
                const int n = Operands(s.op);
                if (n < 0) return {};
                s.end = p + 1 + size_t(n);
                if (s.end > d.size()) return {};
                s.value = n == 1 ? d[p + 1] : n == 2 ? half(p + 1) : 0;
                if (s.op == 8 || s.op == 9) s.to.push_back(jump(p + 1, s.op == 9));
            }
            const Step& kept = steps[p] = s;
            if (kept.op == 0) break;
            p = kept.op == 8 || kept.op == 9 ? kept.to[0] : kept.end;
        }
    }
    return steps;
}
}
