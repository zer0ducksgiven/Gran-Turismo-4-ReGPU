// GT Mode co-op, between the link (hal/coop_net.cpp), its menu widgets (hal/coop_lobby.cpp) and the rest of the host.
#pragma once
#include <cstdint>
#include <string>

struct CoopView
{
    bool menu = false;   // a menu is up, which shows this itself (src/game/runtime/coop_lobby.c)
    std::string line;    // who, and where they are ("" none)
    std::string notice;  // ("" none)
    std::string name;    // on their pointer
    bool pointer = false;
    float x = 0, y = 0;  // the pointer, as a part of the picture
};
// What to show now; false: co-op is off or there is nothing
bool CoopShow(CoopView& v);
// The pad before the game sees it; true: the game sees nothing pressed
bool CoopInput(uint16_t pressed);
uint16_t CoopFriendButtons(); // GT4_COOP_JOIN=play: what a player would press who joins and races by themself
enum class CoopLink { Off, Calling, Waiting, Searching, Linked, Ended };

// ---- hal/coop_lobby.cpp ----
void CoopArt(); // the lobby's pictures, off the disc: before DiscModsStart
bool CoopMapPages(std::string& project);    // GT Mode's menu project, with the lobby; false: left as it is
bool CoopCursorPages(std::string& project); // the pointer's, with what is drawn over every page
// Letters typed go to the lobby's keyboard, not to the game as buttons (hal/iop_pad.cpp, host/presenter.cpp)
bool CoopTyping();
bool CoopTypedLast(); // ... and Enter too: the last thing pressed was a letter
void CoopTypedOver(); // an arrow was pressed
void CoopChar(unsigned c);
std::string CoopTypedText();
void CoopCopy(const std::string& text); // to the clipboard
