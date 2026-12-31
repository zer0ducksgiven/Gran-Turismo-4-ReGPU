#pragma once
// From GT4 Revisited: the zlib calls of engine/gt3r/src/base/gzip.h that PNG needs. MIT, see ../LICENSE.

#include "hal/campaign/core/base.h"

namespace camp::gt3r {

// Raw deflate and zlib-wrapped (RFC 1950). inflate throws FormatError unless exactly `expected_size` bytes come out.
Bytes inflate_raw(ByteSpan src, size_t expected_size);
Bytes inflate_zlib(ByteSpan src, size_t expected_size);
Bytes deflate_zlib(ByteSpan src, int level = 6);

} // namespace camp::gt3r
