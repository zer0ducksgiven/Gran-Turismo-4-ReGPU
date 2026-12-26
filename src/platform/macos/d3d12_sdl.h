// The Mac presenter's way into the D3D12 stand-in (d3d12_sdl.cpp): the SDL3 GPU device behind it, and
// the window's picture.
#pragma once
#include <cstdint>
#include "d3d12.h"

struct SDL_Window;
struct SDL_GPUDevice;
struct SDL_GPUTexture;

namespace gpu_shim
{
bool Start(SDL_Window* window, bool debug); // the device, the window claimed for it
SDL_GPUDevice* Gpu();
ID3D12Device* Device();
ID3D12CommandQueue* Queue();
ID3D12Resource* MakeTexture(uint32_t w, uint32_t h, DXGI_FORMAT format, bool target); // (one reference, the caller's)
SDL_GPUTexture* Texture(ID3D12Resource* r);
void SetView(D3D12_CPU_DESCRIPTOR_HANDLE at, ID3D12Resource* r); // a render target view
bool Present(SDL_Window* window, ID3D12Resource* picture, int back = -1); // the picture scaled into the window, after the work sent so far
int FreeBack(); // the back buffer of three to draw the next picture into (-1: there is only one)
void DrainPresents(); // until the present thread has none of them
void WaitIdle();
// the last Present's GPU work (GT4_FRAMELOG): a token to ask about, freed by PresentDone once done (true)
void* LastPresentToken();
bool PresentDone(void* token);
int PipelinesLeft(); // Metal pipelines still being made ahead of the draws
uint64_t PresentsMade(); // pictures handed to the swapchain so far
int64_t ShownAs(uint64_t present); // the window picture that present became; -1: overtaken by a newer one, -2: not sent yet
}
