#pragma once
// The Circuit Experience's pages (docs/RYGAR-EDITION-PLAN.md 6.7) in GT Mode: its place on the world map, the hall of circuits
// and a circuit's trials; and what the licence tests' menu before a run says when it is a trial's.
#include <string>
#include <vector>

#include "hal/rygar/volume.h"

namespace hal::rygar
{
bool CircuitLayout(std::string& t); // gtmode.mproject: the pages and the place on the map
bool CircuitScript(std::string& d); // gtmode.adc: what they do
bool TrialMenuLayout(std::string& t); // quick-license.mproject: the credits before that menu
bool TrialMenuScript(std::string& d); // quick-license.adc: the menu before a run
std::string CircuitText(const char* what); // what they ask (GetFormatString("@rygar", "circuit|..."))
void CircuitFiles(const ReadVolume& read, std::vector<VolumeFile>& files); // their pictures
}
