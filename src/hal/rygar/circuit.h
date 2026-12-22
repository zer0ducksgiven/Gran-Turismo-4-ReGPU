#pragma once
// Rygar Edition's Circuit Experience (docs/RYGAR-EDITION-PLAN.md, 5.9): 49 circuits in sectors and a full lap, each trial
// run as one of GT4's own licence tests, a sector as a B licence's and a full lap as an S licence's. Its races and cars are
// rows added to the tables (vspec.cpp), its records are kept here, outside the game's save.
#include <cstdint>
#include <string>
#include <vector>

namespace hal::rygar
{
bool CircuitOn();
std::string CircuitEdits();                // the tables' rows (hal/vspec.cpp's edits)
int CircuitPool(uint32_t race, void* to);  // a trial's one car, as gt4_modevent_pool; 0: not a trial
struct TrialNow // where the player is with a trial
{
    int cup;       // the best one: 0 none, 1 bronze, 2 silver, 3 gold
    bool platinum; // the lap time under gold that is not announced; full laps only
    bool open;     // a full lap: a cup in every sector first
    uint32_t best; // ms; 0: none
};
TrialNow CircuitTrial(int trial); // by its place in kTrials
struct TrialRun // the last one that took a cup
{
    int trial = -1, cup = 0, credits = 0; // credits: paid for a new cup
    uint32_t time = 0;
    bool platinum = false; // the first time
};
TrialRun CircuitRun(bool forget = false);
std::vector<TrialRun> CircuitWon(); // the runs that brought a new cup since this was last asked
bool CircuitUnsaved();         // a cup was won since this was last asked
int CircuitDue(int circuit = -1);  // a full lap whose platinum has not given its car yet, on this circuit or on any; -1: none
void CircuitGiven(int trial);  // its car is in the garage
int CircuitTrialOf(const char* code); // "usl0e0301", or without the "us"; -1: another race
std::string CircuitCode(int trial);   // "l0e0301"
int CircuitDriven();                  // the trial last driven; -1: none
int CircuitPrize(int trial, int cup); // paid in all for its cups up to this one
void CircuitKeep();                        // its records into what goes with the save (storage.h)
void CircuitForget();                      // another career: its records are read again
}
