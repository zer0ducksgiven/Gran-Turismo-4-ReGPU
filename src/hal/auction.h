#pragma once
// Z-tune's Auction (auction.cpp, docs/AUCTION.md): an offline used car auction on the World Map

namespace hal
{
// the pages' questions, "@synth" "au:..." (vspec_synth.cpp)
const char* AuctionCommand(const char* what);
// The debug panel's (debug_panel.cpp): another mix of cars this week, and how keen the rivals are (0 none, 1 normal, 2 keen)
void AuctionReroll();
bool AuctionDealAlways(); // the debug panel: a good deal every week
void AuctionSetDealAlways(bool on);
int AuctionRivals();
void AuctionSetRivals(int mode);
}
