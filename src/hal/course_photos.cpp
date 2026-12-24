// The courses' photos: see course_photos.h.
#include "hal/low_memory.h"
#include <algorithm>
#include <filesystem>
#include <future>

#include <windows.h>

#include "hal/course_photos.h"
#include "hal/disc_volume.h"
#include "hal/mod_car4.h"
#include "host/log.h"

#undef near
#undef far

namespace
{
std::vector<uint8_t> ReadWhole(const std::filesystem::path& path)
{
    std::vector<uint8_t> d;
    const HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE)
        return d;
    LARGE_INTEGER size{};
    DWORD got = 0;
    if (GetFileSizeEx(f, &size) && size.QuadPart > 0 && size.QuadPart < 16 << 20)
    {
        d.resize(size_t(size.QuadPart));
        if (!ReadFile(f, d.data(), DWORD(d.size()), &got, nullptr) || got != d.size())
            d.clear();
    }
    CloseHandle(f);
    return d;
}
}

const std::vector<hal::CoursePhoto>& hal::CoursePhotos()
{
    static const std::vector<CoursePhoto> photos = [] {
        wchar_t exe[MAX_PATH] = {};
        GetModuleFileNameW(nullptr, exe, MAX_PATH);
        std::error_code ec;
        std::vector<std::filesystem::path> files;
        for (const auto& e : std::filesystem::directory_iterator(std::filesystem::path(exe).parent_path() / L"courses", ec))
            if (e.path().extension() == L".png")
                files.push_back(e.path());
        std::sort(files.begin(), files.end());
        const ULONGLONG began = GetTickCount64();
        std::vector<CoursePhoto> made(files.size());
        std::vector<std::future<void>> work;
        const size_t hands = std::min<size_t>(4, files.size());
        for (size_t h = 0; h < hands; h++)
            work.push_back(std::async(std::launch::async, [&, h] {
                for (size_t i = h; i < files.size(); i += hands)
                {
                    const std::vector<uint8_t> png = ReadWhole(files[i]);
                    const mods::Image image = png.empty() ? mods::Image{} : mods::ReadImage(png.data(), png.size());
                    if (!image.empty())
                        made[i] = { "piece/course_photo/" + files[i].stem().string() + ".img", mods::MakePicture(image, image.w, image.h, 256) };
                }
            }));
        for (std::future<void>& w : work)
            w.get();
        std::erase_if(made, [](const CoursePhoto& p) { return p.bytes.empty(); });
        Log("vspec: %zu course photos, %llu ms", made.size(), GetTickCount64() - began);
        return made;
    }();
    return photos;
}

namespace
{
template <typename Find> std::string PathFor(std::string course, const Find& find)
{
    if (!course.compare(0, 2, "r_"))
        course.erase(0, 2);
    std::string path = find(course);
    if (path.empty() && course.size() > 2 && !course.compare(course.size() - 2, 2, "24")) // the 24 hours' courses
        path = find(course.substr(0, course.size() - 2));
    return path;
}
}

std::string hal::CoursePhotoPath(std::string course)
{
    return PathFor(std::move(course), [](const std::string& c) -> std::string {
        const std::string path = "piece/course_photo/" + c + ".img";
        for (const CoursePhoto& p : CoursePhotos())
            if (p.path == path)
                return path;
        return {};
    });
}

std::string hal::CourseMapPath(std::string course)
{
    return PathFor(std::move(course), [](const std::string& c) -> std::string {
        const std::string path = "piece/crs_map/" + c + ".img";
        uint64_t at = 0;
        uint32_t bytes = 0;
        return DiscVolumeWhere(path.c_str(), at, bytes) ? path : std::string();
    });
}
