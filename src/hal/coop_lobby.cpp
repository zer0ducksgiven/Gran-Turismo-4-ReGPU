// GT Mode co-op in GT4's own menus: the Co-op place on the world map, its lobby page and keyboard, and what is drawn
// over every page: the other players' pointers, where they are, and notices. Here are the widgets, written into the menu
// projects as the game reads them (regpu_menu.cpp), their pictures, and the words; src/game/runtime/coop_lobby.c works
// them. The link itself is hal/coop_net.cpp.
//
// A page takes its pictures from one file. The lobby's are the game's own from three pages (the option pages', the name
// keyboard's, a helmet), put together here from the player's disc as the game starts, in the place of a page the game
// leaves unused (GT Mode's Template).
#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>

#include "hal/campaign/runtime.h"
#include "hal/coop.h"
#include "hal/game_abi.h"
#include "hal/disc_volume.h"
#include "hal/map_icon.h"
#include "hal/menu_text.h"
#include "host/log.h"
#include "host/presenter.h"
#include "host/settings.h"

using namespace menu_text;

namespace
{
constexpr const char* kLetters = "ABCDEFGHJKMNPQRSTUVWXYZ23456789"; // the codes' (server/coop/src/index.js)
constexpr const char* kNameLetters = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789 -_.";
constexpr size_t kCodeLength = 6, kNameLength = 12;
constexpr int kRows = 6, kRowHeight = 46; // of the player list (ROWS in coop_lobby.c): as many as a session holds
struct Colour { uint8_t r, g, b; };
constexpr Colour kColours[kRows] = { { 255, 200, 72 }, { 112, 176, 255 }, { 120, 220, 120 }, { 240, 110, 100 }, { 200, 140, 240 }, { 235, 235, 235 } }; // this player's, then the others'
std::string Rgba(int i) { return std::to_string(kColours[i].r) + " " + std::to_string(kColours[i].g) + " " + std::to_string(kColours[i].b) + " 255"; }
bool g_art = false, g_cursorArt = false;
std::string g_keyboard; // the name keyboard's widgets

// ---- the pictures ----
uint32_t U32(const uint8_t* p) { uint32_t v; memcpy(&v, p, 4); return v; }
struct Picture { std::string name; std::vector<uint8_t> data; };
using Pictures = std::vector<Picture>;

// a page's pictures ("gpb2": a count at +12, then {name, data, size, 0} each)
bool Unpack(const std::vector<uint8_t>& d, Pictures& out, const char* only = nullptr)
{
    if (d.size() < 16 || memcmp(d.data(), "gpb2", 4))
        return false;
    const uint32_t n = U32(&d[12]);
    bool any = false;
    for (uint32_t i = 0; i < n && 32 + size_t(i) * 16 <= d.size(); i++)
    {
        const uint8_t* e = &d[16 + size_t(i) * 16];
        const uint32_t name = U32(e), at = U32(e + 4), size = U32(e + 8);
        if (name >= d.size() || at > d.size() || size > d.size() - at)
            return false;
        Picture p;
        p.name.assign(reinterpret_cast<const char*>(&d[name]), strnlen(reinterpret_cast<const char*>(&d[name]), d.size() - name));
        if (only && p.name != only)
            continue;
        if (std::any_of(out.begin(), out.end(), [&](const Picture& q) { return q.name == p.name; }))
            continue;
        p.data.assign(d.begin() + at, d.begin() + at + size);
        out.push_back(std::move(p));
        any = true;
    }
    return any;
}
// the game's own gold pointer in another player's colour: what is white in it stays so
bool PointerFor(Pictures& in, int row)
{
    const auto gold = std::find_if(in.begin(), in.end(), [](const Picture& p) { return p.name == "image/cursor/cursor.png"; });
    if (gold == in.end())
        return false;
    Picture blue{ "image/cursor/coop" + std::to_string(row) + ".png", gold->data };
    const Colour& c = kColours[row];
    std::vector<uint8_t>& t = blue.data;
    if (t.size() < 0x20 || memcmp(t.data(), "Tex1", 4))
        return false;
    const auto u16 = [&](size_t at) { return uint32_t(t[at]) | uint32_t(t[at + 1]) << 8; };
    const size_t last = size_t(U32(&t[0x1C])) + 12 * (size_t(u16(0x16)) - 1); // its last part: the colours, or the picture itself
    if (!u16(0x16) || last + 12 > t.size() || t[last + 7] != 0)
        return false;
    const size_t at = U32(&t[last]), size = size_t(u16(last + 8)) * u16(last + 10) * 4;
    if (at > t.size() || size > t.size() - at)
        return false;
    for (size_t i = at; i < at + size; i += 4)
    {
        const int white = std::min({ t[i], t[i + 1], t[i + 2] }), hue = std::max({ t[i], t[i + 1], t[i + 2] }) - white;
        t[i] = uint8_t(white + hue * c.r / 255), t[i + 1] = uint8_t(white + hue * c.g / 255), t[i + 2] = uint8_t(white + hue * c.b / 255);
    }
    in.push_back(std::move(blue));
    return true;
}
std::vector<uint8_t> Pack(Pictures in)
{
    std::sort(in.begin(), in.end(), [](const Picture& a, const Picture& b) { return a.name < b.name; }); // (as the disc has them)
    std::vector<uint8_t> d(16 + in.size() * 16 + 16, 0);
    memcpy(d.data(), "gpb2", 4);
    const auto put = [&](size_t at, uint32_t v) { memcpy(&d[at], &v, 4); };
    put(12, uint32_t(in.size()));
    for (size_t i = 0; i < in.size(); i++)
    {
        put(16 + i * 16, uint32_t(d.size()));
        d.insert(d.end(), in[i].name.c_str(), in[i].name.c_str() + in[i].name.size() + 1);
    }
    for (size_t i = 0; i < in.size(); i++)
    {
        d.resize((d.size() + 15) & ~size_t(15));
        put(20 + i * 16, uint32_t(d.size()));
        put(24 + i * 16, uint32_t(in[i].data.size()));
        d.insert(d.end(), in[i].data.begin(), in[i].data.end());
    }
    d.resize((d.size() + 15) & ~size_t(15));
    return d;
}

// ---- the widgets ----
// what opens with `type` around the first `name` after from: its text ("" none)
std::string Cut(const std::string& t, const char* type, const char* name, size_t from = 0)
{
    const size_t at = t.find(std::string("name string {\"") + name + "\"}", from);
    const size_t open = at == std::string::npos ? at : t.rfind(std::string(type) + " {", at);
    const size_t end = open == std::string::npos ? open : Closes(t, t.find('{', open));
    return end == std::string::npos ? "" : t.substr(open, end + 1 - open) + "\n";
}
void Swap(std::string& t, const std::string& what, const std::string& with)
{
    for (size_t at = 0; (at = t.find(what, at)) != std::string::npos; at += with.size())
        t.replace(at, what.size(), with);
}

std::string Round(const char* name, const std::string& rect, const char* color, const std::string& more = "") // a pane with round corners
{
    return Frame(Name(name) + more + rect + Color({ color }), { DW "4R_A", DW "4R_A", DW "4R_A", DW "4R_A", DW "4R_A", DW "4R_L1", DW "4R_R1", DW "4R_L2", DW "4R_R2" }, 4, 4);
}
// align: 0 top left, 3 left, 1 top middle, none the middle
std::string Text(const char* name, const std::string& rect, const char* color, const char* font, int align, double scale, const std::string& words, const std::string& more = "")
{
    char s[96];
    snprintf(s, sizeof s, " scale_x digit {%.3g}\n scale_y digit {%.3g}\n", scale, scale);
    return Node("TextFace", Name(name) + more + rect + " text_color RGBA {" + color + "}\n" + (font ? std::string(" font string {\"") + font + "\"}\n" : "") +
                                (align >= 0 ? " align digit {" + std::to_string(align) + "}\n" : "") + s + Words(words));
}
std::string Picture_(const char* name, const std::string& rect, const char* color, const char* path, const std::string& more = "")
{
    return Node("ImageFace", Name(name) + more + rect + Color({ color }) + " image_path string {\"image/" + path + ".png\"}\n");
}

// a box to type in: white, its edge gold while the pointer is on it
std::string TextBox(const std::string& name, const char* label, const char* tip, int i, int y)
{
    return Node("Composite", Name(name) + Rect(0, y, 320, 32) +
                                 Children({ ColorFace("bg", "", { i & 1 ? "144 144 150 183" : "154 154 161 183" }), Text("label", Rect(9, 0, 139, 32), "0 0 0 255", nullptr, 3, 1, label),
                                            Node("Composite", Name("Box") + " can_focus digit {1}\n tooltip digit {1}\n" + Rect(150, 4, 160, 24) + " cursor_align digit {3}\n tooltip_key string {\"" + tip + "\"}\n" +
                                                                  Children({ Round("edge", Rect(0, 0, 160, 24), "66 66 72 255"),
                                                                             Round("edgef", Rect(-1, -1, 162, 26), "230 134 0 255", " visible_condition digit {2}\n visible_compare digit {2}\n"),
                                                                             Round("in", Rect(1, 1, 158, 22), "232 232 236 255"),
                                                                             Text("typed", Rect(8, 1, 146, 23), "30 30 34 255", "hm_16", 3, 1, " ") })) }));
}
// a row of the player list: the helmet in the player's colour, grey while nobody is there
std::string Player(int i)
{
    return Node("Composite", Name(("P" + std::to_string(i)).c_str()) + Rect(0, 20 + i * kRowHeight, 264, kRowHeight) +
                                 Children({ ColorFace("bg", "", { i & 1 ? "144 144 150 183" : "154 154 161 183" }), Picture_("nobody", Rect(10, 7, 32, 32), "128 128 134 70", "gtmode/course/icon_freerun"),
                                            Picture_("icon", Rect(10, 7, 32, 32), Rgba(i).c_str(), "gtmode/course/icon_freerun"), Text("who", Rect(52, 3, 150, 23), "0 0 0 255", "hb_24", 3, 0.75, " "),
                                            Text("doing", Rect(52, 24, 206, 18), "50 50 53 255", "hm_16", 3, 0.85, " "), Text("ping", Rect(196, 4, 60, 22), "50 50 53 255", "hm_16", 5, 0.8, " ") }));
}
std::string Pane(const char* name, const std::string& title, int x, int y, int w, int h, std::vector<std::string> in)
{
    in.insert(in.begin(), PaneTitle(title, w));
    in.insert(in.begin(), Round("shadow", Rect(2, 2, w, h), "0 0 0 127"));
    return Node("Composite", Name(name) + Rect(x, y, w, h) + " clip digit {0}\n" + Children(in));
}
std::vector<std::string> Backdrop(const char* title)
{
    return { Node("ImageFace", Name("bg0") + Color({ "235 235 235 255" }) + " image_path string {\"image/option/opt_bg_4.png\"}\n"),
             ColorFace("ColorFace2", Rect(0, 400, 640, 42), { "0 0 0 0", "0 0 0 0", "0 0 0 38", "0 0 0 38" }),
             ColorFace("ColorFace0", Rect(0, 0, 640, 54), { "212 212 212 25" }),
             ColorFace("ColorFace", Rect(0, 0, 640, 70), { "0 0 0 50", "0 0 0 50", "0 0 0 0", "0 0 0 0" }),
             ColorFace("ColorFace3", "", { "0 0 0 101", "0 0 0 0", "212 212 212 76", "255 255 255 76" }),
             Text("heading", Rect(22, 12, 500, 40), "50 50 53 255", "tr_30", 3, 0.9, title) };
}
std::string ToolTip()
{
    return Node("Composite", Name("ToolTip") + Rect(0, 438, 640, 42) +
                                 Children({ ColorFace("bg", "", { "0 0 0 255" }),
                                            Node("ToolTipFace", Name("tip") + Rect(0, 8, 640, 34) + " text_color RGBA {165 165 167 255}\n scale_x digit {1.15}\n scale_y digit {1.15}\n") }));
}

std::string LobbyPage()
{
    std::vector<std::string> in = Backdrop("Co-op");
    in.push_back(Pane("Message", "Session Status", 300, 326, 320, 104,
                      { ColorFace("bg", Rect(0, 20, 320, 84), { "154 154 161 183" }), Text("line1", Rect(8, 26, 304, 28), "0 0 0 255", "hb_24", -1, 0.75, " "),
                        Text("line2", Rect(8, 54, 304, 22), "50 50 53 255", "hm_16", -1, 0.85, " "), Text("line3", Rect(8, 74, 304, 22), "50 50 53 255", "hm_16", -1, 0.85, " ") })); // (a face shows one line)
    std::vector<std::string> players;
    for (int i = 0; i < kRows; i++)
        players.push_back(Player(i));
    players.push_back(ColorFace("foot", Rect(0, 20 + kRows * kRowHeight, 264, 28), { "171 171 178 205" }));
    players.push_back(Text("linked", Rect(12, 20 + kRows * kRowHeight, 240, 28), "50 50 53 255", "hm_16", -1, 0.85, " "));
    in.push_back(Pane("Players", "Players", 20, 78, 264, 48 + kRows * kRowHeight, players));
    in.push_back(Pane("Session", "Session Setup", 300, 78, 320, 236,
                      { Round("Foot", Rect(0, 180, 320, 56), "171 171 178 205"), Button("First", "Start Session", "Open a session and get a code for your friend.", 14, 192, 144), Button("Second", "Join Session", "Join your friend's session with their code.", 162, 192, 144),
                        OptionRow("Names", "Names in Races", "Show your friends' names above their cars.", { "Show", "Hide" }, 4, 148),
                        OptionRow("Pointer", "Friends' Pointers", "Show your friends' pointers when you are on the same screen.", { "Show", "Hide" }, 3, 116),
                        OptionRow("Invites", "Invitations", "What happens when a friend opens a race or an event.", { "Ask Me", "Always Join" }, 2, 84),
                        TextBox("Code", "Session Code", "The six letters and numbers that bring you together.", 1, 52), TextBox("Name", "Your Name", "The name your friends see.", 0, 20) }));
    in.push_back(ToolTip());
    return Node("RootWindow", Name("CoopRoot") + Children(in) + " bgm string {\"keep\"}\n");
}

std::string KeyboardPage()
{
    std::vector<std::string> in = Backdrop("Co-op");
    in.push_back(g_keyboard);
    in.push_back(ColorFace("tipbg", Rect(0, 438, 640, 42), { "0 0 0 255" }));
    in.push_back(Text("tip", Rect(0, 440, 640, 35), "165 165 167 255", nullptr, -1, 1.15, " "));
    return Node("RootWindow", Name("CoopKeyRoot") + Children(in) + " bgm string {\"keep\"}\n");
}

hal::MapIcon g_mapIcon{ "coop", "image/gtmode/map/coop.mdl", kHelmets, false }; // two drivers' helmets

// the place on the world map, right of the used cars of the late 90s and under the beginners' hall: made as the map's own
// are. (Up to 0.11 it lay under the licence centre, where Rygar Edition's Circuit Experience is now.) The map's arrows go by
// a grid of their own; the cell is the right one of the two those used cars had (CoopMapPages leaves them the left one)
std::string Island()
{
    return Node("Composite",
                Name("Coop") + " can_focus digit {1}\n tooltip digit {1}\n" + Rect(800, 806, 94, 124) +
                    " navigate_source region {192 -70 256 -6}\n navigate_target region {192 -70 256 58}\n"
                    " tooltip_key string {\"Race GT Mode's events together with friends.\"}\n" +
                    Children({ Node("TextFace", Name("label") + Rect(0, 75, 94, 50) + " text_color RGBA {50 50 53 255}\n font string {\"tr_30\"}\n align digit {1}\n scale_x digit {0.75}\n scale_y digit {0.7}\n" + Words("Co-op")),
                               hal::MapFace(g_mapIcon, { "-4 -6 102 83.45", "", 12 }, { "0 0 94 77", "image/gtmode/map/hall_M.mdl", 140, "30 110 230", "255 255 255", "127 127 127" }) }));
}

// drawn over every page, with the pointer: hidden until there is something to show
std::string CursorWidgets(int& count)
{
    const std::string off = " visible digit {0}\n is_face digit {0}\n";
    std::vector<std::string> in{ Round("CoopStrip", Rect(16, 404, 200, 24), "0 0 0 150", off),
                                       Round("CoopDot", Rect(24, 411, 10, 10), Rgba(1).c_str(), off),
                                       Text("CoopWhere", Rect(41, 405, 400, 24), "225 225 228 255", "hm_16", 3, 0.9, " ", off),
                                       Round("CoopToast", Rect(120, 66, 400, 34), "230 134 0 225", off),
                                       Text("CoopToastText", Rect(120, 67, 400, 34), "0 0 0 255", "hm_16", -1, 1, " ", off),
                                 };
    for (int i = 1; i < kRows; i++)
    {
        const std::string k = std::to_string(i);
        in.push_back(Round(("CoopTag" + k).c_str(), Rect(0, 0, 80, 18), "0 0 0 150", off));
        in.push_back(Text(("CoopTagText" + k).c_str(), Rect(0, 0, 80, 18), "225 225 228 255", "hm_16", -1, 0.8, " ", off));
        in.push_back(Picture_(("CoopPointer" + k).c_str(), Rect(16, 176, 32, 32), "255 255 255 255", ("cursor/coop" + k).c_str(), off));
    }
    count = int(in.size());
    std::string t;
    for (const std::string& s : in)
        t += s;
    return t;
}
}

