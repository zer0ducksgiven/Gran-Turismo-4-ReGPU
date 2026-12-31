// GT Mode co-op, between the link (hal/coop_net.cpp), its menu widgets (hal/coop_lobby.cpp) and the rest of the host.
#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace hal { struct GsTexture; }

struct CoopView
{
    bool menu = false;   // a menu is up, which shows this itself (src/game/runtime/coop_lobby.c)
    std::string line;    // who, and where they are ("" none)
    std::string notice;  // ("" none)
};
// What to show now; false: co-op is off or there is nothing
bool CoopShow(CoopView& v);
// The pad before the game sees it; true: the game sees nothing pressed
bool CoopInput(uint16_t pressed);
uint16_t CoopFriendButtons(); // GT4_COOP_JOIN=play: what a player would press who joins and races by themself
enum class CoopLink { Off, Calling, Waiting, Searching, Linked, Ended };

// ---- a friend's event, raced as it is in the friend's game (hal/coop_net.cpp) ----
void CoopRaceRow(uint32_t key, void* row);  // its RACE row in place of this game's, if key is one of the event joined
int CoopRacePool(uint32_t key, void* to);   // ... and its opponents, as gt4_modevent_pool; 0 this game's own
bool CoopRaced(double& km, int& level, int& cars); // the race just run was a friend's: what it was like

// ---- Rygar Edition's rules (hal/coop_net.cpp) ----
bool CoopRygarRules(int& penalty, bool& fresh); // a shared race's; false: the race is not shared
bool CoopCompany();                             // there are others in the session

// ---- the names over the cars (hal/coop_names.cpp) ----
bool CoopCarName(int id, std::string& name, uint32_t& colour); // hal/coop_net.cpp; false: not to be shown
std::shared_ptr<const hal::GsTexture> CoopNameTexture(uint32_t which);

// ---- hal/coop_lobby.cpp ----
uint32_t CoopColour(int row); // a player's, by their row in the list: red in the low byte
std::vector<uint8_t> CoopMapPack(const std::vector<uint8_t>& pack); // the World Map's pictures with the Co-op icon; empty: no change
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
