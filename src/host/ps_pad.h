#pragma once
// PlayStation controllers on the PC (src/host/ps_pad.cpp): the DualShock 4 and the DualSense, by USB or
// Bluetooth, read from Windows' HID driver on a thread of their own (XInput does not list them), with their
// motors and the DualSense's adaptive triggers. src/hal/iop_pad.cpp hands them to GT4 as its DualShock 2.
#include <array>
#include <cstddef>
#include <cstdint>

struct PsPadInput
{
    // the DualShock 2's order, set = pressed: Select (Share, Create), L3, R3, Start (Options), Up, Right, Down,
    // Left, L2, R2, L1, R1, Triangle, Circle, Cross, Square
    uint16_t buttons = 0;
    uint8_t lx = 0x80, ly = 0x80, rx = 0x80, ry = 0x80; // 0 left/up .. 255
    uint8_t l2 = 0, r2 = 0;                             // the triggers' travel
};

constexpr int kPadTriggerRest = 8; // a trigger's travel up to here is one let go

// The first such controller's latest report, with what was pressed only between the last call and this one (pad_latch.h):
// for one caller; used: the game used what the last call gave. False when there is none. Starts its threads. Never one in a
// hidden test run, unless GT4_PSPAD_TEST=1 (PsPadTest).
bool PsPadRead(PsPadInput& in, bool used = true);
bool PsPadTest();
// Its motors, 0-255 each: the big one (left) and the small one (right). Sent when they change.
void PsPadRumble(uint8_t big, uint8_t small);

// A DualSense's triggers while driving. What the race last said of the player's car, once a step:
struct PsPadFeel
{
    float speed = 0;    // m/s
    float abs = 0;      // 0..1: the ABS at work (or a wheel locking, without it)
    float traction = 0; // 0..1: the driven wheels past their best grip, or the TCS cutting
    float loose = 0;    // 0..1: how slippery the road is under it (rain, snow, ice)
    float snow = 0;     // how much of that is snow or ice
};
void PsPadDrive(const PsPadFeel& feel, int brakeTrigger, int throttleTrigger); // 0 left, 1 right, -1 neither
void PsPadDriveStop(); // the triggers free again

// Before the process ends (it is terminated, so nothing else runs): motors still, triggers free.
void PsPadStop();

// GT4_PADLOG=file (test runs): what became of the player's inputs, a line each: the time (QueryPerformanceCounter, us), then
// d a controller's report arrived, w it was put into GT4's report, s a race step begins, u the step reads GT4's report; and
// the left stick's horizontal (0-255) and the buttons as of there (u: those with a pressure, a bit each in the report's order).
bool PadLogOn();
void PadLog(char what, int leftX, unsigned buttons);

// The reports themselves, apart from any device.
namespace pspad
{
struct Kind
{
    bool dualsense = false;
    bool bluetooth = false;
    bool dongle = false;       // the DualShock 4's USB adapter: reports go on with no controller there
    bool newVibration = false; // a DualSense of firmware 2.21 or newer, or an Edge
};
using Effect = std::array<uint8_t, 11>; // a DualSense trigger's effect block
struct Output
{
    uint8_t big = 0, small = 0;
    Effect left{ 5 }, right{ 5 }; // 5: off
    bool operator==(const Output&) const = default;
};
// An input report as the device sent it (report id first); false if it is not one of the pad's
bool Parse(const Kind& kind, const uint8_t* report, size_t size, PsPadInput& in);
// An output report (report id first, checksum last by Bluetooth); returns its size, at most 78
size_t Build(const Kind& kind, const Output& out, uint8_t sequence, uint8_t* report);
Effect BrakeEffect(const PsPadFeel& feel);
Effect ThrottleEffect(const PsPadFeel& feel);
}
