#pragma once
// Rygar Edition's snow tyres in the menus (src/game/include/rygar_tyres.h): the changes to the scripts, for scripts.cpp's table
#include <string>

namespace hal::rygar
{
bool SnowTyresEnter(std::string& d);    // gtmode.adc and setting.adc: a car on snow tyres may enter any race as it is
bool SnowTyresSettings(std::string& d); // setting.adc: and its settings offer them before any race
bool SnowTyresArcade(std::string& d);   // arcade.adc: they are the last of the tyres to choose
}
