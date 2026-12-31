// The editor helper by itself, as gt4pc --campaign-editor runs it: editor_main <disc image> <mods folder>.
#include "disc/iso9660.h"
#include "hal/campaign/editor/server.h"

#include <cstdarg>
#include <cstdio>

// What the disc reader takes from the game. This program reads no .chd.
void Log(const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    std::vfprintf(stderr, fmt, args);
    std::fputc('\n', stderr);
    va_end(args);
}
bool IsoImage::OpenChd(void*) { return false; }
bool IsoImage::ReadChd(uint64_t, void*, size_t) { return false; }
void IsoImage::ChdClose::operator()(Chd*) const {}

int main(int argc, char** argv) {
    if (argc != 3) {
        std::fprintf(stderr, "usage: %s <disc image> <mods folder>\n", argv[0]);
        return 2;
    }
    return CampaignEditorMain(argv[1], argv[2]);
}
