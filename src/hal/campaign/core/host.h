#pragma once
// From GT4 Revisited: src/gt4r/save/host_files.h (over std::filesystem here, UTF-8 paths). MIT, see ../LICENSE.

#include "hal/campaign/core/base.h"
#include "hal/campaign/core/file.h"

#include <ctime>
#include <optional>
#include <string>
#include <vector>

namespace camp::gt4r::host {

using gt3r::HostDirEntry;

std::optional<Bytes> read(const std::string& path);
std::optional<std::string> read_text(const std::string& path);
// Written whole (created, or emptied first); the folder must be there.
bool write(const std::string& path, ByteSpan data);
bool write_text(const std::string& path, const std::string& text);
// Written beside as `path`.new, then put in its place: an interrupted write leaves the file as it was.
bool write_safely(const std::string& path, ByteSpan data);

bool exists(const std::string& path);
bool is_dir(const std::string& path);
bool is_file(const std::string& path);
std::optional<std::time_t> mtime(const std::string& path);
std::optional<u64> size(const std::string& path);

// A folder's files and folders, sorted by name; empty when it cannot be read.
std::vector<HostDirEntry> entries(const std::string& dir);
bool make_dirs(const std::string& dir);
// Removes a file, or a folder with everything in it; true when it is gone (or was not there).
bool remove_all(const std::string& path);
// Removes a file or an empty folder.
bool remove(const std::string& path);
bool rename(const std::string& from, const std::string& to);
bool copy_all(const std::string& from, const std::string& to);

} // namespace camp::gt4r::host
