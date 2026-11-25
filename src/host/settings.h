#pragma once
// User settings, read from gt4.ini beside the executable (key = value, '#' comments).
// Unknown keys are logged and ignored; a missing file means defaults.
#include <cstdint>
#include <filesystem>
#include <string>

enum class AspectMode
{
    Native, // the window's own shape: 16:9, 21:9, 32:9 all draw edge to edge (ultrawide)
    Wide,   // 16:9, pillarboxed on wider displays (the PS2's widescreen mode)
    Classic // 4:3, the PS2's default picture
};

struct Settings
{
    uint32_t width = 1920;   // windowed client size; fullscreen uses the display's size
    uint32_t height = 1080;
    bool fullscreen = false; // borderless window over the current monitor
    bool vsync = true;
    // 0: no cap. The window shows each game frame as it is finished: GT4 simulates one step per
    // frame at the PS2's 59.94 Hz (the VBLANK clock, src/hal/kernel.cpp), so the game's speed does
    // not depend on this. A cap below 60 drops game frames from the display.
    uint32_t maxFps = 0;
    // Races at up to twice the game's rate: on steps the render threads have time for, the world is
    // drawn twice, half a step back (the game's own render time parameter, as GT3 Revisited does)
    // and at the step, half a frame apart. The simulation still steps 60 times a second; a missed
    // VBLANK gets a catch-up step, so race time keeps to real time.
    bool frameInterpolation = true;
    AspectMode aspect = AspectMode::Native;
    float renderScale = 1.0f; // internal resolution relative to the output (GS targets scale with it)
    std::filesystem::path disc; // the user's own GT4 disc image (SCUS-97328)

    // The game picture inside an output of outW x outH: the largest rectangle of the chosen
    // aspect, centred (x, y, w, h).
    void PictureRect(uint32_t outW, uint32_t outH, uint32_t& x, uint32_t& y, uint32_t& w, uint32_t& h) const;
    // Aspect ratio the game should project for at this output size (fed to the camera code).
    float ProjectionAspect(uint32_t outW, uint32_t outH) const;
};

Settings& GetSettings();
void LoadSettings(const std::filesystem::path& ini);
