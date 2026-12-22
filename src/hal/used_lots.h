#pragma once
// Z-tune's random used car lots (used_lots.cpp)
#include <cstdint>
#include <string>

namespace hal
{
uint32_t UsedLotsSalt(); // the memory card's own number, 0 with the lots as GT4 has them
uint32_t UsedLotsHash(uint32_t a, uint32_t b, uint32_t c);
void UsedLotsRare(const std::string& label, bool rare); // the list's tag for a car
// The debug panel's (debug_panel.cpp): a new number for the card, so its lots show another mix (false with the lots off),
// and how often a lot's car comes tuned, one in this many (8; 1 for every car)
bool UsedLotsReroll();
// The Parts clipboard (vspec_script.cpp): what the pen wrote on it for the car whose parts the page asked last. "0" to "15":
// a line's grade ("" is not fitted), the engine's eight and then the chassis's; "p0", "p1", "pd" its power as stock, as sold
// and the change, "w0", "w1", "wd" its weight's
const char* UsedLotsSheet(const std::string& what);
int UsedLotsTunedOdds();
void UsedLotsSetTunedOdds(int odds);
}
