// A car mod's model with fewer triangles (src/hal/mod_simplify.cpp), and which engine sounds the game can play
// (src/hal/engine_bank.h). And one more still picture in the menus' archive of them (src/hal/stills.h).
#include "hal/engine_bank.h"
#include "hal/gt4r/mod_cars.h"
#include "hal/mod_mesh.h"
#include "hal/stills.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <set>
#include <string>
#include <vector>

static int g_checks = 0;
#define CHECK(x) (g_checks++, (x) ? void() : (std::printf("%s:%d: %s\n", __FILE__, __LINE__, #x), std::exit(1)))

// ---- a body whose picture is in pieces: a bent sheet of kCells x kCells, a piece for each kPiece x kPiece cells of it, each with
// a place of its own in the picture, far from its neighbours', and every other one lying on its side

constexpr int kCells = 96, kPiece = 24, kPieces = kCells / kPiece;

struct Uv
{
    double u, v;
};
static Uv Picture(int piece, double x, double y) // x, y: from 0 to 1 over the whole sheet
{
    const int px = piece % kPieces, py = piece / kPieces, at = piece * 7 % (kPieces * kPieces);
    double u = x * kPieces - px, v = y * kPieces - py;
    if (piece % 2) std::swap(u, v), u = 1 - u;
    return { (at % kPieces + 0.1 + 0.8 * u) / kPieces, (at / kPieces + 0.1 + 0.8 * v) / kPieces };
}
static int PieceOf(double u, double v)
{
    const int at = int(v * kPieces) * kPieces + int(u * kPieces);
    for (int i = 0; i < kPieces * kPieces; i++)
        if (i * 7 % (kPieces * kPieces) == at) return i;
    return -1;
}

static mods::Mesh Body()
{
    mods::Mesh mesh;
    for (int piece = 0; piece < kPieces * kPieces; piece++)
    {
        const uint32_t first = uint32_t(mesh.vertices.size());
        for (int j = 0; j <= kPiece; j++)
            for (int i = 0; i <= kPiece; i++)
            {
                const double x = double(piece % kPieces * kPiece + i) / kCells, y = double(piece / kPieces * kPiece + j) / kCells;
                const Uv uv = Picture(piece, x, y);
                const double z = 0.15 * std::sin(x * 3) * std::cos(y * 2.5), dx = 0.45 * std::cos(x * 3) * std::cos(y * 2.5), dy = -0.375 * std::sin(x * 3) * std::sin(y * 2.5);
                const double l = std::sqrt(dx * dx + dy * dy + 1);
                mesh.vertices.push_back({ { float(x), float(y), float(z) }, { float(-dx / l), float(-dy / l), float(1 / l) }, { float(uv.u), float(uv.v) } });
            }
        for (uint32_t j = 0; j < kPiece; j++)
            for (uint32_t i = 0; i < kPiece; i++)
            {
                const uint32_t a = first + j * (kPiece + 1) + i, b = a + 1, c = a + kPiece + 1, d = c + 1;
                mesh.indices.insert(mesh.indices.end(), { a, b, d, a, d, c });
            }
    }
    return mesh;
}

// The livery is where it was: every triangle's corners are of one piece, and inside it the picture is off by less than `off`
static void Livery(const mods::Mesh& mesh, double off)
{
    double covered = 0;
    for (size_t t = 0; t + 2 < mesh.indices.size(); t += 3)
    {
        double x = 0, y = 0, u = 0, v = 0;
        std::set<int> pieces;
        const mods::Vertex* p[3];
        for (int k = 0; k < 3; k++)
        {
            p[k] = &mesh.vertices[mesh.indices[t + size_t(k)]];
            x += p[k]->p[0] / 3.0, y += p[k]->p[1] / 3.0, u += p[k]->uv[0] / 3.0, v += p[k]->uv[1] / 3.0;
            pieces.insert(PieceOf(p[k]->uv[0], p[k]->uv[1]));
        }
        CHECK(pieces.size() == 1 && *pieces.begin() >= 0);
        const Uv is = Picture(*pieces.begin(), x, y);
        CHECK(std::hypot(is.u - u, is.v - v) < off);
        covered += ((p[1]->p[0] - p[0]->p[0]) * (p[2]->p[1] - p[0]->p[1]) - (p[1]->p[1] - p[0]->p[1]) * (p[2]->p[0] - p[0]->p[0])) / 2.0;
    }
    CHECK(std::fabs(covered - 1) < 0.002); // no holes, and nothing lies over anything
}

