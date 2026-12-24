#pragma once
// Z-tune's Auction (docs/AUCTION.md) with the used car dealer's cards: its six cars of the week two a row, each drawn live
#include <string>

namespace hal::rygar
{
bool AuctionCards(std::string& t);  // gtmode.mproject, on Z-tune's: the page of the week's cars
bool AuctionScript(std::string& d); // gtmode.adc, the same: what fills it
std::string AuctionPageText(const char* what); // what the page asks (GetFormatString("@rygar", "auction|..."))
}
