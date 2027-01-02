// The optional gauges of the chase view (gt4.ini race_gauge, src/game/runtime/dial_hud.c): their pictures,
// drawn here at the renderer's resolution. The game draws them as it draws its own HUD, with a TEX0 whose PSM (0x3F)
// no GS format has: gs.cpp gives such a primitive one of these textures instead of one decoded from local memory.
// Open arc's and Gear ring's lettering is the game's, as hud_art.h draws it; the others have their own.
#pragma once
#include <cstdint>
#include <memory>

#include "hal/gs_tex.h"

namespace hal
{
inline bool DialTex0(uint64_t tex0) { return ((uint32_t(tex0) >> 20) & 0x3F) == 0x3F; }
// What a dial TEX0 asks for: TBP0 = what | style << 3 | scale << 5 | miles << 9, CBP = the red zone in 50 rpm
enum DialWhat { kDialFace, kDialLit, kDialSprites, kDialName };
std::shared_ptr<const GsTexture> DialTexture(uint64_t tex0);
}
