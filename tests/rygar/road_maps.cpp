// Prints each course file's road map as hal::rygar::MakeRoadMap makes it: name, mesh hash, triangles, then "why" or its runs.
//   road_maps FILE...   (unpacked crs/ files; tests/rygar/run.sh, tests/rygar/check_roads.py)
#include "hal/rygar/road_map.h"
#include "hal/rygar/road_data.h"
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
int main(int argc, char** argv)
{
    using namespace hal::rygar;
    for (int a = 1; a < argc; a++)
    {
        std::ifstream f(argv[a], std::ios::binary);
        const std::vector<char> d((std::istreambuf_iterator<char>(f)), {});
        const std::string_view all(d.data(), d.size());
        const size_t at = all.find("RNW4");
        if (at == all.npos)
            continue;
        const uint8_t* p = reinterpret_cast<const uint8_t*>(d.data()) + at;
        const auto u16 = [&](int o) { uint16_t v; memcpy(&v, p + o, 2); return int(v); };
        const auto u32 = [&](int o) { uint32_t v; memcpy(&v, p + o, 4); return v; };
        std::vector<float> vertices(size_t(u16(0x46)) * 4), boxes(24); // (aligned copies)
        memcpy(vertices.data(), p + u32(0x74), vertices.size() * 4);
        memcpy(boxes.data(), p + u32(0x60) - 96, 96);
        const RoadMesh m{ p + u32(0x60), u16(0x3C), vertices.data(), u16(0x46), p + u32(0x78), u16(0x48), boxes.data() };
        const RoadMap r = MakeRoadMap(m);
        const char* name = strrchr(argv[a], '/');
        const uint32_t hash = RoadMeshHash(m.triangles, m.triangleCount);
        printf("%s %08x %d ", name ? name + 1 : argv[a], hash, m.triangleCount);
        for (const DrawnRoad& w : kDrawnRoads)
            if (w.mesh == hash && w.triangles == m.triangleCount)
                printf("drawn=%s ", w.layout);
        if (r.legal.empty())
            printf("none: %s\n", r.why.c_str());
        else
        {
            for (int i = 0; i < m.triangleCount; i++)
                if (r.legal[i] && (!i || !r.legal[i - 1]))
                {
                    int e = i;
                    while (e + 1 < m.triangleCount && r.legal[e + 1])
                        e++;
                    printf("%d-%d,", i, e);
                }
            puts("");
        }
    }
}
