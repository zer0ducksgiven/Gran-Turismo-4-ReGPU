#pragma once
// From GT4 Revisited: write_zip of engine/gt3r/src/vfs/mod_archive.h. MIT, see ../LICENSE.

#include "hal/campaign/core/base.h"

#include <string>
#include <utility>
#include <vector>

namespace camp::gt3r {

// A ZIP of (name, data): deflate where smaller, UTF-8 names, a fixed date (the same bytes every time). Empty on failure.
Bytes write_zip(const std::vector<std::pair<std::string, Bytes>>& files);

} // namespace camp::gt3r
