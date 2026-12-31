// The disc's facts and digest follow GT4 Revisited's src/gt4r/disc/disc.cpp (MIT, see LICENSE); the volume is read as
// src/hal/disc_volume.cpp reads it (which needs the running game's CD server).
#include "hal/campaign/disc.h"

#include "disc/core_gt4.h"
#include "disc/iso9660.h"
#include "hal/campaign/core/file.h"
#include "hal/campaign/core/sha256.h"

#include <algorithm>
#include <cstring>
#include <unordered_map>
#include <zlib.h>

namespace camp::disc {

using camp::gt3r::FormatError;
using camp::gt3r::rd16;
using camp::gt3r::rd32;
using camp::gt3r::u32;
using camp::gt3r::u64;
using camp::gt3r::u8;

namespace {

constexpr u32 kPage = 0x800, kContents = 0x2159, kKey = 0x14AC327A, kMagic = 0xACB990AD, kPacked = 0xFFF7EEC5;
// The lists of {number, name} the program has of makers, tuners and countries (as src/hal/mod_cars.cpp reads them).
constexpr u32 kMakers = 0x006A7310, kTuners = 0x006A7658, kCountries = 0x006A79C0;

struct Node {
    u32 page = 0, size = 0;
};

// Raw deflate into at most `most` bytes; a contents page stops without the end mark.
Bytes inflate_some(ByteSpan src, size_t most) {
    Bytes out(most);
    z_stream z{};
    if (inflateInit2(&z, -15) != Z_OK) return {};
    z.next_in = const_cast<Bytef*>(src.data()), z.avail_in = uInt(src.size());
    z.next_out = out.data(), z.avail_out = uInt(out.size());
    const int rc = inflate(&z, Z_SYNC_FLUSH);
    out.resize(out.size() - z.avail_out);
    inflateEnd(&z);
    if (rc != Z_OK && rc != Z_STREAM_END && rc != Z_BUF_ERROR) out.clear();
    return out;
}

std::map<int, std::string> name_list(const CoreImage& core, u32 address) {
    const auto at = [&](u32 where, size_t n) -> const u8* {
        for (const CoreSection& s : core.sections)
            if (where >= s.address && where - s.address + n <= s.bytes.size()) return s.bytes.data() + (where - s.address);
        return nullptr;
    };
    std::map<int, std::string> out;
    for (int i = 0; i < 0x100; i++) {
        const u8* e = at(address + u32(i) * 8, 8);
        if (!e) break;
        u32 number, name;
        std::memcpy(&number, e, 4), std::memcpy(&name, e + 4, 4);
        if (number >= 0x100 || name < 0x00100000 || name >= 0x02000000) break;
        std::string s;
        for (const u8* c; s.size() < 32 && (c = at(name + u32(s.size()), 1)) && *c;) s += char(*c);
        if (s.empty()) break;
        out.emplace(int(number), s);
    }
    return out;
}

// The index of GT4L1.VOL, which the second layer's own file system lists; empty on a single layer image.
Bytes second_layer_index(IsoImage& iso) {
    u8 pvd[0x800];
    if (!iso.Read(16 * 0x800, pvd, sizeof pvd)) return {};
    const u64 layer = (u64(rd32(ByteSpan(pvd, sizeof pvd), 80)) - 16) * 0x800; // past layer 0, less its first 16 sectors
    if (!iso.Read(layer + 16 * 0x800, pvd, sizeof pvd) || std::memcmp(pvd + 1, "CD001", 5)) return {};
    const ByteSpan root(pvd + 156, 34);
    const IsoImage::Entry dir{{}, layer + u64(rd32(root, 2)) * 0x800, rd32(root, 10), true};
    const auto volume = [&]() -> u64 {
        for (const IsoImage::Entry& e : iso.List(dir))
            if (e.name == "GT4L1.VOL") return layer + e.offset + u64(kContents) * kPage; // (List leaves the layer out)
        return 0;
    }();
    u8 head[16];
    if (!volume || !iso.Read(volume, head, sizeof head) || rd32(ByteSpan(head, sizeof head), 0) != kMagic) return {};
    const u32 size = rd32(ByteSpan(head, sizeof head), 8);
    if (size > (16u << 20)) return {};
    Bytes index(size);
    return iso.Read(volume, index.data(), index.size()) ? index : Bytes();
}

} // namespace

struct Image::State {
    mutable IsoImage iso;
    u64 files = 0; // the first file page, in the image
    std::unordered_map<std::string, Node> index;
};

Image::~Image() = default;

std::shared_ptr<const Image> Image::open(const std::string& path) {
    std::shared_ptr<Image> image(new Image);
    image->state_ = std::make_unique<State>();
    State& st = *image->state_;
    if (!camp::gt3r::host_path_exists(path))
        throw FormatError("File not found. Check whether " + path + " was moved or renamed, or reconnect the drive.");
    if (!st.iso.Open(camp::gt3r::host_path(path)))
        throw FormatError("This file is not a disc image. Choose an .iso or .chd image made from your Gran Turismo 4 disc.");
    const auto whole = [&](const char* name) -> Bytes {
        const auto e = st.iso.Find(name);
        return e && !e->directory ? st.iso.ReadFile(*e) : Bytes();
    };
    camp::gt4r::DiscInfo& info = image->info_;
    const Bytes cnf = whole("SYSTEM.CNF");
    const std::string text(cnf.begin(), cnf.end());
    const auto setting = [&](const std::string& key) -> std::string {
        const size_t at = text.find(key);
        const size_t eq = at == std::string::npos ? at : text.find('=', at);
        if (eq == std::string::npos) return {};
        std::string v = text.substr(eq + 1, text.find_first_of("\r\n", eq) - eq - 1);
        v.erase(0, v.find_first_not_of(" \t")), v.erase(v.find_last_not_of(" \t") + 1);
        return v;
    };
    std::string boot = setting("BOOT2"); // "cdrom0:\SCUS_973.28;1"
    if (const size_t bs = boot.find_last_of("\\/:"); bs != std::string::npos) boot = boot.substr(bs + 1);
    boot = boot.substr(0, boot.find(';'));
    info.serial = boot;
    info.version = setting("VER");
    const Bytes core = whole("CORE.GT4");
    const auto volume = st.iso.Find("GT4.VOL");
    if (core.empty() || !volume)
        throw FormatError("This is not a Gran Turismo 4 disc image. Choose an image made from your Gran Turismo 4 disc.");
    if (boot != "SCUS_973.28") throw FormatError("Campaigns need the Gran Turismo 4 US disc (SCUS-97328); this disc is " + boot + ".");
    info.key = "SCUS-97328";

    // The volume's index: a header, where each contents page starts, the pages.
    const u64 base = volume->offset + u64(kContents) * kPage;
    u8 head[0x40];
    const auto read = [&](u64 at, void* out, size_t n) {
        if (!st.iso.Read(at, out, n)) throw FormatError("Cannot read this Gran Turismo 4 image. Create a new image from your disc.");
    };
    read(base, head, sizeof head);
    const ByteSpan h(head, sizeof head);
    const u32 size = rd32(h, 8), count = rd16(h, 0x12);
    if (rd32(h, 0) != kMagic || size < 0x44 + count * 4 || size > (16u << 20))
        throw FormatError("Cannot read this Gran Turismo 4 image. Create a new image from your disc.");
    st.files = base + u64(rd32(h, 0x0C)) * kPage;
    Bytes index(size);
    read(base, index.data(), index.size());
    {
        // Over the program and each volume's index, as GT4 Revisited's: the second layer of the DVD has a volume too.
        camp::gt3r::Sha256 hash;
        hash.update(core), hash.update(index);
        hash.update(second_layer_index(st.iso));
        const auto d = hash.finish();
        for (size_t i = 0; i < 8; ++i) info.digest += "0123456789abcdef"[d[i] >> 4], info.digest += "0123456789abcdef"[d[i] & 15];
    }
    // A page ends with its entries' places, the first one last: { key at, key length, value at, value length }. The key
    // is the parent folder (big endian) and the name; a value is 0 { folder } or 1 / 2 { page, time, size ... }.
    std::map<u32, std::pair<u32, std::string>> folders;
    std::vector<std::pair<std::pair<u32, std::string>, Node>> files;
    const ByteSpan all(index);
    for (u32 i = 0; i < count; i++) {
        const u32 from = rd32(all, 0x40 + i * 4) ^ ((i + 1) * kKey), to = rd32(all, 0x44 + i * 4) ^ ((i + 2) * kKey);
        if (to <= from || to > size) throw FormatError("Cannot read this Gran Turismo 4 image. Create a new image from your disc.");
        Bytes p = inflate_some(all.subspan(from, to - from), 0x10000);
        for (u8& b : p) b ^= 0x55;
        if (p.size() <= 16 || p[0] || p[1]) continue; // (a search page)
        const size_t entries = size_t(rd16(p, 2)) / 2;
        for (size_t k = 0; k < entries && (k + 1) * 8 <= p.size(); k++) {
            const size_t row = p.size() - (k + 1) * 8;
            const size_t key = rd16(p, row), length = rd16(p, row + 2), value = rd16(p, row + 4);
            if (length <= 4 || key + length > p.size() || value + 5 > p.size()) continue;
            const u32 parent = u32(p[key]) << 24 | p[key + 1] << 16 | p[key + 2] << 8 | p[key + 3];
            std::string name(p.begin() + key + 4, p.begin() + key + length);
            if (p[value] == 0) folders[rd32(p, value + 1)] = {parent, std::move(name)};
            else if (value + 13 <= p.size()) files.push_back({{parent, std::move(name)}, {rd32(p, value + 1), rd32(p, value + 9)}});
        }
    }
    for (auto& [where, node] : files) {
        std::string full = where.second;
        u32 at = where.first;
        for (int depth = 0; at != 1 && depth < 16; depth++) {
            const auto f = folders.find(at);
            if (f == folders.end()) break;
            full = f->second.second + "/" + full, at = f->second.first;
        }
        if (at == 1) st.index.emplace(std::move(full), node);
    }

    CoreImage program;
    std::string error;
    if (!UnpackCore(core, program, error)) throw FormatError("Cannot read this Gran Turismo 4 image. Its program does not unpack.");
    image->makers = name_list(program, kMakers);
    image->tuners = name_list(program, kTuners);
    image->countries = name_list(program, kCountries);
    return image;
}

std::optional<Bytes> Image::file(const std::string& path) const {
    const auto it = state_->index.find(path);
    if (it == state_->index.end() || !it->second.size || it->second.size > (64u << 20)) return std::nullopt;
    Bytes d(it->second.size);
    if (!state_->iso.Read(state_->files + u64(it->second.page) * kPage, d.data(), d.size())) return std::nullopt;
    if (d.size() <= 8 || rd32(d, 0) != kPacked) return d;
    const size_t plain = u32(0) - rd32(d, 4);
    Bytes out = inflate_some(ByteSpan(d).subspan(8), plain);
    if (out.size() != plain) return std::nullopt;
    return out;
}

// ---- scripts

namespace {

// ADCH005 (tools/adc_dump.py): name, names, two words, the instructions; { line, op, operands }.
struct Cursor {
    ByteSpan d;
    size_t at = 0;
    u8 byte() {
        if (at >= d.size()) throw FormatError("script: cut short");
        return d[at++];
    }
    u32 word() {
        const u32 v = rd32(d, at);
        at += 4;
        return v;
    }
    std::string text() {
        const size_t n = rd16(d, at);
        if (at + 2 + n > d.size()) throw FormatError("script: cut short");
        std::string s(reinterpret_cast<const char*>(d.data()) + at + 2, n);
        at += 2 + n;
        return s;
    }
};

enum : u8 {
    kArray = 0, kAssign = 1, kAttribute = 3, kBinary = 5, kCall = 6, kClass = 7, kInt = 12, kModule = 21, kNil = 22,
    kSetState = 27, kStatic = 28, kString = 29, kVariable = 36
};
// u: a number, b: a byte, s: a string, p: a name (its parts), c: a function's code
const char* const kOperands[] = {"u", "", "s", "s", "s", "s", "u", "sp", "", "u", "sc", "ps", "u", "u", "u", "u", "u", "s", "u",
    "u", "sc", "p", "", "", "", "u", "", "b", "s", "s", "u", "", "u", "s", "s", "p", "pu"};

struct Instruction {
    u8 op = 0;
    u32 number = 0;
    std::string text;
    std::vector<std::string> path;
};

Instruction instruction(Cursor& c, int depth);
void skip_code(Cursor& c, int depth) {
    if (depth > 32) throw FormatError("script: nested too deep");
    c.text();
    for (u32 i = 0, n = c.word(); i < n; i++) c.text();
    c.word(), c.word();
    for (u32 i = 0, n = c.word(); i < n; i++) instruction(c, depth);
}
Instruction instruction(Cursor& c, int depth) {
    Instruction in;
    c.word(); // the line
    in.op = c.byte();
    if (in.op >= std::size(kOperands)) throw FormatError("script: unknown instruction");
    for (const char* k = kOperands[in.op]; *k; k++) {
        if (*k == 'u') in.number = c.word();
        else if (*k == 'b') in.number = c.byte();
        else if (*k == 's') in.text = c.text();
        else if (*k == 'p')
            for (u32 i = 0, n = c.word(); i < n; i++) in.path.push_back(c.text());
        else skip_code(c, depth + 1);
    }
    return in;
}

} // namespace

const Value* Module::find(std::string_view name) const {
    for (const auto& [n, v] : statics)
        if (n == name) return &v;
    return nullptr;
}

std::map<std::string, Module> read_script(ByteSpan adc) {
    if (adc.size() < 8 || std::memcmp(adc.data(), "ADCH005", 7)) throw FormatError("script: not a menu script");
    Cursor c{adc, 8};
    c.text();
    for (u32 i = 0, n = c.word(); i < n; i++) c.text();
    c.word(), c.word();
    std::map<std::string, Module> out;
    std::vector<std::string> open; // the modules and classes the instructions are in
    std::string defining;          // the static being set
    std::vector<Value> stack;
    for (u32 i = 0, n = c.word(); i < n; i++) {
        const Instruction in = instruction(c, 0);
        if (in.op == kModule || in.op == kClass) {
            const std::string name = in.path.empty() ? in.text : in.path.back();
            const size_t colon = name.rfind("::");
            open.push_back(colon == std::string::npos ? name : name.substr(colon + 2));
        } else if (in.op == kSetState && in.number == 0 && !open.empty()) {
            open.pop_back();
        } else if (in.op == kStatic) {
            defining = in.text, stack.clear();
        } else if (defining.empty()) {
            continue;
        } else if (in.op == kString) {
            stack.push_back({Value::Text, 0, in.text, {}});
        } else if (in.op == kInt) {
            stack.push_back({Value::Number, camp::gt3r::s32(in.number), {}, {}});
        } else if (in.op == kNil) {
            stack.push_back({});
        } else if (in.op == kVariable) {
            stack.push_back({Value::Name, 0, in.path.empty() ? std::string() : in.path.front(), {}});
        } else if (in.op == kArray || in.op == kCall) {
            const size_t take = std::min<size_t>(in.number, stack.size());
            Value v{in.op == kArray ? Value::List : Value::Call, 0, {}, {}};
            v.items.assign(std::make_move_iterator(stack.end() - std::ptrdiff_t(take)), std::make_move_iterator(stack.end()));
            stack.resize(stack.size() - take);
            if (in.op == kCall && !stack.empty()) v.text = stack.back().text, stack.pop_back();
            stack.push_back(std::move(v));
        } else if (in.op == kAttribute && !stack.empty()) {
            stack.back() = {Value::Name, 0, in.text, {}};
        } else if (in.op == kBinary && !stack.empty()) {
            stack.pop_back();
            if (!stack.empty()) stack.back() = {};
        } else if (in.op == kAssign) {
            if (stack.size() >= 2)
                out[open.empty() ? std::string() : open.back()].statics.emplace_back(defining, std::move(stack.back()));
            defining.clear(), stack.clear();
        }
    }
    return out;
}

Texts read_texts(ByteSpan d) {
    // "RT03", two words, how many groups; { name, how many, where its pairs are, "^^^^" }; a pair is { key, text }.
    if (d.size() < 16 || std::memcmp(d.data(), "RT03", 4)) throw FormatError("menu texts: not a text file");
    const auto text = [&](size_t at) {
        const void* end = at < d.size() ? std::memchr(d.data() + at, 0, d.size() - at) : nullptr;
        return end ? std::string(reinterpret_cast<const char*>(d.data() + at)) : std::string();
    };
    Texts out;
    for (u32 i = 0, n = rd32(d, 12); i < n; i++) {
        const u32 name = rd32(d, 16 + 16 * i), count = rd32(d, 20 + 16 * i), at = rd32(d, 24 + 16 * i);
        auto& group = out[text(name)];
        for (u32 k = 0; k < count; k++) group.emplace(text(rd32(d, at + 8 * size_t(k))), text(rd32(d, at + 8 * size_t(k) + 4)));
    }
    return out;
}

} // namespace camp::disc
