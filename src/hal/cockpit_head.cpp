// The driver's head in the cockpit view (cockpit_head.h). How far and how fast it all goes was set beside other games' and
// pictures from real cars: the cabin drifts 2 to 3 % of the picture's width over a second or so, never quicker than an eye follows.
#include "hal/game_abi.h"
#include "cockpit_head.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "host/log.h"
#include "host/settings.h"
#include "triple.h"

namespace
{
constexpr float kPi = 3.14159265f, kG = 9.81f, kStep = 1.0f / 60;

struct Spring
{
    float at = 0, speed = 0;
    void Go(float want, float hz, float damping, float most)
    {
        const float w = 2 * kPi * hz;
        for (int k = 0; k < 4; k++)
        {
            speed += (w * w * (want - at) - 2 * damping * w * speed) * (kStep / 4);
            at += speed * (kStep / 4);
        }
        if (std::fabs(at) > most)
            at = std::copysign(most, at), speed = 0;
    }
};

struct Head
{
    Spring right, up, ahead, yaw, pitch, roll, look;
    float fast = 0;
    float along = 0, aside = 0, heave = 0, climb = 0, turning = 0; // what pushes it, smoothed; climb: the car's speed upward, the last step's
    bool climbed = false;
    float clock = 0;     // for the small movements a head never stops making
    HeadPose was, is;    // the last two steps'
    unsigned serial = 0;
    bool any = false;
} g_head;
HeadPose g_now;

// a slow wander, -1 to 1 or so, that does not repeat to the eye
float Wander(float t, float a, float b, float c) { return (std::sin(t * a) + 0.7f * std::sin(t * b + 1.7f) + 0.5f * std::sin(t * c + 4.1f)) / 1.7f; }
float Real(float v, float most) { return std::isfinite(v) ? std::clamp(v, -most, most) : 0.0f; }
float Mix(float is, float was, float back) { return is + (was - is) * back; }
}

void HeadReset() { g_head = Head{}, g_now = HeadPose{}; }

// each step of the race with the cockpit as the view (src/game/runtime/telemetry.c). v: how the car speeds up and is pushed to
// the right (m/s2), its speed upward (m/s), how it turns to the right (radians a second), its speed (m/s)
extern "C" void GT4_GAME_ABI gt4_head_step(const float* v, unsigned serial)
{
    Head& h = g_head;
    if (h.any && serial == h.serial)
        return;
    if (!h.any || serial - h.serial > 8u) // (the view was another, or the race is another)
        h = Head{};
    h.any = true, h.serial = serial;
    const float along = Real(v[0] / kG, 1.6f), aside = Real(v[1] / kG, 1.6f), climb = Real(v[2], 60.0f), turning = Real(v[3], 1.5f), speed = Real(std::fabs(v[4]), 120.0f);
    const float heave = h.climbed ? Real((climb - h.climb) / kStep / kG, 1.5f) : 0.0f;
    h.climb = climb, h.climbed = true;
    // (what the physics says from step to step is rough: a body and a seat are between it and the head)
    h.along += (along - h.along) * 0.22f, h.aside += (aside - h.aside) * 0.18f, h.heave += (heave - h.heave) * 0.35f, h.turning += (turning - h.turning) * 0.10f;
    const float going = std::clamp(speed / 45.0f, 0.0f, 1.0f);
    h.clock += kStep;
    const float t = h.clock;

    h.right.Go(-0.026f * h.aside, 1.2f, 0.75f, 0.045f);
    h.ahead.Go(-0.030f * h.along, 1.1f, 0.70f, 0.045f);
    h.up.Go(-0.050f * h.heave, 1.8f, 0.45f, 0.028f);
    h.yaw.Go(4.6f * std::tanh(h.turning / 0.45f), 0.55f, 0.95f, 5.0f);
    h.pitch.Go(1.35f * h.along - 2.6f * h.heave, 1.25f, 0.55f, 2.6f);
    h.roll.Go(0.9f * h.aside, 0.9f, 0.85f, 1.6f);

    h.look.Go(18.0f * std::tanh(h.turning / 0.55f), 0.50f, 1.0f, 18.0f);
    h.fast += (std::min(speed / 69.4f, 1.0f) - h.fast) * 0.05f;

    h.was = h.is;
    HeadPose& p = h.is;
    p.right = h.right.at + 0.0012f * going * Wander(t, 3.1f, 5.3f, 8.9f);
    p.up = h.up.at + 0.0008f * std::sin(t * 1.5f) + 0.0010f * going * Wander(t, 4.7f, 7.9f, 12.1f); // (breathing, and the road)
    p.ahead = h.ahead.at;
    p.yaw = h.yaw.at + 0.16f * (0.4f + 0.6f * going) * Wander(t, 0.9f, 2.3f, 3.7f);
    p.pitch = h.pitch.at + (0.05f + 0.10f * going) * Wander(t, 1.3f, 3.4f, 7.3f);
    p.roll = h.roll.at + 0.07f * going * Wander(t, 1.1f, 2.9f, 5.1f);
    p.look = h.look.at, p.fast = h.fast;
    static const bool trace = std::getenv("GT4_HEADLOG") != nullptr;
    if (trace)
        Log("head: %u in %.3f %.3f %.3f %.3f %.1f steer %.4f out %.4f %.4f %.4f %.3f %.3f %.3f", serial, along, aside, heave, turning, speed, v[5], p.right, p.up, p.ahead, p.yaw, p.pitch, p.roll);
}

// before each picture's view is made: `back` of a step before step `serial`
extern "C" void GT4_GAME_ABI gt4_head_picture(unsigned serial, float back)
{
    const Head& h = g_head;
    const float much = GetSettings().cockpitHead / 100.0f;
    g_now = HeadPose{};
    if (!h.any || MultiviewVr() || serial - h.serial > 8u)
        return;
    const float b = std::clamp(back, 0.0f, 1.0f);
    g_now.look = Mix(h.is.look, h.was.look, b) * GetSettings().cockpitLook / 100.0f, g_now.fast = Mix(h.is.fast, h.was.fast, b);
    if (much <= 0)
        return;
    g_now.right = Mix(h.is.right, h.was.right, b) * much, g_now.up = Mix(h.is.up, h.was.up, b) * much, g_now.ahead = Mix(h.is.ahead, h.was.ahead, b) * much;
    // GT4_HEAD_JUMP=<metres> (tests): this far aside every other picture (two pictures may come as one frame of the GS)
    if (static const char* const jump = std::getenv("GT4_HEAD_JUMP"); jump)
        if (static bool odd = false; odd = !odd)
            g_now.right += float(std::atof(jump));
    g_now.yaw = Mix(h.is.yaw, h.was.yaw, b) * much, g_now.pitch = Mix(h.is.pitch, h.was.pitch, b) * much, g_now.roll = Mix(h.is.roll, h.was.roll, b) * much;
}

HeadPose HeadNow() { return g_now; }

float WheelEase::To(float want, float dt)
{
    if (!m_set || dt > 0.5f)
    {
        m_at = want, m_speed = 0, m_set = true;
        return m_at;
    }
    constexpr float kQuick = 9.0f, kMost = 5.5f; // (1/s: nine tenths of the way in 0.4 s; radians a second)
    const float lead = 2 * kMost / kQuick;
    for (float t = 0; t < dt; t += 0.004f)
    {
        const float h = std::min(0.004f, dt - t);
        m_speed += (kQuick * kQuick * std::clamp(want - m_at, -lead, lead) - 2 * kQuick * m_speed) * h;
        m_at += m_speed * h;
    }
    return m_at;
}