void CoopArt()
{
    if (!GetSettings().coop) // (without its pictures the pages stay as the disc has them: no way in)
        return Log("co-op: switched off");
    if (hal::campaign::Active()) // (its events are not in the other players' games)
        return Log("co-op: not in a campaign");
    using hal::DiscVolumeUnpacked;
    Pictures page, cursor;
    const std::vector<uint8_t> option = DiscVolumeUnpacked("projects/option/US/RaceRoot.gpb"), keys = DiscVolumeUnpacked("projects/labomode/US/EntryRoot.gpb"),
                               entry = DiscVolumeUnpacked("projects/gtmode/US/CourseEntryRoot.gpb"), pointer = DiscVolumeUnpacked("projects/cursor/US/CursorRoot.gpb"),
                               labo = DiscVolumeUnpacked("projects/labomode/labomode.mproject"),
                               own = DiscVolumeUnpacked("projects/gtmode/US/Template.gpb");
    const std::string text(labo.begin(), labo.end());
    g_keyboard = Cut(text, "Composite", "Keyboard", text.find("name string {\"EntryRoot\"}"));
    Swap(g_keyboard, "name string {\"name\"}", "name string {\"what\"}"); // (a widget's `name` is its own)
    Swap(g_keyboard, "key string {\"ENTER NAME\"}", "text string {\" \"}");
    Swap(g_keyboard, "key string {\"backspace\"}", "text string {\"Back\"}");
    Swap(g_keyboard, "key string {\"enter\"}", "text string {\"Enter\"}");
    Unpack(own, page); // (the disc's own pictures first: the top bar's shade and credits coin are among them)
    if (!g_keyboard.empty() && Unpack(option, page) && Unpack(keys, page) && Unpack(entry, page, "image/gtmode/course/icon_freerun.png"))
        hal::DiscModsMade("projects/gtmode/US/Template.gpb", Pack(std::move(page))), g_art = true;
    if (Unpack(pointer, cursor))
    {
        bool all = true;
        for (int i = 1; i < kRows; i++)
            all &= PointerFor(cursor, i);
        for (const char* p : { "4R_A", "4R_L1", "4R_L2", "4R_R1", "4R_R2" })
            all &= Unpack(option, cursor, (std::string("image/" DW) + p + ".png").c_str());
        if (all)
            hal::DiscModsMade("projects/cursor/US/CursorRoot.gpb", Pack(std::move(cursor))), g_cursorArt = true;
    }
    if (!g_art || !g_cursorArt)
        Log("co-op: the disc's menu pictures are not as expected: no co-op in the menus");
}

