#pragma once
// CORE.GT4: Polyphony's packed PS2 executable. Retail GT4 (SCUS-97328) is not encrypted:
//   u16 boot flags, u32 unpacked size, raw deflate
// and unpacked:
//   u16 hash size, hash, u16 hash size, hash, i32 section count, u32 entry,
//   sections: u32 EE address, i32 size, bytes
// (format: gt4-decomp tools/core2elf.py and the Gran Turismo Modding Hub).
//
// The port does not run this code; it is read for the data the game's C++ expects at fixed
// addresses (tables, vtables, VU1 microcode for the translator) until all of it is lifted to source.
#include <cstdint>
#include <string>
#include <vector>

struct CoreSection
{
    uint32_t address = 0;
    std::vector<uint8_t> bytes;
};

struct CoreImage
{
    uint16_t bootFlags = 0;
    uint32_t entry = 0;
    std::vector<CoreSection> sections;
};

// False (with a reason) if the file is not a retail-format CORE.
bool UnpackCore(const std::vector<uint8_t>& packed, CoreImage& out, std::string& error);
