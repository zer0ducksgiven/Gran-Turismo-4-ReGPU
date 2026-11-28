// VU1 state fed by VIF1 (src/hal/vu1.cpp): micro memory (MPG), data memory (UNPACK, STROW/STCOL,
// STMASK, STCYCL, STMOD, BASE/OFFSET double buffering, ITOP) and microprogram starts (MSCAL).
#pragma once
#include <cstdint>

namespace hal
{
// One VIFcode for VU1 with its payload words (UNPACK/MPG/STMASK/STROW/STCOL); the caller has
// gathered the whole payload. Returns false if the code isn't a VU1 command.
bool Vu1Command(uint32_t code, const uint32_t* payload, uint32_t words);
// Words of payload that follow `code` (0 for codes without data). Called for every VIFcode in
// stream order by the VIF1 parse, which keeps its own STCYCL for the UNPACK sizes.
uint32_t Vu1PayloadWords(uint32_t code);
bool Vu1Handles(uint32_t code); // whether Vu1Command takes it

uint8_t* Vu1Data();  // 16 KB data memory
uint8_t* Vu1Micro(); // 16 KB micro memory

// GT4_VU_WORKERS (src/hal/gif.cpp): the VU1 state this thread works on (nullptr: the one VU1
// thread's), a shadow that only follows the VIF1 registers (exec false), state copies
void* Vu1CtxNew(bool exec, bool worker);
void Vu1CtxUse(void* ctx);
void Vu1CtxCopyState(void* dst, const void* src); // registers, flags, data memory
void Vu1CtxGetVif(const void* ctx, void* out128); // the VIF1 registers
void Vu1CtxSetVif(void* ctx, const void* in128);
}
