#pragma once
// The sound of Rygar Edition's weather, made from noise: rain on the car, wind, thunder. No recording is in it. Stereo at
// 48 kHz; what it should sound like is set from outside, and eased over so that nothing clicks.
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace hal::rygar
{
class StormSound
{
public:
    struct Wanted
    {
        float rain = 0;   // 0..1, on the car
        float wind = 0;   // 0..1
        float roofed = 0; // 0..1: under a bridge or in a tunnel
        float volume = 0; // 0..1
    };
    void Thunder(float metres) // a strike that far away, now: heard once the sound is here
    {
        Bolt& b = bolts_[boltAt_++ % 3];
        b.wait = int(std::clamp(metres, 100.0f, 6000.0f) / 340 * kRate);
        b.age = 0, b.live = true;
        b.near_ = 1 - std::clamp(metres / 5000, 0.0f, 1.0f);
        b.pan = Random() * .6f - .3f;
        b.crack = 0;
    }
    // Adds nothing: out holds the storm alone, about -1..1
    void Render(float* out, uint32_t frames, const Wanted& w)
    {
        for (uint32_t i = 0; i < frames; i++)
        {
            constexpr float ease = 1.0f / (kRate * .15f);
            rain_ += (w.rain - rain_) * ease, wind_ += (w.wind - wind_) * ease * .2f, roofed_ += (w.roofed - roofed_) * ease, volume_ += (w.volume - volume_) * ease * 3;
            float l = 0, r = 0;
            if (rain_ > .001f)
            {
                // the hiss of all of it, and single drops on the body: short, dull knocks
                const float level = std::pow(rain_, .7f) * 2.8f;
                const float a = Noise(), b = Noise();
                const float hl = High(0, Low(0, a, .55f), .16f), hr = High(1, Low(1, b, .55f), .16f);
                const float deep = Low(2, Noise(), .035f) * 1.6f;
                if (Random() < rain_ * .0035f)
                {
                    Drop& d = drops_[dropAt_++ % kDrops];
                    d.level = .15f + .85f * Random() * Random(), d.pan = Random(), d.tone = .10f + .30f * Random(), d.fade = 1 - 1 / (kRate * (.002f + .006f * Random())), d.low = 0;
                }
                float dl = 0, dr = 0;
                for (Drop& d : drops_)
                    if (d.level > .002f)
                    {
                        d.low += (Noise() * d.level - d.low) * d.tone;
                        dl += d.low * (1 - d.pan), dr += d.low * d.pan;
                        d.level *= d.fade;
                    }
                const float open = 1 - roofed_ * .92f;
                l += (hl * .10f * open + deep * .10f + dl * .55f * open) * level, r += (hr * .10f * open + deep * .10f + dr * .55f * open) * level;
            }
            if (wind_ > .001f)
            {
                gustTime_ -= 1;
                if (gustTime_ <= 0)
                    gustTo_ = .35f + .65f * Random(), gustTime_ = kRate * (.6f + 2.4f * Random());
                gust_ += (gustTo_ - gust_) * (1.0f / (kRate * .7f));
                const float k = .006f + .022f * gust_ * wind_;
                const float n = Low(4, Low(3, Noise(), k * 2), k) * 7, m = Low(6, Low(5, Noise(), k * 2), k) * 7;
                const float level = wind_ * gust_ * gust_ * .22f * (1 - roofed_ * .5f);
                l += (n * .8f + m * .2f) * level, r += (m * .8f + n * .2f) * level;
            }
            for (Bolt& b : bolts_)
            {
                if (!b.live)
                    continue;
                if (b.wait > 0)
                {
                    b.wait--;
                    continue;
                }
                const float t = float(b.age++) / kRate, length = 3.5f + 3 * (1 - b.near_);
                if (t > length)
                {
                    b.live = false;
                    continue;
                }
                // it rolls: bursts one over the other, each dying away; near ones begin with a crack
                if (Random() < (3.5f / kRate) * (1 - t / length))
                    b.roll = std::min(b.roll + .35f + .65f * Random(), 1.4f);
                if (b.age == 1)
                    b.roll = .5f + .7f * b.near_, b.crack = b.near_ > .6f ? (b.near_ - .6f) * 2 : 0;
                b.roll *= 1 - 1 / (kRate * .55f), b.crack *= 1 - 1 / (kRate * .09f);
                const float n = Noise();
                b.a += (n - b.a) * (.010f + .02f * b.near_), b.b += (b.a - b.b) * .02f;
                b.c += (n - b.c) * .30f;
                const float tail = 1 - t / length, v = (b.b * 9 * b.roll * (.35f + .65f * b.near_) + b.c * b.crack * .5f) * tail * (1 - roofed_ * .6f);
                l += v * (.5f - b.pan), r += v * (.5f + b.pan);
            }
            out[i * 2] = Soft(l * volume_), out[i * 2 + 1] = Soft(r * volume_);
        }
    }
    bool Silent() const { return volume_ < .0005f || (rain_ < .001f && wind_ < .001f && !bolts_[0].live && !bolts_[1].live && !bolts_[2].live); }

private:
    static constexpr float kRate = 48000;
    static constexpr int kDrops = 12;
    struct Drop
    {
        float level = 0, pan = 0, tone = 0, fade = 0, low = 0;
    };
    struct Bolt
    {
        bool live = false;
        int wait = 0, age = 0;
        float near_ = 0, pan = 0, roll = 0, crack = 0, a = 0, b = 0, c = 0;
    };
    uint32_t seed_ = 0x2545F491;
    float rain_ = 0, wind_ = 0, roofed_ = 0, volume_ = 0, gust_ = .5f, gustTo_ = .5f, gustTime_ = 0;
    float low_[8]{}, high_[2]{};
    Drop drops_[kDrops]{};
    Bolt bolts_[3]{};
    uint32_t dropAt_ = 0, boltAt_ = 0;
    uint32_t Word()
    {
        seed_ ^= seed_ << 13, seed_ ^= seed_ >> 17, seed_ ^= seed_ << 5;
        return seed_;
    }
    float Random() { return float(Word() >> 8) * (1.0f / 16777216); }
    float Noise() { return Random() * 2 - 1; }
    float Low(int i, float v, float k) { return low_[i] += (v - low_[i]) * k; }
    float High(int i, float v, float k) { return v - (high_[i] += (v - high_[i]) * k); }
    static float Soft(float v) { return v / (1 + std::abs(v) * .35f); }
};
}
