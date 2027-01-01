#pragma once
// Window and D3D12 swap chain. The swap chain always matches the window's client area in physical
// pixels, so any resolution and any aspect (ultrawide included) is drawn at native size; the game
// picture is placed inside it by Settings::PictureRect. Structure follows ReGPU's presenter
// (src/render/presenter.cpp there), without its Xenos coupling.
#include <cstdint>

struct ID3D12Device;
struct ID3D12CommandQueue;
struct ID3D12GraphicsCommandList;
struct ID3D12Resource;
struct ID3D12Object;
struct ID3D12Fence;

bool PresenterInit();
// Pumps window messages; false once the window is closed.
bool PresenterPump();
// Current output size (the swap chain).
void PresenterOutputSize(uint32_t& width, uint32_t& height);
// Draws a frame. Until the GS back end exists this is a calibration image: black bars, the game
// picture rectangle, and the 4:3 and 16:9 areas inside it.
void PresenterDrawTestFrame(uint64_t frame);
void PresenterShutdown();

// A frame drawn by someone else (the GS renderer): the command list is open, the back buffer is
// cleared to black and bound for rendering at `rtv`; EndFrame submits and presents. Begin returns
// null when the window is minimised (then skip the frame and do not call End).
struct D3D12_CPU_DESCRIPTOR_HANDLE;
ID3D12GraphicsCommandList* PresenterBeginFrame(D3D12_CPU_DESCRIPTOR_HANDLE& rtv);
void PresenterEndFrame();
// The next PresenterEndFrame runs its picture's work but presents nothing (triple screen: the left and
// centre screens' passes go into the wide picture, presented with the right one's)
void PresenterHoldPresent();
void PresenterWaitIdle();
// the fence value the last PresenterEndFrame signalled, and whether the GPU has passed a value
uint64_t PresenterLastFence();
void PresenterWaitFence(uint64_t value); // until the GPU has done the work signalled with that value
bool PresenterFenceDone(uint64_t value);
uint64_t PresenterDoneFence(); // the last value it has passed
// Any fence of this device's, until it says value. A lost device, or a GPU that is stuck, ends the game with the log saying why
void PresenterFenceWait(ID3D12Fence* fence, uint64_t value, const char* what);
// Takes over a reference (ComPtr::Detach) to something the GPU may still use, also in the list being written: let go when it
// has done all of that
void PresenterRetire(ID3D12Object* object);
// What a GPU page fault's log calls it (LogDred)
template<class T> void PresenterName(const T& object, const wchar_t* name) { if (object) object->SetName(name); }
// How many pictures a game frame (1/59.94 s) the screen can show: 0 when there is no limit
// (vsync off: pictures tear in as they come), else its refresh over the PS2's, at least 1.
unsigned PresenterPicturesPerFrame();
// GT4_PRESENTLOG=file.csv: every picture presented, menus too (tools/presentlog.py). What the next one is: kind 0 a new frame's
// own, 1 one between two frames, 2 a frame shown again; the pictures its frame has (below 0: why it has none between, InBetweenPlan), its primitives, frames merged
// (shows: the moment of the game's motion it shows, steady_clock ns of the VBLANK it was drawn for: tools/menumotion.py)
void PresenterNext(int kind, int pictures, uint32_t prims, uint32_t merged, double shows = 0);
// the next picture presented is an uncapped race's (its number, hal::GsFrame::racePic; 0: none): when the GPU has done it, hal::RacePicShown
void PresenterRacePic(uint64_t n);
// Time spent waiting on a vsynced screen (for a back buffer, in Present, at a simulated refresh),
// all told, in ns: a picture's own cost leaves it out (the renderer's in-between pictures are
// paced by their due times, not by how long the screen held the last one back)
int64_t PresenterPacedNs();
// The GPU time of the pictures retired since the last call (their command lists, timestamped):
// mean and max per picture, and the time spent waiting for a buffer's last picture to retire.
// False when the GPU cannot time them.
bool PresenterGpuStats(double& meanMs, double& maxMs, double& waitMs, unsigned& pictures);
// every picture's GPU time (us) and the pictures timed, so far (the high frame rate loop's load)
void PresenterGpuBusy(uint64_t& us, uint64_t& pictures);
// the GPU's time for one of the game's frames lately, in ms, however many a picture had (0: not known; any thread)
double PresenterGpuFrameMs();
uint64_t PresenterGpuSent();                 // the last presented picture's fence value
bool PresenterGpuReached(uint64_t fence);    // and whether the GPU is through with one
unsigned PresenterGpuPending();
bool PresenterInFront(); // the window in use (a hidden test run's: always)
void GpuKeepWarm();     // a menu's frame: the GPU's clocks kept up while it is in use (gpu_warm.cpp)
void GpuWarmTouched();  // something pressed or pointed at
bool PresenterGpuBound();
// GT4_GPU_SECTIONS: a GPU timestamp tagged (source line << 16 | target), summed to the next one
void PresenterGpuMark(uint32_t tag);
void PresenterGpuSectionsLog();
// GT4_PROF: the render thread's time by phase, in the "phases:" log every 5 s: what ran since the last call goes to `name`
void PhaseMark(const char* name);
// Around any other command (a copy, a clear, a barrier), after a GPU hang only: the GPU notes it as it does a draw.
extern bool g_presenterOps;
void PresenterOp(int line);
void PresenterOpDone();
// list->DrawInstanced(vertices, 1, 0, 0), noted for the log a GPU hang leaves (LogDred): the caller's line and
// what tells the draw apart (the GS renderer's: frame buffer, texture, pipeline, size in pixels)
void PresenterDraw(ID3D12GraphicsCommandList* list, int line, uint32_t vertices, uint32_t fbp = 0, uint32_t tbp = 0, uint32_t pipeline = 0, uint32_t w = 0,
                   uint32_t h = 0);