// the map's pack with our icon in it (empty: as it is)
std::vector<uint8_t> CoopMapPack(const std::vector<uint8_t>& pack)
{
    if (!g_art)
        return {};
    std::vector<hal::script::Picture> map = hal::script::Unpack(pack);
    hal::AddMapIcon(map, g_mapIcon);
    return g_mapIcon.on ? hal::script::Pack(map) : std::vector<uint8_t>{};
}

bool CoopMapPages(std::string& t)
{
    if (!g_art)
        return false;
    std::string now = t;
    const size_t space = now.find("name string {\"space\"}"), notice = now.find("name string {\"NoticeBase\"}");
    const size_t at = notice == std::string::npos ? notice : now.rfind("Composite {", notice), list = space == std::string::npos ? space : now.find("children [", space);
    if (at == std::string::npos || list == std::string::npos || list > at)
        return false;
    now.insert(at, Island());
    if (const size_t used = now.find("name string {\"UsedCarEU\"}"); used != std::string::npos)
        for (const char* wide : { "{207 -170 399 -106}", "{335 -170 399 -42}" })
            if (const size_t cell = now.find(wide, used); cell != std::string::npos && cell - used < 600)
                now.replace(cell, strlen(wide), "{207 -170 271 -106}");
    const size_t num = list + 10, end = now.find(']', num);
    now.replace(num, end - num, std::to_string(strtol(now.c_str() + num, nullptr, 10) + 1));
    if (!AddChildren(now, LobbyPage() + KeyboardPage(), 2))
        return false;
    t = std::move(now);
    return true;
}
bool CoopCursorPages(std::string& t)
{
    const size_t root = t.find("name string {\"CursorRoot\"}"), open = root == std::string::npos ? root : t.rfind("RootWindow {", root);
    if (!g_cursorArt || open == std::string::npos)
        return false;
    int n = 0;
    const std::string in = CursorWidgets(n);
    return AddChildren(t, in, n, open);
}

