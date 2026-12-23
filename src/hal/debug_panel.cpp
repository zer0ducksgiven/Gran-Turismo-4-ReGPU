// The testing panel (debug_panel.h). The buttons only leave requests here; the game takes them on its own thread
// (gt4_debug_take, from src/game/runtime/used_lots.c, once a frame) and reports its credits and day back.
#include "hal/debug_panel.h"
#include "hal/backfire.h"

#include <windows.h>

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <mutex>

#include "hal/auction.h"
#include "hal/game_abi.h"
#include "hal/used_lots.h"
#include "host/log.h"
#include "host/settings.h"

namespace
{
std::mutex g_m;
bool g_open = false;
char g_note[96] = "Click a button. F8 closes this.";
int g_flash = -1;
ULONGLONG g_flashUntil = 0;
std::atomic<uint32_t> g_version{ 1 };
std::atomic<int> g_money{ 0 }, g_days{ 0 };
std::atomic<int> g_credits{ -1 }, g_day{ -1 };
// where the renderer put the panel
struct Placed { int x = 0, y = 0, w = 0, h = 0, backW = 0, backH = 0; float scale = 1; } g_at;

void Note(const char* text)
{
    snprintf(g_note, sizeof g_note, "%s", text);
    g_version++;
}

// 1 234 567 as "1,234,567"
void Commas(char* out, size_t n, long long v)
{
    char d[32];
    snprintf(d, sizeof d, "%lld", v < 0 ? -v : v);
    const int len = int(strlen(d));
    size_t o = 0;
    if (v < 0 && o + 1 < n)
        out[o++] = '-';
    for (int i = 0; i < len && o + 1 < n; i++)
    {
        if (i && (len - i) % 3 == 0 && o + 1 < n)
            out[o++] = ',';
        out[o++] = d[i];
    }
    out[o] = 0;
}

void Press(int button)
{
    char b[96];
    switch (button)
    {
    case 0:
    case 1:
    {
        const int add = button ? 1000000 : 100000;
        g_money += add;
        char c[32];
        Commas(c, sizeof c, add);
        snprintf(b, sizeof b, "Adding %s Cr (shows on the next page)", c);
        Note(b);
        break;
    }
    case 2:
        g_days += 1;
        Note("A day passes (shows on the next page)");
        break;
    case 3:
        g_days += 7;
        Note("A week passes (shows on the next page)");
        break;
    case 4:
        Note(hal::UsedLotsReroll() ? "New used car mix: leave and re-enter the lot"
                                   : "The used lots are GT4's own (Z-tune's random lots are off)");
        break;
    case 5:
    {
        static const int odds[] = { 1, 2, 4, 8, 16 };
        const int now = hal::UsedLotsTunedOdds();
        int next = odds[0];
        for (int i = 0; i < 5; i++)
            if (odds[i] == now)
                next = odds[(i + 1) % 5];
        hal::UsedLotsSetTunedOdds(next);
        snprintf(b, sizeof b, next == 1 ? "Every used car comes tuned (re-enter the lot)" : "1 used car in %d comes tuned (re-enter the lot)", next);
        Note(b);
        break;
    }
    case 6:
        hal::AuctionReroll();
        Note("New Auction mix: leave and re-enter the Auction");
        break;
    case 7:
    {
        const int next = (hal::AuctionRivals() + 1) % 3;
        hal::AuctionSetRivals(next);
        Note(next == 0 ? "Auction rivals: none (every first bid wins)" : next == 1 ? "Auction rivals: as normal" : "Auction rivals: keen");
        break;
    }
    case 8:
    {
        static const char* const names[] = { "Backfires: GT4's own, one bang each", "Backfires: GT4's bangs, one a flash", "Backfires: the new sounds" };
        const int next = (hal::BackfireSoundMode() + 1) % 3;
        hal::BackfireSoundSetMode(next);
        Note(names[next]);
        break;
    }
    case 9:
        hal::AuctionSetDealAlways(!hal::AuctionDealAlways());
        Note(hal::AuctionDealAlways() ? "A good deal every week: leave and re-enter the Auction" : "Good deals as normal: leave and re-enter the Auction");
        break;
    case 10:
        g_open = false;
        g_version++;
        break;
    }
    Log("debug panel: button %d", button);
}

// the panel's rows, in its own pixels at scale 1 (boot_screen.cpp draws it to the same numbers)
constexpr float kTop = 74, kRow = 44, kButtonH = 36;
}

