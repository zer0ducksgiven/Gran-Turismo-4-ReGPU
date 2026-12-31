#pragma once
// What Rygar Edition's real gearboxes are heard by (docs/GEARBOX.md), made from noise and sines: teeth that don't mesh, and the
// starter. No recording is in it. Stereo at 48 kHz; what it should sound like is set from outside once a picture, and eased
// over so that nothing clicks.
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace hal::rygar
{
class GearboxSound
{
public:
    struct Wanted
    {
        float grind = 0;   // 0..1: how hard the teeth hit each other
        float teeth = 0;   // how many pass each other in a second
        float starter = 0; // 0..1: it turns the engine
        float crank = 0;   // the engine's turns in a second meanwhile
        float left = 0, right = 0;
    };
    bool Silent() const { return grind_ < .0005f && starter_ < .0005f; }
    // out holds it alone, about -1..1
    void Render(float* out, uint32_t frames, const Wanted& w)
    {
        for (uint32_t i = 0; i < frames; i++)
        {
            Ease(grind_, w.grind, .006f), Ease(starter_, w.starter, .012f), Ease(left_, w.left, .02f), Ease(right_, w.right, .02f);
            Ease(teeth_, w.teeth, .03f), Ease(crank_, w.crank, .05f);
            float v = 0;
            if (grind_ > .0005f)
            {
                // a knock for each tooth, no two alike, and the scrape between them; what is heard is the casing that rings
                tooth_ += std::clamp(teeth_, 45.0f, 5000.0f) / kRate;
                float hit = 0;
                if (tooth_ >= 1)
                    tooth_ -= 1, hit = (.4f + .6f * Random()) * (Random() < .5f ? -1.0f : 1.0f) * 9;
                const float x = hit + Noise() * .35f;
                const float ring = low_(x) * 1.0f + mid_(x) * 1.3f + high_(x) * .8f;
                v += std::tanh(ring * 1.6f) * std::sqrt(grind_) * .8f;
            }
            if (starter_ > .0005f)
            {
                // its pinion on the flywheel's ring (some 130 teeth), slowed by every cylinder that compresses, and its brushes
                turn_ += crank_ / kRate;
                turn_ -= std::floor(turn_);
                const float squeeze = .5f + .5f * std::sin(2 * kPi * 2 * turn_);
                mesh_ += crank_ * 130 * (1 - .10f * squeeze) / kRate;
                mesh_ -= std::floor(mesh_);
                const float a = 2 * kPi * mesh_;
                const float whine = std::sin(a) * .5f + std::sin(2 * a) * .34f + std::sin(3 * a) * .18f + std::sin(5 * a) * .07f;
                v += starter_ * (whine * (.55f + .45f * squeeze) * .34f + brush_(Noise()) * (.5f + .5f * squeeze) * .22f);
            }
            out[i * 2] = v * left_, out[i * 2 + 1] = v * right_;
        }
    }

private:
    static constexpr float kRate = 48000, kPi = 3.14159265f;
    struct Ring // a band-pass
    {
        float b0, a1, a2, x1 = 0, x2 = 0, y1 = 0, y2 = 0;
        Ring(float hz, float q)
        {
            const float w = 2 * kPi * hz / kRate, al = std::sin(w) / (2 * q), a0 = 1 + al;
            b0 = al / a0, a1 = -2 * std::cos(w) / a0, a2 = (1 - al) / a0;
        }
        float operator()(float x)
        {
            const float y = b0 * (x - x2) - a1 * y1 - a2 * y2;
            x2 = x1, x1 = x, y2 = y1, y1 = y;
            return y;
        }
    };
    static void Ease(float& v, float to, float seconds)
    {
        v += (to - v) / (kRate * seconds);
        if (std::abs(to - v) < 1e-5f)
            v = to;
    }
    float Random()
    {
        rng_ ^= rng_ << 13, rng_ ^= rng_ >> 17, rng_ ^= rng_ << 5;
        return float(rng_ >> 8) / float(1 << 24);
    }
    float Noise() { return Random() * 2 - 1; }

    uint32_t rng_ = 0x6EA2B0C5;
    float grind_ = 0, teeth_ = 0, starter_ = 0, crank_ = 0, left_ = 0, right_ = 0, tooth_ = 0, turn_ = 0, mesh_ = 0;
    Ring low_{ 760, 5 }, mid_{ 1900, 6 }, high_{ 3700, 5 }, brush_{ 2600, 1.2f };
};
}
