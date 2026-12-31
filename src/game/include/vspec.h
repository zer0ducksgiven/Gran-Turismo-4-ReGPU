/* Vspec (src/hal/vspec.cpp, docs/VSPEC-PLAN.md): the port's own rules and table edits; everything here does nothing
 * unless gt4.ini vspec or GT4_VSPEC_TABLES asks for it. */
#ifndef GT4_VSPEC_H
#define GT4_VSPEC_H
#ifdef __cplusplus
extern "C" {
#endif
int gt4_vspec_on(void);
int gt4_vspec_feature(const char *key); /* one feature of Z-tune is on (src/hal/vspec_features.h) */
/* a table file has loaded: its size with the edits, or 0 to keep it; then copy puts it into a block of that size */
int gt4_vspec_table(const char *path, const void *data, int size);
void gt4_vspec_table_copy(void *to);
const char *gt4_vspec_string(unsigned number); /* a text past the disc's own: u16 length, text; or 0 */
/* the key whose CARS/ (table 0) or RACES/ (35) file a row uses: its own, or for a row of ours the one it came from */
unsigned gt4_vspec_file_key(unsigned table, unsigned key);
int gt4_vspec_part(unsigned car, int i, unsigned *table, unsigned *row, unsigned *stage); /* the i-th part our shops sell for a car beside the disc's; 0 past the last */
/* the key of grade to ('a' N1 ... 'c' N3 ... 'l' dirt, 'm' snow) of the tyres key is of; 0 if none, or key is not grade from */
unsigned gt4_vspec_tyre(unsigned table, unsigned key, char from, char to);
/* a garage car has been made from the tables: its tyres by Vspec's rules (src/game/runtime/vspec_car.c) */
void gt4_vspec_new_car(void *car, long long id);
/* the Status page's number of cars (src/game/runtime/regpu_options.c) */
void gt4_vspec_cars_text(char *out, int size, int count, int different, int all);
/* the open model type the scripts see for a car of that label: 1 for Spec II's always-open cars, else type (src/hal/vspec.cpp) */
int gt4_vspec_open_type(const char *label, int type);
/* a car's name as Vspec writes it (one that needs no change is returned as it is); the text stays */
const char *gt4_vspec_car_name(const char *name);
/* for a script: " (owned)" or " (2 owned)" when the garage has the car of that label, else "" (src/game/runtime/vspec_car.c) */
const char *gt4_vspec_owned(const char *label);
const char *gt4_vspec_owned_text(int count);
/* the event of that code (am_sunday_0000) is won: its championship, or each of its races (src/game/runtime/vspec_car.c) */
int gt4_vspec_event_won(const char *event);
/* the save has the prize of that row of PresentData as given */
int gt4_vspec_prize_given(int row);
/* the car you are in gets its paint of that number, written as text: "1", or "0" where it has no such paint */
const char *gt4_vspec_paint(const char *number);
/* the garage with only some cars in it, for an event (src/hal/vspec_script.cpp, EventGarage): "start" with none, a number: that
 * car too, "show": from now on only those (how many there are), "off": all again. The next car's place in the garage after i */
const char *gt4_vspec_eligible(const char *what);
const char *gt4_vspec_synth(const char *what); /* the Event Synthesizer's page: a choice's text, "car|...", "start" (src/hal/vspec_synth.cpp) */
const char *gt4_vspec_menu(const char *what); /* for the Quick Menu: "version", or a town's name in the pages' list from the map's ("DealerJapan") */
const char *gt4_vspec_awd(const char *label); /* "@awd": the tune shop's text for a car's AWD conversion, "" for others */
const char *gt4_vspec_oil(const char *rate); /* "@oil": the oil's life left, "0.85", as "85%" for the garage list */
int gt4_vspec_next_car(void *cars, int i);
/* Z-tune's random used car lots (src/hal/used_lots.cpp, src/game/runtime/used_lots.c): the card's own number (0: GT4's lots),
 * a car of the lot's tag, the true week, what makeUsed did to a car (its price's addition in Cr. and change in thousandths), the
 * price with it, and the tag after the newest car's name */
unsigned gt4_used_salt(void);
void gt4_used_priced(int base, int premium, int old_premium, int gain_permille, int parts); /* the log's line */
int gt4_used_tuned_odds(void);              /* one used car in this many comes with parts (src/hal/used_lots.cpp) */
int gt4_debug_take(int which);              /* the debug panel's requests: 0 credits to add, 1 days to pass */
void gt4_debug_status(int credits, int day);
void gt4_debug_note_host(const char *text); /* note shown in the debug panel (src/hal/debug_panel.cpp) */
void gt4_garage_report_host(const char *text); /* HomeRoot summary for launcher garage snap (src/hal/garage_snap.cpp) */
const char *gt4_debug_text(const char *what); /* "@debug" from GTmodeProject scripts (src/game/runtime/used_lots.c) */
void gt4_debug_game_tick(void);             /* src/game/runtime/used_lots.c, as a page reads the credits */
int gt4_used_rare(const char *label);
void gt4_used_fitted(int kind, int stage, unsigned row, int price); /* for the log */
int gt4_used_week(void);
void gt4_used_note(void *car, int add, int permille, int count, const long long *parts, const int *kinds, float ps0, float ps1, int cat, float tq0, float tq1, int cat_tq, int kg0, int kg1);
/* "used:" and a label: the parts of the lot's car whose price was asked last, if it is that model, for its page */
const char *gt4_used_parts(const char *label);
const char *gt4_used_parts_text(const int *kinds, int count, const char *unit, int power0, int power1, int kg0, int kg1);
/* a lot's car has been bought into the garage at idx: its parts go onto the car built from that record (func_00435568) */
void gt4_used_bought(void *garage, int idx, void *car);
void gt4_used_fit(void *garage, int idx, long long id, void *car);
void gt4_used_keep(int slot, const unsigned *words, int count);
int gt4_used_take(int slot, unsigned id_lo, unsigned id_hi, unsigned *words, int max);
int gt4_used_price(void *car, int price);
const char *gt4_used_badge(const char *label, int rare);
/* Z-tune's Auction (src/hal/auction.cpp): the newest made car's parts' worth on its price new, and your credits */
int gt4_auction_premium(const char *label, int retail);
int gt4_credits_now(void);
int gt4_garage_day(int idx);
void gt4_oil_keep(char *garage); /* a garage record's oil (src/game/runtime/vspec_car.c) */
void gt4_oil_show(const char *record, char *car);
const char *gt4_used_spec(const char *label, int torque); /* the newest car's power or torque with its parts, as the lots write it; "" for one without parts */
/* Full Restoration of the car you are in: "price" gives what it costs as a number ("0": it is as new), "do" does it ("1") */
const char *gt4_vspec_restore(const char *what);
/* this week's sale in the showrooms: a car's price with it (src/game/runtime/vspec_car.c); for a script " (was 14,500)" or
 * "" for a car's label, "1" or "" for a maker's name as in the car lists, and the makers' names for "". (No % in it: the
 * game's texts are formats) */
int gt4_vspec_sale_price(const char *label, int price);
/* what a prize car you have earned costs at its maker's (src/hal/vspec_script.cpp), 0 for any other car */
int gt4_vspec_prize_price(const char *label);
const char *gt4_vspec_sale(const char *text);
/* car makers' wheels: what is "logo", "maker" or "s" with a maker's number as text, "car" or "name" with a wheel; "" when there is none */
const char *gt4_vspec_wheel(const char *what, const char *text);
/* for a script: what Vspec says about the car of that label (src/hal/vspec_about.h), else "" */
const char *gt4_vspec_about(const char *label, int lines);
const char *gt4_vspec_engine(const char *label);
/* for a script: a size or length in eight digits; the code of a race's event; the label of a race's n-th possible opponent, 0 past the last */
const char *gt4_vspec_number(const char *text);
const char *gt4_vspec_event(const char *race);
const char *gt4_vspec_rival(const char *race, int n);
/* the car changes (src/hal/vspec_cars.h): whether races have them, and the disc's numbers back into a row just read */
int gt4_vspec_cars(void);
void gt4_vspec_disc_car_row(unsigned table, unsigned key, void *row);
/* a RACE row (table 35) just read: the track and laps the randomizer gave it go into it (src/hal/vspec_tracks.cpp) */
void gt4_vspec_race_row(unsigned key, void *row);
#ifdef __cplusplus
}
#endif
#endif
