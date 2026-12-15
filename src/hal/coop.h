// GT Mode co-op, what the picture shows of the other player (src/hal/coop_net.cpp has the link).
#pragma once
#include <cstdint>
#include <string>
#include <vector>

struct CoopView
{
    std::string chip;    // the line in the corner: who, and where they are ("" none)
    std::string name;    // on their pointer
    bool pointer = false;
    float x = 0, y = 0;  // the pointer, as a part of the picture
    std::string banner;  // a notice in the middle ("" none)
    bool panel = false;  // the panel is open (below)
};
// What to show now; false: co-op is off or there is nothing
bool CoopShow(CoopView& v);
// The pad before the game sees it; true: the game sees nothing pressed
bool CoopInput(uint16_t pressed);
uint16_t CoopFriendButtons(); // GT4_COOP_JOIN=play: what a player would press who joins and races by themself

// ---- The panel (hal/coop_panel.cpp): a session made or joined with a code ----
enum class CoopLink { Off, Calling, Waiting, Searching, Linked, Ended };
struct CoopInfo
{
    CoopLink link = CoopLink::Off;
    bool host = false, stuck = false; // (stuck: no link found for a while)
    std::string code, error, friendName;
    int rtt = 0; // ms
};
enum class CoopAsk { None, Host, Join, Leave, Name };
constexpr float kCoopPanelWidth = 620; // at scale 1
struct CoopPanelView
{
    struct Row { std::string label, value; bool check = false, checked = false; };
    std::string about, state, big, note, help;
    int slots = 0, mark = -1; // big's places, and the one being changed (-1 none)
    bool good = false;
    std::vector<Row> rows;
    int selected = 0;
    float rowsTop = 0, rowHeight = 0;
};
void CoopPanelToggle();
void CoopPanelClose();
bool CoopPanelOpen();
CoopAsk CoopPanelInput(const CoopInfo& i, uint16_t pressed, uint16_t down, std::string& arg);
void CoopPanelShow(const CoopInfo& i, CoopPanelView& v);
void CoopPanelDrawn(float x, float y, float scale); // where, in the window
void CoopPanelLook(CoopPanelView& v);               // coop_net.cpp: what it shows now
// Letters typed are the panel's, not buttons (hal/iop_pad.cpp, host/presenter.cpp)
bool CoopTyping();
void CoopChar(unsigned c);
