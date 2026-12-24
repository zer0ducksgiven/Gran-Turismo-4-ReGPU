# The Auction (Z-tune)

An offline used car auction: race cars and newer, dearer road cars that start well under their value and are won by
bidding against computer rivals. Nothing online, not a market between players. A Z-tune feature (`auction`, GT Mode
rules); with it off the map has no Auction. Designed with the user 2026-12-21.

Code: `src/hal/auction.cpp` (stock, prices, rivals, the card's file), `src/hal/vspec_script.cpp` (`AuctionLayout`,
`Auction`: the map's place and the two pages), `src/game/runtime/used_lots.c` (`gt4_auction_premium`,
`gt4_credits_now`). The pages ask the host through `GetFormatString("@synth", "au:...")`.

## Where

Its own place on the World Map, right of Used Car Showroom I (the 1990s lot), in the map's grid cell (1120, 352). That
cell used to be a second way onto the 1990s lot; the lot keeps its own cell. Its
icon is a gavel on its block, a 3D model like the map's own: tools/map_models.py draws it (src/hal/map_models.h) and
`mods::MakeIcon` makes GT4's model file of it at load, over the soft shadow of the disc's home.mdl. As the place's `bg`
ModelFace it turns under the cursor as the others do.

## Stock

- Six cars a week (the in-game week, `getElapsedWeek`), the same for one card and week every time: a number of the
  card's own in `auction.ini` beside its saves picks them.
- Three race cars: GENERIC_CAR's race flag, sold by a showroom, and no prize anywhere (every car of the game's prize
  lists, PresentData in `US_carlist.adc`: events, licences, missions, plus the earned-prize cars). 57 on the disc.
