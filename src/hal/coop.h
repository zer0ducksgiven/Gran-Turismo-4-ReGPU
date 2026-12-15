// GT Mode co-op, what the picture shows of the other player (src/hal/coop_net.cpp has the link).
#pragma once
#include <cstdint>
#include <string>

struct CoopView
{
    std::string chip;    // the line in the corner: who, and where they are ("" none)
    std::string name;    // on their pointer
    bool pointer = false;
    float x = 0, y = 0;  // the pointer, as a part of the picture
    std::string banner;  // a notice in the middle ("" none)
};
// What to show now; false: co-op is off or there is nothing
bool CoopShow(CoopView& v);
// The pad before the game sees it; true: the game sees nothing pressed
bool CoopInput(uint16_t pressed);
uint16_t CoopFriendButtons(); // GT4_COOP_JOIN=play: what a player would press who joins and races by themself