// ---- the keyboard: what is being typed, on the page's keys or on the PC's ----
namespace
{
std::atomic<int> g_mode{ 0 }; // 0 closed, 1 a code, 2 a name
std::atomic<bool> g_typedLast{ false };
std::mutex g_lock;
std::string g_typed, g_text; // (typed: from the window's thread)

std::string Pasted()
{
    std::string s;
    if (!OpenClipboard(static_cast<HWND>(PresenterWindow())))
        return s;
    if (HANDLE h = GetClipboardData(CF_TEXT))
        if (const char* t = static_cast<const char*>(GlobalLock(h)))
            s.assign(t, strnlen(t, 64)), GlobalUnlock(h);
    CloseClipboard();
    return s;
}
bool Put(char c) // (g_lock held)
{
    if (c == 8)
    {
        if (g_text.empty())
            return false;
        g_text.pop_back();
        return true;
    }
    if (g_mode == 1)
        c = char(toupper(uint8_t(c)));
    if (!c || !strchr(g_mode == 1 ? kLetters : kNameLetters, c) || g_text.size() >= (g_mode == 1 ? kCodeLength : kNameLength))
        return false;
    g_text += c;
    return true;
}
}

bool CoopTyping() { return g_mode != 0; }
bool CoopTypedLast() { return g_mode && g_typedLast; }
void CoopTypedOver() { g_typedLast = false; }
void CoopChar(unsigned c)
{
    if (!g_mode || c >= 128 || c == 27)
        return;
    if (const char* file = c == '~' ? getenv("GT4_COOP_CODE") : nullptr) // (a test)
    {
        char code[16] = {};
        if (const HANDLE f = CreateFileA(file, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr); f != INVALID_HANDLE_VALUE)
        {
            DWORD got = 0;
            ReadFile(f, code, sizeof code - 1, &got, nullptr);
            CloseHandle(f);
        }
        for (const char* q = code; *q > ' '; q++)
            CoopChar((unsigned char)*q);
        return;
    }
    std::lock_guard lock(g_lock);
    if (c == 13 && !g_typedLast)
        return; // (Enter presses the key the pointer is on)
    g_typedLast = true;
    if (g_typed.size() < 64)
        g_typed += char(c);
}
std::string CoopTypedText()
{
    std::lock_guard lock(g_lock);
    return g_text;
}
void CoopCopy(const std::string& text)
{
    if (!OpenClipboard(static_cast<HWND>(PresenterWindow())))
        return;
    EmptyClipboard();
    if (HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, text.size() + 1))
    {
        if (void* to = GlobalLock(h))
            memcpy(to, text.c_str(), text.size() + 1), GlobalUnlock(h);
        if (!SetClipboardData(CF_TEXT, h))
            GlobalFree(h);
    }
    CloseClipboard();
}