static void TestSimplify()
{
    const mods::Mesh whole = Body();
    CHECK(whole.indices.size() / 3 == 2 * kCells * kCells);
    Livery(whole, 1e-5);

    mods::Mesh same = whole; // nothing to do
    mods::Simplify(same, whole.indices.size() / 3);
    CHECK(same.indices == whole.indices);

    for (const size_t target : { 6000u, 2000u, 600u })
    {
        mods::Mesh mesh = whole;
        mods::Simplify(mesh, target);
        CHECK(mesh.indices.size() / 3 <= target && mesh.indices.size() / 3 > target / 2);
        Livery(mesh, 0.01);
    }
    // fewer than the pieces can be kept whole with: it still gets there
    mods::Mesh few = whole;
    mods::Simplify(few, 12);
    CHECK(few.indices.size() / 3 <= 12);
    for (const uint32_t i : few.indices) CHECK(i < few.vertices.size());
}

// ---- a car: that body in two materials, hundreds of bolts on it, and what nobody sees inside

static void Box(mods::Mesh& mesh, double x, double y, double z, double r)
{
    for (int side = 0; side < 6; side++)
    {
        const int k = side / 2;
        const float out = side & 1 ? 1.0f : -1.0f;
        const uint32_t first = uint32_t(mesh.vertices.size());
        for (int c = 0; c < 4; c++)
        {
            float d[3];
            d[k] = out, d[(k + 1) % 3] = c & 1 ? 1.0f : -1.0f, d[(k + 2) % 3] = c & 2 ? out : -out;
            mods::Vertex v{ { float(x + d[0] * r), float(y + d[1] * r), float(z + d[2] * r) }, {}, { float(side + 0.2 + 0.6 * (c & 1)) / 6, 0.2f + 0.3f * float(c >> 1) } };
            v.n[k] = out;
            mesh.vertices.push_back(v);
        }
        mesh.indices.insert(mesh.indices.end(), { first, first + 1, first + 2, first + 1, first + 3, first + 2 });
    }
}
static size_t Triangles(const std::vector<mods::Mesh>& meshes)
{
    size_t n = 0;
    for (const mods::Mesh& m : meshes) n += m.indices.size() / 3;
    return n;
}
// The body's halves, of a material each, and where they meet along x = 0.5
static std::vector<mods::Mesh> Halves()
{
    const mods::Mesh whole = Body();
    std::vector<mods::Mesh> two(2);
    for (size_t k = 0; k < 2; k++) two[k].material = int(k), two[k].vertices = whole.vertices;
    for (size_t i = 0; i < whole.indices.size(); i += 3)
    {
        const double x = (double(whole.vertices[whole.indices[i]].p[0]) + whole.vertices[whole.indices[i + 1]].p[0] + whole.vertices[whole.indices[i + 2]].p[0]) / 3;
        mods::Mesh& half = two[x > 0.5];
        half.indices.insert(half.indices.end(), whole.indices.begin() + long(i), whole.indices.begin() + long(i) + 3);
    }
    return two;
}
static std::set<float> Joint(const mods::Mesh& mesh)
{
    std::set<float> at;
    for (const uint32_t i : mesh.indices)
        if (mesh.vertices[i].p[0] == 0.5f) at.insert(mesh.vertices[i].p[1]);
    return at;
}
static mods::Mesh Together(const mods::Mesh& a, const mods::Mesh& b)
{
    mods::Mesh both = a;
    for (const uint32_t i : b.indices) both.indices.push_back(i + uint32_t(a.vertices.size()));
    both.vertices.insert(both.vertices.end(), b.vertices.begin(), b.vertices.end());
    return both;
}

