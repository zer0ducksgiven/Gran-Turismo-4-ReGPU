// The cockpit view's dashboard, for the closed cars (GT4 has nothing inside them): a steering wheel where GT4's own data
// put the car's, as large and as tilted, turning with the steering, and behind it a rev counter and a speedometer marked as
// the race's own panel marks them for the car, their needles live. Meshes and pictures are made here once a car; the
// renderer (src/host/renderer/dash.inl) draws them among GT4's own shapes, so triple screens, VR and anti-aliasing take
// them as they do the car. The wheel may be the player's own (cockpit_wheel.h). gt4.ini cockpit_dash = full, dials, wheel, off.
#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "cockpit_cabin.h"
#include "mirror_reach.h"

#include "hal/gs_tex.h"

namespace dash
{
struct Part
{
    uint32_t mesh = 0, index = 0; // bytes into the meshes
    uint32_t verts = 0, indices = 0;
    int picture = -1;             // Picture()'s, -1 none
    bool blend = false, cut = false, repeat = false; // its picture: see-through, cut out at half, repeated
    float at[3][4] = {};          // its space to the car's (metres; x right, y up, front at -z): a row each
    bool cabin = false;           // a piece of the car's 3D dashboard (cockpit_cabin.h): stands where it is, among the car's own
    bool lever = false;           // and moves with GT4's gear lever: its points from the lever's foot
    bool wheel = false;           // or turns with its steering wheel: its points from the wheel's middle
    float own = 0;                // above 0: shown at this much of its own brightness, not lit
    float night[3] = {};          // (with own) and as much more of it over a night, when the lamps are on; 0: none
    int nightPicture = -1;        // its picture then (-1: the same)
    bool paint = false;           // in the car's own paint: the renderer gives it the body's colour
    bool body = false;            // (with paint: the very colour GT4's textures give the body, its picture over it)
    uint32_t coat = 0;            // (with body: its points again for what the paint reflects, their colour how open they lie; 0 none)
    bool door = false;            // a door mirror of ours: the cockpit view's alone
    bool mirror = false;          // a mirror's glass: the world behind (hal/mirrors.h)
    int car = -1;                 // a piece of the car itself as a door mirror shows it: which of OwnCar's
    uint8_t stuff = 0;            // what it is made of (cockpit_cabin.h Live::Stuff), and how glossy that is
    float gloss = 0;
    float sun = 1;                // how much of the sun it takes, where that falls on it
    bool figure = false;          // the driver of ours (cockpit_arms.inl): the cockpit view's alone
    float dark[3] = {}, key[3] = {}, fill[3] = {}, shine[3] = {}; // lit: GT4's units (255 the brightest)
};
constexpr uint32_t kBytes = 40u << 20; // room for the meshes

// The meshes (positions, texture places and normals as native::kVertexBytes has them) when they are other than `seen`
bool Meshes(std::vector<uint8_t>& out, uint32_t& seen);
std::shared_ptr<const hal::GsTexture> Picture(int n); // (null: there are no more)
// Whether this place in the car (metres) is its own steering wheel's, one of ours being drawn in its stead
bool Replacing();
bool Replaced(const float at[3]);
// how much higher, further ahead and further right this car's cabin has its driver's eye (metres)
bool CabinEye(float at[3]);
bool SeatEye(float at[3]); // where that is in the car (metres); false: not known
// What to draw this picture, for an eye at this place of the car (metres); light: 0 night .. 1 a sunny day. None: not for
// this car, or the eye is too near the wheel. turned: that space is the car's turned half round
void Parts(std::vector<Part>& out, const float eye[3], float light, bool& turned);
// the lining's colour in the light of the last Parts, as its key light has it (1: the brightest); false: none
bool Lining(float out[3], bool& painted);
// The top of its dashboard, for its reflection in the windscreen: how high it is, from where to where it goes (z, metres, the
// car's space), how light the last Parts were, and it from above (0.8 m to either side, front to back); false: not known
struct DeckTop { float y = 0, front = 0, back = 0, light = 0; std::shared_ptr<const hal::GsTexture> picture; };
bool Deck(DeckTop& out);
// The room inside this car's cabin, where none of the bodywork is unless a crash has pushed it in (metres, the car's space): half
// its width at the door trims' top, that top's height, how far ahead it goes there (z); false: not known. turned: as Parts has it
bool Room(float out[3], bool turned);
// The same for the damage's code, which keeps the dents out of it (game/runtime/damage_model.c): in tenths of a millimetre, 3: 1
// for a car turned half round, 4 to 7: DoorMirrorsAt's (7: 0 without). 0 all: not known (GT4_INSIDE_ROOM=0, tests)
int RoomPart(int which); // (8, 9: told by the damage code, whether the player's car has no dents, or some)
bool Dented();
bool LooksTurned(const float eye[3]); // whether the eye, as the pieces give it, is that of the car turned half round
// The cabin's parts for the views from outside (renderer/dash.inl OutsideCabins): as Parts' own, but none that moves by a piece
// of GT4's (an open car's wheel and lever: GT4 draws its own there)
void OutsideParts(std::vector<Part>& out, float light);
// Other cars' cabins (cockpit_cabin.h Model): these to be among the meshes; and one's parts, still (its dials at rest, GT4's wheel
// and lever where it has them), once its meshes are there (false till then)
void OthersWanted(const std::vector<std::shared_ptr<const cabin::Cabin>>& want);
bool OtherParts(const cabin::Cabin* c, std::vector<Part>& out, float light);
// The driver's arms' meshes, made anew each picture (Parts' figure parts point at them, in the last 4 MB of the room): taken once
constexpr uint32_t kFigureAt = kBytes - (4u << 20);
void TakeFigure(std::vector<uint8_t>& into); // (into: the last picture's, whose room is used again)
void MakeHands(); // the driver's hands' model (0.15 to 0.3 s), on a thread as the program starts: a race's first picture did
bool OwnFigure(); // the car the cockpit view is in is open, its driver modelled
// Whether this car's 3D cabin is what the view from the seat has
bool CabinThere();
// Whether the car's own pieces with this texture are gone, its 3D dashboard being drawn in their place
bool Hides(uint64_t texture, uint32_t triangles, uint32_t points, const float* first, std::vector<std::pair<uint32_t, uint32_t>>* only = nullptr); // (only these of its triangles, from and to; none: all)
// Which of GT4's pieces the player's car's door mirrors' colour is read from, at which points of its texture (their number; 0: none)
int MirrorPaint(uint32_t& triangles, uint32_t& points, float at[3], float uv[7][2]);
// Where its door mirrors of ours are, either side: from how far out, their middle's height and place along the car, and how far they reach from it (metres; false: none)
bool DoorMirrorsAt(float at[4]);
// The car's own body and wheels, as GT4 drew them last for its mirror (once a race step; metres, in the car), each point with its
// light on it (GS colours) and its place on its texture: the door mirrors show its side
struct CarPoint { float p[3], n[3], s, t; int32_t c[4]; };
struct CarPiece { std::vector<CarPoint> points; std::vector<uint16_t> order; bool oneSided = false, over = false; uint32_t shape = 0; }; // (over: a see-through layer on others;
// shape: OwnCar's own number, the same as long as its points are where they were)
void OwnCar(std::vector<CarPiece>&& pieces, std::vector<mirror_reach::Car>&& behind); // behind: the other cars in the same picture
uint64_t Lever(); // the texture of its gear lever, when the 3D dashboard has one of its own; 0: none
uint64_t Wheel(); // the same of its steering wheel; 0 as well while one of ours is drawn in its stead
bool WheelStands(float at[3]); // where GT4 has it, if the cabin has one of its own: what stands there is GT4's, whatever its texture (cars that share a cabin, other paints)
// GT4's own wheel in an open car whose 3D dashboard has none, as it is drawn now: its middle, and its ways to the right (metres, any
// length); where its gear lever's foot is
bool WantsWheel(float at[3]); // whether that is asked for, and about where it is
void WheelIs(const double x[3]);
void LeverIs(const double at[3]);
bool OursShown(); // the driver is ours, just now
bool Shown(); // it was, the last time it was asked for
// What of it is drawn (cockpit_dash = full, dials, off)
enum { kOff, kDials, kFull, kWheelOnly };
extern const char* const kModes[4];
int Mode();
void SetMode(int mode);
bool SettingsKey(const std::string& key, const std::string& value); // gt4.ini: true when it is ours
}
