// macOS stand-ins for the Windows-only host parts (docs/MACOS-PLAN.md, phase 4): the window and the
// renderer (presenter.cpp, gs_renderer.cpp, old_renderer.cpp, sslight.cpp, ui_font.cpp), sound (audio.cpp),
// wheels, PlayStation pads and VR. They let the game run headless (GT4_HEADLESS) until the SDL3 window,
// SDL3 GPU renderer, SDL3 audio and SDL3 controllers take their places one by one.
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include <d3d12.h>
#include "hal/game_abi.h"
#include "host/audio.h"
#include "host/boot_screen.h"
#include "host/discord_relay.h"
#include "host/texpack_load.h"
#include "host/ui_font.h"
#include "host/gs_renderer.h"
#include "host/log.h"
#include "host/png.h"
#include "host/presenter.h"
#include "host/ps_pad.h"
#include "host/settings.h"
#include "host/sslight.h"
#include "host/wheel.h"
#include "host/xr.h"

// ---- window and presenting (presenter.cpp): the rest is in sdl_host.cpp ----
bool PresenterGamePointerShown() { return false; }
bool PresenterRaceMenuClick() { return false; }
bool PresenterRaceMenuUp() { return false; }
void PresenterKeyInput() {}

extern "C" int GT4_GAME_ABI gt4_mouse_moved(float*, float*) { return 0; }
extern "C" void GT4_GAME_ABI gt4_mouse_pointer_shown() {}
extern "C" int GT4_GAME_ABI gt4_mouse_mode() { return 0; }
extern "C" int GT4_GAME_ABI gt4_mouse_pointer_wanted() { return 0; }
extern "C" int GT4_GAME_ABI gt4_race_menu_mouse(float*, float*) { return 0; }
extern "C" void GT4_GAME_ABI gt4_race_menu_over(int) {}
extern "C" int GT4_GAME_ABI gt4_mouse_left_held() { return 0; }
extern "C" void GT4_GAME_ABI gt4_mouse_native_click(int) {}
extern "C" int GT4_GAME_ABI gt4_mouse_ui_buttons() { return 0; }

// ---- the renderer (gs_renderer.cpp, old_renderer.cpp, sslight.cpp, ui_font.cpp) ----
bool OldRenderer() { return false; }
bool SsLightRtOn(ID3D12Device*) { return false; }
bool SsLightOn() { return false; }
void XrEyeSize(uint32_t& w, uint32_t& h) { w = h = 0; }
void XrSubmitPair(ID3D12Resource*, uint32_t) {}
void XrSubmitFlat(ID3D12Resource*) {}
bool XrWantsFlat() { return false; }

