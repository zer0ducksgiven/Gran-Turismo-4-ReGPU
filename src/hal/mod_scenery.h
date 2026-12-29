#pragma once
// A mod course's scenery (an "MDLS" set of pre-lit models) as small as the disc's own: mod_scenery.cpp

#include <string>

#include "hal/mod_mesh.h"

namespace mods
{
// Empty, with why in error, when the set isn't one that can be made smaller
Bytes PackScenery(const uint8_t* set, size_t size, std::string& error);
// All its models as one, drawn texture by texture. false: it has something this doesn't know, and stays as it is
bool OrderScenery(std::vector<uint8_t>& set);
// GT4 Revisited's own sets lack two things GT4 needs: the list of the set's pointers, and the set's instance (the few words
// its drawing keeps). A set without them gets them; any other stays as it is. false: not a set that can be used
bool CompleteSet(std::vector<uint8_t>& set);
}
