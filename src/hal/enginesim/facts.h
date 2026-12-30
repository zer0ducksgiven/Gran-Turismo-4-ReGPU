#pragma once
#include <array>

// What is known of an engine and of a car: the rows of tables.h
namespace hal::sim
{
enum class Joins { Single, Dual, H, X, Y, YDual }; // one bank, or how two of them go on: apart, a balance pipe, crossed, one pipe, one pipe and two tips

struct EngineFacts // (mm, degrees of the crank, litres, bar)
{
    const char *key, *layout;
    int diesel;
    double litres, bore, stroke, squeeze, valves;
    const char *train, *firing, *banks; // (degrees between the burns; the bank each is in)
    double inOpens, inCloses, exOpens, exCloses, switchRpm; // before the top, after the bottom, before the bottom, after the top
    const char* breathes;
    double runner, plenum;
    int air; // 0 by itself, 1 a turbo, 2 two, 3 a blower, 4 both
    double boost;
    const char* manifold;
    double primary, primaryWide, spread;
    Joins joins;
    double pipe, cats, silencers, tips;
};
// What nobody has published of a car, as far as a recording of it tells: times what is estimated for it, and dB
struct Quirks
{
    double primary = 1, runner = 1, front = 1, way = 1, box = 1, boxLength = 1, tail = 1, apart = 1, uneven = 1, block = 1; // lengths, litres, what differs, how high the block rings
    double intakeUp = 0, blockUp = 0, dull = 0; // how much of the intake and the engine comes through its body; its exhaust over 1.5 kHz
    int dice = 0;                               // which of its cylinders are a little stronger
    std::array<double, 8> ear{};                // all of it on its way to who hears it, at 56 Hz and each octave above, dB: what its body and its road do
};
struct CarFacts
{
    const char *label, *engine;
    int position, kind; // in front, amidships, behind; road, race, tuner, concept, other
    double year, length, wheelbase;
    int tips;
    double tipX, tipY, tipZ, tip2X, tip2Y, tip2Z, tipBack; // m: right, up, behind the middle; how much the first points back
    double torque, there; // Nm, and the revs at which 85 parts in a hundred of it are there
    const char* gears[4]; // as sold, close, super close, full custom ("": none)
    double final_[4];
    Quirks quirks;
};
}