static void TestCar()
{
    // the two stay shut where they meet, and share what there is
    for (const size_t target : { 6000u, 2000u, 600u })
    {
        std::vector<mods::Mesh> two = Halves();
        mods::Simplify(two, target);
        CHECK(Triangles(two) <= target && Triangles(two) > target / 2);
        CHECK(Joint(two[0]) == Joint(two[1]) && Joint(two[0]).size() < size_t(kCells));
        Livery(Together(two[0], two[1]), 0.01);
    }

    // bolts can't get smaller than a few triangles: they go, not the body. (Of one material with it, as exporters have it)
    mods::Mesh body = Body();
    const size_t skin = body.vertices.size();
    for (int i = 0; i < 900; i++) Box(body, (i % 30 + 0.5) / 30, (i / 30 + 0.5) / 30, 0.5, 0.0005);
    mods::Simplify(body, 1500);
    CHECK(body.indices.size() / 3 <= 1500);
    mods::Mesh rest = body;
    rest.indices.clear();
    for (size_t i = 0; i < body.indices.size(); i += 3)
        if (body.vertices[body.indices[i]].p[2] < 0.4f) rest.indices.insert(rest.indices.end(), body.indices.begin() + long(i), body.indices.begin() + long(i) + 3);
    CHECK(skin > 0 && rest.indices.size() / 3 > 750);
    Livery(rest, 0.01);
}

static void TestSeen()
{
    // a shut box with another in it; beside it a box behind glass; a hinged one hides nothing
    enum { Shell, Engine, Glass, Seat, Flap, Lamp, Count };
    const auto make = [&] {
        std::vector<mods::Mesh> m(Count);
        for (int k = 0; k < Count; k++) m[size_t(k)].material = k;
        Box(m[Shell], 12, 0, 0, 1), Box(m[Engine], 12, 0, 0, 0.5); // (away from the seats, which are in the middle)
        Box(m[Glass], 0, 0, 0, 1), Box(m[Seat], 0, 0, 0, 0.5);
        Box(m[Flap], 3, 0, 0, 1), Box(m[Lamp], 3, 0, 0, 0.5);
        m[Flap].mover = 0;
        return m;
    };
    std::vector<char> clear(Count);
    clear[Glass] = 1;
    std::vector<mods::Mesh> car = make();
    mods::Seen(car, clear);
    const auto all = [&](int k, float least, float most) {
        CHECK(car[size_t(k)].weight.size() == car[size_t(k)].indices.size() / 3);
        for (const float w : car[size_t(k)].weight) CHECK(w >= least && w <= most);
    };
    all(Shell, 1, 1), all(Glass, 1, 1), all(Flap, 1, 1);
    all(Engine, 0, 0);
    all(Seat, 0.01f, 0.99f), all(Lamp, 0.01f, 0.99f);

    // what nobody sees goes first, and the rest is as it was
    const std::vector<mods::Mesh> before = make();
    mods::Simplify(car, Triangles(car) - 1);
    CHECK(car[Engine].indices.empty() && car[Engine].weight.empty());
    for (const int k : { Shell, Glass, Seat, Flap, Lamp }) CHECK(car[size_t(k)].indices == before[size_t(k)].indices);
}

// ---- engine sounds

