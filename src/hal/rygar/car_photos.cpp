// The cars' photos: which there are, which are wanted, and their files (car_photos.h)
#include "hal/rygar/car_photos.h"

#include <windows.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstring>
#include <deque>
#include <map>
#include <mutex>
#include <thread>
#include <utility>

#include "hal/campaign/core/png.h"
#include "hal/disc_volume.h"
#include "hal/vspec.h"
#include "host/cabin_pack.h"
#include "game/include/paints.h"
#include "hal/game_abi.h"
#include "hal/mod_car4.h"
#include "hal/mod_mesh.h"
#include "hal/rygar/dealer.h"
#include "host/log.h"
#include "host/settings.h"
#include "host/texpack_load.h"

namespace
{
using Clock = std::chrono::steady_clock;
constexpr uint8_t kTell[3] = { 0xD1, 0xC7, 0xB5 }, kRest[3] = { 0xC3, 0xD5, 0xCE };
constexpr uint32_t kTextureW = 32, kTextureH = 16;

struct Photo
{
    std::string key;            // <label>_<paint>_<model>
    std::filesystem::path file; // once there is one; the pack: in there
    bool wanted = false;        // by a card, and to be taken
    Clock::time_point asked{};  // its shot went to the renderer
    bool taken = false;         // being developed
    int tries = 0;
};
struct Developing
{
    int photo;
    uint32_t w, h;
    std::vector<uint8_t> black, white;
};
std::mutex g_mutex;             // everything below
std::filesystem::path g_dir;  // car_photos: those the game takes
std::filesystem::path g_pack; // car_photos.pak: those that came with it
std::deque<Photo> g_photos;     // by number, never let go
std::map<std::string, int> g_byKey, g_byCar; // ... and by <label>_<paint>, those asked for
std::array<int, hal::rygar::kCards> g_cards = [] { std::array<int, hal::rygar::kCards> a; a.fill(-1); return a; }();
std::array<bool, hal::rygar::kCards> g_loaded{}; // a card's live car was used since the page opened
std::vector<Developing> g_developing;
std::condition_variable g_work;
bool g_worker = false;
std::atomic<uint64_t> g_shotAt{ 0 }; // the last shot, GetTickCount64
std::atomic<bool> g_any{ false }; // some card has asked for one

// What a photo is of besides the car's name and the paint's number: the model the game loads now (a mod's or Spec II's instead of
// the disc's is another car), and a paint of the player's own (paints.h). Photos of other models stay where they are, unused
std::string Model(const std::string& label, int colour)
{
    static std::map<std::string, uint32_t> cars, models;
    static std::map<uint32_t, std::string> modelOf;
    static std::map<uint32_t, int> paints;
    static std::map<std::string, uint64_t> hashes;
    const auto hash = [](uint64_t h, const void* p, size_t n) { for (size_t i = 0; i < n; i++) h = (h ^ static_cast<const uint8_t*>(p)[i]) * 0x100000001B3ull; return h; };
    static const bool read = [] {
        std::map<uint32_t, std::vector<uint8_t>> rows;
        if (!hal::VspecNames("CAR_VARIATION_american", cars) || !hal::VspecRows("CAR_VARIATION_american", rows) || !hal::VspecNames("VARIATIONamerican", models) || !hal::VspecCounts("VARIATIONamerican", paints))
            return false;
        for (const auto& [name, id] : models) // "<model>_<n>"
            modelOf[id] = name.substr(0, name.rfind('_'));
        for (auto& [name, id] : cars)
            if (const auto r = rows.find(id); r != rows.end() && r->second.size() >= 4)
                memcpy(&id, r->second.data(), 4);
        return true;
    }();
    const auto car = cars.find(label);
    if (!read || car == cars.end() || !modelOf.count(car->second))
        return "";
    uint64_t& of = hashes[label];
    if (!of)
        if (const std::vector<uint8_t> file = hal::DiscVolumeFile(("car/menu/" + modelOf[car->second]).c_str()); !file.empty())
            of = hash(0xCBF29CE484222325ull, file.data(), file.size());
    if (!of)
        return "";
    uint64_t h = of;
    if (const int own = gt4_paint_find(car->second, colour - paints[car->second]); own >= 0)
    {
        const unsigned rgb = gt4_paint_rgb(own);
        h = hash(h, &rgb, sizeof rgb);
    }
    char t[9];
    snprintf(t, sizeof t, "%08x", unsigned(h ^ h >> 32));
    return t;
}

// The photos there are, by their names <label>_<paint>_<model>: those that came with the game, and the game's own
void ReadFolder()
{
    static bool done = false;
    if (std::exchange(done, true))
        return;
    size_t packed = 0, own = 0;
    for (const std::string& name : cabinpack::Names(g_pack, ""))
        if (name.ends_with(".jpg") && g_byKey.emplace(name.substr(0, name.size() - 4), int(g_photos.size())).second)
            g_photos.push_back({ name.substr(0, name.size() - 4), g_pack }), packed++;
    std::error_code ec;
    for (const auto& e : std::filesystem::directory_iterator(g_dir, ec))
        if (e.path().extension() == ".png" && g_byKey.emplace(e.path().stem().string(), int(g_photos.size())).second)
            g_photos.push_back({ e.path().stem().string(), e.path() }), own++;
    Log("rygar: car photos: %zu that came with the game, %zu of its own", packed, own);
}

bool Write(const std::filesystem::path& file, const std::vector<uint8_t>& bytes)
{
    const std::filesystem::path part = std::filesystem::path(file).concat(".part"); // (a game ended half way leaves no half a photo)
    const HANDLE h = CreateFileW(part.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE)
        return false;
    DWORD done = 0;
    const bool ok = WriteFile(h, bytes.data(), DWORD(bytes.size()), &done, nullptr) && done == bytes.size();
    CloseHandle(h);
    std::error_code ec;
    if (ok)
        std::filesystem::rename(part, file, ec);
    if (!ok || ec)
        std::filesystem::remove(part, ec);
    return ok && !ec;
}

void Worker()
{
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
    for (std::unique_lock lock(g_mutex);;)
    {
        g_work.wait(lock, [] { return !g_developing.empty(); });
        const Developing d = std::move(g_developing.front());
        g_developing.erase(g_developing.begin());
        const std::string key = g_photos[size_t(d.photo)].key;
        const std::filesystem::path folder = g_dir, file = folder / (key + ".png");
        lock.unlock();
        const auto t0 = Clock::now();
        const std::vector<uint8_t> rgba = hal::rygar::DevelopPhoto(d.w, d.h, d.black.data(), d.white.data());
        bool ok = false;
        if (!rgba.empty())
        {
            std::vector<uint32_t> px(rgba.size() / 4);
            memcpy(px.data(), rgba.data(), rgba.size());
            const auto png = camp::gt3r::encode_png(hal::rygar::kPhotoW, hal::rygar::kPhotoH, px);
            std::error_code ec;
            std::filesystem::create_directories(folder, ec);
            ok = Write(file, std::vector<uint8_t>(png.begin(), png.end()));
        }
        Log("rygar: car photos: %s, %ux%u, %s (%.0f ms)", key.c_str(), d.w, d.h, ok ? "taken" : rgba.empty() ? "no car in it" : "can't be written", std::chrono::duration<double, std::milli>(Clock::now() - t0).count());
        lock.lock();
        Photo& p = g_photos[size_t(d.photo)];
        if (ok)
            p.file = file, p.wanted = false;
        else
            p.asked = {}, p.taken = false, p.wanted = ++p.tries < 5;
    }
}
}

