#include "core_gt4.h"

#include <cstring>

#include <zlib.h>

namespace
{
template <typename T> bool Get(const std::vector<uint8_t>& d, size_t& pos, T& v)
{
    if (pos + sizeof(T) > d.size())
        return false;
    memcpy(&v, d.data() + pos, sizeof(T));
    pos += sizeof(T);
    return true;
}
}

bool UnpackCore(const std::vector<uint8_t>& packed, CoreImage& out, std::string& error)
{
    if (packed.size() < 6)
    {
        error = "file too small";
        return false;
    }
    uint32_t size;
    memcpy(&out.bootFlags, packed.data(), 2);
    memcpy(&size, packed.data() + 2, 4);
    if (size == 0 || size > 64u << 20)
    {
        error = "implausible unpacked size (encrypted CORE? Tourist Trophy and GT4 Online are)";
        return false;
    }
    std::vector<uint8_t> data(size);
    z_stream z{};
    if (inflateInit2(&z, -15) != Z_OK)
    {
        error = "inflateInit2 failed";
        return false;
    }
    z.next_in = const_cast<Bytef*>(packed.data() + 6);
    z.avail_in = uInt(packed.size() - 6);
    z.next_out = data.data();
    z.avail_out = uInt(data.size());
    const int rc = inflate(&z, Z_FINISH);
    const uLong produced = z.total_out;
    inflateEnd(&z);
    if (rc != Z_STREAM_END || produced != size)
    {
        error = "deflate stream did not unpack to the header's size";
        return false;
    }

    size_t pos = 0;
    for (int i = 0; i < 2; i++)
    {
        uint16_t hashSize;
        if (!Get(data, pos, hashSize) || pos + hashSize > data.size())
        {
            error = "truncated hash block";
            return false;
        }
        pos += hashSize;
    }
    int32_t count;
    if (!Get(data, pos, count) || !Get(data, pos, out.entry) || count <= 0 || count > 64)
    {
        error = "bad section table";
        return false;
    }
    for (int32_t i = 0; i < count; i++)
    {
        CoreSection s;
        int32_t len;
        if (!Get(data, pos, s.address) || !Get(data, pos, len) || len < 0 || pos + size_t(len) > data.size())
        {
            error = "truncated section";
            return false;
        }
        s.bytes.assign(data.begin() + pos, data.begin() + pos + len);
        pos += size_t(len);
        out.sections.push_back(std::move(s));
    }
    if (pos != data.size())
    {
        error = "bytes left after the last section";
        return false;
    }
    return true;
}
