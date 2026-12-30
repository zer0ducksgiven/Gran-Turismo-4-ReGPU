#pragma once
#include <cstdint>
#include <string>

namespace hal
{
// Before GT4's sound registers are written (iop_sound.cpp): which voices are the player's engine now. notes: the voices, a bit
// each of core 0 and 1, that start a note with this write.
void EngineVoicesStep(const uint32_t notes[2]);
// How much of the road about a place on the course is under a roof, 0 to 1 (engine_roofs.cpp); ax, az: the way along it
float Roofed(float x, float y, float z, float ax, float az);
// What an engine's turbo does as the throttle shuts, tuned like this (EngineParts' number) and nothing chosen: 0 nothing, 1 a
// blow-off, a hal::Flutter. -1 when there is nothing to choose: no turbo, or one as the factory fits it
int TurboValve(int engine, int parts);
// When the game last took what the controller says, which it does once a frame, in races and menus (iop_pad.cpp): ms of the steady clock
int64_t PadLookedAt();
uint32_t PadLooks(); // how often so far
}
