#pragma once
// Z-tune's exhaust flames (docs/BACKFIRE.md): their pictures, asked for by a TEX0 as the race gauges' are (dial_art.h)
#include <cstdint>
#include <memory>

#include "hal/gs_tex.h"

namespace hal
{
constexpr uint32_t kFlameWhat = 4; // TBP0's low three bits; the next two are the palette
// The sheet for tex0 (made on a thread of its own at the first call; a clear one until then)
std::shared_ptr<const GsTexture> FlameTexture(uint64_t tex0);

// The sounds (backfire_sound.cpp)
void BackfireSoundPrepare();
int BackfireSoundMode(); // 0 GT4's, 1 GT4's for each flash, 2 the new ones
void BackfireSoundSetMode(int mode);
}
