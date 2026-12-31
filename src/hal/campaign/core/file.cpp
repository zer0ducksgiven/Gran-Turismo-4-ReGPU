// From GT4 Revisited: engine/gt3r/src/base/file.cpp and src/gt4r/save/host_files.cpp, over std::filesystem. MIT, see
// ../LICENSE.
#include "hal/campaign/core/file.h"
#include "hal/campaign/core/host.h"

#include <algorithm>
#include <chrono>
#include <fstream>
#include <iterator>
#include <system_error>

namespace fs = std::filesystem;

namespace camp::gt3r {

namespace {
s64 seconds_of(fs::file_time_type t) {
    const auto system = std::chrono::system_clock::now() + std::chrono::duration_cast<std::chrono::system_clock::duration>(t - fs::file_time_type::clock::now());
    return std::chrono::duration_cast<std::chrono::seconds>(system.time_since_epoch()).count();
}
}

std::optional<Bytes> read_host_file(const std::string& path) {
    if (path.empty() || host_is_directory(path)) return std::nullopt;
    std::ifstream f(host_path(path), std::ios::binary);
    if (!f) return std::nullopt;
    Bytes b{std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()};
    if (f.bad()) return std::nullopt;
    return b;
}

bool write_host_file(const std::string& path, ByteSpan data) {
    std::ofstream f(host_path(path), std::ios::binary | std::ios::trunc);
    if (!f) return false;
    f.write(reinterpret_cast<const char*>(data.data()), std::streamsize(data.size()));
    f.close();
    return !f.fail();
}

std::optional<s64> host_file_mtime(const std::string& path) {
    std::error_code ec;
    const auto t = fs::last_write_time(host_path(path), ec);
    if (ec) return std::nullopt;
    return seconds_of(t);
}

bool host_path_exists(const std::string& path) {
    std::error_code ec;
    return !path.empty() && fs::exists(host_path(path), ec);
}

bool host_is_directory(const std::string& path) {
    std::error_code ec;
    return !path.empty() && fs::is_directory(host_path(path), ec);
}

std::vector<HostDirEntry> host_dir_entries(const std::string& dir) {
    std::vector<HostDirEntry> out;
    std::error_code ec;
    if (dir.empty()) return out;
    for (fs::directory_iterator it(host_path(dir), ec), end; !ec && it != end; it.increment(ec)) {
        std::error_code e;
        HostDirEntry entry;
        entry.name = utf8_of(it->path().filename());
        entry.dir = it->is_directory(e);
        if (!entry.dir) entry.size = it->file_size(e);
        const auto t = it->last_write_time(e);
        if (!e) entry.mtime = seconds_of(t);
        out.push_back(std::move(entry));
    }
    std::sort(out.begin(), out.end(), [](const auto& a, const auto& b) { return a.name < b.name; });
    return out;
}

std::vector<std::string> list_host_dir(const std::string& dir) {
    std::vector<std::string> out;
    for (auto& e : host_dir_entries(dir)) out.push_back(std::move(e.name));
    return out;
}

bool host_make_dir(const std::string& dir) {
    std::error_code ec;
    fs::create_directories(host_path(dir), ec);
    return host_is_directory(dir);
}

bool host_remove(const std::string& path) {
    std::error_code ec;
    fs::remove(host_path(path), ec);
    return !ec;
}

bool host_rename(const std::string& from, const std::string& to) {
    std::error_code ec;
    fs::rename(host_path(from), host_path(to), ec);
    return !ec;
}

bool host_copy_file(const std::string& from, const std::string& to) {
    std::error_code ec;
    return fs::copy_file(host_path(from), host_path(to), fs::copy_options::overwrite_existing, ec) && !ec;
}

} // namespace camp::gt3r

namespace camp::gt4r::host {

namespace {
std::string with_sep(std::string d) {
    if (!d.empty() && d.back() != '/' && d.back() != '\\') d += '/';
    return d;
}
}

std::optional<Bytes> read(const std::string& path) { return gt3r::read_host_file(path); }

std::optional<std::string> read_text(const std::string& path) {
    const std::optional<Bytes> b = read(path);
    if (!b) return std::nullopt;
    return std::string(b->begin(), b->end());
}

bool write(const std::string& path, ByteSpan data) { return !path.empty() && gt3r::write_host_file(path, data); }

bool write_text(const std::string& path, const std::string& text) {
    return write(path, ByteSpan(reinterpret_cast<const u8*>(text.data()), text.size()));
}

bool write_safely(const std::string& path, ByteSpan data) {
    const std::string tmp = path + ".new";
    if (!write(tmp, data)) {
        gt3r::host_remove(tmp);
        return false;
    }
    if (rename(tmp, path)) return true;
    gt3r::host_remove(tmp);
    return false;
}

bool exists(const std::string& path) { return gt3r::host_path_exists(path); }
bool is_dir(const std::string& path) { return gt3r::host_is_directory(path); }
bool is_file(const std::string& path) { return exists(path) && !is_dir(path); }

std::optional<std::time_t> mtime(const std::string& path) {
    if (!is_file(path)) return std::nullopt;
    const auto t = gt3r::host_file_mtime(path);
    if (!t) return std::nullopt;
    return std::time_t(*t);
}

std::optional<u64> size(const std::string& path) {
    std::error_code ec;
    if (!is_file(path)) return std::nullopt;
    const auto n = fs::file_size(gt3r::host_path(path), ec);
    if (ec) return std::nullopt;
    return u64(n);
}

std::vector<HostDirEntry> entries(const std::string& dir) { return gt3r::host_dir_entries(dir); }
bool make_dirs(const std::string& dir) { return !dir.empty() && gt3r::host_make_dir(dir); }
bool remove(const std::string& path) { return !path.empty() && gt3r::host_remove(path); }

bool remove_all(const std::string& path) {
    if (path.empty()) return true;
    std::error_code ec;
    fs::remove_all(gt3r::host_path(path), ec); // (a link is removed, not followed)
    return !ec;
}

bool rename(const std::string& from, const std::string& to) { return gt3r::host_rename(from, to); }

bool copy_all(const std::string& from, const std::string& to) {
    if (!exists(from)) return false;
    if (!is_dir(from)) return gt3r::host_copy_file(from, to);
    if (!make_dirs(to)) return false;
    for (const HostDirEntry& e : entries(from))
        if (!copy_all(with_sep(from) + e.name, with_sep(to) + e.name)) return false;
    return true;
}

} // namespace camp::gt4r::host
