// The widget text of GT4's menu projects (.mproject), for the pages the port adds to them: the ReGPU Options
// (regpu_menu.cpp) and the co-op lobby (coop_lobby.cpp).
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <initializer_list>
#include <string>
#include <vector>

namespace menu_text
{
#define DW "DesignWork/"
inline std::string Rect(double x, double y, double w, double h)
{
    const auto n = [](double v) { return std::to_string(int(std::lround(v))); };
    return " geometry rectangle {" + n(x) + " " + n(y) + " " + n(w) + " " + n(h) + "}\n";
}
inline std::string Name(const std::string& s) { return " name string {\"" + s + "\"}\n"; }
inline std::string Words(const std::string& s) { return " text string {\"" + s + "\"}\n"; }
inline std::string Children(const std::vector<std::string>& c)
{
    std::string t = " children [" + std::to_string(c.size()) + "] {\n";
    for (const std::string& s : c)
        t += s;
    return t + " }\n";
}
inline std::string Node(const char* type, const std::string& body) { return std::string(type) + " {\n" + body + "}\n"; }
inline std::string Color(std::initializer_list<const char*> c)
{
    std::string t = " color [" + std::to_string(c.size()) + "] {\n";
    for (const char* s : c)
        t += std::string("  RGBA {") + s + "}\n";
    return t + " }\n";
}
inline std::string ColorFace(const char* name, const std::string& rect, std::initializer_list<const char*> c) { return Node("ColorFace", Name(name) + rect + Color(c)); }
inline std::string Packed(double w, double h) // a row of the pane's column
{
    return " minimum_width digit {" + std::to_string(int(w)) + "}\n minimum_height digit {" + std::to_string(int(h)) + "}\n";
}
// a nine-piece frame: middle, top, bottom, left, right, then its corners (image/<dir><name>.png; null: the game's default)
inline std::string Frame(const std::string& head, std::initializer_list<const char*> images, int fw, int fh)
{
    static const char* const part[] = { "", "t_", "b_", "l_", "r_", "tl_", "tr_", "bl_", "br_" };
    std::string t = head;
    int i = 0;
    for (const char* s : images)
    {
        if (s)
            t += std::string(" ") + part[i] + "image_path string {\"image/" + s + ".png\"}\n";
        i++;
    }
    if (fw)
        t += " frame_width digit {" + std::to_string(fw) + "}\n frame_height digit {" + std::to_string(fh) + "}\n";
    return Node("FrameImageFace", t);
}

// where the project's closing brace is (npos: not all there yet), and its children's
inline size_t ProjectEnd(const std::string& t, size_t& childrenEnd)
{
    int depth = 0;
    bool quote = false;
    for (size_t i = 0; i < t.size(); i++)
    {
        const char c = t[i];
        if (c == '"')
            quote = !quote;
        else if (quote)
            continue;
        else if (c == '{')
            depth++;
        else if (c == '}')
        {
            if (--depth == 1)
                childrenEnd = i;
            else if (depth == 0)
                return i;
        }
    }
    return std::string::npos;
}


inline std::string Item(int i, const char* text) // a pull-down's line
{
    return Node("Composite",
                Name("I" + std::to_string(i)) + Rect(0, 24 * i, 160, 24) +
                    Children({ Node("ColorFace", Name("bgf") + " visible_condition digit {2}\n visible_compare digit {2}\n" + Rect(-1, 0, 161, 24) + Color({ "184 132 46 222" })),
                               Node("ImageFace", Name("dot") + " visible_condition digit {1}\n visible_compare digit {1}\n" + Rect(4, 10, 4, 4) + Color({ "71 71 80 255" }) +
                                                     " image_path string {\"image/system/dot.png\"}\n"),
                               Node("TextFace", Name("label") + Rect(10, 1, 128, 24) + " text_color RGBA {0 0 0 255}\n font string {\"hm_16\"}\n align digit {3}\n" + Words(text)) }));
}

inline std::string OptionRow(const std::string& name, const char* label, const std::string& tip, const std::vector<const char*>& choices, int i, int y)
{
    std::vector<std::string> items{ ColorFace("bg", "", { "191 191 191 210" }) };
    for (size_t k = 0; k < choices.size(); k++)
        items.push_back(Item(int(k), choices[k]));
    const std::string popup = Node("Composite", Name("popup") + Rect(0, 0, 160, 24) +
                                                    Children({ ColorFace("shadow", Rect(2, 2, 160, 24), { "0 0 0 120" }), Node("VBox", Name("vbox") + Rect(0, 0, 160, 24) + Children(items)) }));
    const std::string menu =
        Node("OptionMenu",
             Name("OptionMenu") + " tooltip digit {1}\n" + Rect(150, 4, 160, 24) + " cursor_align digit {3}\n tooltip_key string {\"" + tip + "\"}\n" +
                 Children({ Frame(Name("bg") + " visible_compare digit {10}\n",
                                  { "arcade/common/popup_item_button", DW "txtarea_3", DW "txtarea_4", nullptr, nullptr, DW "txtarea_1", DW "popup_pulldown1", DW "txtarea_2", DW "popup_pulldown2" }, 21, 12),
                            Frame(Name("bga") + " visible_condition digit {2}\n visible_compare digit {10}\n",
                                  { "arcade/common/popup_item_button_o", DW "txtarea_3", DW "txtarea_4", nullptr, nullptr, DW "txtarea_1", DW "popup_pulldown_o1", DW "txtarea_2", DW "popup_pulldown_o2" }, 21, 12),
                            popup }));
    return Node("Composite", Name(name) + " packing digit {1}\n" + Rect(0, y, 320, 32) + Packed(320, 32) +
                                 Children({ ColorFace("bg", "", { i & 1 ? "144 144 150 183" : "154 154 161 183" }),
                                            Node("TextFace", Name("label") + Rect(9, 0, 139, 32) + " text_color RGBA {0 0 0 255}\n align digit {3}\n" + Words(label)), menu }));
}

inline std::string Button(const char* name, const char* label, const char* tip, int x, int y, int w)
{
    return Node("Composite",
                Name(name) + " can_focus digit {1}\n tooltip digit {1}\n" + Rect(x, y, w, 33) + " tooltip_key string {\"" + tip + "\"}\n" +
                    Children({ Frame(Name("bg") + Rect(0, 0, w, 32), { nullptr, DW "bt_3", DW "bt_4", nullptr, nullptr, DW "bt_1", DW "bt_5", DW "bt_2", DW "bt_6" }, 0, 0),
                               Frame(Name("bgf") + " visible_condition digit {2}\n visible_compare digit {2}\n" + Rect(0, 0, w, 32),
                                     { nullptr, DW "bt_o3", DW "bt_o4", nullptr, nullptr, DW "bt_o1", DW "bt_o5", DW "bt_o2", DW "bt_o6" }, 0, 0),
                               Node("TextFace", Name("label") + Rect(0, 1, w, 32) + " text_color RGBA {0 0 0 255}\n font string {\"hm_16\"}\n" + Words(label)) }));
}

inline std::string PaneTitle(const std::string& words, int w = 320) // a pane's top, 20 high
{
    return Node("Composite", Name("Title") + " packing digit {1}\n" + Rect(0, 0, w, 20) + Packed(w, 20) +
                                 Children({ Frame(Name("bg") + Color({ "41 34 29 255" }) + " round digit {8}\n",
                                                  { DW "4R_A", DW "4R_A", DW "4R_A", DW "4R_A", DW "4R_A", DW "4R_L1", DW "4R_R1", DW "4R_A", DW "4R_A" }, 4, 4),
                                            Node("TextFace", Name("title") + Rect(0, 2, w, 18) + " text_color RGBA {121 121 127 255}\n font string {\"hm_16\"}\n scale_x digit {0.875}\n scale_y digit {0.875}\n" +
                                                                 Words(words)) }));
}

// the closing brace of what opens at i
inline size_t Closes(const std::string& t, size_t i)
{
    int depth = 0;
    bool quote = false;
    for (; i < t.size(); i++)
    {
        const char c = t[i];
        if (c == '"')
            quote = !quote;
        else if (!quote && c == '{')
            depth++;
        else if (!quote && c == '}' && --depth == 0)
            return i;
    }
    return std::string::npos;
}

// nodes added after the children of the node that opens at `from` (0: the project itself)
inline bool AddChildren(std::string& t, const std::string& nodes, int count, size_t from = 0)
{
    const size_t open = t.find('{', from), at = t.find("children [", from);
    if (open == std::string::npos || at == std::string::npos)
        return false;
    const size_t end = Closes(t, open), close = Closes(t, t.find('{', at));
    if (end == std::string::npos || close == std::string::npos || close > end)
        return false;
    if (!from)
        t.resize(end + 1);
    t.insert(close, nodes);
    const size_t num = at + 10, numEnd = t.find(']', num);
    t.replace(num, numEnd - num, std::to_string(std::strtol(t.c_str() + num, nullptr, 10) + long(count)));
    return true;
}
}
