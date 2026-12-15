// A zip of the memory card in use (host/card_backup.h). Its files are stored as they are: a card is 8 MB at most.
#include "host/card_backup.h"

#include <windows.h>

#include <cstdint>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

#include "hal/iop.h"
#include "host/log.h"

namespace fs = std::filesystem;

namespace
{
uint32_t Crc(const std::vector<uint8_t>& d)
{
    uint32_t c = ~0u;
    for (const uint8_t b : d)
    {
        c ^= b;
        for (int i = 0; i < 8; i++)
            c = c >> 1 ^ (0xEDB88320u & (0u - (c & 1)));
    }
    return ~c;
}
void Put(std::vector<uint8_t>& z, uint32_t v, int bytes)
{
    for (int i = 0; i < bytes; i++)
        z.push_back(uint8_t(v >> (8 * i)));
}
bool ReadAll(const fs::path& p, std::vector<uint8_t>& d)
{
    HANDLE f = CreateFileW(p.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE)
        return false;
    LARGE_INTEGER size{};
    DWORD got = 0;
    bool ok = GetFileSizeEx(f, &size) && size.QuadPart < (32 << 20);
    if (ok)
    {
        d.resize(size_t(size.QuadPart));
        ok = d.empty() || (ReadFile(f, d.data(), DWORD(d.size()), &got, nullptr) && got == d.size());
    }
    CloseHandle(f);
    return ok;
}
}

bool BackUpCard(const char* tag)
{
    const fs::path card = MemoryCardFolder(), folder = card.parent_path() / "backups";
    const std::wstring name = card.filename().wstring();
    SYSTEMTIME t;
    GetLocalTime(&t);
    wchar_t day[32], hour[32];
    swprintf(day, 32, L" %04d-%02d-%02d ", t.wYear, t.wMonth, t.wDay);
    swprintf(hour, 32, L"%02d%02d%02d ", t.wHour, t.wMinute, t.wSecond);
    const std::wstring label(tag, tag + strlen(tag));
    std::error_code ec;
    fs::create_directories(folder, ec);
    for (const auto& e : fs::directory_iterator(folder, ec))
    {
        const std::wstring n = e.path().filename().wstring();
        if (n.rfind(name + day, 0) == 0 && n.size() > label.size() + 4 && n.compare(n.size() - label.size() - 4, label.size(), label) == 0)
            return true; // (today's is there)
    }

    std::vector<uint8_t> z, index, d;
    unsigned files = 0;
    const uint32_t stamp = uint32_t(t.wSecond / 2 | t.wMinute << 5 | t.wHour << 11), date = uint32_t(t.wDay | t.wMonth << 5 | (t.wYear - 1980) << 9);
    for (fs::recursive_directory_iterator it(card, ec), end; !ec && it != end; it.increment(ec))
    {
        if (!it->is_regular_file(ec))
            continue;
        if (!ReadAll(it->path(), d))
        {
            Log("card backup: could not read %s", it->path().string().c_str());
            return false;
        }
        const std::u8string path = (card.filename() / fs::relative(it->path(), card, ec)).generic_u8string();
        const uint32_t crc = Crc(d), at = uint32_t(z.size());
        const auto fields = [&](std::vector<uint8_t>& to) {
            Put(to, 20, 2), Put(to, 0x800, 2), Put(to, 0, 2), Put(to, stamp, 2), Put(to, date, 2);
            Put(to, crc, 4), Put(to, uint32_t(d.size()), 4), Put(to, uint32_t(d.size()), 4), Put(to, uint32_t(path.size()), 2), Put(to, 0, 2);
        };
        Put(z, 0x04034B50, 4), fields(z);
        z.insert(z.end(), path.begin(), path.end());
        z.insert(z.end(), d.begin(), d.end());
        Put(index, 0x02014B50, 4), Put(index, 20, 2), fields(index);
        Put(index, 0, 2), Put(index, 0, 2), Put(index, 0, 2), Put(index, 0, 4), Put(index, at, 4);
        index.insert(index.end(), path.begin(), path.end());
        files++;
    }
    if (ec || !files)
        return false;
    const uint32_t at = uint32_t(z.size());
    z.insert(z.end(), index.begin(), index.end());
    Put(z, 0x06054B50, 4), Put(z, 0, 4), Put(z, files, 2), Put(z, files, 2), Put(z, uint32_t(index.size()), 4), Put(z, at, 4), Put(z, 0, 2);

    const fs::path to = folder / (name + day + hour + label + L".zip");
    HANDLE f = CreateFileW(to.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    DWORD put = 0;
    const bool ok = f != INVALID_HANDLE_VALUE && WriteFile(f, z.data(), DWORD(z.size()), &put, nullptr) && put == z.size();
    if (f != INVALID_HANDLE_VALUE)
        CloseHandle(f);
    Log("card backup: %s %s (%u files)", ok ? "made" : "could not write", to.filename().string().c_str(), files);
    if (!ok)
        DeleteFileW(to.c_str());
    return ok;
}