void PresenterPaceLog(); // GT4_PROF: the time between presents
// GT4_FRAMELOG=file.csv: a line for every picture of an uncapped race (tools/framelog.py reads it)
struct FrameLogLine { uint64_t n = 0; int64_t start = 0, end = 0, world = 0, closed = 0, taken = 0, ready = 0, picked = 0; uint32_t prims = 0, merged = 0, first = 0; };
bool PresenterFrameLogOn();
void PresenterFrameLog(const FrameLogLine& line); // the picture PresenterBeginFrame starts next
// the GPU time of the last picture retired
bool PresenterKeepPicture(); // before PresenterBeginFrame
double PresenterLastGpuMs();
// F9 pressed since the last call (the renderer's picture capture: GT4_SHOT_SEQ's, on demand)
bool PresenterTakeCapture();
ID3D12Resource* PresenterBackBuffer(); // the one bound by BeginFrame
D3D12_CPU_DESCRIPTOR_HANDLE PresenterBackBufferRtv(); // its render target view

// Mouse input for the pad (hal/iop_pad.cpp), from the game window's messages: wheel notches since the
// last call (vertical: + up; horizontal: + right, Shift+wheel counts as horizontal), and the buttons
// held over the window (bit 0 left, bit 1 right, bit 2 middle).
int PresenterTakeWheel(bool horizontal);
// the game window (an HWND), null before PresenterInit: the steering wheel needs it for force feedback
void* PresenterWindow();
// Borderless fullscreen on or off (Alt+Enter's), from any thread
bool PresenterIsFullscreen();
void PresenterSetFullscreen(bool on);
unsigned PresenterMouseButtons();
// When a key was pressed in the window (GetTickCount's clock): each press once, 0 when there is none left
uint32_t PresenterTakeKeyPress(int vk);
// Where the mouse is on the game's picture: 0..1 across and down (outside it: below 0 or above 1)
bool PresenterMousePicture(float& u, float& v);
// The mouse buttons held, none swallowed by the click that hands the menus to the mouse (bit 0 left)
unsigned PresenterMouseRaw();
// Whether the game drew its own menu pointer lately (the left button is then the game's mouse click).
bool PresenterGamePointerShown();
// Whether a left click is Cross: always, except in a race menu with the pointer off its buttons.
bool PresenterRaceMenuClick();
// Whether a race menu (the pause menu, say) is up: its navigator ran in the last 250 ms.
bool PresenterRaceMenuUp();
// A key or pad button was pressed: the menu pointer follows the focus again (mouse mode ends).
void PresenterKeyInput();
// Whether to show the toast asking for a click to switch the menus to the mouse (it was moved while
// the controller or keyboard drives them).
bool PresenterMouseToast();

// A failed D3D12 call: logs a lost device's reason (and DRED's page fault) or the video memory in
// use, then stops the game with a message that says which it was.
[[noreturn]] void PresenterGpuFailure(const char* what, long hr);
void PresenterLogVideoMemory();
// The video memory the OS gives this process (DXGI budget, local segment), bytes; 0 when unknown
unsigned long long PresenterVideoMemoryBudget();
// Whether the chosen adapter is integrated / shared-memory graphics (UMA, <=512 MB dedicated VRAM, or AMD APU under vkd3d)
bool PresenterIntegratedGpu();

struct PresenterPerf
{
    double fps = 0.0;
    double lastGpuMs = 0.0;
    double meanGpuMs = 0.0;
    double waitMs = 0.0;
    uint64_t pictures = 0;
    uint64_t gpuBusyUs = 0;
    uint64_t gpuTimedPictures = 0;
    unsigned pendingGpu = 0;
    bool gpuBound = false;
    uint32_t width = 0, height = 0;
    uint64_t vramLocalUsed = 0, vramLocalBudget = 0;
    uint64_t vramSharedUsed = 0, vramSharedBudget = 0;
};
PresenterPerf PresenterGetPerf();

ID3D12Device* RenderDevice();
ID3D12CommandQueue* RenderQueue();
