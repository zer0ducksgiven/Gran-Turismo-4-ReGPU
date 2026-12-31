#pragma once
// Rygar Edition's features and options (docs/RYGAR-EDITION-PLAN.md): gt4.ini rygar turns them all off together, rygar_off
// lists the ones turned off (comma-separated keys), rygar_on the ones turned on of those that are off as shipped (false at the
// end of their row), rygar_<option> holds each number. The launcher's page is made from this
// file by tools/module_features.py (launcher/GT4Launcher/wwwroot/module_features.js): run it after changing a row here.
// GT4_RYGAR, GT4_RYGAR_OFF, GT4_RYGAR_ON and GT4_RYGAR_<OPTION> override them for test runs.
#include "hal/modules.h"

namespace hal::rygar
{
inline constexpr const char* kId = "rygar";
inline constexpr ModuleFeature kFeatures[] = {
    { "weather", "Time and weather", "Dynamic time and weather", "Day turns to night and the weather changes as you race: rain, storms, snow, fog and grip. Needs the native renderer.", "start" },
    { "lamps_3d", "Time and weather", "3D track lamps", "The flat street lamps and floodlights of Suzuka, Capri and Autumn Ring get a real shape.", "race" },
    { "gearbox", "Driving", "Real clutch and gearbox", "With a clutch pedal and an H-shifter: each car is driven with the gearbox it really has, stalls, and grinds its gears.", "race", false },
    { "qualifying", "Race weekend", "Qualifying", "A session alone on the track sets the grid. Without a time you start last.", "race" },
    { "start_types", "Race weekend", "Start types", "Every rolling start is in two files at 30 km/h. Most Beginner cups stand on the grid.", "race" },
    { "penalties", "Rules", "Penalties", "Time lost for contact, walls, cones and leaving the track with all four wheels.", "race" },
    { "disqualification", "Rules", "Disqualification", "A very hard impact ends your race.", "race" },
    { "payouts", "Economy", "Higher payouts", "The top three are paid more, the others nothing.", "race" },
    { "beginner_wear", "Economy", "No wear in Beginner events", "Beginner races use no fuel and no tyres.", "start" },
    { "dealer", "Economy", "Used car dealer", "All used cars on one page, with filters, and Buy Used on the event page. The Auction's list in the same cards.", "start" },
    { "circuit", "Circuit Experience", "Circuit Experience", "49 circuits to learn sector by sector, each with its own car, cups and prizes.", "start" },
    { "snow_tyres", "Race weekend", "Snow tyres for every car", "Every car can buy them, start any race on them and change to them and back in the pits, as the modern drivers do. They hold far better on snow, and less on tarmac.", "start" },
};
inline constexpr ModuleOption kOptions[] = {
    { "penalty_s", "penalties", "Length", "How long a penalty lasts.", "s", 1, 10, 1, 5 },
    { "dq_g", "disqualification", "Impact", "The force that ends your race.", "g", 4, 12, 0.5, 6 },
    { "payout", "payouts", "Multiplier", "What the top three are paid, against GT4's prizes.", "x", 1, 3, 0.1, 1.5 },
    { "weather_odds", "weather", "How often", "The odds of rain, snow and fog, from never to twice as often.", "x", 0, 2, 0.1, 1 },
    { "weather_quality", "weather", "Quality", "Beams, reflections and drops drawn. Changes only the picture.", "", 0, 2, 1, 1, "low|medium|high" },
    { "night_light", "weather", "Night brightness", "How bright the night is. Changes only the picture.", "x", 1, 3, 0.1, 1 },
    { "gearbox_wear", "gearbox", "Wear", "Ground gears and an over-revved engine stay so until the race ends. Your own car's clutch wears for good: GT Auto has a new one.", "", 0, 1, 1, 1, "off|on" },
    { "restart_button", "circuit", "Restart button", "Hold it for half a second in a trial to start again. L3 is the left stick's click; a wheel's is set on the Wheel tab.", "", 0, 3, 1, 0, "l3|r3|d-pad down|select" },
    { "restart_key", "circuit", "Restart key", "The same on the keyboard.", "", 0, 5, 1, 0, "backspace|t|g|x|f|z" },
    { "arcade_time", "weather", "Arcade: time of day", "The hour of Arcade mode's single races.", "", 0, 5, 1, 0, "random|dawn|morning|noon|dusk|night" },
    { "arcade_sky", "weather", "Arcade: weather", "The weather of Arcade mode's single races.", "", 0, 6, 1, 0, "random|clear|clouds|rain|storm|snow|fog" },
    { "dealer_cars", "dealer", "Car previews", "Show a static picture or the real 3D car on each card in the Used Car Dealership and Auction. Static pictures use far less graphics power.", "", 0, 1, 1, 0, "static_picture|real_car" },
};
}
