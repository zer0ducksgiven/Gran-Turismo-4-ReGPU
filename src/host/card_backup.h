// A zip of the memory card in use, in memcard\backups, as the launcher's Back up makes them (its Saves page lists and
// restores it: launcher/GT4Launcher/Saves.cs).
#pragma once

// Once for each tag and day. False: there is no card yet, or it could not be written.
bool BackUpCard(const char* tag);