struct Sound
{
    std::vector<uint8_t> file;
    void Put(size_t at, uint32_t v) { std::memcpy(&file[at], &v, 4); }
    Sound(uint32_t recordings, uint32_t samples)
    {
        const uint32_t table = 0x30 + recordings * 16;
        file.resize(table + samples);
        std::memcpy(file.data(), "ENGN", 4);
        Put(8, table), Put(0x10, samples), Put(0x14, table), Put(0x18, recordings), Put(0x1C, 0x30);
        for (uint32_t i = 0; i < recordings; i++) Put(0x30 + i * 16 + 12, samples / recordings * i / 16 * 16);
    }
    bool Reads(hal::EngineBank& bank, size_t have = ~size_t(0)) const { return hal::ReadEngineBank(file.data(), std::min(have, file.size()), file.size(), bank); }
    bool Plays() const { hal::EngineBank bank; return Reads(bank); }
};

static void TestEngine()
{
    hal::EngineBank bank;
    CHECK(Sound(10, 79552).Reads(bank) && bank.table == 0xD0 && bank.samples == 79552);     // one of the disc's
    CHECK(Sound(18, 0x40460).Reads(bank) && bank.table == 0x150 && bank.samples == 0x40460); // a mod's, too much for the PS2
    CHECK(Sound(18, 0x40460).Reads(bank, 0x150) && !Sound(18, 0x40460).Reads(bank, 0x140)); // the table is all it needs to see
    CHECK(Sound(253, 0x80000).Plays() && !Sound(254, 0x80000).Plays() && !Sound(18, 0x80010).Plays()); // as much as there is room for
    CHECK(!Sound(0, 0x1000).Plays());
    const auto broken = [](size_t at, uint32_t v) { Sound s(18, 0x40460); s.Put(at, v); return !s.Plays(); };
    CHECK(broken(0, 0));                   // another file altogether
    CHECK(broken(8, 0x140));               // its two sizes of the table
    CHECK(broken(0x10, 0x40470));          // recordings past its end
    CHECK(broken(0x18, 19));               // more of them than the table has
    CHECK(broken(0x18, 0x10000001));       // (whose size in bytes is that of one)
    CHECK(broken(0x1C, 0x7FFFFFF0) && broken(0x1C, 0));
    CHECK(broken(0x20, 1));                // the second list, from nowhere
    CHECK(broken(0x30 + 17 * 16 + 12, 0x40460)); // a recording that starts at the end
    Sound cut(18, 0x40460);
    cut.file.resize(cut.file.size() - 1);
    CHECK(!cut.Plays());
    cut.file.resize(0x20);
    CHECK(!cut.Plays());

    for (const char* path : { "sound/engine/61101", "sound/normal0/61101", "sound/normal3/1", "sound/turbo2/61101" }) CHECK(hal::EngineBankPath(path));
    for (const char* path : { "sound/engine", "sound/carse/61101", "sound/normal/1", "sound/turbos/1x/2", "sounds/engine/1", "car/engine/1" }) CHECK(!hal::EngineBankPath(path));
}

// ---- an archive of stills like the disc's: a list with room for some more, each picture on a 64-byte step

static std::vector<uint8_t> Archive(const std::vector<std::pair<std::string, uint32_t>>& pictures, uint32_t first)
{
    std::vector<uint8_t> d(first);
    const auto put = [&](size_t at, uint32_t v) { memcpy(&d[at], &v, 4); };
    memcpy(&d[0], "ipua", 4), put(4, uint32_t(pictures.size()));
    for (size_t i = 0; i < pictures.size(); i++)
    {
        const auto& [name, bytes] = pictures[i];
        const uint32_t at = uint32_t(d.size());
        put(8 + 32 * i, at), memcpy(&d[8 + 32 * i + 4], name.data(), name.size());
        d.resize(at + ((bytes + 63) & ~63u), uint8_t(i + 1));
        memcpy(&d[at], "ipum", 4), put(at + 4, bytes - 8);
    }
    return d;
}

