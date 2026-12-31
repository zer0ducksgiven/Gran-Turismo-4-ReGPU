#pragma once
// From GT4 Revisited: the host file helpers of engine/gt3r/src/base/file.h (over std::filesystem, no SDL). MIT, see
// ../LICENSE. Paths are UTF-8, with / between.

#include "hal/campaign/core/base.h"

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace camp::gt3r {

inline std::filesystem::path host_path(const std::string& p) { return std::filesystem::path(std::u8string(p.begin(), p.end())); }
inline std::string utf8_of(const std::filesystem::path& p) {
    const std::u8string s = p.u8string();
    return std::string(s.begin(), s.end());
}

std::optional<Bytes> read_host_file(const std::string& path);
bool write_host_file(const std::string& path, ByteSpan data);
std::optional<s64> host_file_mtime(const std::string& path);
bool host_path_exists(const std::string& path);
bool host_is_directory(const std::string& path);
std::vector<std::string> list_host_dir(const std::string& dir); // names, sorted

struct HostDirEntry {
    std::string name;
    bool dir = false;
    s64 mtime = 0; // seconds since 1970
    u64 size = 0;
};
std::vector<HostDirEntry> host_dir_entries(const std::string& dir); // sorted by name
bool host_make_dir(const std::string& dir); // and the missing ones above it; true when it is there
bool host_remove(const std::string& path);  // a file or an empty folder
bool host_rename(const std::string& from, const std::string& to); // replaces `to`
bool host_copy_file(const std::string& from, const std::string& to);

} // namespace camp::gt3r
