// VU0: the VIF0 path (vu0.cpp) and the micro programs the EE starts with vcallms.
#pragma once
#include <cstdint>

#include "hal/vu1_rt.h"

namespace hal
{
void Vif0Data(const uint8_t* data, uint32_t qwc);
void Vif0Words(const uint32_t* words, uint32_t count); // (a DMA tag's upper half with TTE)
#if GT4_SPECII
bool Vif0Stalled();  // at an i bit, waiting for FBRST.STC
bool Vif0Pending();  // words received and not yet parsed
void Vif0Resume();   // FBRST.STC
unsigned Vif0Stops(); // i bits reached so far (each raises the VIF0 interrupt)
#endif
// Run the VU0 micro program at byte address `pc` to its end (E bit) on the shared VU0 state.
void Vu0CallMs(uint32_t pc);
// The VU0 register file: macro-mode code (recompiled COP2 instructions) and micro programs share
// it, as on the hardware. Same layout as hal::Vu1 (vu1_rt.h); its data memory is 0x11004000.
Vu1& Vu0();
// tools/vu1_translate.py --name Vu0Exec output (src/hal/vu0_gen.cpp); returns the end pc
uint32_t Vu0Exec(Vu1& v, uint32_t pc);
}
