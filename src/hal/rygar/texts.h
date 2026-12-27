#pragma once
// Every text Rygar Edition shows in the game, one row each with a column a language (English first; the PS2 mod's Italian,
// French, German and Spanish go in the columns after it). %s, %d: filled in where it is used.
#include <cstring>

namespace hal::rygar
{
enum Language { kEnglish, kLanguages };
struct Said
{
    const char* key;
    const char* text[kLanguages];
};
inline constexpr Said kTexts[] = {
    // the menu before a race
    { "start.qualify", { "Qualifying: your best lap sets your place. No lap: you start last." } },
    { "start.race", { "Race: you start %s. Your lap: %s" } },
    { "start.last", { "Race: you start last, without a qualifying lap." } },
    { "bspec.last", { "B-Spec = Director's mode. No qualifying: your car starts last." } },
    // tips, each once (tips.cpp); %s: the button and the key that start a trial again
    { "tip.qualifying", { "Qualifying comes first here.\nYour best lap sets your place on the grid.\nWithout a time you start last." } },
    { "tip.penalty", { "You had a time penalty.\nContact, walls, cones and leaving the track\nwith all four wheels all cost you time." } },
    { "tip.night", { "That was a race with the lights on.\nIf the night is too dark, raise its brightness\nin Options: ReGPU, Rygar options." } },
    { "tip.dealer", { "All used cars are on this one page now.\nThe filters at the top show only the cars\nyou are looking for." } },
    { "tip.circuit", { "Win a cup in every sector to open the full lap.\nThe car is provided. In a trial, hold %s\nor %s to start again." } },
    // the real gearboxes (src/game/runtime/gearbox.c)
    { "gearbox.h", { "H-shifter" } },
    { "gearbox.h.under", { "This car has no paddles: clutch and lever" } },
    { "gearbox.seq", { "Sequential gearbox" } },
    { "gearbox.seq.under", { "Paddles, not the H-shifter. Clutch to pull away" } },
    { "gearbox.paddles", { "Paddles" } },
    { "gearbox.paddles.under", { "This car has no H-shifter and works its clutch itself" } },
    { "gearbox.auto", { "Automatic" } },
    { "gearbox.auto.under", { "This car has no H-shifter: use the paddles" } },
    { "gearbox.stall", { "Engine stalled" } },
    { "gearbox.stall.under", { "Clutch to the floor starts it" } },
    { "gearbox.broken", { "Broken gear" } },
    { "gearbox.broken.under", { "Use another one" } },
    { "gearbox.hot", { "Hot clutch" } },
    { "gearbox.hot.under", { "Let the pedal up, or press it down" } },
    { "gearbox.burnt", { "Burning clutch" } },
    { "gearbox.burnt.under", { "Let the pedal up, or press it down" } },
    // the Circuit Experience (circuit.cpp)
    { "circuit", { "Circuit Experience" } },
    { "circuit_sector", { "Sector %d" } },
    { "circuit_full", { "Full lap" } },
    { "circuit.map", { "Circuit Experience: learn 49 circuits, a sector at a time, then drive the lap." } },
    { "circuit.count", { "Cups %d of %d" } },
    { "circuit.done", { "Laps %d of %d" } },
    { "circuit.needed", { "License needed" } },
    { "circuit.locked", { "In calibration" } },
    { "circuit.locked.why", { "In calibration: this circuit opens in a later version." } },
    { "circuit.tip", { "%d m, %d sectors and the full lap." } },
    { "circuit.length", { "%d m" } },
    { "licence.0", { "No License Needed" } },
    { "licence.1", { "B License" } },
    { "licence.2", { "A License" } },
    { "licence.3", { "International B License" } },
    { "licence.4", { "International A License" } },
    { "circuit.tyres.f", { "Car provided. Sports tires, soft" } },
    { "circuit.tyres.j", { "Car provided. Racing tires, soft" } },
    { "circuit.tyres.l", { "Car provided. Dirt tires" } },
    { "circuit.tyres.m", { "Car provided. Snow tires" } },
    { "circuit.best", { "Best  %s" } },
    { "circuit.sectors.first", { "Win a cup in every sector to open the full lap." } },
    { "circuit.trial.tip", { "%s, %d m. A gold cup pays %s." } },
    { "circuit.trial.won", { "%s, %d m. You have won all its credits." } },
    // and in the menu before a run
    { "circuit.start", { "Start the trial." } },
    { "circuit.exit", { "Back to the circuit's trials." } },
    { "circuit.next", { "Go on to: %s." } },
    { "circuit.won.platinum", { "Platinum lap!" } },
    { "circuit.car", { "For your platinum lap of %s." } },
    { "circuit.car.waits", { "Your garage is full.\nThe car of this circuit's platinum lap is kept for you.\nMake room for it, then come back here." } },
    { "circuit.money", { "Your money" } },
    { "circuit.cup.platinum", { "%s: platinum cup" } },
    { "circuit.cup.gold", { "%s: gold cup" } },
    { "circuit.cup.silver", { "%s: silver cup" } },
    { "circuit.cup.bronze", { "%s: bronze cup" } },
    { "circuit.won.gold", { "Gold cup! %s won." } },
    { "circuit.won.silver", { "Silver cup! %s won." } },
    { "circuit.won.bronze", { "Bronze cup! %s won." } },
    { "circuit.gap.gold", { "Gold in %s s" } },
    { "circuit.gap.silver", { "Silver in %s s" } },
    { "circuit.gap.bronze", { "Bronze in %s s" } },
    { "circuit.info.sector", { "Sector %d of %d, %d m, from a rolling start." } },
    { "circuit.info.full", { "The full lap, %d m, from a rolling start." } },
    { "circuit.info", { "No driving aids. Leave the track and the trial is over." } },
    { "circuit.info.restart", { "Hold %s or %s to start again." } },
    // the used car dealer (dealer.cpp)
    { "dealer.country", { "Country" } },
    { "dealer.maker", { "Maker" } },
    { "dealer.train", { "Drivetrain" } },
    { "dealer.sort", { "Sort by" } },
    { "dealer.least", { "Min. price" } },
    { "dealer.most", { "Max. price" } },
    { "dealer.any", { "Any" } },
    { "dealer.tip.price", { "Type a price in credits, or leave it empty for any price" } },
    { "dealer.keyboard", { "%Be : type     %Bf : delete     %Bc : done" } },
    { "dealer.all", { "All" } },
    { "sort.cheap", { "Price: lowest" } },
    { "sort.dear", { "Price: highest" } },
    { "sort.powerful", { "Power: highest" } },
    { "sort.weak", { "Power: lowest" } },
    { "sort.newest", { "Year: newest" } },
    { "sort.oldest", { "Year: oldest" } },
    { "dealer.event", { "For " } },
    { "dealer.none", { "There are no used cars this week." } },
    { "dealer.none.filter", { "No car matches these filters." } },
    { "dealer.none.event", { "None of this week's used cars can enter this event." } },
    { "dealer.tip.best", { ".  Best power to weight for its price" } },
    { "dealer.tip.owned", { ".  In your garage" } },
    { "dealer.tip.rare", { ".  A rare find" } },
    { "dealer.tip.tuned", { ".  Tuned: its own page lists the parts" } },
    { "dealer.tip.sold", { ".  Sold" } },
    // Z-tune's Auction on the dealer's cards (auction_page.cpp)
    { "auction.tip.open", { ".  Opening bid" } },
    { "auction.tip.deal", { ".  A good deal: a low opening bid" } },
    { "auction.tip.sold", { ".  A rival has bought it" } },
    { "auction.tip.won", { ".  You have won it" } },
    { "auction.tip.past", { ".  Sold last week" } },
    // the event's page (event_page.cpp)
    { "buy.used", { "Buy Used" } },
    { "rule.qualifying", { "Qualify" } },
    { "rule.qualifying.tip", { "Qualifying: a session alone on the track sets the grid. Without a lap you start last." } },
    { "rule.rolling", { "Rolling" } },
    { "rule.rolling.tip", { "Rolling start: two files at 30 km/h." } },
    { "rule.standing", { "Standing" } },
    { "rule.standing.tip", { "Standing start from the grid." } },
    { "rule.penalties", { "%d s" } },
    { "rule.penalties.tip", { "Penalties: %d seconds for contact, walls, cones and leaving the track with all four wheels." } },
    { "rule.dq", { "%s g" } },
    { "rule.dq.tip", { "Disqualification: an impact above %s g ends your race." } },
    { "rule.weather", { "Weather" } },
    { "rule.weather.tip", { "Weather: each race has its own hour, sky and grip. The forecast is on the page before it." } },
    // under GT4's penalty message
    { "reason.contact", { "Contact" } },
    { "reason.wall", { "Wall" } },
    { "reason.cone", { "Cone" } },
    { "reason.limits", { "Track limits" } },
    { "dq", { "Disqualified!" } },
    { "dq.under", { "Impact %d.%d g, limit %d.%d g" } },
};
inline const char* Say(const char* key)
{
    for (const Said& s : kTexts)
        if (!strcmp(s.key, key))
            return s.text[kEnglish];
    return key;
}
}
