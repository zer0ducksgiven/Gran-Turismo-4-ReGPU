// VU1 state fed by VIF1 (src/hal/vu1.cpp): micro memory (MPG), data memory (UNPACK, STROW/STCOL,
// STMASK, STCYCL, STMOD, BASE/OFFSET double buffering, ITOP) and microprogram starts (MSCAL).
#pragma once
#include <cstdint>

namespace hal
{
// One VIFcode for VU1 with its payload words (UNPACK/MPG/STMASK/STROW/STCOL); the caller has
// gathered the whole payload. Returns false if the code isn't a VU1 command.
bool Vu1Command(uint32_t code, const uint32_t* payload, uint32_t words);
// Words of payload that follow `code` (0 for codes without data).
uint32_t Vu1PayloadWords(uint32_t code);

uint8_t* Vu1Data();  // 16 KB data memory
uint8_t* Vu1Micro(); // 16 KB micro memory
}