extern "C" void GT4_GAME_ABI gt4_coop_keys_open(int mode, const char* text)
{
    std::lock_guard lock(g_lock);
    g_mode = mode, g_typedLast = false;
    g_typed.clear(), g_text = text ? text : "";
}
extern "C" int GT4_GAME_ABI gt4_coop_key(int c) // 0: not one for this
{
    std::lock_guard lock(g_lock);
    return Put(char(c));
}
// each frame: 1 Enter was typed
extern "C" int GT4_GAME_ABI gt4_coop_keys_typed(void)
{
    std::string typed;
    bool enter = false;
    {
        std::lock_guard lock(g_lock);
        typed.swap(g_typed);
    }
    for (const char c : typed)
        if (c == 13)
            enter = true;
        else if (c == 22) // Ctrl+V
        {
            const std::string all = Pasted();
            std::lock_guard lock(g_lock);
            g_text.clear();
            for (const char q : all)
                if (q != 8)
                    Put(q);
        }
        else
        {
            std::lock_guard lock(g_lock);
            Put(c);
        }
    return enter;
}
extern "C" int GT4_GAME_ABI gt4_coop_keys_full(void)
{
    std::lock_guard lock(g_lock);
    return g_mode == 1 ? g_text.size() == kCodeLength : !g_text.empty() && g_text.find_first_not_of(' ') != std::string::npos;
}
extern "C" void GT4_GAME_ABI gt4_coop_keys_text(char* out, int n)
{
    std::lock_guard lock(g_lock);
    strncpy_s(out, size_t(n), g_text.c_str(), _TRUNCATE);
}

uint32_t CoopColour(int row)
{
    const Colour& c = kColours[std::clamp(row, 0, kRows - 1)];
    return uint32_t(c.r) | uint32_t(c.g) << 8 | uint32_t(c.b) << 16;
}
