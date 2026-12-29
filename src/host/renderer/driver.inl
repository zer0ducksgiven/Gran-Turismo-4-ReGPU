// The drivers' figures, smoother (gt4.ini driver_smooth): GT4 draws a driver's arms and hands as small pieces of two sets
// of vertices it mixes each picture (SH_PRE_MIX), a few dozen corners each, and legs and body as plain pieces in the same
// pictures, made new each picture. Here each
// such piece is made again, mixed as GT4 would, every triangle cut into kDriverCuts x kDriverCuts and bent along its corners'
// normals (curved "PN" triangles), and drawn in its place with GT4's own matrix and light: the figure moves as before,
// only rounder. The new meshes lie at the end of the dashboard's room in the mesh buffer (kDriverAt), sent every picture.
constexpr uint32_t kDriverBytes = 4u << 20;
constexpr uint32_t kDriverAt = kDashAt + dash::kBytes - kDriverBytes;
constexpr int kDriverCuts = 4;
constexpr float kDriverReach = 15.0f; // (further off a whole head is some 20 lines of a 1080p picture high: as GT4 has it)
static_assert(kDriverAt + kDriverBytes == native::kMeshRing + livery::kBytes + dash::kBytes); // (UploadMeshes sends g_driverBytes there)

static void SmoothDrivers(hal::GsFrame& f)
{
    if (!Cockpits())
        return;
    dash::TakeFigure(g_driverBytes); // (a closed car's driver's arms, cockpit_arms.inl; GT4's own go after them)
    if (!GetSettings().driverSmooth)
        return;
    PullMeshes(); // (the legs are new each picture: in g_meshMirror now)
    if (!g_meshMirror)
        return;
    struct Corner { float p[3], t[3], n[3], w; };
    std::vector<Corner> c;
    const auto pictureOf = [&](const hal::GsPrim& p) { return p.tex >= 0 && size_t(p.tex) < f.textures.size() && f.textures[size_t(p.tex)] ? f.textures[size_t(p.tex)]->hash : 0ull; };
    // (the figures' pictures: the arms' (two sets mixed), so their legs and bodies, whole shapes of plain points, go with them)
    static std::vector<uint64_t> figure;
    // (and the drivers' own pictures, as GT4 has them: faces, gloves, jackets, trousers, boots, belts)
    figure.assign({ 0x3d8f8789f81dde22ull, 0x5809f274c877cc65ull, 0xfece25f5c4f0899cull, 0x032a11bd26d3051eull, 0x20073912d38cbfd1ull, 0x8c24043f364cde63ull,
                    0xd4eb028261b609c1ull, 0x92517047da659280ull, 0xe6951613f5468ed2ull, 0x528e5946dbd51bb5ull, 0x48f91eeb75e010d5ull });
    static std::vector<uint32_t> plain; // (the pieces it may be: few of a picture's thousands)
    plain.clear();
    for (size_t n = 0; n < f.prims.size(); n++)
        if (const hal::GsPrim& p = f.prims[n]; p.type == native::kPrimShape && p.shapeIndex < f.shapes.size())
            if (const native::ShapeDraw& sd = f.shapes[p.shapeIndex]; sd.pad != kOursMark && (sd.pre == 4 || sd.pre == 0))
                plain.push_back(uint32_t(n));
    for (const uint32_t n : plain)
        if (const hal::GsPrim& p = f.prims[n]; f.shapes[p.shapeIndex].pre == 4)
            if (const uint64_t h = pictureOf(p); h && std::find(figure.begin(), figure.end(), h) == figure.end())
                figure.push_back(h);
    // (each mesh made once: GT4 draws some again over themselves, a leather's shine, in another picture)
    struct Made { uint32_t mesh, index, indices; uint16_t verts; };
    static std::unordered_map<uint32_t, Made> made;
    made.clear();
    for (int pass = 0; pass < 2; pass++)
    for (const uint32_t which : plain)
    {
        hal::GsPrim& p = f.prims[which];
        native::ShapeDraw& sd = f.shapes[p.shapeIndex];
        if (pass == 1)
        {
            if (const auto it = made.find(sd.mesh); it != made.end() && sd.pad != kOursMark && sd.pre == 0)
                sd.pad = kOursMark, sd.mesh = it->second.mesh, sd.index = it->second.index, sd.indices = it->second.indices, sd.verts = it->second.verts;
            continue;
        }
        if (sd.pad == kOursMark || (sd.pre != 4 && sd.pre != 0) || sd.verts == 0 || sd.verts > 127 || sd.indices < 3 || sd.light == 0)
            continue;
        if (sd.k[3][3] > kDriverReach) // (its middle's w: metres from the camera)
            continue;
        if (sd.pre == 0 && std::find(figure.begin(), figure.end(), pictureOf(p)) == figure.end())
            continue;
        const uint32_t tris = sd.indices / 3, points = tris * (kDriverCuts + 1) * (kDriverCuts + 2) / 2;
        const size_t need = size_t(points) * native::kVertexBytes + size_t(tris) * kDriverCuts * kDriverCuts * 3 * 2 + 16;
        if (g_driverBytes.size() + need > kDriverBytes)
            break;
        // (GT4's two sets mixed, as gs.hlsl's vsn does)
        c.resize(sd.verts);
        const float m = sd.pre == 4 ? sd.mix : 0.0f;
        for (uint32_t v = 0; v < sd.verts; v++)
        {
            float a[10], b[10];
            memcpy(a, g_meshMirror + sd.mesh + v * native::kVertexBytes, 40);
            memcpy(b, g_meshMirror + sd.mesh + ((sd.pre == 4 ? sd.verts : 0) + v) * native::kVertexBytes, 40);
            float q[10];
            for (int i = 0; i < 10; i++)
                q[i] = a[i] * (1.0f - m) + b[i] * m;
            Corner& k = c[v];
            memcpy(k.p, q, 12), memcpy(k.t, q + 3, 12), memcpy(k.n, q + 6, 12), k.w = q[9];
            const float l = std::sqrt(k.n[0] * k.n[0] + k.n[1] * k.n[1] + k.n[2] * k.n[2]);
            for (int i = 0; i < 3; i++)
                k.n[i] = l > 1e-6f ? k.n[i] / l : 0.0f;
        }
        // (where corners meet at one place with different normals, as at a seam of the picture: one normal for the shape,
        // so the pieces' edges stay together; each keeps its own for the light)
        std::vector<std::array<float, 3>> bend(sd.verts);
        for (uint32_t v = 0; v < sd.verts; v++)
        {
            float s[3] = {};
            for (uint32_t u = 0; u < sd.verts; u++)
                if (std::fabs(c[u].p[0] - c[v].p[0]) + std::fabs(c[u].p[1] - c[v].p[1]) + std::fabs(c[u].p[2] - c[v].p[2]) < 1e-5f)
                    for (int i = 0; i < 3; i++)
                        s[i] += c[u].n[i];
            const float l = std::sqrt(s[0] * s[0] + s[1] * s[1] + s[2] * s[2]);
            for (int i = 0; i < 3; i++)
                bend[v][i] = l > 1e-6f ? s[i] / l : c[v].n[i];
        }
        const uint16_t* ix = reinterpret_cast<const uint16_t*>(g_meshMirror) + sd.index;
        const size_t start = g_driverBytes.size();
        std::vector<float> verts;
        std::vector<uint16_t> list;
        verts.reserve(size_t(points) * 10);
        for (uint32_t t = 0; t < tris; t++)
        {
            const uint16_t i0 = ix[t * 3], i1 = ix[t * 3 + 1], i2 = ix[t * 3 + 2];
            if (i0 == i1 || i1 == i2 || i0 == i2 || i0 >= sd.verts || i1 >= sd.verts || i2 >= sd.verts)
                continue;
            const Corner* k[3] = { &c[i0], &c[i1], &c[i2] };
            const float* N[3] = { bend[i0].data(), bend[i1].data(), bend[i2].data() };
            float e[3][3]; // (two edges' cross: none, no triangle)
            for (int i = 0; i < 3; i++)
                e[0][i] = k[1]->p[i] - k[0]->p[i], e[1][i] = k[2]->p[i] - k[0]->p[i];
            e[2][0] = e[0][1] * e[1][2] - e[0][2] * e[1][1], e[2][1] = e[0][2] * e[1][0] - e[0][0] * e[1][2], e[2][2] = e[0][0] * e[1][1] - e[0][1] * e[1][0];
            if (e[2][0] * e[2][0] + e[2][1] * e[2][1] + e[2][2] * e[2][2] < 1e-14f)
                continue;
            // the cubic triangle's control points (Vlachos et al.): b210 = (2 P0 + P1 - w01 N0) / 3, ..., b111 from the middle
            float b[10][3];
            const auto edge = [&](int a, int z, float* out) {
                const float w = (k[z]->p[0] - k[a]->p[0]) * N[a][0] + (k[z]->p[1] - k[a]->p[1]) * N[a][1] + (k[z]->p[2] - k[a]->p[2]) * N[a][2];
                for (int i = 0; i < 3; i++)
                    out[i] = (2.0f * k[a]->p[i] + k[z]->p[i] - w * N[a][i]) / 3.0f;
            };
            for (int i = 0; i < 3; i++)
                b[0][i] = k[0]->p[i], b[1][i] = k[1]->p[i], b[2][i] = k[2]->p[i];
            edge(0, 1, b[3]), edge(1, 0, b[4]), edge(1, 2, b[5]), edge(2, 1, b[6]), edge(2, 0, b[7]), edge(0, 2, b[8]);
            for (int i = 0; i < 3; i++)
            {
                const float E = (b[3][i] + b[4][i] + b[5][i] + b[6][i] + b[7][i] + b[8][i]) / 6.0f, V = (b[0][i] + b[1][i] + b[2][i]) / 3.0f;
                b[9][i] = E + (E - V) / 2.0f;
            }
            const uint16_t first = uint16_t(verts.size() / 10);
            for (int r = 0; r <= kDriverCuts; r++)
                for (int s = 0; s <= kDriverCuts - r; s++)
                {
                    const float v = float(r) / kDriverCuts, w = float(s) / kDriverCuts, u = 1.0f - v - w; // (u: corner 0's, v: 1's, w: 2's)
                    float q[10];
                    for (int i = 0; i < 3; i++)
                        q[i] = b[0][i] * u * u * u + b[1][i] * v * v * v + b[2][i] * w * w * w + 3.0f * (b[3][i] * u * u * v + b[4][i] * u * v * v + b[5][i] * v * v * w +
                               b[6][i] * v * w * w + b[7][i] * w * w * u + b[8][i] * w * u * u) + 6.0f * b[9][i] * u * v * w;
                    for (int i = 0; i < 3; i++)
                        q[3 + i] = k[0]->t[i] * u + k[1]->t[i] * v + k[2]->t[i] * w;
                    float n[3], l = 0;
                    for (int i = 0; i < 3; i++)
                        n[i] = k[0]->n[i] * u + k[1]->n[i] * v + k[2]->n[i] * w, l += n[i] * n[i];
                    l = l > 1e-12f ? 1.0f / std::sqrt(l) : 0.0f;
                    for (int i = 0; i < 3; i++)
                        q[6 + i] = n[i] * l;
                    q[9] = k[0]->w * u + k[1]->w * v + k[2]->w * w;
                    verts.insert(verts.end(), q, q + 10);
                }
            // (rows from corner 0 towards corner 1; each row's points along towards corner 2; GT4's turn of the corners kept)
            const auto at = [&](int r, int s) { return uint16_t(first + r * (kDriverCuts + 1) - r * (r - 1) / 2 + s); };
            for (int r = 0; r < kDriverCuts; r++)
                for (int s = 0; s < kDriverCuts - r; s++)
                {
                    list.insert(list.end(), { at(r, s), at(r + 1, s), at(r, s + 1) });
                    if (s + 1 < kDriverCuts - r)
                        list.insert(list.end(), { at(r + 1, s), at(r + 1, s + 1), at(r, s + 1) });
                }
        }
        if (list.empty() || verts.size() / 10 > 65535)
            continue;
        g_driverBytes.resize(start + verts.size() * 4);
        memcpy(g_driverBytes.data() + start, verts.data(), verts.size() * 4);
        while (g_driverBytes.size() & 15)
            g_driverBytes.push_back(0);
        const size_t indexAt = g_driverBytes.size();
        g_driverBytes.resize(indexAt + list.size() * 2);
        memcpy(g_driverBytes.data() + indexAt, list.data(), list.size() * 2);
        while (g_driverBytes.size() & 15)
            g_driverBytes.push_back(0);
        const Made m2{ kDriverAt + uint32_t(start), (kDriverAt + uint32_t(indexAt)) / 2, uint32_t(list.size()), uint16_t(std::min<size_t>(verts.size() / 10, 65535)) };
        if (sd.pre == 0)
            made[sd.mesh] = m2;
        sd.pre = 0, sd.mix = 0, sd.pad = kOursMark;
        sd.mesh = m2.mesh, sd.index = m2.index, sd.indices = m2.indices, sd.verts = m2.verts;
    }
}
