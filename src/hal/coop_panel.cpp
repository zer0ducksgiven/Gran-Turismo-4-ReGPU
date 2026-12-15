// The co-op panel over GT Mode's world map (Select): a session made or joined with a code, and how the link is.
// Drawn by gs_renderer.cpp (DrawCoop); what the player picks goes back to the link (coop_net.cpp), which calls all of
// this with its lock held, the typed characters aside.
#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cstring>
#include <mutex>

#include "hal/coop.h"
#include "host/presenter.h"
#include "host/settings.h"

namespace
{
constexpr const char* kLetters = "ABCDEFGHJKMNPQRSTUVWXYZ23456789"; // the codes' (server/coop/src/index.js)
constexpr const char* kNameLetters = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789 -_.";
constexpr size_t kCodeLength = 6, kNameLength = 12;
enum : uint16_t { kSelect = 1, kStart = 8, kUp = 0x10, kRight = 0x20, kDown = 0x40, kLeft = 0x80, kTriangle = 0x1000, kCircle = 0x2000, kCross = 0x4000, kSquare = 0x8000 };

enum class Page { Main, Join, Name };
struct Panel
{
    Page page = Page::Main;
    int selected = 0;
    std::string text;  // being typed
    size_t at = 0;     // the letter the controller changes
    std::string note;  // what went wrong with it
    int64_t copiedAt = -100000;
    float x = 0, y = 0, scale = 1; // where it was drawn last
    unsigned clicked = 0;          // the mouse's buttons last seen
    uint16_t held = 0;
    ULONGLONG repeatAt = 0;
} p;
std::atomic<bool> g_open{ false }, g_typing{ false };
std::mutex g_typedLock;
std::string g_typed;

enum class Row { Host, Join, Name, RelayOnly, Close, Copy, Leave, Go, Back };
struct Item { Row row; const char* label; };

// The code in big letters, for the host to read out: until the friend is here
bool ShowsCode(const CoopInfo& i) { return i.host && !i.code.empty() && i.link != CoopLink::Linked && i.link != CoopLink::Ended; }

std::vector<Item> Items(const CoopInfo& i)
{
    if (p.page == Page::Join)
        return { { Row::Go, "Connect" }, { Row::Back, "Back" } };
    if (p.page == Page::Name)
        return { { Row::Go, "Keep this name" }, { Row::Back, "Back" } };
    if (i.link == CoopLink::Off)
        return { { Row::Host, "Start a session" }, { Row::Join, "Join with a code" }, { Row::Name, "Your name" }, { Row::RelayOnly, "Hide my internet address" }, { Row::Close, "Close" } };
    if (i.link == CoopLink::Ended)
        return { { Row::Leave, "OK" } };
    if (ShowsCode(i))
        return { { Row::Copy, "Copy the code" }, { Row::Leave, "End the session" }, { Row::Close, "Close" } };
    return { { Row::Leave, i.link != CoopLink::Linked ? "Cancel" : i.host ? "End the session" : "Leave the session" }, { Row::Close, "Close" } };
}

void Copy(const std::string& text)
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

bool Full() { return p.text.size() == kCodeLength; }

void Type(char c)
{
    if (c == 8)
    {
        if (!p.text.empty())
            p.text.pop_back();
        p.at = std::min(p.at, p.text.size());
        return;
    }
    if (p.page == Page::Join)
    {
        c = char(toupper(uint8_t(c)));
        if (strchr(kLetters, c) && c && !Full())
            p.text += c, p.at = std::min(p.text.size(), kCodeLength - 1);
    }
    else if (p.page == Page::Name && strchr(kNameLetters, c) && c && p.text.size() < kNameLength)
        p.text += c, p.at = std::min(p.text.size(), kNameLength - 1);
}

// Up and down: the letter at the mark goes through the alphabet
void Turn(int by)
{
    const char* letters = p.page == Page::Join ? kLetters : kNameLetters;
    const int n = int(strlen(letters));
    if (p.at >= p.text.size())
    {
        p.text += by > 0 ? letters[0] : letters[n - 1];
        p.at = p.text.size() - 1;
        return;
    }
    const char* now = strchr(letters, p.text[p.at]);
    p.text[p.at] = letters[((now ? int(now - letters) : 0) + by + n) % n];
}

void To(Page page)
{
    p.page = page;
    p.selected = 0;
    p.note.clear();
    g_typing = page != Page::Main;
    if (page != Page::Main)
    {
        p.text = page == Page::Name ? GetSettings().coopName : "";
        p.at = std::min(p.text.size(), (page == Page::Join ? kCodeLength : kNameLength) - 1);
        std::lock_guard lock(g_typedLock);
        g_typed.clear();
    }
}

CoopAsk Pick(const CoopInfo& i, Row row, std::string& arg)
{
    switch (row)
    {
    case Row::Host: return CoopAsk::Host;
    case Row::Join: To(Page::Join); break;
    case Row::Name: To(Page::Name); break;
    case Row::RelayOnly: return CoopAsk::RelayOnly;
    case Row::Close: CoopPanelClose(); break;
    case Row::Copy: Copy(i.code), p.copiedAt = int64_t(GetTickCount64()); break;
    case Row::Leave: p.selected = 0; return CoopAsk::Leave;
    case Row::Back: To(Page::Main); break;
    case Row::Go:
        arg = p.text;
        if (p.page == Page::Join)
        {
            if (!Full())
            {
                p.note = "A code has six letters and numbers";
                break;
            }
            To(Page::Main);
            return CoopAsk::Join;
        }
        while (!arg.empty() && arg.back() == ' ')
            arg.pop_back();
        To(Page::Main);
        return CoopAsk::Name;
    }
    return CoopAsk::None;
}

// where the rows are, at scale 1
float RowsTop(bool big) { return big ? 190.0f : 96.0f; }
constexpr float kRowHeight = 40;
}

