// The EE DMA controller (src/hal/dmac.cpp).
#pragma once
#include <cstdint>

namespace hal
{
void DmacStart();
uint64_t DmacTransfers();
void DmacServiceOthers(int stalled); // on the DMA thread, while `stalled` waits: run any other started channel
void DmacVif1Stall(bool stalled);
bool DmacPath3Held(); // VIF1 entered/left an interrupt stall (PATH3 arbitration)
void DmacComplete(int channel); // STR off, D_STAT CIS, the game's handlers: for channels other modules drive (IPU)
uint32_t DmacStatus();             // D_STAT (src/hal/ipu.cpp traps the DMAC control page)
void DmacStatusRaise(uint32_t bits); // sets D_STAT interrupt status bits
void RaiseDmac(int channel); // src/hal/kernel.cpp: runs the game's DMAC handlers for the channel
}