bool hal::DebugPanelEnabled()
{
    static const bool on = [] {
        const char* e = getenv("GT4_DEBUG_PANEL");
        const bool v = e ? atoi(e) != 0 : GetSettings().debugPanel;
        if (v)
            Log("debug panel: on (F8)");
        return v;
    }();
    return on;
}

bool hal::DebugPanelOpen()
{
    std::lock_guard lock(g_m);
    return g_open;
}

void hal::DebugPanelToggle()
{
    if (!DebugPanelEnabled())
        return;
    std::lock_guard lock(g_m);
    g_open = !g_open;
    g_version++;
    Log("debug panel: %s", g_open ? "open" : "closed");
}

void hal::DebugPanelGet(DebugPanelView& v)
{
    std::lock_guard lock(g_m);
    const int credits = g_credits, day = g_day;
    if (credits < 0)
        snprintf(v.status, sizeof v.status, "Credits and day show once a GT Mode page loads");
    else
    {
        char c[32];
        Commas(c, sizeof c, credits);
        snprintf(v.status, sizeof v.status, "%s Cr   Day %d (week %d)", c, day, day / 7);
    }
    snprintf(v.note, sizeof v.note, "%s", g_note);
    const int odds = UsedLotsTunedOdds();
    const char* labels[kDebugButtons] = { "+100,000 Cr", "+1,000,000 Cr", "Next day", "Next week", "New used car mix", nullptr, "New Auction mix", nullptr, nullptr, nullptr, "Close (F8)" };
    for (int i = 0; i < kDebugButtons; i++)
        if (labels[i])
            snprintf(v.labels[i], sizeof v.labels[i], "%s", labels[i]);
    if (odds == 1)
        snprintf(v.labels[5], sizeof v.labels[5], "Tuned used cars: all");
    else
        snprintf(v.labels[5], sizeof v.labels[5], "Tuned used cars: 1 in %d", odds);
    static const char* const rivals[] = { "none", "normal", "keen" };
    snprintf(v.labels[7], sizeof v.labels[7], "Auction rivals: %s", rivals[AuctionRivals()]);
    static const char* const sounds[] = { "Backfire sound: GT4", "Backfire sound: GT4 synced", "Backfire sound: new" };
    snprintf(v.labels[8], sizeof v.labels[8], "%s", sounds[BackfireSoundMode()]);
    snprintf(v.labels[9], sizeof v.labels[9], "Auction deal: %s", AuctionDealAlways() ? "every week" : "1 week in 10");
    if (g_flash >= 0 && GetTickCount64() > g_flashUntil)
        g_flash = -1, g_version++;
    v.flash = g_flash;
    v.version = g_version;
}

void hal::DebugPanelPlaced(int x, int y, int w, int h, float scale, int backW, int backH)
{
    std::lock_guard lock(g_m);
    g_at = { x, y, w, h, backW, backH, scale };
}

namespace
{
// the button under (x, y) of a w x h client area: -1 off the buttons, -2 off the panel
int ButtonAt(int x, int y, int w, int h)
{
    if (!g_open || !g_at.w || !w || !h)
        return -2;
    const float bx = float(x) * g_at.backW / w, by = float(y) * g_at.backH / h;
    if (bx < g_at.x || by < g_at.y || bx >= g_at.x + g_at.w || by >= g_at.y + g_at.h)
        return -2;
    const float ly = (by - g_at.y) / g_at.scale - kTop;
    if (ly < 0)
        return -1;
    const int row = int(ly / kRow);
    if (row >= hal::kDebugButtons || ly - row * kRow > kButtonH)
        return -1;
    return row;
}
}

bool hal::DebugPanelHit(int x, int y, int w, int h)
{
    std::lock_guard lock(g_m);
    return ButtonAt(x, y, w, h) != -2;
}

bool hal::DebugPanelClick(int x, int y, int w, int h)
{
    std::lock_guard lock(g_m);
    const int b = ButtonAt(x, y, w, h);
    if (b == -2)
        return false;
    if (b >= 0)
    {
        g_flash = b, g_flashUntil = GetTickCount64() + 250;
        Press(b);
    }
    return true;
}

// The game's side (src/game/runtime/used_lots.c): credits to add and days to pass, each taken once;
// and what it has now, for the panel's top line.
extern "C" int GT4_GAME_ABI gt4_debug_take(int which)
{
    if (!hal::DebugPanelEnabled())
        return 0;
    return (which ? g_days : g_money).exchange(0);
}
extern "C" void GT4_GAME_ABI gt4_debug_status(int credits, int day)
{
    if (!hal::DebugPanelEnabled())
        return;
    const bool changed = g_credits.exchange(credits) != credits;
    if (g_day.exchange(day) != day || changed)
        g_version++;
}
