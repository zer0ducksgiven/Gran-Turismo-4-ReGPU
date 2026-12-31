#pragma once
// What mod cars are made from (docs/MODS.md): binary glTF models and pictures, read into plain arrays, and the two
// things GT4's formats need done to them: fewer triangles, and pictures with a palette.

#include <array>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace mods
{
using Bytes = std::vector<uint8_t>;

struct Image
{
    uint32_t w = 0, h = 0;
    Bytes rgba; // w * h * 4, alpha 0..255
    Bytes file; // as it is in the model's file (PNG or JPEG)
    bool empty() const { return rgba.empty(); }
};
// PNG or JPEG bytes; empty when they are neither
Image ReadImage(const uint8_t* data, size_t size);
Image Resize(const Image& from, uint32_t w, uint32_t h);

struct Vertex
{
    float p[3], n[3], uv[2];
};

struct Material
{
    std::string name;
    float color[4] = { 1, 1, 1, 1 }; // sRGB, as a picture's
    int image = -1;                  // Model::images
    enum Alpha { Opaque, Mask, Blend } alpha = Opaque;
    bool doubleSided = false;
};

struct Mesh // the triangles of one material at one level of detail
{
    int material = 0, level = 0;
    int mover = -1; // Model::movers
    std::vector<Vertex> vertices;
    std::vector<uint32_t> indices;
    std::vector<float> weight; // by triangle: how much its shape matters (Seen); empty: all 1
};

struct Mover // a hinged part (a pop-up headlamp): shut as it is in the file, turned by the car's lights
{
    std::string name;
    float hinge[3] = {}, axis[3] = { 1, 0, 0 }, degrees = 0; // a place on the hinge, its way, how far it opens
};

struct Model
{
    std::vector<Image> images;
    std::vector<Material> materials;
    std::vector<Mesh> meshes;
    std::vector<Mover> movers;
    int levels = 1;
};
// A .glb; false with why in error. A node named "<slot>.<option>" with "part:" before it is one of several parts that
// can be fitted there: fitted has the option of a slot, else it is "standard". A node an animation named "popup" turns
// becomes a Mover.
bool ReadGlb(const Bytes& file, Model& out, std::string& error, const std::vector<std::pair<std::string, std::string>>& fitted = {});

// How much each triangle of a car can be seen, into Mesh::weight: 1 from outside, less through the glass, kFromSeats from the seats
// alone, 0 not at all. clear: the see-through materials, by material
constexpr float kFromSeats = 0.1f;
void Seen(std::vector<Mesh>& meshes, const std::vector<char>& clear);
// Edges collapsed over all the meshes, the least visible first, until no more than target triangles are left. Open borders and
// the edges two materials share stay put, the pieces of a picture stay apart, and what nobody sees (weight 0) goes first
void Simplify(std::vector<Mesh>& meshes, size_t target);
void Simplify(Mesh& mesh, size_t target);
// Triangles as strips of vertex numbers
std::vector<std::vector<uint32_t>> Strips(const Mesh& mesh);

struct Paletted
{
    uint32_t w = 0, h = 0;
    Bytes pixels;                                // a byte each
    std::vector<std::array<uint8_t, 4>> palette; // RGBA, alpha 0..255
};
Paletted Quantise(const Image& image, uint32_t colours);
}
