#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace hal
{
// Fast stripped-down garage capture mode for the launcher (GT4_GARAGE=1 / GT4_GARAGE_OUT=<dir>).
// Zero effect on normal gameplay: all helpers are no-ops unless GT4_GARAGE=1 is set.
bool GarageMode();
bool GarageSnapActive();

// Starts a daemon watchdog thread in GT4_GARAGE=1 runs: exits immediately if the parent launcher
// process (GT4_PARENT_PID) dies, and enforces a hard 60 s self-timeout so a hidden helper can never linger.
void GarageStartWatchdog();

// Script patches for GT4_GARAGE=1: skip MovieRoot/TitleRoot/TopRoot/EntryRoot/CheckRoot straight
// into GTmodeProject::HomeRoot with the shutter already open and report car count + power.
bool GarageScript(const char* path, std::string& text);
std::vector<std::string> GarageFiles();

// Called from gs_renderer.cpp once per presented frame when GT4_GARAGE_OUT is set.
bool GarageWantSnap();
void GarageOnFrame(uint32_t width, uint32_t height, const std::vector<uint8_t>& rgba);
}
