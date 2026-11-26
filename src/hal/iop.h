// The IOP side, natively (src/hal/iop.cpp).
#pragma once
#include <cstdint>

namespace hal
{
// A native RPC server: answers function `fno` with `send` in and `recv` out, returns 0 on success.
using RpcServer = int (*)(uint32_t fno, void* send, uint32_t ssize, void* recv, uint32_t rsize);

void RegisterRpcServer(uint32_t sid, RpcServer server);
bool BindRpc(uint32_t client, uint32_t sid);
int CallRpc(uint32_t client, uint32_t fno, uint32_t mode, void* send, uint32_t ssize, void* recv, uint32_t rsize);
// The IOP's 2 MB of RAM: what sceSifSetDma sends lands here (the sound driver's banks and streams)
constexpr uint32_t kIopRamBytes = 2u << 20;
uint8_t* IopRam();
// sceSifSetDma: n transfers {EE address, IOP address, size, mode}
void SifSetDma(const uint32_t* transfers, uint32_t n);
}

extern "C"
{
// called from the game library's native SIF layer (src/game/runtime/sif_native.c)
int gt4_sif_bind(uint32_t client, uint32_t sid);
int gt4_sif_call(uint32_t client, uint32_t fno, uint32_t mode, void* send, uint32_t ssize, void* recv, uint32_t rsize);
}

namespace hal
{
void CdvdInit(const wchar_t* disc); // src/hal/iop_cdvd.cpp
void PadInit(); // src/hal/iop_pad.cpp
void PdiInit(); // src/hal/iop_cdvd.cpp
void McInit(); // src/hal/iop_mc.cpp
void SoundInit(); // src/hal/iop_sound.cpp
}
