#include "settings.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <fstream>

#include "log.h"

namespace
{
Settings g_settings;

std::string Trim(std::string s)
{
    auto notSpace = [](unsigned char c) { return !std::isspace(c); };
    s.erase(s.begin(), std::find_if(s.begin(), s.end(), notSpace));
    s.erase(std::find_if(s.rbegin(), s.rend(), notSpace).base(), s.end());
    return s;
}

bool ParseBool(const std::string& v) { return v == "1" || v == "true" || v == "yes" || v == "on"; }

float AspectOf(AspectMode mode, float native)
{
    switch (mode)
    {
    case AspectMode::Wide: return 16.0f / 9.0f;
    case AspectMode::Classic: return 4.0f / 3.0f;
    default: return native;
    }
}
}

Settings& GetSettings() { return g_settings; }

// ui_upscale: the display it is for (1080p: 3x the PS2's art, 1440p: 4x), or the factor itself (2-4)
uint32_t ParseUiUpscale(std::string v)
{
    std::transform(v.begin(), v.end(), v.begin(), [](unsigned char c) { return char(std::tolower(c)); });
    if (v == "1080p" || v == "1080")
        return 3;
    if (v == "1440p" || v == "1440")
        return 4;
    const unsigned long n = std::strtoul(v.c_str(), nullptr, 10);
    return n >= 2 && n <= 4 ? uint32_t(n) : 1;
}

void Settings::PictureRect(uint32_t outW, uint32_t outH, uint32_t& x, uint32_t& y, uint32_t& w, uint32_t& h) const
{
    const float native = outH ? float(outW) / float(outH) : 1.0f;
    const float want = std::min(AspectOf(aspect, native), native); // never wider than the output
    if (want >= native - 1e-4f)
    {
        x = 0, y = 0, w = outW, h = outH;
        return;
    }
    // Narrower than the output: pillarbox. (A wider-than-output aspect is never letterboxed:
    // the picture always fills the height.)
    w = std::max<uint32_t>(1, uint32_t(float(outH) * want + 0.5f));
    h = outH;
    x = (outW - w) / 2;
    y = 0;
}

float Settings::ProjectionAspect(uint32_t outW, uint32_t outH) const
{
    uint32_t x, y, w, h;
    PictureRect(outW, outH, x, y, w, h);
    return h ? float(w) / float(h) : 4.0f / 3.0f;
}

void LoadSettings(const std::filesystem::path& ini)
{
    std::ifstream in(ini);
    if (!in)
    {
        Log("settings: %s not found, using defaults", ini.string().c_str());
        return;
    }
    Settings& s = g_settings;
    std::string line;
    while (std::getline(in, line))
    {
        if (auto hash = line.find('#'); hash != std::string::npos)
            line.resize(hash);
        const auto eq = line.find('=');
        if (eq == std::string::npos)
            continue;
        std::string key = Trim(line.substr(0, eq)), value = Trim(line.substr(eq + 1));
        std::transform(key.begin(), key.end(), key.begin(), [](unsigned char c) { return char(std::tolower(c)); });
        if (key == "width") s.width = uint32_t(std::strtoul(value.c_str(), nullptr, 10));
        else if (key == "height") s.height = uint32_t(std::strtoul(value.c_str(), nullptr, 10));
        else if (key == "fullscreen") s.fullscreen = ParseBool(value);
        else if (key == "vsync") s.vsync = ParseBool(value);
        else if (key == "max_fps") s.maxFps = uint32_t(std::strtoul(value.c_str(), nullptr, 10));
        else if (key == "frame_interpolation") s.frameInterpolation = ParseBool(value);
        else if (key == "render_scale") s.renderScale = std::clamp(float(std::atof(value.c_str())), 0.25f, 8.0f);
        else if (key == "clarity") s.clarity = ParseBool(value);
        else if (key == "deflicker") s.deflicker = ParseBool(value);
        else if (key == "look_camera") s.lookCamera = ParseBool(value);
        else if (key == "ui_upscale") s.uiUpscale = ParseUiUpscale(value);
        else if (key == "ui_font") s.uiFont = value;
        else if (key == "disc") s.disc = value;
        else if (key == "aspect")
            s.aspect = value == "16:9" ? AspectMode::Wide : value == "4:3" ? AspectMode::Classic : AspectMode::Native;
        else
            Log("settings: unknown key '%s'", key.c_str());
    }
    s.width = std::max<uint32_t>(s.width, 320);
    s.height = std::max<uint32_t>(s.height, 240);
    Log("settings: %ux%u%s, aspect %s, vsync %d, max fps %u (0: none), frame interpolation %d, scale %.2f, ui upscale %ux, ui font '%s'", s.width, s.height, s.fullscreen ? " fullscreen" : "",
        s.aspect == AspectMode::Native ? "native" : s.aspect == AspectMode::Wide ? "16:9" : "4:3", s.vsync, s.maxFps, s.frameInterpolation, s.renderScale, s.uiUpscale, s.uiFont.c_str());
}

// the race camera override asks (game code cannot include the host headers)
extern "C" int gt4_look_camera(void)
{
    return GetSettings().lookCamera ? 1 : 0;
}
