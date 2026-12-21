#pragma once
// The nodes our pages in the game's menus are made of (script_patch.h), in the game's own fonts and colours.
#include <initializer_list>
#include <string>

#include "hal/script_patch.h"

namespace hal::rygar
{
inline std::string N(int n) { return std::to_string(n); }
inline std::string Rect(int x, int y, int w, int h) { return N(x) + " " + N(y) + " " + N(w) + " " + N(h); }
inline std::string Rgba(int r, int g, int b, int a) { return "RGBA {" + N(r) + " " + N(g) + " " + N(b) + " " + N(a) + "}\n"; }
inline std::string Plain(const char* name, const std::string& rect, const std::string& rgba, const std::string& more = {})
{
    return script::Node("ColorFace", script::Box(name, rect, more + "color [1] {\n" + rgba + "}\n"));
}
inline std::string Shade(const char* name, const std::string& rect, std::initializer_list<std::string> corners) // top left, top right, bottom right, bottom left
{
    std::string c;
    for (const std::string& k : corners)
        c += k;
    return script::Node("ColorFace", script::Box(name, rect, "color [4] {\n" + c + "}\n"));
}
inline std::string Words(const char* name, const std::string& rect, const std::string& rgba, const char* font, const char* align, const char* scale, const std::string& more = {}, const std::string& text = {})
{
    return script::Node("TextFace", script::Box(name, rect, "text_color " + rgba + "font string {\"" + font + "\"}\nalign digit {" + align + "}\nscale_x digit {" + scale + "}\nscale_y digit {" + scale + "}\n" + more +
        (text.empty() ? "" : "text string {\"" + text + "\"}\n")));
}
// The head of a page as GT4's own have it: the shade under its title, and a band for a line of ours
inline script::Lines Head()
{
    return {
        Shade("ColorFace0", "0 0 640 80", { Rgba(0, 0, 0, 50), Rgba(0, 0, 0, 25), Rgba(0, 0, 0, 0), Rgba(0, 0, 0, 0) }),
        Shade("ColorFace", "0 0 640 47", { Rgba(72, 123, 160, 255), Rgba(72, 123, 160, 12), Rgba(72, 123, 160, 0), Rgba(72, 123, 160, 101) }),
        Shade("ColorFace2", "0 47 320 32", { Rgba(121, 121, 127, 25), Rgba(20, 20, 20, 127), Rgba(20, 20, 20, 127), Rgba(121, 121, 127, 25) }),
        Shade("ColorFace1", "320 47 320 32", { Rgba(20, 20, 20, 127), Rgba(121, 121, 127, 25), Rgba(121, 121, 127, 25), Rgba(20, 20, 20, 127) }),
    };
}
// ASK("x") in a script  ->  main::menu::MUtility::GetFormatString("@rygar", "<of>|x"): what the host is asked (scripts.cpp)
inline std::string HostCalls(std::string text, const std::string& ask, const std::string& of)
{
    const std::string was = ask + "(\"";
    for (size_t at; (at = text.find(was)) != text.npos;)
        text.replace(at, was.size(), "main::menu::MUtility::GetFormatString(\"@rygar\", \"" + of + "|");
    return text;
}
}
