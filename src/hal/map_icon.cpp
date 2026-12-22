#include "hal/map_icon.h"

#include <cmath>
#include <cstdint>
#include <utility>

#include "hal/mod_car4.h"
#include "host/log.h"

namespace
{
mods::Model IconModel(const MapModel& from)
{
    mods::Model g;
    constexpr uint32_t side = kMapModelSide;
    mods::Image i{ side, side, mods::Bytes(size_t(side) * side * 4, 255) };
    for (uint32_t y = 0; y < side; y++) // a column a colour, dark (a corner that gets little light) to light
        for (uint32_t x = 0; x < side; x++)
            for (int k = 0; k < 3; k++)
                i.rgba[(size_t(y) * side + x) * 4 + k] = uint8_t(std::lround(from.colours[x * from.colourCount / side][k] * (0.42 + 0.58 * y / (side - 1))));
    g.images.push_back(std::move(i));
    mods::Material m;
    m.name = "icon", m.image = 0;
    g.materials.push_back(m);
    mods::Mesh mesh;
    for (unsigned n = 0; n < from.vertexCount; n++)
    {
        const float* v = from.vertices[n];
        mesh.vertices.push_back({ { v[0], v[1], v[2] }, { v[3], v[4], v[5] }, { v[6], v[7] } });
    }
    mesh.indices.assign(from.triangles, from.triangles + from.numberCount);
    g.meshes.push_back(std::move(mesh));
    return g;
}
}

void hal::AddMapIcon(std::vector<script::Picture>& map, MapIcon& icon)
{
    mods::Bytes home;
    for (const script::Picture& p : map)
        if (p.name == "image/gtmode/map/home.mdl")
            home = p.data;
    icon.on = false;
    if (home.empty())
        return;
    const float* w = icon.model.shadow;
    const mods::Bytes made = mods::MakeIcon(home, IconModel(icon.model), { w[0], w[1], w[2], w[3] });
    if (icon.on = !made.empty(); icon.on)
        script::Put(map, { icon.path, made });
    Log("the map's %s, %zu bytes", icon.path, made.size());
}

std::string hal::MapFace(const MapIcon& icon, const MapLook& ours, const MapLook& theirs)
{
    const MapLook& l = icon.on ? ours : theirs;
    return script::Node("ModelFace", script::Box("bg", l.box, "model_set_path string {\"" + (icon.on ? std::string(icon.path) : l.path) + "\"}\nmodel_rotate vector3 {15 " + std::to_string(l.turn) +
        " 0}\nview_angle digit {7.3}\nfar digit {50}\ncamera_trans [3] {\ndigit {0}\ndigit {7.2}\ndigit {14}\n}\ncamera_rotate [3] {\ndigit {-25}\ndigit {0}\ndigit {0}\n}\n"
        "l0_pos [4] {\ndigit {0}\ndigit {0.629198}\ndigit {0.777245}\ndigit {0}\n}\nl0_amb RGBA {" + l.ambient + " 255}\nl0_dif RGBA {" + l.diffuse + " 255}\nl0_spe RGBA {" + l.specular + " 255}\n"));
}