static void TestStills()
{
    const std::vector<uint8_t> disc = Archive({ { "tsukuba", 1000 }, { "suzuka", 640 }, { "suzuka_west", 77 } }, 192);
    const hal::Stills stills(disc.data());
    CHECK(stills.good());
    CHECK(stills.Find("suzuka") && stills.Find("suzuka")->second == 640 && stills.Find("suzuka")->first == 192 + 1024);
    CHECK(!stills.Find("suz") && !stills.Find("tt_valencia"));
    // with one more: the others where they were, and it after them
    const std::vector<uint8_t> theirs = Archive({ { "tt_valencia", 333 } }, 64);
    const auto [at, bytes] = *hal::Stills(theirs.data()).Find("tt_valencia");
    const uint32_t room = stills.With(bytes);
    CHECK(room == disc.size() + 384);
    std::vector<uint8_t> made(room + 1, 0xEE);
    stills.Add(made.data(), "tt_valencia", theirs.data() + at, bytes);
    CHECK(made[room] == 0xEE); // nothing past its end
    const hal::Stills more(made.data());
    CHECK(more.good() && more.Find("tt_valencia") && more.Find("tt_valencia")->second == bytes);
    CHECK(!memcmp(made.data() + more.Find("tt_valencia")->first, theirs.data() + at, bytes));
    for (const char* name : { "tsukuba", "suzuka", "suzuka_west" })
        CHECK(more.Find(name) == stills.Find(name) && !memcmp(made.data() + more.Find(name)->first, disc.data() + stills.Find(name)->first, stills.Find(name)->second));
    // a full list has no room for another; and what isn't an archive is left alone
    CHECK(hal::Stills(Archive({ { "a", 100 }, { "b", 100 } }, 72).data()).With(100) == 0);
    std::vector<uint8_t> other = disc;
    other[0] = 'x';
    CHECK(!hal::Stills(other.data()).good() && hal::Stills(other.data()).With(100) == 0 && !hal::Stills(nullptr).good());
    other = disc, other[4] = 0;
    CHECK(!hal::Stills(other.data()).good());
}

// Adjacent paint panels share UVs along their edges but have distinct shading normals.
static void TestPanelNormals()
{
    std::vector<mods::Mesh> meshes{ Body() };
    auto& mesh = meshes.front();
    for (size_t i = 0; i < mesh.vertices.size(); ++i)
    {
        auto& v = mesh.vertices[i];
        v.uv[0] = v.p[0], v.uv[1] = v.p[1];
        v.p[2] *= 2;
        const size_t panel = i / ((kPiece + 1) * (kPiece + 1));
        v.n[0] = panel % 2 ? 0.06f : -0.06f;
        v.n[1] = panel / kPieces % 2 ? 0.048f : -0.048f;
        v.n[2] = 0.997044f;
    }
    mods::Simplify(meshes, 1200);
    CHECK(!mesh.indices.empty() && mesh.indices.size() <= 1200 * 3);
    for (size_t i = 0; i < mesh.indices.size(); ++i)
        for (int k = 0; k < 2; ++k)
            CHECK(mesh.vertices[mesh.indices[i]].n[k] == mesh.vertices[mesh.indices[i - i % 3]].n[k]);
}

int main()
{
    TestPanelNormals();
    // A ground-referenced body inherits the donor suspension when ride_height_mm is absent.
    gt4r::db::ModCarDef car;
    const gt3r::Bytes suspension{ 80, 0, 160, 0, 120, 0 };
    car.inherit_ride_height({});
    CHECK(car.model_lift_mm() == 0);
    car.inherit_ride_height(suspension);
    CHECK(car.model_lift_mm() == 120);
    car.model_lower_mm = -2.5f;
    CHECK(car.model_lift_mm() == 117.5f);
    car.ride_height_mm = 95;
    car.inherit_ride_height(suspension);
    CHECK(car.model_lift_mm() == 92.5f);
    car.ride_height_mm = 0;
    car.inherit_ride_height(suspension);
    CHECK(car.model_lift_mm() == -2.5f);

    TestSimplify();
    TestCar();
    TestSeen();
    TestEngine();
    TestStills();
    std::printf("mods: %d checks passed\n", g_checks);
}
