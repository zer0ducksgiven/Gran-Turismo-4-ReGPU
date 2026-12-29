// The game's own reader of its car and event tables: nothing past a file's end is read or pointed at.
//   test_tables [folder of .dbt files]     (tests/tables/run_unit.sh puts the disc's there)
#include "game/override/race/unit_004271E8/func_004490F8.cpp"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <vector>

static int g_checks = 0;
#define CHECK(x) (g_checks++, (x) ? void() : (std::printf("%s:%d: %s\n", __FILE__, __LINE__, #x), std::exit(1)))

// Bytes after the file that no size or offset can come from: what the reader takes from them shows in its pointers
constexpr size_t kPast = 0x400;
constexpr unsigned char kPastByte = 0x3C;

struct Bound
{
    std::unique_ptr<int[]> memory;
    char* file;
    size_t size;
    Table table{};

    explicit Bound(const std::vector<unsigned char>& bytes) : memory(new int[(bytes.size() + kPast) / 4 + 1]), file(reinterpret_cast<char*>(memory.get())), size(bytes.size())
    {
        std::memset(file, kPastByte, size + kPast);
        std::memcpy(file, bytes.data(), size);
        func_004490F8(&table, reinterpret_cast<Header*>(file));
    }
    bool Inside(const void* p) const { return uintptr_t(p) >= uintptr_t(file) && uintptr_t(p) <= uintptr_t(file) + size; }
};

static void Put(std::vector<unsigned char>& d, uint32_t v)
{
    for (int i = 0; i < 4; i++)
        d.push_back(uint8_t(v >> (8 * i)));
}

// ARCADEINFO_TUNED.dbt, all of it: packed, no rows, an index of 520 bytes of which the file has 8
static void Empty()
{
    std::vector<unsigned char> d;
    for (const uint32_t v : { 0x42445447u, 1u, 0u, 65u, 520u, 0u, 8u, 0u })
        Put(d, v);
    const Bound b(d);
    CHECK(b.table.header->count == 0 && b.table.header->padC == 65);
    CHECK(b.table.end == b.file + 16);
}

// A packed table with a row: its index, its strings and its rows, each where the one before ends
static void Packed()
{
    std::vector<unsigned char> d;
    for (const uint32_t v : { 0x42445447u, 1u, 1u, 4u, 7u, 0u }) // (key 7, at 0)
        Put(d, v);
    Put(d, 0x208), Put(d, 0);
    d.resize(d.size() + 0x200);
    Put(d, 12), Put(d, 0), Put(d, 0x11223344); // (one shared row)
    const size_t rows = d.size();
    Put(d, 0);
    const Bound b(d);
    CHECK(b.table.entries[0].key == 7);
    CHECK(b.table.indexData == b.file + 24 + 8 && b.table.indexEnd == b.file + 24 + 0x208);
    CHECK(b.table.stringData == b.file + 24 + 0x208 + 8);
    CHECK(b.table.end == b.file + rows);
}

static void Plain()
{
    std::vector<unsigned char> d;
    for (const uint32_t v : { 0x42445447u, 0u, 1u, 4u, 7u, 0u, 0x11223344u })
        Put(d, v);
    const Bound b(d);
    CHECK(b.table.end == b.file + 24);
}

int main(int argc, char** argv)
{
    Empty(), Packed(), Plain();
    int files = 0;
    if (argc > 1)
        for (const auto& at : std::filesystem::directory_iterator(argv[1]))
        {
            std::ifstream in(at.path(), std::ios::binary);
            const std::vector<unsigned char> d{ std::istreambuf_iterator<char>(in), {} };
            const Bound b(d);
            if (!b.Inside(b.table.end))
                std::printf("%s: its rows would start past its end\n", at.path().filename().string().c_str());
            CHECK(b.Inside(b.table.end));
            files++;
        }
    CHECK(argc < 2 || files > 50);
    std::printf("tables: %d checks, %d of the disc's files, ALL PASS\n", g_checks, files);
}
