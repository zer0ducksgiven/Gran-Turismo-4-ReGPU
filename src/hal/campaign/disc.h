#pragma once
// The user's disc image as the campaign editor reads it: its facts (GT4 Revisited's DiscInfo), the files of GT4.VOL,
// the program's lists of makers, and the two kinds of file the menus keep their data in (.adc statics, .rt2 texts).
// No menu runtime and no game memory: it runs in the editor helper and in the tests.

#include "hal/campaign/core/base.h"

#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace camp::disc {

using camp::gt3r::Bytes;
using camp::gt3r::ByteSpan;

class Image {
public:
    // Throws FormatError with a message for the player. Only the US disc (SCUS-97328) is taken.
    static std::shared_ptr<const Image> open(const std::string& path);
    ~Image();

    const camp::gt4r::DiscInfo& info() const { return info_; }
    // A file of GT4.VOL, unpacked; none when the volume has no such file. Any thread.
    std::optional<Bytes> file(const std::string& path) const;

    // The program's lists by number (GENERIC_CAR +0x0F, +0x10, +0x0E): "toyota", "hks", "JP".
    std::map<int, std::string> makers, tuners, countries;

private:
    Image() = default;
    struct State;
    std::unique_ptr<State> state_;
    camp::gt4r::DiscInfo info_;
};

// What a static of a script is set to, read without running the script.
struct Value {
    enum Kind { Nil, Number, Text, List, Name, Call } kind = Nil;
    long long number = 0;
    std::string text;         // Text; Name's last part; Call's function
    std::vector<Value> items; // a List's items; a Call's arguments
};
// A script's modules (by their own name) and their statics, in the order they are defined.
struct Module {
    std::vector<std::pair<std::string, Value>> statics;
    const Value* find(std::string_view name) const;
};
// Throws FormatError when the file is not a script this reads.
std::map<std::string, Module> read_script(ByteSpan adc);

// A menu text file: by group ("EventName", "GTmodeProject::EventHallRoot"), by key.
using Texts = std::map<std::string, std::map<std::string, std::string>>;
Texts read_texts(ByteSpan rt2);

} // namespace camp::disc
