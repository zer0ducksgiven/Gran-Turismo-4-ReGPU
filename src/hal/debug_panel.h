#pragma once

#include <cstdint>

// A testing panel over the game (F8, with debug_panel = true in gt4.ini or GT4_DEBUG_PANEL=1): buttons to add credits,
// move the calendar on, give the used car lots a new mix and change how often their cars come tuned, and give the Auction
// another mix and keener or no rivals.
namespace hal
{
bool DebugPanelEnabled();
bool DebugPanelOpen();
void DebugPanelToggle();

enum { kDebugButtons = 11 };
struct DebugPanelView
{
    char status[96];               // credits and the day, as the game last reported them
    char note[96];                 // what the last button did
    char labels[kDebugButtons][32];
    int flash;                     // the button just pressed, -1 for none
    uint32_t version;              // changes whenever any of it does
};
void DebugPanelGet(DebugPanelView& v);

// Where the renderer drew it, in the back buffer's pixels, and the back buffer's size
void DebugPanelPlaced(int x, int y, int w, int h, float scale, int backW, int backH);
// A click or the pointer at (x, y) of the window's client area (w x h): over the panel; a click there presses its button.
bool DebugPanelHit(int x, int y, int w, int h);
bool DebugPanelClick(int x, int y, int w, int h);
}
