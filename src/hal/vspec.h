#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "hal/vspec_features.h"

namespace hal
{
// gt4.ini vspec (GT4_VSPEC overrides it): the Vspec rules and tables, read once at the start
bool VspecOn();
// Whether the randomizer deals out "prizes" or "tracks", and then the number its seed gives for them. GT4_VSPEC_RANDOM
// (any of the two words) and GT4_VSPEC_SEED override gt4.ini's random_prizes, random_tracks and random_seed
bool VspecSeed(const char* what, uint64_t& number);
// The randomizer's car for a prize that is not one of GT4's events' ("circuit 3"): always the same one for a seed. "": not dealt out
std::string VspecDealtCar(const std::string& what);
// a table of the disc with Vspec's edits to its rows (not its new rows): the rows' names and what is in them, by key
bool VspecTable(const char* table, std::map<std::string, uint32_t>& names, std::map<uint32_t, std::vector<uint8_t>>& rows);
// The script or layout at path with Vspec's changes in; false when it has none, or the file is not as expected
bool VspecFile(const char* path, std::string& text);
std::vector<std::string> VspecFiles(); // every file it has changes for (and the first weeks of the used car lots)
// Vspec's changes to the option screen's project, which src/hal/regpu_menu.cpp serves itself
void VspecOptions(std::string& text);
// Files of GT4.VOL with Vspec's changes in, for the disc's server to put in the old ones' place at the start; read gets
// a file as it is now. None with Vspec off.
struct VspecVolumeFile
{
    std::string path;
    std::vector<uint8_t> bytes;
};
std::vector<VspecVolumeFile> VspecVolume(const std::function<std::vector<uint8_t>(const char*)>& read);
// The disc's own table ("RACE"): its names' keys, its rows by key. False when it did not read
bool VspecNames(const char* table, std::map<std::string, uint32_t>& names);
uint32_t VspecCarChanges(); // the car changes in use, as a number: the same in two copies whose cars drive the same; 0 none
bool VspecRows(const char* table, std::map<uint32_t, std::vector<uint8_t>>& rows);
// Spec II's cars' files (the user's image): { the path the game asks for, the path in the image }
std::vector<std::pair<std::string, std::string>> VspecSpecIIFiles();
bool VspecSpecIIReplaces(const std::string& path); // whether one of those takes the disc's place: its cars with more paints
// Spec II's cars' files from specii_cars.bin when the image is not there (none when it is)
std::vector<std::pair<std::string, std::vector<uint8_t>>> VspecSpecIICachedFiles();
// How many rows each key has, of any table (VARIATION has one a paint)
bool VspecCounts(const char* table, std::map<uint32_t, int>& counts);
// The key a new row of that name gets
// Spec II's events the disc has not, from the user's own image (vspec.cpp): a series of mod events' kind each, its hall's list,
// the code the list gets (series_0000, or series_0500 for a championship of five), and each race's opponents (ENEMY_CARS keys)
struct SpecIIEvent
{
    std::string series, title, about, list, entry, theirs; // (theirs: Spec II's name, am_fourcyl)
    int cylinders = 0; // the engine rule: 4, 6, or 8 (eight or more); 0 none
    std::vector<std::pair<std::string, std::vector<uint32_t>>> pools;
};
const std::vector<SpecIIEvent>& SpecIIEvents();
std::vector<std::pair<std::string, std::vector<uint8_t>>> SpecIIEventRows(); // their races: code, RACE row
bool VspecHasCar(const std::string& label); // a car of the disc's, or one Vspec adds
// Whether an event of theirs gives a car, by the code of one of its races (Spec II's own list, vspec_script.cpp)
bool SpecIIGivesCar(const std::string& code);
// Spec II's opponents for the disc's own races where it changed them: { RACE key, ENEMY_CARS keys }
const std::vector<std::pair<uint32_t, std::vector<uint32_t>>>& SpecIIChangedPools();
// The engine rule of a race of theirs (a series of SpecIIEvents', by its code): "" when none, else what it asks ("Four
// cylinders"); and whether car (GENERIC_CAR's name) keeps it
std::string SpecIICylinderRule(const std::string& code);
bool SpecIICylinderFits(const std::string& code, const std::string& car);
uint32_t VspecNewKey(const std::string& name);
// The metres of a lap of a tarmac circuit for six cars (src/hal/vspec_tracks.cpp), 0 when it is not one of them
uint32_t VspecLapMetres(const char* course);
// The Event Synthesizer (src/hal/vspec_synth.cpp): its event among the mod events' (with Vspec on), the race's row as the
// game copies it, the race's opponents (a RACES file, as gt4_modevent_pool; 0 for another race)
void SynthStart();
bool SynthRow(uint32_t key, void* row);
int SynthPool(uint32_t key, void* to);
// The start the player chose for the Synthesizer's race (GT4_START_*), when the race being set up is it; else -1
int SynthStartType();
// The Championship Builder (src/hal/vspec_champ.cpp): its championships among the mod events' (with Vspec on), their rows as the
// game copies them, the season's rivals (as SynthPool), its start type (as SynthStartType), and its page's questions ("cb:...")
void ChampStart();
bool ChampCanResume(const char* code);
bool ChampRow(uint32_t key, void* row);
int ChampPool(uint32_t key, void* to);
int ChampStartType();
void ChampSave(); // the game is writing a save
const char* ChampCommand(const char* what);
std::vector<std::string> ChampCarLabels(); // every car the builder knows (GENERIC_CAR's names)
// Every car any prize gives (PresentData in projects/gtmode/US_carlist.adc: events, licences, missions), as the disc has them
std::set<std::string> VspecPrizeCars();
// What a car is worth (src/hal/vspec_champ.cpp): its price, or one like its power's for a car GT4 has no price for
int VspecCarWorth(const std::string& label);
// Driver levels (src/hal/vspec_xp.cpp): a race of ours finished (place from 1), the prize money's factor, the pages' questions
void XpRace(int place, double km, int level, int cars, bool round, const std::string& car);
void XpGain(int xp, const std::string& why); // something else that gives XP: a car bought or sold at the Auction ("Car bought")
double XpPrizeFactor();
// What a race of the Synthesizer's or the Championship Builder's pays (src/hal/vspec_pay.cpp): the credits a kilometre for a car
// of that power and weight; a win, by the race's length, difficulty and cars; the most a prize car is worth (its price) for
// a season that pays that much
double PayRate(int hp, int kg);
double PayWin(double rate, double km, int level, int cars);
int PayCarWorth(double credits);
const char* XpCommand(const char* what);
// the race the Synthesizer or the builder set up last: its laps, difficulty, cars and the car raced; false when none
double SynthKm(uint32_t course, int laps); // a race's length, by its COURSE key (a friend's race: coop_net.cpp)
bool SynthRaced(double& km, int& level, int& cars, std::string& car);
bool ChampRaced(double& km, int& level, int& cars, std::string& car);
}
