#pragma once
// A challenge run as it is played: what its page shows and what a choice does (src/hal/run_play.cpp), by the rules of run_core.h.
// All of it under the run's lock (challenge.cpp), its state in the run's run.ini.
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace hal::runplay
{
std::string Do(const std::string& what); // the page's side: "run:p|..."
void Begin();                            // a new run: its seed
void Entered();                          // the career in memory is a run's, from its save or new
bool Placed(int place);                  // the race is finished in this place (from 1): whether that will do
void Lost();                             // it was given up, or cut off twice
// the sale's two cars, for the Auction's room (auction.cpp)
struct SaleLot { std::string label; int seed, metres, price; };
std::vector<SaleLot> SaleLots();
std::string SaleWas(int lot); // what the Auction keeps of each, in the run
void SaleIs(int lot, const std::string& what);
bool SaleFull();
uint32_t SaleSeed();
int SaleLevel(); // how well the room knows you, as a driver level: it goes up with the stages
}
namespace hal
{
// the run's state, in challenge.cpp
std::string RunGet(const std::string& key);
void RunPut(const std::string& key, const std::string& value);
void RunWrite();

// its race, as the Event Synthesizer's: the event, its row and its rivals
void RunStart();
bool RunRow(uint32_t key, void* row);
int RunPool(uint32_t key, void* to);
bool RunNoAids(); // the race is one without driving aids
int RunRule();    // its twist (src/game/include/run_rules.h); 0: none, or no run's race
bool RunWeather(std::string_view label, int& time, int& sky);
}