void hal::rygar::PhotosFolder(const std::filesystem::path& dir, const std::filesystem::path& pack) { g_dir = dir, g_pack = pack; }
bool hal::rygar::PhotosOn()
{
#if GT4_MACOS // (no picture decoder there yet: texpack_load.h)
    return false;
#else
    return DealerPictures() && !g_dir.empty() && !OldRenderer();
#endif
}

std::string hal::rygar::PhotoTexture(int card) { return "piece/rygar/photo" + std::to_string(card) + ".img"; }
void hal::rygar::PhotoFiles(std::vector<VolumeFile>& files)
{
    for (int c = 0; c < kCards; c++)
    {
        // next to clear (alpha 1 of 128): without a photo nothing is seen of it
        mods::Image image{ kTextureW, kTextureH, mods::Bytes(size_t(kTextureW) * kTextureH * 4) };
        for (size_t i = 0; i < size_t(kTextureW) * kTextureH; i++)
        {
            const uint8_t* rgb = i == 0 ? kTell : kRest;
            uint8_t* p = &image.rgba[i * 4];
            p[0] = rgb[0], p[1] = rgb[1], p[2] = uint8_t(rgb[2] + (i == 0 ? c : 0)), p[3] = 2;
        }
        files.push_back({ PhotoTexture(c), mods::MakePicture(image, kTextureW, kTextureH, 256) });
    }
}
int hal::rygar::PhotoCardOf(const GsTexture& t)
{
    if (!g_any.load(std::memory_order_relaxed) || t.w != kTextureW || t.h != kTextureH || t.pixels.size() < 2)
        return -1;
    const uint32_t a = t.pixels[0], b = t.pixels[1];
    if ((b & 0xFFFFFF) != (uint32_t(kRest[0]) | uint32_t(kRest[1]) << 8 | uint32_t(kRest[2]) << 16) || (a & 0xFFFF) != (uint32_t(kTell[0]) | uint32_t(kTell[1]) << 8))
        return -1;
    const int c = int(a >> 16 & 0xFF) - kTell[2];
    return c >= 0 && c < kCards ? c : -1;
}

