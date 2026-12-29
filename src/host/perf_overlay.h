// The frame rate overlay (perf_overlay in gt4.ini, GT4_PERF_OVERLAY=1, F8 in the game): frames a second,
// frame times and a graph of the last few seconds' frame times, over the top middle of the window.
// Drawn on the CPU with its own pixel font (no system fonts), so it is the same on Windows and the Mac.
#pragma once
#include <cstdint>
#include <vector>

bool PerfOverlayOn();
void PerfOverlayToggle(); // F8: on or off until the game closes (gt4.ini keeps its own value)
// a picture was shown now (the renderer, once a presented picture)
void PerfOverlayNote();
// the panel, its own size at this scale (1 = 1080 lines), RGBA8
void PerfOverlayCompose(float scale, uint32_t& w, uint32_t& h, std::vector<uint8_t>& rgba);
