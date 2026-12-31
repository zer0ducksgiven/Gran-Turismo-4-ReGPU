// The campaign editor helper (gt4pc --campaign-editor): requests in, one reply each, the pages of creator.cpp and
// event_creator.cpp as JSON views. The protocol is campaigns' own; the launcher only draws it.
#pragma once

#include "hal/campaign/editor/json.h"
#include "hal/campaign/editor/shim.h"

#include <string>

namespace camp::gt4r {

class Server {
public:
    Server(std::string mods_dir, DiscLoader loader) : app_(std::move(mods_dir), std::move(loader)) {}

    // One request line to one reply line (no newline).
    std::string handle(const std::string& line);
    bool done() const { return done_; }
    App& app() { return app_; }

private:
    json::Value dispatch(const json::Value& request, const std::string& cmd);
    void open();           // the first page, when none is up
    void tick(Input input); // the input to the top screen, then what it asked for
    void render();         // view_ and rev_ from the top screen
    json::Value view() const;
    json::Value details() const;
    json::Value campaigns();

    App app_;
    Ui view_;
    std::string last_; // what the rev was given for
    int rev_ = 0;
    bool closed_ = false, done_ = false;
};

} // namespace camp::gt4r

// Runs the helper on stdin and stdout until EOF or `quit`. Paths are UTF-8. Returns the exit code.
int CampaignEditorMain(const std::string& disc, const std::string& mods);
