// The EE kernel, natively (src/hal/kernel.cpp).
#pragma once
#include <chrono>
#include <cstdint>

namespace hal
{
// INTC causes
constexpr int kIntcGs = 0, kIntcSbus = 1, kIntcVblankStart = 2, kIntcVblankEnd = 3, kIntcVif1 = 5;
void KernelPoll(); // a game thread busy on a device: take pending interrupts now, as the EE would
bool IntcEnabled(int cause); // the cause's INTC mask bit (EnableIntc / DisableIntc)
void KernelBarrier(); // returns once no interrupt handler or kernel call is in progress
void RaiseIntc(int cause); // from a device thread: the game's INTC handlers run at the next kernel entry or tick

struct VideoMode
{
    int interlace = 1, mode = 2 /* NTSC */, field = 1;
};
VideoMode GetVideoMode();
void SetVideoMode(int interlace, int mode, int field);

void KernelInit();      // before the game's start-up sequence, on the thread that runs it
void KernelDescribe();  // log the threads (watchdog)
uint64_t VsyncCount();
std::chrono::steady_clock::time_point LastVblankTime(); // when the last VBLANK was due
// Game time in seconds: vsyncs / 59.94. The test aids (GT4_INPUT, GT4_SHOT, GT4_RUN_SECONDS)
// run on it, so a scripted route lands on the same frames whatever the speed or host load.
double GameSeconds();
// GT4_SPEED_PC=<hex PS2 address> (test runs): the first native call through that code pointer
// marks the game time and ends GT4_SPEED there; MarkSeconds is that time, or -1 before it
void NoteCodePointer(uint32_t pc);
double MarkSeconds();
uint32_t ThreadFuncOfHost(unsigned long tid); // the entry of the game thread a host thread runs (0: none)
}
