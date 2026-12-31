#pragma once
// How many of the menus' frames may go to the renderer as one picture (FinishBuilding, gs.cpp).
//
// A frame the renderer has not taken yet is drawn with the next one, so that a renderer that was held up, or a screen
// slower than the game (max_fps under 60), doesn't hold the game back. But all of both is drawn: where the GPU is what is
// slow, a picture of two frames takes twice as long, in which three more come, and so on up to the most there may be. A
// garage's car (GT4 draws it four times a frame) took graphics in a processor 18 ms, and was shown 12 times a second, four
// frames in each, not 54. Merging can't make up for time there, so the GS waits for the renderer.
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>

namespace hal
{
constexpr double kGpuSlowMs = 14.0; // the GPU's time for a frame from which on it hardly keeps up with 60 a second

// gpuMs: the GPU's time for one of the game's frames (0: not known); maxFps: the cap on what is shown (0: none)
inline unsigned MergeMost(unsigned most, double gpuMs, unsigned maxFps)
{
    if (gpuMs < kGpuSlowMs)
        return most;
    // (a cap under 60: as many frames as the GPU draws anyway in the time a picture is up)
    const double shown = maxFps && maxFps < 60 ? 1000.0 / maxFps : 0.0;
    return std::min(most, std::max(1u, unsigned(std::floor(shown / gpuMs))));
}
// that time, followed from picture to picture: one of `frames` frames took the GPU `ms`
inline double FollowGpuMs(double was, double ms, unsigned frames)
{
    const double one = ms / std::max(frames, 1u);
    return was > 0 ? was + (one - was) * 0.25 : one;
}
// test runs: the GPU taken to need this many ms more for each of the menus' frames (0: as it is)
inline std::atomic<uint32_t> testMenuSlowMs{ 0 };
}