bool CoopPanelOpen() { return g_open; }
bool CoopTyping() { return g_typing; }
void CoopPanelClose()
{
    g_open = false;
    To(Page::Main);
}
void CoopPanelToggle()
{
    To(Page::Main);
    g_open = !g_open;
}
void CoopChar(unsigned c)
{
    if (!g_typing)
        return;
    std::lock_guard lock(g_typedLock);
    if (g_typed.size() < 64 && c < 128)
        g_typed += char(c);
}
void CoopPanelDrawn(float x, float y, float scale) { p.x = x, p.y = y, p.scale = scale; }

CoopAsk CoopPanelInput(const CoopInfo& i, uint16_t pressed, uint16_t down, std::string& arg)
{
    // held up, down, left and right repeat
    const ULONGLONG now = GetTickCount64();
    const uint16_t arrows = pressed & (kUp | kDown | kLeft | kRight);
    if (arrows != p.held)
        p.held = arrows, p.repeatAt = now + 400;
    else if (arrows && now >= p.repeatAt)
        down |= arrows, p.repeatAt = now + 70;

    if (p.page != Page::Main)
    {
        std::string typed;
        {
            std::lock_guard lock(g_typedLock);
            typed.swap(g_typed);
        }
        for (const char c : typed)
            if (c == 22) // Ctrl+V
            {
                p.text.clear(), p.at = 0;
                for (const char q : Pasted())
                    if (q != 8)
                        Type(q);
            }
            else
                Type(c);
        if (!typed.empty())
            p.note.clear();
        if (i.link != CoopLink::Off && p.page == Page::Join)
            To(Page::Main);
    }
    const auto items = Items(i);
    p.selected = std::clamp(p.selected, 0, int(items.size()) - 1);

    // the mouse: a click on a row
    const unsigned buttons = PresenterMouseButtons();
    const bool click = (buttons & 1) && !(p.clicked & 1);
    p.clicked = buttons;
    float mx, my;
    if (PresenterMouseAt(mx, my) && p.scale > 0)
    {
        const float x = (mx - p.x) / p.scale, y = (my - p.y) / p.scale - RowsTop(p.page != Page::Main || (ShowsCode(i)));
        const int row = y < 0 ? -1 : int(y / kRowHeight);
        if (x >= 0 && x < kCoopPanelWidth && row >= 0 && row < int(items.size()))
        {
            if (p.page == Page::Main)
                p.selected = row;
            if (click)
                return Pick(i, items[size_t(row)].row, arg);
        }
    }

    if (p.page != Page::Main)
    {
        const size_t most = p.page == Page::Join ? kCodeLength : kNameLength;
        if (down & (kCircle | kTriangle))
            To(Page::Main);
        else if (down & kUp)
            Turn(-1);
        else if (down & kDown)
            Turn(1);
        else if (down & kLeft)
            p.at -= p.at ? 1 : 0;
        else if (down & kRight)
            p.at = std::min({ p.at + 1, p.text.size(), most - 1 });
        else if (down & kSquare)
            Type(8);
        else if ((down & kCross) && p.page == Page::Join && !Full() && p.at < p.text.size())
            p.at = std::min(p.at + 1, most - 1); // the next letter
        else if (down & (kCross | kStart))
            return Pick(i, Row::Go, arg);
        return CoopAsk::None;
    }
    if (down & (kCircle | kTriangle | kSelect))
        CoopPanelClose();
    else if (down & kUp)
        p.selected = (p.selected + int(items.size()) - 1) % int(items.size());
    else if (down & kDown)
        p.selected = (p.selected + 1) % int(items.size());
    else if (down & (kCross | kStart))
        return Pick(i, items[size_t(p.selected)].row, arg);
    return CoopAsk::None;
}