void hal::rygar::PhotoCards()
{
    std::lock_guard lock(g_mutex);
    ReadFolder();
    g_cards.fill(-1), g_loaded.fill(false);
    for (Photo& p : g_photos)
        p.wanted = false;
}
std::string hal::rygar::PhotoCard(int card, const std::string& label, int colour)
{
    if (card < 0 || card >= kCards)
        return "";
    std::lock_guard lock(g_mutex);
    g_any = true;
    const std::string car = label + "_" + std::to_string(colour), model = Model(label, colour);
    if (model.empty()) // (nothing the game could load: the disc's picture)
        return g_cards[size_t(card)] = -1, "";
    const std::string key = car + "_" + model;
    const auto [at, fresh] = g_byKey.emplace(key, int(g_photos.size()));
    if (fresh)
        g_photos.push_back({ key });
    g_cards[size_t(card)] = g_byCar[car] = at->second;
    // what no card shows any more is not taken
    for (size_t i = 0; i < g_photos.size(); i++)
        if (g_photos[i].wanted && std::find(g_cards.begin(), g_cards.end(), int(i)) == g_cards.end())
            g_photos[i].wanted = false;
    Photo& p = g_photos[size_t(at->second)];
    p.wanted = p.file.empty() && p.tries < 5;
    if (!p.wanted)
        return p.file.empty() ? "" : "have";
    return std::exchange(g_loaded[size_t(card)], true) ? "take" : "first";
}

int hal::rygar::PhotoOf(int card)
{
    std::lock_guard lock(g_mutex);
    const int p = card >= 0 && card < kCards ? g_cards[size_t(card)] : -1;
    return p >= 0 && !g_photos[size_t(p)].file.empty() ? p : -1;
}
bool hal::rygar::PhotoLoad(int photo, PackImage& out, const char*& why)
{
    std::unique_lock lock(g_mutex);
    const Photo p = g_photos[size_t(photo)];
    lock.unlock();
    if (p.file != g_pack)
        return LoadPackImage(p.file, 2048, out, why);
    const std::vector<uint8_t> colours = cabinpack::Read(g_pack, p.key + ".jpg"), solid = cabinpack::Read(g_pack, p.key + ".png");
    mods::Image a = mods::ReadImage(colours.data(), colours.size());
    const mods::Image b = mods::ReadImage(solid.data(), solid.size());
    why = "damaged";
    if (a.empty() || a.w != b.w || a.h != b.h)
        return false;
    for (size_t i = 0; i < size_t(a.w) * a.h; i++)
        a.rgba[i * 4 + 3] = b.rgba[i * 4];
    MakePackImage(std::move(a.rgba), a.w, a.h, out);
    return true;
}
void hal::rygar::PhotoBad(int photo)
{
    std::lock_guard lock(g_mutex);
    Photo& p = g_photos[size_t(photo)];
    std::error_code ec;
    if (p.file != g_pack)
        std::filesystem::remove(p.file, ec);
    p.file.clear();
    g_byKey.erase(p.key); // (the next card with that car gets a number of its own for it)
}
void hal::rygar::PhotoTaken(int shot, uint32_t w, uint32_t h, std::vector<uint8_t> black, std::vector<uint8_t> white)
{
    std::lock_guard lock(g_mutex);
    if (shot < 1 || shot > int(g_photos.size()) || std::exchange(g_photos[size_t(shot) - 1].taken, true))
        return;
    g_photos[size_t(shot) - 1].wanted = false;
    g_developing.push_back({ shot - 1, w, h, std::move(black), std::move(white) });
    if (!g_worker)
        g_worker = true, std::thread(Worker).detach();
    g_work.notify_one();
}
void hal::rygar::PhotoAgain(int shot)
{
    std::lock_guard lock(g_mutex);
    if (shot >= 1 && shot <= int(g_photos.size()))
        g_photos[size_t(shot) - 1].asked = {};
}

bool hal::rygar::PhotosTaking() { return g_shotAt.load(std::memory_order_relaxed) + 5000 > GetTickCount64(); }

// The game: a card's car is about to be drawn (mCarFace__virtual_70). ready: it is loaded. The photo to take now (its
// number), 0: it is not to be seen, -1: it is a car like any other
extern "C" int GT4_GAME_ABI gt4_car_photo(unsigned face, const char* label, int colour, int ready)
{
    if (!hal::rygar::PhotosOn())
        return -1;
    // a card's car that changes is the one before until the loader has begun; and its paint is laid on after it is there
    struct Face { std::string key; bool loading = false; int still = 0; };
    static std::map<unsigned, Face> faces;
    if (faces.size() > 64)
        faces.clear();
    Face& f = faces[face];
    const std::string key = std::string(label ? label : "") + "_" + std::to_string(colour);
    if (f.key != key)
        f = { key };
    if (!ready)
        f.loading = true, f.still = 0;
    else
        f.still++;
    if (f.still < (f.loading ? 4 : 90))
        return 0;
    std::lock_guard lock(g_mutex);
    const auto at = g_byCar.find(key);
    if (at == g_byCar.end() || !g_photos[size_t(at->second)].wanted)
        return 0;
    // one at a time; one the renderer never answered for (its frame was left out) again after three seconds
    const auto now = Clock::now();
    for (const Photo& p : g_photos)
        if (p.wanted && now - p.asked < std::chrono::seconds(3))
            return 0;
    g_photos[size_t(at->second)].asked = now;
    g_shotAt = GetTickCount64();
    return at->second + 1;
}
