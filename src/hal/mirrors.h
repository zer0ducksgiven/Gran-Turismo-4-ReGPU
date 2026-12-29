// The cockpit view's mirrors show what is behind: GT4 draws its back mirror's world (RacePS2Base::render_back_mirror) as it
// does in its own bumper view, but wide, and the renderer takes it aside into a picture of its own (dash.inl, MirrorPrims),
// which the mirrors' glasses then show, each what it would reflect (cockpit_mirrors.inl). gt4.ini cockpit_mirrors.
#pragma once
#include <cstdint>

#include "hal/game_abi.h"

namespace mirrors
{
// The world behind the driver, as wide and high as this each side of straight back (tangents), on kWide x kHigh GS pixels
constexpr float kTanX = 0.80f, kTanY = 0.275f;
constexpr int kLeft = 1, kTop = 1, kWide = 509, kHigh = 175; // (a rectangle GT4 draws nothing else in: its primitives are known by it)
constexpr uint32_t kFramePage = 0x1FE, kDepthPage = 0x1FF;  // where the renderer has it: pages GT4 draws no picture at
// The cockpit view with mirrors of ours is on screen (the dashboard says so each picture): GT4 should draw behind
void Wanted();
// GT4 has drawn it these last ten seconds (long after the last picture that has it is through): else no picture need be looked through for it
bool Drawn();
}
extern "C"
{
// This race pass: 0 as GT4 has it, 1 no mirror of its own on the screen, 2 nor that, and the cockpit's drawn now
int GT4_GAME_ABI gt4_cabin_mirror(int view, unsigned step); // step: the race step's number
void GT4_GAME_ABI gt4_cabin_mirror_rect(float* rect); // x, y, w, h
void GT4_GAME_ABI gt4_cabin_mirror_projection(float* p); // (while it is drawn; others stay as they are)
void GT4_GAME_ABI gt4_cabin_mirror_done(void);
// The body model (0 the finest .. 2) a car is drawn with; own: the car the cockpit is in, whose side the door mirrors show from
// close by. GT4's own mirror asks for the coarsest
int GT4_GAME_ABI gt4_cabin_mirror_model(int model, int own);
}