void CoopPanelShow(const CoopInfo& i, CoopPanelView& v)
{
    v.rowsTop = RowsTop(p.page != Page::Main || (ShowsCode(i))), v.rowHeight = kRowHeight;
    const auto items = Items(i);
    for (const Item& item : items)
    {
        CoopPanelView::Row row;
        row.label = item.label;
        if (item.row == Row::Name)
            row.value = GetSettings().coopName.empty() ? "not set" : GetSettings().coopName;
        if (item.row == Row::RelayOnly)
            row.check = true, row.checked = GetSettings().coopRelayOnly;
        if (item.row == Row::Copy && int64_t(GetTickCount64()) - p.copiedAt < 2000)
            row.value = "copied";
        v.rows.push_back(row);
    }
    v.selected = p.page == Page::Main ? std::clamp(p.selected, 0, int(items.size()) - 1) : -1;
    v.help = "Up/Down choose   Cross / Enter pick   Circle / Esc close";
    if (p.page != Page::Main)
    {
        const bool join = p.page == Page::Join;
        v.about = join ? "Type or paste your friend's code" : "What your friend sees you called";
        v.big = p.text;
        v.slots = join ? int(kCodeLength) : 0;
        v.mark = int(p.at);
        v.note = p.note;
        v.help = "Type, or Up/Down letter   Left/Right move   Square delete   Cross / Enter next";
        return;
    }
    if (ShowsCode(i))
        v.big = i.code, v.slots = int(kCodeLength), v.mark = -1;
    const std::string who = i.friendName.empty() ? "your friend" : i.friendName;
    switch (i.link)
    {
    case CoopLink::Off:
        v.about = "Race GT Mode's events with a friend, each with your own save";
        v.state = "OFF";
        v.note = !i.error.empty() ? i.error : !GetSettings().coopRelayOnly ? "Your friend's PC sees your internet address, unless you hide it" : "Hidden: every session goes through the relay";
        break;
    case CoopLink::Calling:
        v.about = i.host ? "Getting a code" : "Looking for the session";
        v.state = "CONNECTING";
        break;
    case CoopLink::Waiting:
        v.about = "Give this code to your friend";
        v.state = "WAITING";
        v.note = i.friendName.empty() ? "Play on meanwhile: the session stays open" : i.friendName + " has left. The code still works";
        break;
    case CoopLink::Searching:
        v.about = i.friendName.empty() ? "Connecting to your friend" : "Connecting to " + i.friendName + " again";
        v.state = "CONNECTING";
        v.note = i.noRelay == "full" ? "No direct link, and the relay is full this month" : !i.noRelay.empty() ? "No direct link so far, and no relay" : "";
        break;
    case CoopLink::Linked:
        v.about = "Playing with " + who;
        v.state = "CONNECTED";
        v.good = true;
        v.note = std::string(i.relayed ? "Through the relay, " : "Directly, ") + std::to_string(i.rtt) + " ms there and back";
        break;
    case CoopLink::Ended:
        v.about = (i.friendName.empty() ? std::string("Your friend") : i.friendName) + " has ended the session";
        v.state = "ENDED";
        break;
    }
}
