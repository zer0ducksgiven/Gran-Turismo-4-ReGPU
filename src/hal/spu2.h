// The SPU2 (the PS2's sound processor), natively: 2 cores x 24 voices playing ADPCM from 2 MB of
// sound RAM with ADSR envelopes, mixed to 48 kHz stereo. It is driven the way the IOP's libsd
// drives the chip (sceSdSetParam/SetSwitch/SetAddr entries, voice transfers into sound RAM): the
// sound driver's RPC servers (src/hal/iop_sound.cpp) call these on the game's behalf, and the host's
// audio thread (src/host/audio.cpp) pulls the mix.
#pragma once
#include <cstdint>

namespace hal::spu2
{
// libsd entry encodings (the low bit is the core; voice parameters carry the voice in bits 1-5)
constexpr uint16_t kVoice(uint16_t v) { return uint16_t(v << 1); }
enum : uint16_t
{
    VP_VOLL = 0x0000, VP_VOLR = 0x0100, VP_PITCH = 0x0200, VP_ADSR1 = 0x0300, VP_ADSR2 = 0x0400,
    VP_ENVX = 0x0500, VP_VOLXL = 0x0600, VP_VOLXR = 0x0700,
    VA_SSA = 0x2040, VA_LSAX = 0x2140, VA_NAX = 0x2240,
    P_MMIX = 0x0180, P_MVOLL = 0x0980, P_MVOLR = 0x0A80, P_EVOLL = 0x0B80, P_EVOLR = 0x0C80,
    P_AVOLL = 0x0D80, P_AVOLR = 0x0E80, P_BVOLL = 0x0F80, P_BVOLR = 0x1080, P_MVOLXL = 0x1180, P_MVOLXR = 0x1280,
    S_PMON = 0x1380, S_NON = 0x1480, S_KON = 0x1580, S_KOFF = 0x1680, S_ENDX = 0x1780,
    S_VMIXL = 0x1880, S_VMIXEL = 0x1980, S_VMIXR = 0x1A80, S_VMIXER = 0x1B80,
    A_ESA = 0x1C80, A_EEA = 0x1D80, A_TSA = 0x1E80, A_IRQA = 0x1F80,
    C_EFFECT_ENABLE = 1 << 1, C_IRQ_ENABLE = 2 << 1, C_MUTE_ENABLE = 3 << 1, C_NOISE_CLK = 4 << 1, C_SPDIF_MODE = 5 << 1,
};

void SetParam(uint16_t entry, uint16_t value);
uint16_t GetParam(uint16_t entry);
void SetSwitch(uint16_t entry, uint32_t value);
uint32_t GetSwitch(uint16_t entry);
void SetAddr(uint16_t entry, uint32_t byteAddr);
uint32_t GetAddr(uint16_t entry);
void SetCoreAttr(uint16_t entry, uint16_t value);
uint16_t GetCoreAttr(uint16_t entry);
// sceSdSetEffectAttr: reverb mode (0 off .. 9), depth and the echo/delay modes' delay and feedback;
// clear zeroes the work area (which ends at the core's EEA, so set that first)
void SetEffect(int core, int mode, int16_t depthL, int16_t depthR, int delay, int feedback, bool clear);

// sound RAM (2 MB), byte addresses
void WriteRam(uint32_t byteAddr, const void* src, uint32_t bytes);
void ReadRam(uint32_t byteAddr, void* dst, uint32_t bytes);

// The core's next n frames at 48 kHz, interleaved stereo (the audio thread)
void Mix(int16_t* out, uint32_t frames);
// Core 0 or 1's direct input (the "sound data input" a block transfer streams: BGM, movie audio):
// stereo 16-bit frames queued for playback, mixed at the core's AVOL/BVOL.
void QueueInput(int core, const int16_t* frames, uint32_t count);
uint32_t InputQueued(int core);
// A source mixed after the cores at unity gain: the BGM stream server's music (src/hal/iop_bgm.cpp),
// pulled in n 48 kHz stereo frames on the audio thread.
void SetMusic(void (*pull)(int16_t* out, uint32_t frames));
}
