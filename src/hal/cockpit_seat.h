// The cockpit view's seat (docs/COCKPIT.md): the eye moved from where the car's driver has theirs, the view tilted and its
// field of view changed, for every car and on top of that for one car; set on a page of its own in the race pause menu
// (drawn by the renderer as the chase camera's is). gt4.ini cockpit_*.
#pragma once
#include <cstdint>
#include <string>

// All from the car's own seat (0: GT4's data as it is)
struct SeatSettings
{
    float up = 0, ahead = 0, right = 0; // metres
    float tilt = 0;                     // degrees, up +
    float fov = 0;                      // degrees wider, vertically
    float turn = 0;                     // degrees, to the right +
};
struct ChasePageRow;

// Where the seat's settings start from (cockpit_framing): the view as other games frame theirs, the head at a set distance
// from the car's own steering wheel; closer still; or wide, with GT4's lens and the head where the car's seat has it. Only on
// one screen: triple screens and VR start from the seat
enum { kFramingStandard, kFramingClose, kFramingWide, kFramings };
extern const char* const kFramingNames[kFramings]; // (gt4.ini's)
int SeatFraming();
void SetSeatFraming(int framing);

// Whether the cockpit is the view on screen (paused too)
// The cockpit view, its 3D cabins and convertibles raced open: Z-tune's feature "cockpits" is on (GT4_COCKPIT=0 or 1 goes before it)
bool Cockpits();
bool SeatViewShown();
// The page: opened from the race pause menu (Select / Tab) while the cockpit is the view
bool SeatPageOpen();
bool SeatLooksBack(); // the cockpit view turned round (L1)
bool SeatWheelPage(); // and it shows the steering wheel's rows (host/cockpit_wheel.h)
bool SeatFitPage(); // its interior's page
bool SeatEye(float eye[3]); // where the pictures' eye is in the car (its space, metres: front at -z), its head's movement and all; false: not known
void SeatRaceMode(const char* mode); // the race's kind, as GT4 names it (host/events.cpp)
bool SeatGhosts(); // the other car is a ghost: it drives through the player's
void SeatMoved(float moved[3]); // right, up, ahead: how the pictures' eye is from the car's own seat, metres
void SeatPageShow();
void SeatPageInput(uint16_t held, uint8_t lx, uint8_t ly); // as ChasePageInput
int SeatPageRows(ChasePageRow* rows, int max, int& selected, uint32_t& version);

// Triple screens with their real sizes (triple_mode = physical): where in the car they stand (cockpit_screens), the seat
// moved forward or back for it. The renderer measures the windscreen: asked for (moved: right, up, ahead, how the picture's
// eye is from the car's own seat), and its answer, metres ahead of the seat's eye at eye level and at its foot (0: none)
bool SeatWantsWindscreen(float moved[3]);
void SeatWindscreen(float level, float foot);

// gt4.ini: a key's value taken (false: not one of these); the keys written (host/settings.cpp)
bool SeatKey(const std::string& key, const std::string& value);
