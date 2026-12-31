// Memory below 2 GB for what game code points at (docs/X64.md): its pointers are 4 bytes in the 64-bit build
// too, whose own allocations can lie anywhere.
#pragma once
#include <windows.h>
#include <cstddef>

namespace hal
{
// CreateThread for a thread that runs game code: in the 64-bit build its stack lies below 2 GB
// (nullptr: no room for it)
HANDLE CreateGameThread(size_t stack, LPTHREAD_START_ROUTINE entry, void* param);
// The same for a thread the game can't go on without: it starts, or the game stops and says why (what: whose it is)
HANDLE NeedGameThread(size_t stack, LPTHREAD_START_ROUTINE entry, void* param, const char* what);
#if defined(_M_X64) || GT4_MACOS
void* LowAlloc(size_t n);
void LowFree(void* p);
void LogLowMemory(const char* when); // how much is free below 2 GB, for the log
#endif
#if defined(_M_X64) && !GT4_MACOS
void HoldLowMemory(); // at the start of the game's process, before anything large: keeps the host's own memory out of there
struct LowRoom
{
    size_t free = 0, largest = 0;
};
LowRoom LowMemoryRoom();
#endif
}

namespace hal
{
// A text the host hands to game code (64-bit: copied below 2 GB, once per distinct text; 32-bit: as is)
const char* GameString(const char* s);
const char* GameBytes(const char* s, size_t length); // the same, its length given (a text with 0s in it)
}