- Three road cars from 2000 on that a showroom sells for 60,000 Cr. or more. 71 on the disc.
- Each is made as the used car lots make theirs (`MCarGarage.makeUsed`): its mileage, paint, and parts one time in
  eight (the debug panel's tuned setting counts here too).

## Prices

- Value: the car's price new, plus what its parts add as a tuned used car's premium does (on the price new).
- Opening bid: 30-50 % of the value (fixed per car and week).
- A good deal: one week in ten, one of the six cars (any of them) opens at 10-25 % instead, tagged "Good deal" in green on
  the list and its page. The rivals bid as on any other car. Simulated: it goes for 40 % of its value on average at level 1,
  26 % at 10, 21 % at 20, 19 % at 30. A dealer pays about a quarter of the value, so one can be resold at a profit (5 % of
  the value on average at level 30, if you stop bidding at the dealer's price). Debug panel: "Auction deal: every week"; GT4_AUCTION_DEAL=1 for tests.
- Your bid: the opening bid first, then 5 % over the price (rounded to hundreds), never above 90 % of the value.
- A jump bid: 15 % over the price (or over the opening bid), up to the same 90 %. A rival is then a quarter less likely to
  answer. Simulated: about the same price in the end as plain bids (62 for 64 % at level 1, dearer at high levels: 51 for
  44 % at 30), in half the bids. Not offered when it would be no more than the plain bid.
- A rival's bid: 5-10 % over yours, never above 97 % of that 90 % ceiling, so you can always top it.
- How likely a rival answers: 92 % at the opening, falling to none at the ceiling (1 - q^2, q how far the price is from
  opening bid to ceiling), times your driver level's weight, like a reputation: all of it at level 1, down evenly to
  45 % of it at level 30. Simulated (you always bid again): a car goes for 64 % of its value on average at level 1,
  54 % at level 10, 47 % at 20, 44 % at 30; the first bid wins 8, 24, 42 and 58 times in 100.

## Pages

The list is drawn as the used car lots' list (UsedCarRoot.gpb), the bid page as the used car showroom (BuyCarRoot.gpb), mapped in mUpdateContextPS2__virtual_53.cpp.

**The list (AuctionMenu).** One title line, as the lots have, and six rows: paint chip, name, mileage and power, price,
"Race car" / "Tuned" under the price in the orange the lots write a low mileage in, and a stamp once the week's sale is
over: SOLD (a rival has it) or YOURS. Pressing a sold or bought car says so in the title line. The button at the top right
(GT4's own) changes to last week's sales and back: the same rows with each car's value, what it went for and to whom. The
ones you took part in are as they went; the others went to one of their bidders for 45-80 % of the value (fixed per car). Behind them a gavel in
inlaid lines, where the lots have their decade.

**With Rygar Edition's used car dealer on**, the list is drawn as that dealer's page instead (`src/hal/rygar/auction_page.cpp`):
the six cars as its cards, two in a row, each with the car itself in 3D, in its own paint, turning while the cursor is on it.
The marks are cards' marks too: race car, tuned, good deal, SOLD, YOURS. Sell a Car and last week's sales are in the band
above. Stock, prices, rivals and the bid page are the same. With the edition, or its dealer, turned off the list is the one above.

**The bid page (AuctionBid).** The car on the turntable, its logo at the top right; at the top left the price, whose it
is (opening, yours, a rival's by name), the value and the mileage; one line of words and GT4's own progress
bar under the car, the bar only while a bid is closing; Bid (a bidder's paddle, with the amount), Jump (piles of coins, likewise) and Walk away (an open
door). The pictures are rendered by tools/auction_icons.py to sit beside the showroom's key and clipboard.

**The bidders.** With your first bid a clipboard slides in from the left (GT4's own MMoveActor): you and five made-up
names, the same for a car all week. Tick: still in; highlighter: has the highest bid; red cross and struck out: the
price has passed their limit. Under them your reputation, from your driver
level: Newcomer, Regular (5), Respected (10), Renowned (15), Formidable (20), Legend (30). Limits are drawn when the car is opened; one bidder always lasts as long as any rival
would, so the names show how the bidding stands and don't change the odds. With the rivals off (debug) only you are on it.

- Bid: refused with a reason if you can't pay, already lead, or your garage is full. Then the bar runs five seconds
  ("Any more bids?", "Going once...", "Going twice...", "Sold!"); you can't bid while it runs.
- A rival answers part-way through: "Outbid!", the bar stops, your turn again.
- The bar runs out on your bid: the car goes to your garage as a used car (with its parts, as a lot's tuned
  car does), the game's used-car purchase event goes in the diary (a day passes, as at the lots), and GT4's new car page follows as at the showrooms (it takes the money; "Get in this car now?"; OK back to the Auction).
- Presses while the bar runs come in after it. Walk away then does nothing once the car is won: it used to open the list
  over the new car page, which is where the money is taken, and the car was free.
- Walk away (or Back) after bidding asks first, then the car is a rival's for the week. Before any bid, leaving costs
  nothing.

The list's band shows your driver level as the championships' page does: the gold-rimmed badge, the XP bar and the XP
(asked for by the user 2026-12-22). The clipboard on the bid page has it in words, as your reputation.

## Selling your car

"Sell a car" on the list opens GT4's garage as "Sell a car", with only the cars that can be sold here and what a dealer pays for
each (`vspecPick`, the garage's own filter `@eligible`). The car pressed comes up on the bid page: the paddle starts the
sale, the door goes back to the garage. Asked for by the user 2026-12-22; there is no reserve, as the risk is the point.

- GT4 pays a quarter of a car's used value (func_004411F0), and fitted parts count for nothing in it. The Auction goes by the
  same value (four times `getUsedSellPrice`), so parts don't count here either.
- Bids open at 12 % of the used value. Six rivals each have a limit of 13-55 % of it, most of them low, all up to 15 % more
  or less with the room's mood; your level draws a keener room. A bid is 5-12 % over the last and starts the bar over.
  Simulated, after the fee: 1.5 times the dealer's price on average at level 1 (0.9 to 2.1 times in nine sales of ten,
  more than the dealer 90 times in 100), 1.7 times at level 30 (99). A sale takes about half a minute.
- The house keeps 5 %. The last bid takes the car, however low.
- One sale a week (`sale=` in the card's file, written as the bidding starts, so stopping the game half-way doesn't give
  another try). The car goes and the money comes together at the end, then the game's autosave (or the mark that a save is
  needed) and its sell event in the diary, which takes a day.
- Not in the list: cars GT4 gives nothing for, and cars won here (`car=` in the card's file: the car's label and the day its
  garage record has, `gt4_garage_day`), as at a high level they could be sold for more than they were won for. Cars won
  before this was added aren't known.
- The car you are in can be sold, as in GT4's garage; you are then without one until you choose another.

## Driver XP

A deal gives driver XP (`DealXp`, auction.cpp): a car won 30 x log10(price / 1000), from 20 to 120 (Cr. 10,000: 30,
100,000: 60, 1,000,000: 90); a car sold half of that, three quarters when it beat the dealer's price.

New XP is shown once, on the driver level card (`XpCard`, `XpFunctions`, vspec_script.cpp): it slides in, its bar fills
from the XP shown last to the XP now, and a level reached says what it gives. `hal::XpGain` and the races put XP in
the queue; the next page with the card shows it: the race's own Result page (projects quick-event and
quick-championship), the Synthesizer, the builder's two pages, the Auction's list and its sale page. The pages' own
level bars move with it. Test: GT4_XP_TEST=250 makes that much of the card's XP new.

## The room

GT4's showrooms are a flat backdrop picture (640 x 438, 256 colours: a wall of one material, out of focus, over a floor with a
pool of light), a round picture of what the paint reflects, and the page's own lights; the car and its mirror image are drawn
over it. The Auction's are its own (tools/auction_hall.py, no part of the disc's): a curtain, 11 m behind the
car by the page's camera, and a stage. They go into the showrooms' pack (BuyCarRoot.gpb).

## Sounds

`src/hal/auction_sound.cpp`, made ready at the first visit (0.3 s, on a thread of its own): a murmur of twenty voices that
say nothing, made in code, swelling with each bid (more for a jump) and dying away over some seconds; and the gavel, two
blows in the same hall, when a car is won or you leave it to a rival. The gavel is a recording, "Gavel, 2 blows" by Joseph
Sardin, BigSoundBank.com no. 1589, CC0 (assets/auction_gavel.wav, tools/auction_gavel.py). At the game's effects volume. `GT4_AUCTION_WAV=file`
writes both (48 kHz stereo, no header).

## Music

The pages ask for `AUCTION`: the World Map's place in the game's table of songs, with a song that comes with the port
(src/hal/music_pack.cpp), played on GT4's own instruments as a player's MIDI files are (src/hal/midi_song.cpp). It is
"maybe" by Fredrik Johansson, CC BY-SA 4.0 (assets/auction_song.mid and .txt, tools/auction_song.py). It plays on from the
list to a car's page, and starts over after a car is won, as GT4's page for that has no music. The map's own songs are left
as they are.

## The card's file

`auction.ini` beside the saves: the card's number, the week, and each car sold or bought this week with its price
and its buyer, the same of the week before (`past`, `was0`...), the week you last sold a car, and the cars won here. A
bid still running when the game stops counts as walked away. Delete it for another mix.

## Debug panel (F8)

- New Auction mix: another number for the card, so another six cars this week.
- Auction rivals: normal / none / keen (keen: 95 %, falling only near the ceiling).
- Tests: `GT4_AUCTION_RIVALS=0|1|2` sets the rivals from the start.

## Test route

Card copy with a GT Mode save, hidden run (`GT4_HIDDEN=1`): on the map `up, right, right, cross` reaches the Auction
from the start position; `cross` opens the first car, `cross` bids. Credits: the debug panel's +1,000,000 Cr. (posted
clicks need the panel drawn first, after about 14 s). Log lines start `auction:`.

Verified 2026-12-21: the list, outbids with keen rivals, walking away (SOLD), a win with no rivals (credits taken, car in
garage slot 9 with its 2 parts, YOURS), two race checks.
