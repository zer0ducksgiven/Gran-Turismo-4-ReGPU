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
    // Races at twice the game's rate: each step the world is drawn twice, half a step back (the
    // game's own render time parameter, as GT3 Revisited does) and at the step, half a frame apart. The simulation still steps 60 times a second; a missed
    // VBLANK gets a catch-up step, so race time keeps to real time.
    bool frameInterpolation = true;
    AspectMode aspect = AspectMode::Native;
    float renderScale = 1.0f; // internal resolution relative to the output (GS targets scale with it)
    // Clarity: GT4's full-screen passes (the field copy, the colour curves) read every sample of the
    // upscaled targets instead of one per GS pixel, and the picture reaches the window filtered
    // (sharp bilinear up, averaged down) instead of point sampled. Off: the PS2's own result.
    bool clarity = true;
    // GT4's flicker filter (the field buffer blended with itself a line lower): softens the picture
    // for an interlaced TV; off on a progressive screen.
    bool deflicker = false;
    // the right stick (or J/L/I/K) turns the race camera: in-car about the eye, the chase views
    // round the car (src/game/override/race/RaceBGMPS2_RacePS2Base/func_0033EAB8.cpp); off for GT4's
    // right-stick throttle option
    bool lookCamera = true;
    // Enhancements, sharp UI (ui_upscale = off | 1080p | 1440p): the menus', fonts' and HUD's 2D art
    // redrawn this many times larger on the GPU when first drawn (gs_renderer.cpp, UpscaledFor), from
    // the textures the game reads off the disc: 1 off, 3 for 1080p, 4 for 1440p
    uint32_t uiUpscale = 1;
    // Enhancements, PC font (ui_font = a font family, bundled in fonts beside the exe or installed, or a
    // .ttf/.otf file): with the sharp UI on, the game's text drawn from this font in place of the
    // upscaled glyphs (ui_font.cpp). Empty: off. TeX Gyre Adventor comes with the port.
    std::string uiFont = "TeX Gyre Adventor";
    std::filesystem::path disc; // the user's own GT4 disc image (SCUS-97328)

    // The game picture inside an output of outW x outH: the largest rectangle of the chosen
    // aspect, centred (x, y, w, h).
    void PictureRect(uint32_t outW, uint32_t outH, uint32_t& x, uint32_t& y, uint32_t& w, uint32_t& h) const;
    // Aspect ratio the game should project for at this output size (fed to the camera code).
    float ProjectionAspect(uint32_t outW, uint32_t outH) const;
};

Settings& GetSettings();
void LoadSettings(const std::filesystem::path& ini);
// ui_upscale's value (off, 1080p, 1440p, or 2-4) as the factor: 1 off
uint32_t ParseUiUpscale(std::string v);
