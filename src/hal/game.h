#pragma once
// The native game code: loading its data, relocating code pointers, starting it (game.cpp).
#include <cstdint>
#include <filesystem>

namespace hal
{
// The native function for a PS2 function address, or null.
void* NativeFunction(uint32_t ps2Address);
// Replaces PS2 code addresses in guest memory [first, last) by native ones; returns how many.
uint32_t RelocateCodePointers(uint32_t first, uint32_t last);
// CORE.GT4's data at its addresses, code pointers relocated.
bool LoadGame(const std::filesystem::path& disc);
// Runs the PS2 start-up sequence on the game thread.
bool StartGame();
bool GameRunning();
unsigned StubCalls();
}
