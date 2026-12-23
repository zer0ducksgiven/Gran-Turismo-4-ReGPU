#pragma once
#include "hal/game_abi.h"
// The PS2's memory map, recreated at its own addresses inside this 32-bit process.
//
// Main RAM (32 MB) is one file-mapping section viewed at 0x00000000-relative addresses, plus the
// EE's uncached mirrors (0x20000000, 0x30000000) as further views of the same section, so a write
// through one address is seen through all of them, as on the console. Scratchpad (16 KB) sits at
// 0x70000000. This is ordinary host memory that the game's native code reads and writes
// directly. Nothing is interpreted; it only means the pointers baked into the game's data and code
// stay valid as they are.
//
// Below 0x00600000 nothing is mapped. On the PS2 that is the kernel (0x0-0xFFFFF) and the game's
// code (0x00100000-0x00617A14, pure .text per gt4-decomp config/gt4.yaml), which this port never
// needs as data because it runs native code. In a WoW64 process Windows owns that range anyway
// (the 64-bit side's stack and bookkeeping sit at 0x00100000-0x00400000 before any of our code
// runs). Native code that reads a PS2 code address as data faults there, loudly, by design.
// The game's data starts at 0x00617A80.
#include <cstdint>

namespace hal
{
constexpr uint32_t kRamSize = 32u << 20;
constexpr uint32_t kRamFirst = 0x00600000; // first mapped byte (64 KB aligned, below the data at 0x00617A80)
constexpr uint32_t kUncachedMirror = 0x20000000;
constexpr uint32_t kUncachedAccelMirror = 0x30000000;
constexpr uint32_t kScratchpad = 0x70000000;
constexpr uint32_t kEeRegisters = 0x10000000;  // 64 KB: timers, IPU, GIF, VIF, DMAC, INTC, SIF
constexpr uint32_t kVuMemory = 0x11000000;     // VU0/VU1 micro and data memory
constexpr uint32_t kGsPrivileged = 0x12000000; // PMODE ... CSR, IMR, SIGLBLID
constexpr uint32_t kScratchpadSize = 16u << 10;

// Guest main RAM's size: kRamSize, more with the bigger grid option (memory.cpp).
// Fast path stays inline so callers (DMAC tag/address checks) avoid the slow path's stack frame.
extern uint32_t g_ramSize;
uint32_t GuestRamSizeInit();
inline uint32_t GuestRamSize() { return g_ramSize ? g_ramSize : GuestRamSizeInit(); }
// A main RAM address as the DMAC (and IPU) reach it: the mirror bits off and, as on the PS2, wrapped
// at 32 MB, except where the guest RAM is bigger: the heap then runs past 32 MB, and textures and
// packets placed there are read where they are.
inline uint32_t RamPhys(uint32_t address)
{
    address &= 0x0FFFFFFFu;
    return address < GuestRamSize() ? address : address & (kRamSize - 1);
}
// True in the game process, where the launcher mapped everything above (memory.cpp says why it
// takes a relaunch).
bool GuestMemoryMapped();
// The launcher: starts this executable again with the guest memory mapped, waits, and returns
// its exit code.
int RunWithGuestMemory();

#if GT4_MACOS
} // namespace hal
extern "C" int64_t gt4_mirror_delta; // the image mirror (base + 0x60000000) minus the image
extern "C" void* gt4_guest_base; // src/platform/macos/guest_memory.cpp: guest address a is at gt4_guest_base + a
namespace hal
{
inline uint8_t* Ptr(uint32_t address) { return static_cast<uint8_t*>(gt4_guest_base) + address; }
// a game function's address as game code stores it: in the image's mirror (base + 0x60000000 + offset)
inline uint32_t GameCode(const void* f) { return uint32_t(uintptr_t(f) + uintptr_t(gt4_mirror_delta) - uintptr_t(gt4_guest_base)); }
// what Ptr undoes: the 4-byte address game code has for memory in the window (guest RAM, LowAlloc's blocks)
inline uint32_t GuestAddr(const void* p) { return p ? uint32_t(uintptr_t(p) - uintptr_t(gt4_guest_base)) : 0; }
bool MacMapGuestMemory();
#else
inline uint8_t* Ptr(uint32_t address) { return reinterpret_cast<uint8_t*>(uintptr_t(address)); }
inline uint32_t GameCode(const void* f) { return uint32_t(uintptr_t(f)); }
inline uint32_t GuestAddr(const void* p) { return uint32_t(uintptr_t(p)); }
#endif
}
