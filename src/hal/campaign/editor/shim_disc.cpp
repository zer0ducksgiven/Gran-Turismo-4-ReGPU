// The editor's data off the user's disc and the mods folder: catalog.h's clean catalog and database with mods.
#include "hal/campaign/catalog.h"
#include "hal/campaign/disc.h"
#include "hal/campaign/editor/server.h"

#include <cstdio>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#else
#include <unistd.h>
#endif

namespace camp::gt4r {

DiscLoader disc_loader(std::string image) {
    // The clean disc is read once: a mods change only builds the database again.
    struct Kept {
        std::shared_ptr<const campaign::Catalog> catalog;
        std::shared_ptr<const camp::disc::Image> disc;
    };
    auto kept = std::make_shared<Kept>();
    return [kept, image = std::move(image)](const std::string& mods_dir) {
        if (!kept->catalog) {
            kept->catalog = campaign::Catalog::read(image);
            kept->disc = camp::disc::Image::open(image);
        }
        DiscData data;
        data.catalog = kept->catalog;
        data.mods = gt3r::scan_mods(mods_dir, data.catalog->disc.key, data.catalog->disc.serial);
        std::shared_ptr<campaign::GameDb> db = campaign::GameDb::open(image, mods_dir);
        for (const auto& problem : db->problems()) std::fprintf(stderr, "campaign editor: %s\n", problem.c_str());
        for (const auto& c : db->car_info()) data.cars.push_back({c.label, c.name, c.maker, c.maker_key, c.year, c.price});
        data.paints = [db](const std::string& label) {
            std::vector<CarCatalog::Paint> out;
            for (const auto& p : db->paints(label)) out.push_back({p.name, p.rgb, 0, false});
            return out;
        };
        data.db = db;
        data.read = [disc = kept->disc](const std::string& path) { return disc->file(path); };
        return data;
    };
}

} // namespace camp::gt4r

int CampaignEditorMain(const std::string& disc, const std::string& mods) {
    // Only replies go to stdout: whatever else prints is sent to stderr.
    std::fflush(stdout);
#ifdef _WIN32
    const int keep = _dup(1);
    _dup2(2, 1);
    _setmode(0, _O_BINARY);
    _setmode(keep, _O_BINARY);
    std::FILE* out = keep < 0 ? nullptr : _fdopen(keep, "wb");
#else
    const int keep = dup(1);
    dup2(2, 1);
    std::FILE* out = keep < 0 ? nullptr : fdopen(keep, "wb");
#endif
    if (!out) return 1;
    camp::gt4r::Server server(mods, camp::gt4r::disc_loader(disc));
    std::string line;
    while (!server.done()) {
        line.clear();
        int c;
        while ((c = std::getc(stdin)) != EOF && c != '\n')
            if (line.size() <= 1u << 20) line += char(c); // (a longer line is refused)
        if (c == EOF && line.empty()) break;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;
        const std::string reply = server.handle(line);
        std::fwrite(reply.data(), 1, reply.size(), out);
        std::fputc('\n', out);
        std::fflush(out);
        if (c == EOF) break;
    }
    std::fclose(out);
    return 0;
}
