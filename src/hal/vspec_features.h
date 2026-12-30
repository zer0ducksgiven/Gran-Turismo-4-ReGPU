#pragma once
// Z-tune's features, each with its own switch: gt4.ini evo_off lists the ones turned off (comma-separated keys), and
// vspec turns them all off together. The launcher's Z-tune tab shows this list (made from this file by
// tools/evo_features.py into launcher/GT4Launcher/wwwroot/evo_features.js: run it after changing a row here).
// A feature that is off at first is on only when evo_on lists it (and evo_off does not).
// GT4_EVO_OFF and GT4_EVO_ON override the two for test runs.

struct VspecFeatureInfo
{
    const char *key, *group, *name, *about;
    bool offAtFirst = false;
};

inline constexpr VspecFeatureInfo kVspecFeatures[] = {
    // GT Mode's rules
    { "extreme_b", "GT Mode rules", "Extreme Events at International B", "Extreme Events ask for an International B licence, not A." },
    { "endurance_20", "GT Mode rules", "Endurance events at 20%", "Endurance events open once 20% of the game is done." },
    { "refresher_price", "GT Mode rules", "Rigidity Refresher price", "A quarter of the car's value, up to 35,000 Cr." },
    { "power_limits", "GT Mode rules", "Power limits include the exact value", "A car with exactly an event's power limit may enter." },
    { "any_car_won", "GT Mode rules", "Any car in events already won", "Once every race of an event is won, any car may enter it." },
    { "cylinder_rules", "GT Mode rules", "Cylinder rules", "Four, Six and Eight-Plus Cylinder events check the engine." },
    { "shorter_races", "GT Mode rules", "Shorter endurance races", "1000 Miles! and the Formula GT championship, a third as long." },
    { "road_tyres", "GT Mode rules", "Road cars start on road tyres", "New road cars come on N3 tyres; sports tyres are bought at the tune shop." },
    { "rally_tyres", "GT Mode rules", "Dirt and snow tyres for rally cars", "Race cars that can take dirt tyres own a set of each." },
    { "used_cars", "GT Mode rules", "More older used cars", "Some everyday used cars make room for older ones, week by week." },
    { "random_lots", "GT Mode rules", "Random used car lots", "Each card gets its own used cars each week; some come tuned or with high mileage." },
    { "auction", "GT Mode rules", "The Auction", "A World Map place with six cars a week, race cars among them, won by bidding against rivals." },
    { "trade_in", "GT Mode rules", "Trade-in at the dealers", "Part-exchange the car you are in: what it sells for comes off the new one's price." },
    { "sales", "GT Mode rules", "Dealership sales", "Each week three makers sell their cars for 20% less." },
    { "cheat_codes", "GT Mode rules", "Cheat codes at any time", "GT4's button codes for money, gold results and licences work from the first day, not after 365." },
    { "earned_prizes", "GT Mode rules", "Prize cars on sale once earned", "A prize car no shop sells is at its maker's once its event is won." },
    // cars and parts
    { "car_stats", "Cars and parts", "Spec II's car corrections", "Weights, balance, grip, downforce, torque and more for 185 cars." },
    { "shown_power", "Cars and parts", "Power on every car's sheet", "Power and torque where GT4 prints ----." },
    { "hidden_cars", "Cars and parts", "Hidden cars on sale", "Cars on the disc that no shop sells: the Mini 1.3i, the Altezzas, the Esso cars and more." },
    { "vauxhall", "Cars and parts", "Vauxhall dealership", "Six Vauxhalls in the British showroom." },
    { "plain_ford_gt", "Cars and parts", "Ford GT without stripes", "Sold beside the striped one." },
    { "turbo_kits", "Cars and parts", "Turbo kits for more cars", "Stages 1 to 3 for the road cars GT4 sells none for." },
    { "superchargers", "Cars and parts", "Superchargers", "For 110 road cars." },
    { "displacement", "Cars and parts", "More displacement for every car", "GT4's one bore-up, for every tunable car but the rotaries." },
    { "engine_stage3", "Cars and parts", "Stage 3 engine tuning", "For the 11 road cars GT4 stops at stage 2." },
    { "gearboxes", "Cars and parts", "Close and super-close gearboxes", "For the cars GT4 sells only a close one, or none." },
    { "awd", "Cars and parts", "AWD conversions", "For two-wheel-drive road cars, 25,000 Cr." },
    { "missing_parts", "Cars and parts", "Missing parts", "Dirt and snow tyres for every road car, nitrous for four more; intercoolers need boost." },
    { "instant_parts", "Cars and parts", "Parts fitted at once", "No timer bar, no question: a bought part is on the car." },
    // GT Auto
    { "paint_shop", "GT Auto", "Paint shop", "Repaint your car in any of its colours, 5,000 Cr." },
    { "restoration", "GT Auto", "Full Restoration", "Engine, oil and body as new, the mileage back to 0." },
    { "maker_wheels", "GT Auto", "Maker wheels", "The makers' own wheels at the Wheel Shop." },
    // menus
    { "title_logo", "Menus", "Z-tune logo on the title screen", "Under the Gran Turismo 4 logo." },
    { "quick_menu", "Menus", "Quick Menu on Select", "Jump to any place in GT Mode." },
    { "l1r1_jump", "Menus", "L1 and R1 jump by 10", "In lists and sliders." },
    { "map_shortcuts", "Menus", "L2 and R2 on the world map", "To GT Auto and Tuner Village." },
    { "makers_az", "Menus", "Makers A to Z in the garage", "" },
    { "garage_columns", "Menus", "Garage columns", "Engine, its size and length, to show and sort by." },
    { "owned_marks", "Menus", "Owned cars marked", "\"(owned)\" after a car's name in the showrooms and used car lots." },
    { "descriptions", "Menus", "Car descriptions", "A Description button in the dealers, and a line in the garage's car view." },
    { "engine_names", "Menus", "Engine names", "On the spec sheet and in the descriptions." },
    { "car_names", "Menus", "Fixed car names", "102 names with their spacing and slips put right." },
    { "gear_lines", "Menus", "Gear chart lines", "Upright lines at 100, 200 and 300 km/h in the Gear Ratios chart." },
    { "home_week", "Menus", "The week on Home", "The week number after the days." },
    { "home_car", "Menus", "Your car on Home", "Its power, weight and engine under the garage door." },
    { "prize_car", "Menus", "Prize car on event pages", "" },
    { "prize_paint", "Menus", "Prize car's paint name", "On the prize screen." },
    { "best_points", "Menus", "Best A-spec points on event pages", "" },
    { "opponents", "Menus", "Opponents on event pages", "Every car an event's first race can give you." },
    { "event_garage", "Menus", "Garage from an event's page", "When an event does not take your car, your garage with only the cars it does." },
    { "licence_times", "Menus", "Your best licence times", "On the licence pages." },
    { "licence_prizes", "Menus", "Licence and mission prize cars", "Shown in the licence hall and the missions." },
    { "next_prizes", "Menus", "Next prize car and course", "In Game Status." },
    { "cars_owned_count", "Menus", "Different cars owned", "\"3 cars (3 of 721)\" in Game Status." },
    { "confirm_theater", "Menus", "Ask before the Replay Theater", "" },
    { "saved_courses", "Menus", "Course Registration of any course", "Courses not open yet can be registered too." },
    { "arcade_laps", "Menus", "Arcade laps up to 99", "Options, Arcade and 2 Player (GT4: 50)." },
    { "secret_options", "Menus", "Hidden options shown", "The two option pages GT4 keeps for controller 2." },
    // new races
    { "synth", "New races", "Event Synthesizer", "Make your own races." },
    { "champ", "New races", "Championship Builder", "Make your own championships." },
    // on track
    { "modern_pad", "On track", "Modern controller layout", "Accelerate with R2 and brake with L2, shift up with Cross and down with Square. Buttons you set up yourself stay as they are." },
    { "solo_starts", "On track", "Rolling or standing time trials", "Time trials and solo practice ask how you want to start: rolling, or standing on the grid." },
    { "cockpits", "On track", "Cockpit view", "Drive from the driver's seat: change view goes there after the bonnet. The 3D interiors download by themselves. Convertibles race with their roofs down. By braaap-stututu." },
    { "engine_sounds", "On track", "Simulated engine sounds", "Your car's engine and tuning parts are simulated as you drive, not played from recordings.", true },
    { "backfires", "On track", "New exhaust flames", "Backfires that differ from car to car: pops, crackles, fireballs, long jets and anti-lag bangs." },
    { "backfire_sounds", "On track", "New backfire sounds", "A bang for every flash of the new exhaust flames, and a different one for each kind of car." },
    { "car_damage", "On track", "Car damage", "Crashes dent the bodywork, scrapes scratch the paint, hard hits break lamps and glass and tear parts off, on every car. The driving stays GT4's own. By Aiden-Piercee." },
};

namespace hal
{
// the feature is on: Z-tune (vspec) is on and evo_off does not list it (off at first: and evo_on does)
bool VspecFeature(const char* key);
}
