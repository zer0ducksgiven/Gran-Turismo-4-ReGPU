#pragma once
// The sound a car's turbo makes as the throttle shuts, as chosen on its settings page (Z-tune's engine_sounds; engine_flutter.cpp)
#include <atomic>
#include <string>

namespace hal
{
enum TurboSound { kTurboAuto, kTurboBlowOff, kTurboSoft, kTurboDeep, kTurboPigeon, kTurboRapid, kTurboChirp, kTurboFalling, kTurboSounds }; // (from soft on: hal::Flutter's numbers)
int TurboSoundOf(const std::string& car); // chosen for a car, kTurboAuto when none is
extern std::atomic<int> g_turboSoundsChanged; // goes up with each choice
// the pages' questions, "@synth" "fl:..." (vspec_synth.cpp):
//   can|car|stage|exhaust    "1" when its valve is one to choose: a turbo kit (stage 1 on), a race car's turbo or a tuner's
//   name|n                   a choice in words, "" past the last
//   get|car                  the car's
//   set|car|n                chooses
//   play|car|n|stage|exhaust what it sounds like
const char* TurboSoundCommand(const std::string& what);
}
