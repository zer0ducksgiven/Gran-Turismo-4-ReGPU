// A car's dashboard as a 3D model (.glb) of ours or a modder's, drawn in the cockpit view in place of the few triangles GT4
// has for it, its instruments live. From the folder cabins beside the game: <name>.ini says which cars it is for and which
// of GT4's pieces go. docs/COCKPIT.md, "A dashboard in 3D". gt4.ini cockpit_cabins.
#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "cockpit_fit.h"
#include "cockpit_grip.h"
#include "cockpit_wheel.h"

namespace cabin
{
// What a piece shows, told by its material's name: "glow" (a light of its own, not lit), and after it, with colons between,
// revs:<from>:<to> (as many of its triangle pairs as the revs reach), speed:<100, 10 or 1>:<figure>, gear:<0 (reverse) to 9>, unit:<mph or km/h>,
// needle:<revs, km/h, mph or boost (kgf/cm2)>:<from>:<to>:<degrees at from>:<at to>:<x>:<y>:<z>:<lean>,
// and on its own water:<x>:<y>:<z>:<radius>:<to the rim> (a cup's water: its surface, points from its middle there, tilts as the
// car speeds up, brakes and turns, and sloshes)
struct Live
{
    enum Kind : uint8_t { kAlways, kRevs, kSpeed, kUnit, kNeedle, kWater, kGear } kind = kAlways;
    bool glow = false;
    bool lever = false; // "lever" and anything after a colon: moves as GT4's gear lever does, about its foot
    bool wheel = false; // "wheel" and anything after a colon: turns as GT4's steering wheel does, about its middle
    float tone = 1, shine = 1; // its finish, by its material's name (FinishOf): how light, and how much of the light glances off it
    // What it is made of, by the same: its grain up close (gs.hlsl StuffAt); from kGlossy on it has none (kPane: GT4's window glass, seen from inside; no material)
    enum Stuff : uint8_t { kBare, kLeather, kCloth, kPlastic, kCarpet, kVinyl, kSuede, kLining, kGlossy, kMetal, kPane } stuff = kBare;
    char pedal = 0; // c, b or t: of the clutch, the brake or the throttle (SplitPedals): it turns about its arm's top
    char head = 0; // "...:head:<l, r or i>": a mirror's housing (left, right, inner), "mirror:<which>" its glass: they turn as one (cockpit_mirrors.inl)
    bool mine = false; // the back of the driver's own seat (SplitSeat): from the seat it is not drawn, the eye being nearly in it
    bool door = false; // of the door mirrors of the folder cabins/mirrors: the cockpit view's alone
    bool paint = false; // "paint" and anything after a colon: in the car's own paint (its body's colour), lit as the rest
    bool body = false; // (with it: painted by the player's choice, its picture's light and shade over the very colour)
    float from = 0, to = 0; // kRevs, kNeedle
    // kNeedle: what it shows; its angles at from and to, clockwise from upright; its middle in the car (its points are from there,
    // itself upright); how far its dial leans back, degrees
    enum Shows : uint8_t { kOfRevs, kOfKmh, kOfMph, kOfBoost } shows = kOfRevs;
    float yaw = 0; // (kNeedle: its dial turned about the upright after that, radians)
    float angle[2] = {}, at[3] = {}, lean = 0; // (kWater: at its middle, lean its radius, from how far it stands below the rim)
    int litPicture = -1; // (glow: with the lamps on by night: what of its picture shines, the marks and figures or a white face, a picture more. -2: nothing does)
    int place = 0, figure = 0; // kSpeed; kUnit: figure 1 mph, 0 km/h; kGear: 0 reverse
};
struct Cabin
{
    std::string name;
    ownwheel::Model model; // its points in the car's space: metres, x right, y up, the front at -z
    std::vector<Live> live; // each piece's
    struct Hidden
    {
        uint64_t texture = 0;
        uint32_t triangles = 0, points = 0; // (0: however many it has)
        bool placed = false; // only the one whose first point is here (the car's space, to 1.5 cm): a car's left and right may be alike in all else
        float at[3] = {};
        std::vector<std::pair<uint32_t, uint32_t>> only; // these of its triangles, from and to; none: all
    };
    struct PaintAt { uint32_t triangles = 0, points = 0; float at[3] = {}, uv[7][2] = {}; int many = 0; } paintAt; // where GT4's door mirrors' colour is: this piece, those points of its texture (many 0: not known)
    // The same triangles by themselves ("hide_tri", "outside_tri": tools/hidetri.py), sorted: with the lamps lit (at night, at each
    // touch of the brakes) GT4 draws some of them in other pieces, which the lists do not know (renderer/livery.inl LampPiece)
    std::vector<uint32_t> hiddenTri, outsideTri;
    std::vector<Hidden> doorMirrors; // GT4's, ours are there for them: not drawn in the cockpit view
    std::vector<Hidden> hidden; // GT4's pieces, or parts of them, that are not drawn
    // A hard top whose show car is open (Hyundai HCD6), with roofs_down (gt4.ini) on: its model then has no roof ("open_model",
    // and "open_hide" in place of "hide"), and these triangles of its body are not drawn in the other views either, on the
    // player's car alone ("roof"; renderer/dash.inl RoofsOff)
    std::vector<Hidden> roof;
    bool open = false; // (read as such)
    fit::Fit fit;            // what it is fitted with (cockpit_fit.h)
    bool sequential = false; // its lever goes straight back and forward
    bool stripped = false; // a racing interior: its bare metal in the body's paint
    // ("open = always": the car is raced open whatever roofs_down says)
    std::vector<Hidden> outside; // of GT4's pieces those that show through the windows from outside, left out when the cabin is drawn there
    // A hard top's back pressed flat onto the open car's deck ("squash" pieces, "squash_line = <z0> <y0> <z1> <y1> <how much stays>":
    // the deck's line, metres in the car, and what of a piece's height over it is left): GT4's own glass and paint, lying there
    std::vector<Hidden> squash;
    float squashLine[5] = { 0, 0, 1, 0, 0.05f };
    uint64_t lever = 0; // the texture of its gear lever, a piece that moves by itself; 0: left alone
    uint64_t wheel = 0; // the same of its steering wheel
    // A closed car has neither: where the model's own are then, the lever's foot and the wheel's middle (the car's space)
    struct Place { bool set = false; float at[3] = {}; } leverAt, wheelAt;
    // Where the wheel is that the driver holds: wheelAt, or in an open car where GT4 has its own (Seated). gt4s: it is GT4's own,
    // the cabin has none
    Place wheelIs;
    bool gt4s = false;
    // Its instruments with the lamps on by night (Rygar Edition): "dial_light = <r> <g> <b> [<needles' r> <g> <b>]" (0..1), how the
    // marks and figures (or a white face) shine and how the needles do. What has a light of its own, a clock or a digital dash, keeps its colours
    float dialLight[3] = { 0.80f, 0.78f, 0.66f }, needleLight[3] = { 0.9f, 0.9f, 0.9f };
    float dialDark[3] = { -1, -1, -1 }; // "dial_dark = <r> <g> <b>" (0..255): the pale metal its instruments are set in, which stays dark
    bool closed = false; // (with either: the model is the whole cabin, so no other dials or wheel of ours)
    // The driver's arms of ours (cockpit_arms.inl): "arms = <wider> <higher> <further back> [<arm length scale>]" moves both
    // shoulders (metres), "arms = off" leaves them out; "suit = <r> <g> <b>" (0..1) the sleeves' colour
    struct ArmsAt { bool off = false; float shift[3] = {}; float scale = 1; float suit[3] = { 0.105f, 0.125f, 0.190f }; } arms;
    bool vintage = false; // its driver wears a leather jacket and tan gloves, not a race suit (driver = modern | vintage; else by the car's year)
    // Its pedals, found by their shape (all cabins have the same three, hung alike; an automatic has no clutch): the pads' middles
    // in the car; the driver's feet work them (cockpit_arms.inl). rest: the pad for the left foot, where there is one
    struct Pedals { bool any = false, clutch = false, rest = false; float at[3][3] = {}, restAt[3] = {}, floor = 0, seat = 0; } pedals; // (c, b, t; seat: its cushion's top under the thighs, 0: not known)
    float knob[3] = {}, knobHalf = 0; // its own gear lever's knob from the lever's foot, half its width (0: no such lever)
    float eye[3] = {}; // "eye = <higher> [<further ahead> [<further right>]]" (metres): where this car's driver sits, from where the game's figures put them
    float wheelTilt = 0; // "wheel_tilt = <degrees>": its wheel's top further from the driver than GT4 has it
    bool feet = false; // "feet = on": the driver's legs, though its model has no pedals
    float rim = 0; // its wheel's rim, its middle line's radius (metres; 0: none of its own)
    float rimBy[72] = {}; // the same every 5 degrees from its top, to the left (a flat bottom, a racing wheel's corners)
    float rimAt = 0; // and how far that is from the wheel's middle, towards the driver
    float rimHalf = 0; // half its thickness
    bool shaped = false; // a racing car's wheel far from round (cut off below, open above, a yoke): 240 degrees from lock to lock, and the hands never leave their places on it
    std::shared_ptr<const grip::Field> wheelNear; // how near its surfaces are, for the fingers to close on
};
// An open car's cabin once GT4 has said where its steering wheel is and how large (metres): with all the driver needs to sit in it
// (its pedals, the wheel's rim). It takes a while
std::shared_ptr<const Cabin> Seated(const std::shared_ptr<const Cabin>& cabin, const float wheel[3], float radius);
void Shade(Cabin& c); // its soft shadows (cockpit_shade.cpp), in its points' normals; as it is read
// The one for the player's car, once read (on a thread of its own); null: none
std::shared_ptr<const Cabin> Now();
// Which boost kits the player's car has besides its own parts (1 a turbo's, 2 a supercharger's): with one, a gauge of ours stands on
// its dashboard (cabins/gauge/boost.glb, where the cabin's "gauge = <x> <y> <z> <turned, degrees>" says), as cockpit_fit.h has it
void SetBoostKit(int kit);
// Other cars' cabins (the computer's, seen from outside): which car's model a piece of GT4's is, by the pieces each cabin's
// "hide" names that are its model's alone (-1: none known); and that model's cabin, read on a thread of its own when first asked
// for (null till then). A few are kept.
int ModelOf(uint64_t texture, uint32_t triangles, uint32_t points);
bool ModelPicture(uint64_t texture); // some piece of a cabin's model has this picture
std::shared_ptr<const Cabin> Model(int model);
// The cars that are always raced open ("open = always"), whoever drives them: each its roof's triangles and what of its back is
// pressed flat
struct Opened { std::vector<Cabin::Hidden> roof, squash; float line[5]; };
const std::vector<Opened>& AlwaysOpen();

void LookAhead(); // looks the cabins' folder through (0.2 s), on a thread as the program starts: the first picture did
bool On();
void SetOn(bool on);
bool SettingsKey(const std::string& key, const std::string& value); // gt4.ini: true when it is ours
}
