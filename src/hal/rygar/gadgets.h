#pragma once
// A course's movable objects (its file's "GDGT": cones, on some courses also posts and the START and FINISH banners of GT4's
// licence tests) with more from other courses, all from the player's own disc. After the mod's scripts/gt4_build/ce_stands.py.
// An object i is 160 bytes of properties, models 2i and 2i+1, shapes 2i and 2i+1 and picture set i of one model file.
#include <cmath>
#include <string>

#include "hal/rygar/model_file.h"

namespace hal::rygar
{
class Gadgets : ModelFile // read only
{
public:
    explicit Gadgets(const std::vector<uint8_t>& course) : ModelFile({}) // "crs/<course>", unpacked
    {
        uint32_t at = 0, size = 0;
        if (course.size() > 0xC0)
            memcpy(&at, &course[0xBC], 4);
        if (!at || at > course.size() || course.size() - at < 0x20 || memcmp(&course[at], "GDGT", 4))
            return;
        memcpy(&size, &course[at + 8], 4);
        if (size > course.size() - at || size < 0x20)
            return;
        all_.assign(course.begin() + at, course.begin() + at + size);
        uint32_t inner = 0, innerSize = 0;
        memcpy(&n_, &all_[0x1C], 4), memcpy(&inner, &all_[0x10], 4);
        if (n_ > 64 || inner < 0x20 + n_ * kProperties || inner > size || size - inner < 0x60)
            return;
        memcpy(&innerSize, &all_[inner + 0x10], 4);
        if (memcmp(&all_[inner], "MDLS", 4) || innerSize > size - inner || innerSize < 0x60)
            return;
        f_.assign(all_.begin() + inner, all_.begin() + inner + innerSize);
        models_ = At(0x38), shapes_ = At(0x3C), materials_ = At(0x40), list_ = At(0x44);
        good_ = Half(0x16) == 2 * n_ && Half(0x18) == 2 * n_ && Half(0x1C) == n_ && Half(0x1E) == 1 && Places(At(4), places_)
             && Fits(models_, 2 * n_ * kModel) && Fits(shapes_, 8 * n_) && Fits(materials_, Half(0x1A) * kMaterial) && Fits(list_, 4) && Fits(At(list_), 4 * n_);
    }
    bool Good() const { return good_; }
    uint32_t Count() const { return n_; }

private:
    friend class GadgetMerge;
    static constexpr uint32_t kProperties = 160, kModel = 0x28, kMaterial = 0x50;
    std::vector<uint8_t> all_;
    std::vector<uint32_t> places_;
    uint32_t n_ = 0, models_ = 0, shapes_ = 0, materials_ = 0, list_ = 0;
    bool good_ = false;
};

class GadgetMerge : ModelFile
{
public:
    GadgetMerge() : ModelFile({}) {}
    struct More { const Gadgets* from; uint32_t object; };
    // The course's own objects as they are, then `more`; for a night course the light is baked into those (its own have no
    // light of a direction either). Empty: what() says why
    std::vector<uint8_t> Make(const Gadgets& own, const std::vector<More>& more, bool night)
    {
        const uint32_t end = own.At(4), count = own.n_ + uint32_t(more.size());
        if (!own.good_ || !own.Fits(0, end))
            return No("its own objects are not as expected");
        f_.assign(own.f_.begin(), own.f_.begin() + end);
        std::vector<uint32_t> places, shapes, pictures;
        for (uint32_t at : own.places_)
            if (at < end)
                places.push_back(at);
        std::vector<uint8_t> records(own.f_.begin() + own.models_, own.f_.begin() + own.models_ + 2 * own.n_ * Gadgets::kModel);
        for (uint32_t i = 0; i < 2 * own.n_; i++)
            shapes.push_back(own.At(own.shapes_ + 4 * i));
        for (uint32_t i = 0; i < own.n_; i++)
            pictures.push_back(own.At(own.At(own.list_) + 4 * i));
        for (uint32_t j = 0; j < more.size(); j++)
        {
            const Gadgets& from = *more[j].from;
            const uint32_t g = more[j].object, now = own.n_ + j;
            if (!from.good_ || g >= from.n_)
                return No("the other course's objects are not as expected");
            for (uint32_t part = 0; part < 2; part++)
            {
                const uint32_t at = from.models_ + (2 * g + part) * Gadgets::kModel;
                int moved = 0;
                for (uint32_t p : from.places_)
                    moved += p >= at && p < at + Gadgets::kModel ? p == at + 0x18 ? 1 : 100 : 0;
                std::vector<uint8_t> steps;
                if (moved != 1 || !Commands(from, from.At(at + 0x18), g, now, steps))
                    return No("a model's commands");
                std::vector<uint8_t> record(from.f_.begin() + at, from.f_.begin() + at + Gadgets::kModel);
                const uint32_t to = Put(steps, 1);
                memcpy(&record[0x18], &to, 4);
                records.insert(records.end(), record.begin(), record.end());
            }
            for (uint32_t part = 0; part < 2; part++)
            {
                std::vector<uint8_t> shape;
                if (!Shape(from, from.At(from.shapes_ + 4 * (2 * g + part)), own, night, shape))
                    return No("a shape");
                shapes.push_back(Put(shape, 16));
            }
            const uint32_t tex = from.At(from.At(from.list_) + 4 * g), size = from.At(tex + 12);
            if (!from.Fits(tex, 16) || memcmp(&from.f_[tex], "Tex1", 4) || !from.Fits(tex, size))
                return No("a picture");
            pictures.push_back(Put({ from.f_.begin() + tex, from.f_.begin() + tex + size }, 0x80));
        }
        const uint32_t recordsAt = Put(records, 16), shapesAt = Put(Words(shapes), 16), picturesAt = Put(Words(pictures), 16), listAt = Put(Words({ picturesAt }), 16);
        for (uint32_t i = 0; i < 2 * count; i++)
            places.push_back(recordsAt + i * Gadgets::kModel + 0x18), places.push_back(shapesAt + 4 * i);
        for (uint32_t i = 0; i < count; i++)
            places.push_back(picturesAt + 4 * i);
        places.push_back(listAt);
        SetHalf(0x16, 2 * count), SetHalf(0x18, 2 * count), SetHalf(0x1C, count);
        Set(0x38, recordsAt), Set(0x3C, shapesAt), Set(0x44, listAt);
        const std::vector<uint8_t> list = List(places);
        const uint32_t newEnd = Put(list, 16);
        Set(4, newEnd), Set(8, uint32_t(list.size())), Set(0x10, uint32_t(f_.size()));

        std::vector<uint8_t> out(own.all_.begin(), own.all_.begin() + 0x20 + own.n_ * Gadgets::kProperties);
        for (uint32_t j = 0; j < more.size(); j++)
        {
            const uint8_t* from = &more[j].from->all_[0x20 + more[j].object * Gadgets::kProperties];
            const uint16_t number = uint16_t(own.n_ + j);
            const size_t at = out.size();
            out.insert(out.end(), from, from + Gadgets::kProperties);
            memcpy(&out[at], &number, 2);
        }
        out.resize((out.size() + 0x3F) & ~size_t(0x3F));
        const uint32_t inner = uint32_t(out.size()), size = inner + uint32_t(f_.size());
        out.insert(out.end(), f_.begin(), f_.end());
        memcpy(&out[8], &size, 4), memcpy(&out[0x10], &inner, 4), memcpy(&out[0x1C], &count, 4);
        return out;
    }
    const char* what() const { return what_; }

private:
    std::vector<uint8_t> No(const char* what) { what_ = what; return {}; }
    uint32_t Put(const std::vector<uint8_t>& d, uint32_t round)
    {
        f_.resize((f_.size() + round - 1) / round * round);
        const uint32_t at = uint32_t(f_.size());
        f_.insert(f_.end(), d.begin(), d.end());
        return at;
    }
    void SetHalf(uint32_t at, uint32_t v) { const uint16_t h = uint16_t(v); memcpy(&f_[at], &h, 2); }
    static std::vector<uint8_t> Words(const std::vector<uint32_t>& v)
    {
        std::vector<uint8_t> d(v.size() * 4);
        memcpy(d.data(), v.data(), d.size());
        return d;
    }
    // What a model does to be drawn, with its own shapes and pictures given their new numbers
    static bool Commands(const Gadgets& from, uint32_t at, uint32_t was, uint32_t now, std::vector<uint8_t>& to)
    {
        for (uint32_t p = at;;)
        {
            if (!from.Fits(p, 4))
                return false;
            const uint8_t* b = &from.f_[p];
            uint32_t n = 0;
            switch (b[0])
            {
            case 0x00: case 0x0B: case 0x1A: case 0x1B: case 0x25: case 0x26: case 0x2D: case 0x2E: break;
            case 0x1C: case 0x20: n = 2; break;
            case 0x24: n = 4; break;
            case 0x0A: n = 1 + 12 * b[1] + 2; break; // the box it is in
            case 0x2B: n = 1; break; // its pictures
            case 0x04: n = 1; break; // a shape of it
            default: return false;
            }
            if (!from.Fits(p, n + 1))
                return false;
            to.insert(to.end(), b, b + n + 1);
            if (b[0] == 0x2B && (b[1] != was || now > 0xFF))
                return false;
            if (b[0] == 0x04 && (b[1] / 2u != was || 2 * now + 1 > 0xFF))
                return false;
            if (b[0] == 0x2B)
                to.back() = uint8_t(now);
            if (b[0] == 0x04)
                to.back() = uint8_t(2 * now + b[1] % 2);
            p += n + 1;
            if (!b[0])
                return true;
        }
    }
    static bool Shape(const Gadgets& from, uint32_t at, const Gadgets& own, bool night, std::vector<uint8_t>& to)
    {
        const uint32_t parts = from.Half(at + 10);
        uint32_t size = 0;
        if (!from.Fits(at, 16 + 8 * parts))
            return false;
        for (uint32_t k = 0; k < parts; k++)
        {
            if (from.At(at + 16 + 8 * k) > from.f_.size())
                return false;
            size = std::max(size, from.At(at + 16 + 8 * k) + from.Half(at + 20 + 8 * k) * 16);
        }
        if (!from.Fits(at, size) || size < 16 + 8 * parts)
            return false;
        to.assign(from.f_.begin() + at, from.f_.begin() + at + size);
        if (night && !BakeLight(to))
            return false;
        for (uint32_t k = 0; k < parts; k++)
        {
            const uint32_t flags = from.Half(at + 22 + 8 * k);
            uint32_t material = flags >> 9;
            if (material) // the same one of this course
            {
                if (material > from.Half(0x1A))
                    return false;
                const uint8_t* const wanted = &from.f_[from.materials_ + (material - 1) * Gadgets::kMaterial];
                for (material = own.Half(0x1A); material && memcmp(&own.f_[own.materials_ + (material - 1) * Gadgets::kMaterial], wanted, 0x4C); material--) {}
                if (!material)
                    return false;
            }
            const uint16_t made = uint16_t(material << 9 | (flags & 0x1FF));
            memcpy(&to[22 + 8 * k], &made, 2);
        }
        return true;
    }
    // Colours in place of the directions a lit shape's points face: night courses have no light for those. A shape with colours
    // (a shadow) is left
    static bool BakeLight(std::vector<uint8_t>& s)
    {
        const auto word = [&](size_t at) { uint32_t v; memcpy(&v, &s[at], 4); return v; };
        const auto half = [&](size_t at) { uint16_t v; memcpy(&v, &s[at], 2); return v; };
        if (half(8) == 0x4100)
            return true;
        if (half(8) != 0x4001)
            return false;
        s[8] = 0;
        for (uint32_t k = 0; k < half(10); k++)
        {
            const size_t at = word(16 + 8 * k), end = at + 16 * half(20 + 8 * k);
            if (end > s.size() || at + 24 > end || word(at) != 0x6801C0C0 || (word(at + 16) & 0xFF00FFFF) != 0x6800C000)
                return false;
            const uint32_t n = s[at + 18];
            const size_t normal = at + 20 + 12 * n;
            if (!n || normal + 4 + 12 * n > end || word(normal) != (0x6800C080 | n << 16))
                return false;
            std::vector<uint8_t> colours(12 * n);
            for (uint32_t j = 0; j < n; j++)
            {
                float v[3];
                memcpy(v, &s[normal + 4 + 12 * j], 12);
                if (!(std::abs(double(v[0]) * v[0] + double(v[1]) * v[1] + double(v[2]) * v[2] - 1) <= 0.02))
                    return false;
                const uint8_t light = uint8_t(std::nearbyint(128 * (0.72 + 0.18 * std::max(0.0, double(v[1])) + 0.08 * std::abs(double(v[0])))));
                const uint8_t c[4] = { light, light, light, 128 };
                memcpy(&colours[4 * j], c, 4);
            }
            const uint32_t kind = 0x6E00C080 | n << 16;
            memcpy(&s[normal], &kind, 4);
            memcpy(&s[normal + 4], colours.data(), colours.size());
        }
        return true;
    }
    const char* what_ = "";
};
}
