// GIF and VIF1 paths (src/hal/gif.cpp), the DMA controller (src/hal/dmac.cpp).
#pragma once
#include <cstdint>

namespace hal
{
void GifPath1(const uint8_t* mem, uint32_t qaddr); // XGKICK from VU1 data memory
void GifPath3(const uint8_t* data, uint32_t qwc);
uint64_t GifPath3Images(); // IMAGE-mode chunks PATH3 has carried so far (counted as queued)
void Vif1Data(const uint8_t* data, uint32_t qwc);
void Vif1Tag(const uint8_t* upper); // the upper 64 bits of a DMA tag with TTE set
}
