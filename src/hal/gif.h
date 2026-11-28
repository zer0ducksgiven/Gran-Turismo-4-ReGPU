// GIF and VIF1 paths (src/hal/gif.cpp), the DMA controller (src/hal/dmac.cpp).
#pragma once
#include <cstdint>

namespace hal
{
void GifPath1(const uint8_t* mem, uint32_t qaddr); // XGKICK from VU1 data memory
void GifPath3(const uint8_t* data, uint32_t qwc);
uint64_t GifPath3Images();
// VU1 batch identity (frame interpolation): every XGKICK's GS packet carries a key made of the
// program's entry, the EE address and size of the last REF'd data before its MSCAL (a model's
// mesh, the same every frame) and the kick's ordinal since the MSCAL. DMA thread only.
void Vif1RefSource(uint32_t addr, uint32_t qwc);
void Vif1RefSourceNow(uint32_t addr, uint32_t qwc); // on the VU1 thread (src/hal/gif.cpp VuThread)
void Vif1RefSourceGet(uint32_t& addr, uint32_t& qwc); // this thread's (GT4_VU_WORKERS)
void Vif1BatchStart(uint32_t entry); // MSCAL (not MSCNT) // IMAGE-mode chunks PATH3 has carried so far (counted as queued)
void Vif1Data(const uint8_t* data, uint32_t qwc);
void Vif1Tag(const uint8_t* upper); // the upper 64 bits of a DMA tag with TTE set
}
