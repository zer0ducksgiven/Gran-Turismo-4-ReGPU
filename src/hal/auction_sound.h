#pragma once
// Z-tune's Auction: the room's sounds (auction_sound.cpp, docs/AUCTION.md)

namespace hal
{
enum AuctionSound { kAuctionMurmur, kAuctionStir, kAuctionSold }; // a bid; a jump bid; the gavel, and the room goes quiet
void AuctionSoundPrepare(); // made on a thread of its own, once
void AuctionSoundPlay(AuctionSound what);
}