// ---- pictures drawn with Windows' fonts and image decoders (boot_screen.cpp's GDI, ui_font.cpp's DirectWrite,
// texpack_load.cpp's WIC): none on the Mac yet ----
void BootArtLoad() {}
void BootScreenPreview(const char*) {}
// (BootScreenCompose: boot_screen_mac.cpp)
// (one clear pixel: the renderer makes a texture of the size it is given, and Metal has none of 0 x 0)
static void NoPicture(uint32_t& w, uint32_t& h, std::vector<uint8_t>& rgba) { w = h = 1, rgba.assign(4, 0); }
void ShaderPanelCompose(float, const ShaderPanelInfo&, uint32_t& w, uint32_t& h, std::vector<uint8_t>& rgba) { NoPicture(w, h, rgba); }
void MouseToastCompose(float, uint32_t& w, uint32_t& h, std::vector<uint8_t>& rgba) { NoPicture(w, h, rgba); }
void ChaseChipCompose(float, uint32_t& w, uint32_t& h, std::vector<uint8_t>& rgba) { NoPicture(w, h, rgba); }
void ChasePageCompose(float, const ChasePageRow*, int, int, bool, uint32_t& w, uint32_t& h, std::vector<uint8_t>& rgba) { NoPicture(w, h, rgba); }
void SeatChipCompose(float, uint32_t& w, uint32_t& h, std::vector<uint8_t>& rgba) { NoPicture(w, h, rgba); }
void SeatPageCompose(float, const ChasePageRow*, int, int, uint32_t& w, uint32_t& h, std::vector<uint8_t>& rgba) { NoPicture(w, h, rgba); }
void LiveryPageCompose(float, const ChasePageRow*, int, int, uint32_t& w, uint32_t& h, std::vector<uint8_t>& rgba) { NoPicture(w, h, rgba); }
void VrHudPageCompose(float, const ChasePageRow*, int, int, uint32_t& w, uint32_t& h, std::vector<uint8_t>& rgba) { NoPicture(w, h, rgba); }
void TriplePageCompose(float, const ChasePageRow*, int, int, uint32_t& w, uint32_t& h, std::vector<uint8_t>& rgba) { NoPicture(w, h, rgba); }
void DebugPanelCompose(float, const char*, const char*, const char (*)[32], int, int, uint32_t& w, uint32_t& h, std::vector<uint8_t>& rgba) { NoPicture(w, h, rgba); }
bool LoadPackImage(const std::filesystem::path&, uint32_t, PackImage&, const char*& why) { why = "no image decoder on the Mac yet"; return false; }
void MakePackImage(std::vector<uint8_t>, uint32_t, uint32_t, PackImage&) {}
std::vector<UiGlyphImage> UiFontGlyphs(uint64_t, const hal::GsTexture&, uint32_t, uint64_t& id) { id = 0; return {}; }
const std::wstring& UiFontName() { static const std::wstring none; return none; }
D3D12_CPU_DESCRIPTOR_HANDLE SsLightDepthCopy(ID3D12Device*, ID3D12GraphicsCommandList*, ID3D12Resource*, UINT, UINT) { return {}; }
ID3D12Resource* SsLightDepthCopyTexture() { return nullptr; }
void SsLightPrepare(ID3D12Device*, bool) {}
void SsLightDraw(ID3D12Device*, ID3D12GraphicsCommandList*, ID3D12Resource*, D3D12_CPU_DESCRIPTOR_HANDLE, ID3D12Resource*, const SsLightFrame&, bool, const float*, UINT, UINT) {}
extern "C" void GT4_GAME_ABI gt4_ui_font_seen(const void*, uint64_t) {}

// ---- the GPU kept awake in menus (gpu_warm.cpp): never with graphics that share the processor's memory, as a Mac's do ----
void GpuWarmTouched() {}
void GpuKeepWarm() {}

// ---- Linux Discord from under Wine (discord_relay.cpp) ----
bool UnderWine() { return false; }
bool DiscordRelay::Open(const std::string&) { return false; }
void DiscordRelay::Close() {}
bool DiscordRelay::Write(const void*, size_t) { return false; }
int DiscordRelay::Read(void*, size_t) { return -1; }

// ---- wheels (wheel.cpp, DirectInput) ----
bool WheelPresent() { return false; }
bool WheelRead(WheelInput&) { return false; }
void WheelEffectSet(int, const uint8_t*) {}
void WheelEffectRun(int, bool) {}
void WheelEffectDestroy(int) {}
void WheelSettingsChanged() {}
int WheelProbe(const wchar_t*, double) { return 1; }
int WheelWatch() { return 1; }
int WheelPull(const wchar_t*) { return 1; }
extern "C" void GT4_GAME_ABI gt4_wheel_gear_shown(int) {}
extern "C" int GT4_GAME_ABI gt4_wheel_handbrake(void) { return 0; }
extern "C" int GT4_GAME_ABI gt4_wheel_shift(void) { return 0; }
extern "C" int GT4_GAME_ABI gt4_wheel_rig(int* clutch, int* lever) { *clutch = *lever = 0; return 0; }

// ---- VR (xr.cpp, OpenXR on D3D12) ----
void XrStart() {}
bool XrStereoActive() { return false; }
uint32_t XrTakePoses() { return 0; }
bool XrPoses(uint32_t, XrEyePoses&) { return false; }
int64_t XrDisplayPeriodNs() { return 0; }

