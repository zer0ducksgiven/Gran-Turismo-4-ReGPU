#pragma once
// Places of ours on GT Mode's World Map: 3D icons in the manner of the map's own (tools/map_models.py draws them), packed into
// the map's file format as the volume is made, over the soft shadow of the disc's home. Z-tune's (vspec_script.cpp) and Rygar
// Edition's (rygar/circuit_page.cpp) go into the same pack.
#include <string>
#include <vector>

#include "hal/map_models.h"
#include "hal/script_patch.h"

namespace hal
{
inline constexpr char kMapPack[] = "projects/gtmode/US/TopRoot.gpb";
struct MapIcon
{
    const char *feature, *path;
    const MapModel& model;
    bool on; // it is in the pack
};
// Puts it into the map's pack (and says so in icon.on)
void AddMapIcon(std::vector<script::Picture>& map, MapIcon& icon);

// the place's ModelFace, seen as the map's own are; without its model, one of the map's in a light of our colour. (Its name
// is bg: the game's script turns that one under the cursor, and back when on_leave has no third argument; the halls, round,
// have one and stay as they are.)
struct MapLook
{
    std::string box, path;
    int turn;
    const char *ambient = "212 212 212", *diffuse = "255 255 255", *specular = "127 127 127";
};
std::string MapFace(const MapIcon& icon, const MapLook& ours, const MapLook& theirs);
}
