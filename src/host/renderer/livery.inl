// Included before native_geometry.inl's BakeShape: the cars' bodies found, the livery on them, the cockpit view's car.
constexpr uint32_t kDashAt = native::kMeshRing + uint32_t(livery::kBytes); // where the cockpit dashboard's meshes are in the mesh buffer (dash.inl)
constexpr uint8_t kOursMark = 1; // ShapeDraw::pad: one of those, not GT4's
constexpr uint8_t kBackMark = 2; // the inner side of a piece of the car's (CockpitPicture); 1 more: of one with the car turned half round, 4 more: its picture has much cut out
static bool Gt4Shape(const hal::GsFrame& f, const hal::GsPrim& p) { return p.type == native::kPrimShape && f.shapes[p.shapeIndex].pad == 0; }
// Those of a picture, by GsFrame::prims' index, for the passes that look only at them: each going through all of a picture's
// primitives (3 MB with 24 cars) cost 0.2 to 0.3 ms on an FX-8350. Good until a primitive is added or moved.
static std::vector<uint32_t> g_shapesAt;
static void ListShapes(const hal::GsFrame& f)
{
    g_shapesAt.clear();
    for (size_t k = 0; k < f.prims.size(); k++)
        if (Gt4Shape(f, f.prims[k]))
            g_shapesAt.push_back(uint32_t(k));
}
// The livery (livery.h): which of the picture's shapes are a car body's paint, and that body's box. A car's body is a
// run of shapes with one matrix, lit, with GT4's reflection layer among them, car-shaped; its wheels and the course
// have matrices of their own. A body gets the livery made for its size (one car model). GT4_LIVERY_CAR=n: only the
// n-th body of a picture (0: the first drawn).
std::vector<uint8_t> g_liveryClass; // by GsFrame::shapes' index: what the shape is (LiveryClass)
// The player's headlights' light in the colour painted on them (livery::HeadlightTint): the flare sprites (by prim) and GT4's
// lamp glows (tint shapes, by GsFrame::shapes' index) at the front of the player's car, and the colour
std::unordered_map<uint32_t, std::array<float, 3>> g_beamSprites, g_beamShapes;
// A car body's shape's texture, for the livery: its mean colour and how busy it is (the mean change from a texel to the
// next, in RGB summed): kept by the texture's hash. Untextured: none (busy 0, colour -1).
// And the same of its solid part alone (texels that are not see-through, nor black), and how much of it that is; and of the
// bright of those alone (vivid: a pillar on a sheet of dark glass).
struct TexLook { float rgb[3] = { -1, -1, -1 }; float busy = 0; uint64_t hash = 0; float solidRgb[3] = {}, solidBusy = 0, solid = 0, black = 0, vividRgb[3] = {}, vividBusy = 0, vivid = 0; };
static TexLook LiveryTexLook(const hal::GsFrame& f, const hal::GsPrim& p)
{
    if (!((p.prim >> 4) & 1) || p.tex < 0 || size_t(p.tex) >= f.textures.size() || !f.textures[size_t(p.tex)])
        return {};
    const hal::GsTexture& tx = *f.textures[size_t(p.tex)];
    static std::unordered_map<uint64_t, TexLook> seen;
    if (const auto it = seen.find(tx.hash); it != seen.end())
        return it->second;
    const size_t n = tx.pixels.size();
    const uint32_t w = tx.w, h = std::min<uint32_t>(tx.h, w ? uint32_t(n / w) : 0);
    double sum[3] = {}, busy = 0, count = 0, pairs = 0, solidSum[3] = {}, solidBusy = 0, solid = 0, solidPairs = 0, black = 0, vividSum[3] = {}, vivid = 0, vividBusy = 0, vividPairs = 0;
    const auto opaque = [&](uint32_t x, uint32_t y) { // (alpha: 128 is solid, as the GS has it)
        const uint32_t px = tx.pixels[size_t(y) * w + x];
        return (px >> 24) >= 126;
    };
    const auto bright = [](const float* c) { return std::max({ c[0], c[1], c[2] }) > 0.08f; };
    const auto strong = [](const float* c) { return std::max({ c[0], c[1], c[2] }) > 0.25f; };
    const auto rgb = [&](uint32_t x, uint32_t y, float* o) {
        const uint32_t px = tx.pixels[size_t(y) * w + x];
        o[0] = float(px & 255) / 255.0f, o[1] = float((px >> 8) & 255) / 255.0f, o[2] = float((px >> 16) & 255) / 255.0f;
    };
    for (uint32_t y = 0; y < h; y++)
        for (uint32_t x = 0; x < w; x++)
        {
            float c[3], r[3], d[3];
            rgb(x, y, c);
            for (int k = 0; k < 3; k++)
                sum[k] += c[k];
            count++;
            const bool on = opaque(x, y) && bright(c);
            if (on)
            {
                solid++;
                for (int k = 0; k < 3; k++)
                    solidSum[k] += c[k];
                if (x + 1 < w && opaque(x + 1, y))
                    if (rgb(x + 1, y, r); bright(r))
                    {
                        const double change = std::fabs(r[0] - c[0]) + std::fabs(r[1] - c[1]) + std::fabs(r[2] - c[2]);
                        solidBusy += change, solidPairs++;
                        if (strong(c) && strong(r))
                            vividBusy += change, vividPairs++;
                    }
                if (strong(c))
                {
                    vivid++;
                    for (int k = 0; k < 3; k++)
                        vividSum[k] += c[k];
                }
            }
            else if (opaque(x, y))
                black++;
            if (x + 1 < w)
                rgb(x + 1, y, r), busy += std::fabs(r[0] - c[0]) + std::fabs(r[1] - c[1]) + std::fabs(r[2] - c[2]), pairs++;
            if (y + 1 < h)
                rgb(x, y + 1, d), busy += std::fabs(d[0] - c[0]) + std::fabs(d[1] - c[1]) + std::fabs(d[2] - c[2]), pairs++;
        }
    TexLook look;
    look.hash = tx.hash;
    if (count)
        for (int k = 0; k < 3; k++)
            look.rgb[k] = float(sum[k] / count);
    look.busy = pairs ? float(busy / pairs) : 0.0f;
    if (solid)
        for (int k = 0; k < 3; k++)
            look.solidRgb[k] = float(solidSum[k] / solid), look.vividRgb[k] = vivid ? float(vividSum[k] / vivid) : 0.0f;
    look.vivid = count ? float(vivid / count) : 0.0f, look.vividBusy = vividPairs ? float(vividBusy / vividPairs) : 0.0f;
    look.solidBusy = solidPairs ? float(solidBusy / solidPairs) : 0.0f, look.solid = count ? float(solid / count) : 0.0f, look.black = count ? float(black / count) : 0.0f;
    if (static const char* dump = getenv("GT4_LIVERY_DUMP"); dump && count) // (tests: each car texture's picture, named by its numbers)
    {
        char name[512];
        snprintf(name, sizeof name, "%s\\b%03d_c%03d-%03d-%03d_%ux%u_%016llx.pam", dump, int(look.busy * 1000), int(look.rgb[0] * 255), int(look.rgb[1] * 255),
                 int(look.rgb[2] * 255), tx.w, h, (unsigned long long)tx.hash);
        if (FILE* o = fopen(name, "wb"))
        {
            fprintf(o, "P7\nWIDTH %u\nHEIGHT %u\nDEPTH 4\nMAXVAL 255\nTUPLTYPE RGB_ALPHA\nENDHDR\n", w, h); // (alpha: 128 is full)
            for (size_t i = 0; i < size_t(w) * h; i++)
                for (int k = 0; k < 4; k++)
                    fputc(int((tx.pixels[i] >> (8 * k)) & 255), o);
            fclose(o);
        }
    }
    if (seen.size() > 8192)
        seen.clear();
    return seen[tx.hash] = look;
}
// What a car body's shape is, for the livery: 0 paint, 1 lights and trim, 2 glass, 3 GT4's reflection layer (here: the
// last two; LiveryBodies tells the paint from the rest)
static uint8_t LiveryClass(const hal::GsFrame&, const hal::GsPrim& p, const native::ShapeDraw& sd)
{
    return sd.light == 6 || sd.light == 9 ? 3 : (p.prim >> 6) & 1 ? 2 : 1;
}
std::vector<float> g_liveryPaint;   // by GsFrame::shapes' index: its paint's brightness, 0: the body's (g_liveryBoxes')
// a model-space point of a shape's vertex n
static void ShapePoint(const native::ShapeDraw& sd, uint32_t n, float q[3])
{
    const uint8_t* at = g_meshMirror + sd.mesh + n * native::kVertexBytes;
    if (sd.pre >= 1 && sd.pre <= 3)
    {
        int32_t iq[3];
        memcpy(iq, at, 12);
        q[0] = float(iq[0]), q[1] = float(iq[1]), q[2] = float(iq[2]);
    }
    else
        memcpy(q, at, 12);
}
// Knows a shape's points again: the mesh's place, and its first and last point should another mesh be put there
static uint64_t ShapeKey(const native::ShapeDraw& sd)
{
    uint64_t key = 14695981039346656037ull;
    const auto mix = [&](uint64_t v) { key = (key ^ v) * 1099511628211ull, key ^= key >> 29; };
    mix(uint64_t(sd.mesh) << 32 | uint32_t(sd.index));
    mix(uint64_t(sd.indices) << 32 | uint32_t(sd.verts) << 16 | uint32_t(sd.light) << 8 | uint32_t(sd.pre & 15));
    if (sd.verts)
        for (const uint32_t n : { 0u, std::min<uint32_t>(sd.verts, 128) - 1 })
        {
            uint64_t at[2] = {};
            memcpy(at, g_meshMirror + sd.mesh + n * native::kVertexBytes, 12);
            mix(at[0]), mix(at[1]);
        }
    return key;
}
static const std::array<float, 6>& ShapeBounds(const native::ShapeDraw& sd)
{
    static std::unordered_map<uint64_t, std::array<float, 6>> each;
    if (each.size() > 50000)
        each.clear();
    const auto [at, fresh] = each.try_emplace(ShapeKey(sd), std::array<float, 6>{ 1e30f, 1e30f, 1e30f, -1e30f, -1e30f, -1e30f });
    std::array<float, 6>& box = at->second;
    for (uint32_t n = 0; fresh && n < sd.verts && n < 128; n++)
    {
        float q[3];
        ShapePoint(sd, n, q);
        for (size_t c = 0; c < 3; c++)
            box[c] = std::min(box[c], q[c]), box[3 + c] = std::max(box[3 + c], q[c]);
    }
    return box;
}
// The livery editor's click: where on the body (its run of prims, box lo..hi) the picture's point (u, v: 0..1) lands
// (classes: the kinds of shape it may land on, bit LiveryClass)
static uint8_t LiveryClass(const hal::GsFrame& f, const hal::GsPrim& p, const native::ShapeDraw& sd);
static void LiveryPick(const hal::GsFrame& f, const std::vector<size_t>& run, const float lo[3], const float hi[3], float u, float v, unsigned classes)
{
    float bestW = 1e30f, hit[3] = {}, nrm[3] = {};
    for (const size_t k : run)
    {
        const hal::GsPrim& p = f.prims[k];
        const native::ShapeDraw& sd = f.shapes[p.shapeIndex];
        const uint8_t kind = p.shapeIndex < g_liveryClass.size() ? g_liveryClass[p.shapeIndex] : LiveryClass(f, p, sd); // (as LiveryBodies sorted them)
        if (!((classes | (classes & 5u ? 1u << 5 : 0u) | (classes & 1u ? 3u << 6 : 0u)) >> kind & 1u)) // (5: paint and glass in one; 6, 7: paint too)
            continue;
        const float sx = float((p.scissor >> 16) & 0x7FF) + 1.0f, sy = float((p.scissor >> 48) & 0x7FF) + 1.0f;
        const float mx = u * sx, my = v * sy;
        const float ox = float(int32_t(p.xyoffset & 0xFFFF)) / 16.0f, oy = float(int32_t((p.xyoffset >> 32) & 0xFFFF)) / 16.0f;
        const uint32_t nv = std::min<uint32_t>(sd.verts, 128);
        float sp[128][3], mq[128][3];
        for (uint32_t n = 0; n < nv; n++)
        {
            ShapePoint(sd, n, mq[n]);
            const float* q = mq[n];
            const auto row = [&](int c) { return sd.k[0][c] * q[0] + sd.k[1][c] * q[1] + sd.k[2][c] * q[2] + sd.k[3][c]; };
            const float w = row(3);
            sp[n][2] = w;
            if (w > 0.01f)
                sp[n][0] = row(0) / w * sd.k[4][0] + sd.k[5][0] - ox, sp[n][1] = row(1) / w * sd.k[4][1] + sd.k[5][1] - oy;
        }
        const uint16_t* ix = reinterpret_cast<const uint16_t*>(g_meshMirror) + sd.index;
        for (uint32_t n = 0; n + 2 < sd.indices; n += 3)
        {
            const uint16_t a = ix[n], b = ix[n + 1], c = ix[n + 2];
            if (a >= nv || b >= nv || c >= nv || sp[a][2] <= 0.01f || sp[b][2] <= 0.01f || sp[c][2] <= 0.01f)
                continue;
            const float d = (sp[b][1] - sp[c][1]) * (sp[a][0] - sp[c][0]) + (sp[c][0] - sp[b][0]) * (sp[a][1] - sp[c][1]);
            if (std::fabs(d) < 1e-6f)
                continue;
            const float l0 = ((sp[b][1] - sp[c][1]) * (mx - sp[c][0]) + (sp[c][0] - sp[b][0]) * (my - sp[c][1])) / d;
            const float l1 = ((sp[c][1] - sp[a][1]) * (mx - sp[c][0]) + (sp[a][0] - sp[c][0]) * (my - sp[c][1])) / d, l2 = 1.0f - l0 - l1;
            if (l0 < 0 || l1 < 0 || l2 < 0)
                continue;
            const float w = l0 * sp[a][2] + l1 * sp[b][2] + l2 * sp[c][2];
            if (w >= bestW)
                continue;
            bestW = w;
            for (int i = 0; i < 3; i++)
                hit[i] = l0 * mq[a][i] + l1 * mq[b][i] + l2 * mq[c][i];
            const float e1[3] = { mq[b][0] - mq[a][0], mq[b][1] - mq[a][1], mq[b][2] - mq[a][2] }, e2[3] = { mq[c][0] - mq[a][0], mq[c][1] - mq[a][1], mq[c][2] - mq[a][2] };
            nrm[0] = e1[1] * e2[2] - e1[2] * e2[1], nrm[1] = e1[2] * e2[0] - e1[0] * e2[2], nrm[2] = e1[0] * e2[1] - e1[1] * e2[0];
        }
    }
    if (bestW >= 1e30f)
        return;
    // in the shader's terms (livery.h): x 1 on the right, y up, z 1 at the front (GT4's cars face -z, their left at +x)
    float b[3];
    for (int i = 0; i < 3; i++)
        b[i] = (hit[i] - (lo[i] + hi[i]) * 0.5f) / std::max((hi[i] - lo[i]) * 0.5f, 1.0f);
    b[0] = -b[0], b[2] = -b[2];
    const float ax = std::fabs(nrm[0]), ay = std::fabs(nrm[1]), az = std::fabs(nrm[2]);
    if (ax >= ay && ax >= az)
        livery::EditorPicked(b[0] > 0 ? 1 : 0, b[2], b[1]);
    else if (ay >= az)
        livery::EditorPicked(2, b[0], b[2]);
    else
        livery::EditorPicked(b[2] > 0 ? 3 : 4, b[0], b[1]);
}
// a 4x4 matrix's inverse (rows as k's: a point is [x y z 1] times it); false when it has none
static bool Invert4(const float (*m)[4], double out[4][4])
{
    double a[4][8];
    for (int r = 0; r < 4; r++)
        for (int c = 0; c < 8; c++)
            a[r][c] = c < 4 ? double(m[r][c]) : (c - 4 == r ? 1.0 : 0.0);
    for (int c = 0; c < 4; c++)
    {
        int piv = c;
        for (int r = c + 1; r < 4; r++)
            if (std::fabs(a[r][c]) > std::fabs(a[piv][c]))
                piv = r;
        if (std::fabs(a[piv][c]) < 1e-30)
            return false;
        std::swap(a[c], a[piv]);
        const double d = a[c][c];
        for (int k = 0; k < 8; k++)
            a[c][k] /= d;
        for (int r = 0; r < 4; r++)
            if (r != c)
            {
                const double x = a[r][c];
                for (int k = 0; k < 8; k++)
                    a[r][k] -= x * a[c][k];
            }
    }
    for (int r = 0; r < 4; r++)
        for (int c = 0; c < 4; c++)
            out[r][c] = a[r][c + 4];
    return true;
}
// Which car body is the player's, from where the race's cars are in the world (telemetry, metres). The course's
// shapes are drawn through the camera alone (and a scale): through the inverse of one of the most used of their
// matrices, a body's middle comes out in the course's own units. GT4's courses use 500 to the metre, some pieces
// metres themselves; a few scales are tried. The picture is some steps older than the last places (triple screens the
// most: 3 m at 80 km/h): of the last steps, the one whose cars' places fit all the picture's bodies best is its own, and
// the body at the player's place then is the player's. -1: it is not in the picture (or no race runs). off: each body's
// distance from the player's place, if it is that car (a wet road's reflection of the car is as near as the car)
// (ListShapes first)
static int LiveryPlayerBody(const hal::GsFrame& f, const std::vector<std::pair<size_t, std::array<float, 3>>>& bodies, const std::vector<livery::Places>& places, float& error, std::vector<float>& off, std::vector<int>& who)
{
    error = 1e30f;
    off.assign(bodies.size(), 1e30f), who.assign(bodies.size(), -1); // (who: which of the race's cars each is)
    if (bodies.empty() || places.empty() || !places[0].count)
        return -1;
    std::unordered_map<uint64_t, std::pair<int, size_t>> counts; // (by a hash of the matrix; most shapes have the one before's)
    std::pair<int, size_t>* same = nullptr;
    const float(*last)[4] = nullptr;
    for (const size_t k : g_shapesAt)
        if (f.shapes[f.prims[k].shapeIndex].light == 0)
        {
            const float(*m)[4] = f.shapes[f.prims[k].shapeIndex].k;
            if (!same || memcmp(m, last, 64) != 0)
            {
                uint64_t bits[8], key = 14695981039346656037ull;
                memcpy(bits, m, 64);
                for (const uint64_t v : bits)
                    key = (key ^ v) * 1099511628211ull, key ^= key >> 29;
                same = &counts[key], last = m; // (a map's entries stay where they are)
            }
            if (!same->first++)
                same->second = k;
        }
    std::vector<std::pair<int, size_t>> top;
    for (const auto& [key, c] : counts)
        top.push_back(c);
    std::sort(top.begin(), top.end(), [](auto& a, auto& b) { return a.first > b.first; });
    // (the course matrix and scale are the ones that put the bodies at the cars' places: another matrix or scale could put
    // some one of them at one by chance)
    static float lastScale = 500.0f, lastAge = 1.0f; // (the last picture's: tried first, and the age liked best)
    const int steps = int(places.size()), cars = places[0].count, player = places[0].player;
    float age = 0, fit = 1e30f;
    float kScales[] = { lastScale, 500.0f, 1.0f, 1000.0f, 250.0f, 100.0f };
    std::vector<std::array<double, 3>> found(bodies.size());
    // (past 32 cars the 12 bodies nearest the eye decide which places fit: every body against every car at each age, scale and
    // matrix took milliseconds a picture)
    std::vector<size_t> judge(bodies.size());
    for (size_t b = 0; b < judge.size(); b++)
        judge[b] = b;
    std::vector<double> ahead(bodies.size());
    bool matched = false;
    for (size_t i = 0; i < top.size() && i < 4; i++)
    {
        double inv[4][4];
        if (!Invert4(f.shapes[f.prims[top[i].second].shapeIndex].k, inv))
            continue;
        // (the camera alone, if the course's shapes were drawn through it as the cars are: then each car's matrix through its
        // inverse is a car's place in the world, a turn and a move at one scale, with nothing of a perspective left; through
        // another (the mirror's view, a piece of the course placed on its own) the cars come out in a row)
        bool camera = true;
        for (size_t b = 0; b < bodies.size() && camera; b++)
        {
            const native::ShapeDraw& bs = f.shapes[f.prims[bodies[b].first].shapeIndex];
            double w[4][4];
            for (int r = 0; r < 4; r++)
                for (int c = 0; c < 4; c++)
                    w[r][c] = bs.k[r][0] * inv[0][c] + bs.k[r][1] * inv[1][c] + bs.k[r][2] * inv[2][c] + bs.k[r][3] * inv[3][c];
            if (std::fabs(w[3][3]) < 1e-12)
            {
                camera = false;
                break;
            }
            double lo = 1e300, hi = 0, persp = 0;
            for (int r = 0; r < 3; r++)
            {
                const double n = std::sqrt(w[r][0] * w[r][0] + w[r][1] * w[r][1] + w[r][2] * w[r][2]) / std::fabs(w[3][3]);
                lo = std::min(lo, n), hi = std::max(hi, n), persp = std::max(persp, std::fabs(w[r][3] / w[3][3]));
            }
            // (one scale within 5 %; the perspective over a car's length (4 m at 4096 to the metre) under 1 %)
            camera = lo > 0 && hi / lo < 1.05 && persp * 16384.0 < 0.01;
        }
        if (!camera)
            continue;
        for (size_t b = 0; b < bodies.size(); b++)
        {
            const native::ShapeDraw& bs = f.shapes[f.prims[bodies[b].first].shapeIndex];
            const std::array<float, 3>& mid = bodies[b].second;
            double clip[4], wp[4];
            for (int c = 0; c < 4; c++)
                clip[c] = bs.k[0][c] * mid[0] + bs.k[1][c] * mid[1] + bs.k[2][c] * mid[2] + bs.k[3][c];
            ahead[b] = clip[3] > 0 ? clip[3] : 1e30;
            for (int c = 0; c < 4; c++)
                wp[c] = clip[0] * inv[0][c] + clip[1] * inv[1][c] + clip[2] * inv[2][c] + clip[3] * inv[3][c];
            found[b] = { std::fabs(wp[3]) > 1e-12 ? wp[0] / wp[3] : 1e30, std::fabs(wp[3]) > 1e-12 ? wp[1] / wp[3] : 1e30, std::fabs(wp[3]) > 1e-12 ? wp[2] / wp[3] : 1e30 };
        }
        if (cars > 32 && bodies.size() > 12)
        {
            judge.resize(bodies.size());
            for (size_t b = 0; b < judge.size(); b++)
                judge[b] = b;
            std::partial_sort(judge.begin(), judge.begin() + 12, judge.end(), [&](size_t a, size_t b) { return ahead[a] != ahead[b] ? ahead[a] < ahead[b] : a < b; });
            judge.resize(12);
        }
        // (the most used matrix and the usual scale first; the bodies' mean distance from the nearest car, across the ground,
        // 2 m at most each (a car may be missing, a reflection is a little below))
        for (const float s : kScales)
        {
            for (int k = 0; k < steps * 4 - 3; k++) // (quarter steps: the uncapped pictures are between two)
            {
                const int at = std::min(k / 4, steps - 1), next = std::min(at + 1, steps - 1);
                const float t = float(k % 4) * 0.25f;
                double sum = 0;
                const float late = 0.06f * std::fabs(float(k) * 0.25f - lastAge);
                const double enough = (double(fit) - late) * double(judge.size()); // (no better than the best so far from here on)
                for (size_t n = 0; n < judge.size() && sum <= enough; n++)
                {
                    const size_t b = judge[n];
                    double near2 = 4.0;
                    for (int c = 0; c < cars; c++)
                    {
                        const float* p = places[size_t(at)].at[c];
                        const float* q = places[size_t(next)].at[c];
                        const double dx = found[b][0] / s - (p[0] + (q[0] - p[0]) * t), dy = found[b][1] / s - (p[1] + (q[1] - p[1]) * t), dz = found[b][2] / s - (p[2] + (q[2] - p[2]) * t);
                        if (std::fabs(dy) < 2.5)
                            near2 = std::min(near2, dx * dx + dz * dz);
                    }
                    sum += std::sqrt(near2);
                }
                // (a rival behind comes by where the player was: the age about the last picture's, all else alike)
                if (sum > enough)
                    continue;
                const float score = float(sum / double(judge.size())) + late;
                if (score < fit)
                    fit = score, age = float(k) * 0.25f, error = float(sum / double(judge.size()));
            }
            if (error < 1.0f)
            {
                matched = true, lastScale = s, lastAge += (std::clamp(age, 0.0f, 12.0f) - lastAge) * 0.2f;
                for (auto& p : found)
                    p[0] /= s, p[1] /= s, p[2] /= s;
                break;
            }
            fit = error = 1e30f;
        }
        if (matched)
            break;
    }
    if (!matched)
        return -1;
    const int at = std::min(int(age), steps - 1), next = std::min(at + 1, steps - 1);
    const float t = age - std::floor(age);
    int best = -1;
    for (size_t b = 0; b < bodies.size(); b++)
    {
        float nearest = 1.5f;
        int which = -1;
        for (int c = 0; c < cars; c++)
        {
            float d[3];
            for (int k = 0; k < 3; k++)
                d[k] = float(found[b][size_t(k)]) - (places[size_t(at)].at[c][k] + (places[size_t(next)].at[c][k] - places[size_t(at)].at[c][k]) * t);
            if (const float e = std::hypot(d[0], d[2]); std::fabs(d[1]) < 2.5f && e < nearest)
                nearest = e, which = c;
        }
        who[b] = which;
        if (which == player)
        {
            off[b] = nearest;
            if (best < 0 || nearest < off[size_t(best)])
                best = int(b);
        }
    }
    error = best >= 0 ? off[size_t(best)] : 1e30f;
    if (static const bool log = getenv("GT4_LIVERY_LOG") != nullptr; log)
        if (static ULONGLONG told = 0; GetTickCount64() - told > 2000)
            told = GetTickCount64(), Log("livery place: %zu bodies, %d cars, %.2f steps old (%.2f), fit %.2f m, scale %.0f", bodies.size(), cars, double(age), double(lastAge), double(fit), double(lastScale));
    return best;
}
// The car the eye is inside of (its shapes: g_insideRun, gs_renderer.cpp)
float g_backMirrors[4] = { 1e9f, 0, 0, 0 }; // dash::DoorMirrorsAt, for the inner sides (kBackMark)
float g_insideEye[3] = {}; // the eye in its car's space, metres
float g_insideUnit = 4096; // that car's model's units to the metre
static bool EyeOf(const native::ShapeDraw& s, double eye[3]) // (in the shape's space: where its clip x, y and w are all 0)
{
    double a[3], b[3], d[3];
    for (int i = 0; i < 3; i++)
        a[i] = s.k[i][0], b[i] = s.k[i][1], d[i] = s.k[i][3];
    const auto cross = [](const double* u, const double* v, double* o) { o[0] = u[1] * v[2] - u[2] * v[1], o[1] = u[2] * v[0] - u[0] * v[2], o[2] = u[0] * v[1] - u[1] * v[0]; };
    double bd[3], da[3], ab[3];
    cross(b, d, bd), cross(d, a, da), cross(a, b, ab);
    const double det = a[0] * bd[0] + a[1] * bd[1] + a[2] * bd[2];
    if (det == 0)
        return false;
    for (int i = 0; i < 3; i++)
        eye[i] = -(s.k[3][0] * bd[i] + s.k[3][1] * da[i] + s.k[3][3] * ab[i]) / det;
    return true;
}
// The eye is further than this from the shape's middle, in the shape's units, for sure (the middle's w is at most that far times the
// w column's length): most of a picture's pieces are, and need no EyeOf
static bool EyeFar(const native::ShapeDraw& s, float units)
{
    return s.k[3][3] * s.k[3][3] > units * units * 1.01f * (s.k[0][3] * s.k[0][3] + s.k[1][3] * s.k[1][3] + s.k[2][3] * s.k[2][3]);
}
const hal::GsFrame* g_insideFor = nullptr; // the frame InsideCar has just looked at (CockpitDash)
struct InsideTrim { size_t prim; std::vector<std::pair<uint32_t, uint32_t>> runs; }; // (its first index and how many, each)
uint32_t g_insideLever = UINT32_MAX; // the shape of the car's gear lever that the 3D dashboard's own takes its movement from
uint32_t g_insideWheel = UINT32_MAX; // and of its steering wheel
std::vector<InsideTrim> g_insideTrim; // pieces of which only these triangles are drawn (CockpitDash does it)
size_t g_insideAny = SIZE_MAX;   // one of the car's pieces not turned half round, whatever it is (CockpitPicture's last way out)
size_t g_insideCabin = SIZE_MAX; // the first of the car's pieces that its 3D dashboard replaces (dash::Hides)
float g_insideBright = 0.6f; // how light it is outside: 0 .. 1
float g_insideLight = -1; // how light it is outside: 1 a sunny day; below 0: the cabin stays black, as GT4 has it
float g_insideLining[3] = {}; // the cabin's lining, lit (dash::Lining); 0: none
static uint8_t InsideOf(uint32_t shape) { return shape < g_insideSkip.size() ? g_insideSkip[shape] : 0; }
// How far straight ahead of a point of the car's space (metres, its front at -z) the car the eye is in has a surface; 0: none
static float AheadOf(const hal::GsFrame& f, const std::vector<uint8_t>& turned, float x, float y, float z)
{
    float best = 0;
    const uint16_t* all = reinterpret_cast<const uint16_t*>(g_meshMirror);
    for (const size_t k : g_insideRun)
    {
        const native::ShapeDraw& sd = f.shapes[f.prims[k].shapeIndex];
        const uint32_t nv = std::min<uint32_t>(sd.verts, 128);
        const float way = (turned[k] ? -1.0f : 1.0f) / g_insideUnit;
        float q[128][3];
        for (uint32_t n = 0; n < nv; n++)
            ShapePoint(sd, n, q[n]), q[n][0] = q[n][0] * way - x, q[n][1] = q[n][1] / g_insideUnit - y, q[n][2] = z - q[n][2] * way;
        for (uint32_t t = 0; t + 2 < sd.indices; t += 3)
        {
            const uint16_t* ix = all + sd.index + t;
            if (ix[0] >= nv || ix[1] >= nv || ix[2] >= nv)
                continue;
            const float *a = q[ix[0]], *b = q[ix[1]], *c = q[ix[2]];
            const float l0 = b[0] * c[1] - b[1] * c[0], l1 = c[0] * a[1] - c[1] * a[0], l2 = a[0] * b[1] - a[1] * b[0], sum = l0 + l1 + l2;
            if (std::fabs(sum) < 1e-7f || l0 * sum < 0 || l1 * sum < 0 || l2 * sum < 0)
                continue;
            const float d = (l0 * a[2] + l1 * b[2] + l2 * c[2]) / sum;
            if (d > 0.05f && (best == 0 || d < best))
                best = d;
        }
    }
    return best;
}
// Where the windscreen is, for the cockpit's seat on triple screens (hal/cockpit_seat.h; once a car): from the driver's
// eye the first surface ahead is its glass, and lower down it goes on in a straight line to its foot at the dashboard
static void FindWindscreen(const hal::GsFrame& f, const std::vector<uint8_t>& turned)
{
    float moved[3];
    if (f.view == 0 || f.view == 2 || !SeatWantsWindscreen(moved)) // (the middle screen's picture has it)
        return;
    const float x = g_insideEye[0] - moved[0], y = g_insideEye[1] - moved[1], z = g_insideEye[2] + moved[2];
    float level = 0, foot = 0;
    for (int side = -1; side <= 1; side++)
    {
        const float at = x + float(side) * 0.12f, d0 = AheadOf(f, turned, at, y, z), d1 = AheadOf(f, turned, at, y - 0.02f, z), d2 = AheadOf(f, turned, at, y - 0.04f, z);
        // (glass: no steeper back than about 20 degrees off level, and straight)
        if (!(d0 > 0.15f && d0 < 1.5f && d1 >= d0 - 0.005f && d1 < d0 + 0.06f && std::fabs(d2 - 2 * d1 + d0) < 0.01f))
            continue;
        float last = d2, step = (d2 - d0) / 2;
        for (int down = 3; down <= 15; down++)
        {
            const float d = AheadOf(f, turned, at, y - 0.02f * float(down), z);
            if (d == 0 || std::fabs(d - last - step) > 0.015f)
                break;
            step = step * 0.7f + (d - last) * 0.3f, last = d;
        }
        if (side == 0 || level == 0)
            level = d0;
        foot = std::max(foot, last);
    }
    SeatWindscreen(level, foot);
}
// What a shape with a matrix of its own is in the space of the car the eye is in (metres): where its 0 is, and where its
// own ways go (of any length)
static bool PlaceIn(const native::ShapeDraw& car, float unit, const native::ShapeDraw& shape, double at[3], double (*ways)[3] = nullptr);
static bool PlaceInCar(const hal::GsFrame& f, uint32_t shape, double at[3], double (*ways)[3] = nullptr)
{
    return PlaceIn(f.shapes[f.prims[g_insideRun[0]].shapeIndex], g_insideUnit, f.shapes[shape], at, ways);
}
// (the same of any car, by a piece of its body)
static bool PlaceIn(const native::ShapeDraw& car, float unit, const native::ShapeDraw& shape, double at[3], double (*ways)[3])
{
    const auto &m = car.k, &q = shape.k;
    double r[3][3]; // the car's space to the picture's x, y and w
    const int lane[3] = { 0, 1, 3 };
    for (int c = 0; c < 3; c++)
        for (int i = 0; i < 3; i++)
            r[c][i] = double(m[i][lane[c]]) * unit;
    const double det = r[0][0] * (r[1][1] * r[2][2] - r[1][2] * r[2][1]) - r[0][1] * (r[1][0] * r[2][2] - r[1][2] * r[2][0]) + r[0][2] * (r[1][0] * r[2][1] - r[1][1] * r[2][0]);
    if (det == 0)
        return false;
    const auto back = [&](const double b[3], double to[3]) {
        for (int i = 0; i < 3; i++)
        {
            const int j = (i + 1) % 3, n = (i + 2) % 3;
            to[i] = (b[0] * (r[1][j] * r[2][n] - r[1][n] * r[2][j]) + b[1] * (r[2][j] * r[0][n] - r[2][n] * r[0][j]) + b[2] * (r[0][j] * r[1][n] - r[0][n] * r[1][j])) / det;
        }
    };
    double b[3];
    for (int c = 0; c < 3; c++)
        b[c] = double(q[3][lane[c]]) - m[3][lane[c]];
    back(b, at);
    for (int w = 0; ways && w < 3; w++)
    {
        for (int c = 0; c < 3; c++)
            b[c] = q[w][lane[c]];
        back(b, ways[w]);
    }
    return true;
}
// Which triangles of a piece are among those a cabin hides, by where their corners are (Cabin::hiddenTri; tools/hidetri.py makes the
// numbers); empty: none. And the spikes a lit lamp has, from its glass in through the whole car: triangles that share a tip, its base
// far off. Looked at once a piece.
// The numbers are of the corners in the body's own units, but the tool took some cars' units for another's (a Daihatsu Mira's, 4295 to
// the metre, for 5705): of what the corners are then, from metres with four decimals, as it had them, they are looked up too.
static const std::vector<uint8_t>& LampPiece(const std::shared_ptr<const cabin::Cabin>& c, const std::vector<uint32_t>& list, const native::ShapeDraw& sd, uint64_t texture)
{
    static const std::vector<uint8_t> none;
    static std::unordered_map<uint64_t, std::vector<uint8_t>> known;
    if (sd.pre < 1 || sd.pre > 3 || !g_meshMirror || !sd.verts || uint64_t(sd.mesh) + uint64_t(sd.verts) * native::kVertexBytes > native::kMeshRing || (uint64_t(sd.index) + sd.indices) * 2 > native::kMeshRing)
        return none;
    if (known.size() > 20000)
        known.clear();
    const auto mix = [](uint64_t h, uint64_t v) { return (h ^ v) * 0x100000001B3ull; };
    uint64_t key = mix(mix(mix(0xCBF29CE484222325ull, texture), uint64_t(sd.indices) << 32 | sd.verts), std::hash<std::string>{}(c->name) * 2 + (&list == &c->hiddenTri) + list.size() * 1024); // (its size: a racing interior has more than the street one)
    const uint8_t* mesh = g_meshMirror + sd.mesh;
    // (dents move its points, but not up or down: by their heights it is known for what it was before)
    static std::unordered_map<uint64_t, uint64_t> whole_; // by heights -> the key it had undented
    uint64_t heights = key;
    for (const uint32_t v : { 0u, uint32_t(sd.verts) / 2, uint32_t(sd.verts) - 1 })
    {
        uint32_t q[3];
        memcpy(q, mesh + v * native::kVertexBytes, 12);
        heights = mix(heights, q[1]);
        for (const uint32_t x : q)
            key = mix(key, x);
    }
    if (whole_.size() > 20000)
        whole_.clear();
    if (!dash::Dented())
        whole_[heights] = key;
    else if (const auto was = whole_.find(heights); was != whole_.end() && known.contains(was->second))
        key = was->second;
    const auto [it, fresh] = known.try_emplace(key);
    if (!fresh)
        return it->second;
    std::vector<uint8_t> gone(sd.indices / 3);
    bool any = false;
    const uint16_t* ix = reinterpret_cast<const uint16_t*>(g_meshMirror) + sd.index;
    static constexpr double kUnits[] = { 4294.967, 4538.83, 5461.17, 5705.03 };
    double unit = 1 / std::max(std::sqrt(double(sd.k[0][3]) * sd.k[0][3] + double(sd.k[1][3]) * sd.k[1][3] + double(sd.k[2][3]) * sd.k[2][3]), 1e-9);
    for (const double u : kUnits)
        if (std::fabs(unit / u - 1) < 0.001)
            unit = u;
    static const bool rescale = !getenv("GT4_INSIDE_RESCALE") || atoi(getenv("GT4_INSIDE_RESCALE")); // (tests: 0 takes the numbers as they are)
    const auto whole = [&](uint32_t n) { return std::max({ ix[n * 3], ix[n * 3 + 1], ix[n * 3 + 2] }) < sd.verts; }; // (a few pieces' last triangles name points they have not)
    for (uint32_t n = 0; n < sd.indices / 3; n++)
    {
        if (!whole(n))
            continue;
        const auto listed = [&](double as) { // (as: in these units; 0: its own)
            uint32_t best = ~0u;
            for (const int way : { 1, -1 }) // (some pieces are drawn with the car turned half round)
            {
                std::array<std::array<int32_t, 3>, 3> p;
                for (size_t v = 0; v < 3; v++)
                {
                    memcpy(p[v].data(), mesh + ix[n * 3 + v] * native::kVertexBytes, 12);
                    for (int32_t& x : p[v])
                        if (as > 0)
                            x = int32_t(std::nearbyint(std::nearbyint(x / unit * 1e4) / 1e4 * as));
                    p[v][0] *= way, p[v][2] *= way;
                }
                std::sort(p.begin(), p.end());
                uint32_t h = 2166136261u;
                for (const auto& a : p)
                    for (const int32_t x : a)
                        h = (h ^ uint32_t(x)) * 16777619u;
                best = std::min(best, h);
            }
            return std::binary_search(list.begin(), list.end(), best);
        };
        bool there = !list.empty() && listed(0);
        for (const double u : kUnits)
            there = there || (rescale && !list.empty() && u != unit && listed(u));
        gone[n] = there, any |= there;
    }
    // (a spike: four triangles or more with one tip, their other corners 0.8 m or more away from it and near each other)
    std::vector<std::pair<std::array<int32_t, 3>, uint32_t>> tips;
    for (uint32_t n = 0; n < sd.indices / 3; n++)
    {
        if (!whole(n))
            continue;
        std::array<std::array<int32_t, 3>, 3> p;
        for (size_t v = 0; v < 3; v++)
            memcpy(p[v].data(), mesh + ix[n * 3 + v] * native::kVertexBytes, 12);
        const auto far_ = [&](size_t a, size_t b) { return std::sqrt(std::pow(float(p[a][0] - p[b][0]), 2.0f) + std::pow(float(p[a][1] - p[b][1]), 2.0f) + std::pow(float(p[a][2] - p[b][2]), 2.0f)) / livery::kUnitsPerMetre; };
        for (size_t v = 0; v < 3; v++)
            if (const size_t a = (v + 1) % 3, b = (v + 2) % 3; far_(v, a) > 0.8f && far_(v, b) > 0.8f && far_(a, b) < 0.25f)
                tips.push_back({ p[v], n });
    }
    std::sort(tips.begin(), tips.end());
    for (size_t a = 0, b; a < tips.size(); a = b)
    {
        for (b = a + 1; b < tips.size() && tips[b].first == tips[a].first;)
            b++;
        for (size_t q = a; q < b && b - a >= 4; q++)
            gone[tips[q].second] = 1, any = true;
    }
    if (any)
        it->second = std::move(gone);
    return it->second;
}
// Which pictures of the car's pieces stand for which of the cabin's list, where most of the list's are not there (g_insideRun's; false:
// they are, or none does). A picture of the list goes to the one whose pieces have the most triangles in pieces like its own
static std::unordered_map<uint64_t, uint64_t> g_listedAs;
static uint64_t ListedAs(uint64_t picture)
{
    const auto at = g_listedAs.find(picture);
    return at == g_listedAs.end() ? 0 : at->second;
}
template<class PictureOf> static bool GuessPictures(const cabin::Cabin& c, const hal::GsFrame& f, const std::vector<uint8_t>& turned, const PictureOf& pictureOf)
{
    static uint64_t of = 0;
    uint64_t key = std::hash<std::string>{}(c.name);
    for (const size_t k : g_insideRun)
        key = (key ^ pictureOf(f.prims[k]) ^ f.shapes[f.prims[k].shapeIndex].indices) * 0x100000001B3ull;
    if (key == of)
        return !g_listedAs.empty();
    of = key, g_listedAs.clear();
    std::unordered_set<uint64_t> here, listed;
    for (const size_t k : g_insideRun)
        here.insert(pictureOf(f.prims[k]));
    for (const auto& h : c.hidden)
        listed.insert(h.texture);
    std::map<std::pair<uint64_t, uint64_t>, uint32_t> like; // (the piece's picture and the list's: how many triangles)
    uint32_t exact = 0, any = 0;
    for (const size_t k : g_insideRun)
    {
        const native::ShapeDraw& sd = f.shapes[f.prims[k].shapeIndex];
        const uint64_t t = pictureOf(f.prims[k]);
        float q[3];
        ShapePoint(sd, 0, q);
        const float way = (turned[k] ? -1.0f : 1.0f) / g_insideUnit;
        bool by = false, byCounts = false;
        std::unordered_set<uint64_t> told;
        for (const auto& h : c.hidden)
        {
            if (h.texture == ~0ull || (!h.triangles && !h.points) || (h.triangles && h.triangles != sd.indices / 3) || (h.points && h.points != sd.verts) ||
                (h.placed && std::fabs(q[0] * way - h.at[0]) + std::fabs(q[1] / g_insideUnit - h.at[1]) + std::fabs(q[2] * way - h.at[2]) >= 0.015f))
                continue;
            by |= h.texture == t, byCounts = true;
            if (t && !listed.count(t) && !here.count(h.texture) && told.insert(h.texture).second)
                like[{ t, h.texture }] += sd.indices / 3;
        }
        exact += by, any += byCounts;
    }
    if (exact * 2 >= any)
        return false;
    std::vector<std::pair<std::pair<uint64_t, uint64_t>, uint32_t>> order(like.begin(), like.end());
    std::stable_sort(order.begin(), order.end(), [](const auto& a, const auto& b) { return a.second > b.second; });
    std::unordered_set<uint64_t> taken;
    for (const auto& [pair, n] : order)
        if (!g_listedAs.count(pair.first) && taken.insert(pair.second).second)
            g_listedAs[pair.first] = pair.second;
    Log("inside: a colour %s's list does not know (%u of %u pieces): %zu pictures by their pieces", c.name.c_str(), exact, any, g_listedAs.size());
    return !g_listedAs.empty();
}
// A ghost driving through the player's car, seen from the seat: its bodywork would stand in the cabin, so it is out of the picture
// while the two are in one place. Its body is told by its matrix; what moves by itself (the wheels) by the player's own such
// pieces being where they always are, learnt while there is no ghost about
static void GhostInside(const hal::GsFrame& f)
{
    // (only from the seat: in the chase view the pieces about the eye were a stand of spectators', and the player's own car, near
    // them, was taken for the ghost and left out)
    if (!SeatViewShown() || !SeatGhosts() || g_insideRun.empty())
        return;
    struct Body { double at[3]; size_t n; };
    static std::vector<Body> bodies;
    struct Loose { size_t prim; uint64_t key; double at[3]; };
    static std::vector<Loose> loose;
    struct Own { float at[3]; int seen; }; // (the player's own wheels are always in their places: a piece seen there for a second or so is one)
    static std::unordered_map<uint64_t, std::vector<Own>> ours;
    constexpr int kOwn = 60;
    bodies.clear(), loose.clear();
    const native::ShapeDraw& own = f.shapes[f.prims[g_insideRun[0]].shapeIndex];
    const auto from = [&](const native::ShapeDraw& sd, double at[3]) { return PlaceIn(own, g_insideUnit, sd, at); };
    std::vector<int> of(f.prims.size(), -1);
    size_t next = 0; // (in g_insideRun)
    for (size_t k = 0; k < f.prims.size(); k++)
    {
        while (next < g_insideRun.size() && g_insideRun[next] < k)
            next++;
        if (!Gt4Shape(f, f.prims[k]) || (next < g_insideRun.size() && g_insideRun[next] == k))
            continue;
        const native::ShapeDraw& sd = f.shapes[f.prims[k].shapeIndex];
        double at[3];
        // (the wheels are of kind 0, lit; the sky and the course, of that kind too, are not)
        if (sd.pre > 3 || (sd.pre == 0 && (sd.light < 1 || sd.light > 4)) || !from(sd, at) || std::fabs(at[0]) > 4 || std::fabs(at[1]) > 2 || std::fabs(at[2]) > 8)
            continue;
        auto b = std::find_if(bodies.begin(), bodies.end(), [&](const Body& o) { return std::fabs(o.at[0] - at[0]) + std::fabs(o.at[1] - at[1]) + std::fabs(o.at[2] - at[2]) < 0.03; });
        if (b == bodies.end())
            b = bodies.insert(bodies.end(), Body{ { at[0], at[1], at[2] }, 0 });
        b->n++, of[k] = int(b - bodies.begin());
    }
    const auto keyOf = [&](const native::ShapeDraw& sd) { return uint64_t(sd.indices) << 32 | sd.verts; };
    const auto body = [&](int b) { return bodies[size_t(b)].n >= 24 && std::fabs(bodies[size_t(b)].at[1]) < 0.8; };
    bool ghost = false, near_ = false;
    for (size_t b = 0; b < bodies.size(); b++)
        if (body(int(b)) && std::fabs(bodies[b].at[0]) + std::fabs(bodies[b].at[2]) > 0.03)
            ghost = true, near_ |= std::fabs(bodies[b].at[0]) < 1.75 && std::fabs(bodies[b].at[2]) < 4.4;
    for (size_t k = 0; k < f.prims.size(); k++)
    {
        if (of[k] < 0)
            continue;
        const native::ShapeDraw& sd = f.shapes[f.prims[k].shapeIndex];
        const double* at = bodies[size_t(of[k])].at;
        std::vector<Own>& places = ours[keyOf(sd)];
        const auto here = [&](float within) { return std::find_if(places.begin(), places.end(), [&](const Own& p) { return std::fabs(p.at[0] - at[0]) + std::fabs(p.at[1] - at[1]) + std::fabs(p.at[2] - at[2]) < within; }); };
        const auto known = [&](float within) { return std::any_of(places.begin(), places.end(), [&](const Own& p) { return p.seen >= kOwn && std::fabs(p.at[0] - at[0]) + std::fabs(p.at[1] - at[1]) + std::fabs(p.at[2] - at[2]) < within; }); };
        if (!ghost)
        {
            if (body(of[k]))
                continue;
            if (std::fabs(at[0]) < 1.2 && std::fabs(at[2]) < 3)
            {
                if (const auto p = here(0.05f); p != places.end())
                    p->seen = std::min(p->seen + 1, 100000);
                else if (places.size() < 32)
                    places.push_back({ { float(at[0]), float(at[1]), float(at[2]) }, 1 });
            }
            // (close by, GT4 leaves the ghost's body out itself, but not its wheels)
            if (std::fabs(at[0]) < 3 && std::fabs(at[2]) < 7.5 && !known(0.25f) && std::any_of(places.begin(), places.end(), [&](const Own& p) { return p.seen >= kOwn; }))
                g_insideSkip[f.prims[k].shapeIndex] = 1;
            continue;
        }
        if (!near_)
            continue;
        bool gone = false;
        if (body(of[k]))
            gone = std::fabs(at[0]) + std::fabs(at[2]) > 0.03 && std::fabs(at[0]) < 1.75 && std::fabs(at[2]) < 4.4;
        else if (!known(0.12f))
            for (size_t b = 0; b < bodies.size() && !gone; b++)
                gone = body(int(b)) && std::fabs(bodies[b].at[0] - at[0]) < 1.4 && std::fabs(bodies[b].at[2] - at[2]) < 3.2;
        if (gone)
            g_insideSkip[f.prims[k].shapeIndex] = 1;
    }
    if (ours.size() > 4000)
        ours.clear();
    if (static const bool log = getenv("GT4_INSIDE_LOG") != nullptr; log)
        if (static ULONGLONG told = 0; ghost && GetTickCount64() - told > 200)
        {
            told = GetTickCount64();
            for (size_t b = 0; b < bodies.size(); b++)
                if (body(int(b)))
                    Log("inside: another car %.2f %.2f %.2f from the player's, %zu pieces, near %d", bodies[b].at[0], bodies[b].at[1], bodies[b].at[2], bodies[b].n, near_);
        }
}
bool g_insidePart = false; // the frame closed amid the car: here is the lesser part of its pieces
// Where each picture of a frame begins (g_insideAll is the frame's). A frame can hold two of the race's or more (the renderer
// behind: merged, or closed late): another has begun where the car's pieces go on after drawing into other buffers
static std::vector<size_t> InsidePictures(const hal::GsFrame& f);
std::vector<size_t> g_insideAll; // the car's pieces of every picture the frame holds: the eye is not in quite the same place in each (the head moves)
static std::vector<size_t> InsidePictures(const hal::GsFrame& f)
{
    std::vector<size_t> from{ 0 };
    for (size_t n = 1; n < g_insideAll.size(); n++)
        for (size_t k = g_insideAll[n - 1] + 1; k < g_insideAll[n]; k++)
            if ((f.prims[k].frame ^ f.prims[g_insideAll[n - 1]].frame) & 0x1FF)
            {
                from.push_back(k);
                break;
            }
    return from;
}
void InsideCar(const hal::GsFrame& f)
{
    g_insideAll.clear(), g_insidePart = false;
    g_insideRun.clear(), g_insideAny = SIZE_MAX, g_insideSkip.clear(), g_insideTrim.clear(); // (a picture without the car must not find the last one's)
    if (!g_meshMirror)
        return;
    // (most pieces with the eye at one place of their space; a car's are often drawn a few at a time, and a side
    // screen's picture has only some of them)
    struct Place { double eye[3]; size_t first, n; };
    static std::vector<Place> places;
    places.clear();
    ListShapes(f);
    for (const size_t k : g_shapesAt)
        {
            const native::ShapeDraw& sd = f.shapes[f.prims[k].shapeIndex];
            double eye[3];
            if (sd.pre < 1 || sd.pre > 3 || EyeFar(sd, 4.1f * 4096) || !EyeOf(sd, eye) || !(std::fabs(eye[0]) < 1.2 * 4096 && eye[1] > 0 && eye[1] < 2.5 * 4096 && std::fabs(eye[2]) < 3.0 * 4096))
                continue;
            const auto at = std::find_if(places.begin(), places.end(), [&](const Place& p) { return std::fabs(p.eye[0] - eye[0]) + std::fabs(p.eye[1] - eye[1]) + std::fabs(p.eye[2] - eye[2]) < 0.02 * 4096; });
            if (at != places.end())
                at->n++;
            else if (places.size() < 64)
                places.push_back({ { eye[0], eye[1], eye[2] }, k, 1 });
        }
    static struct { float eye[3], unit; ULONGLONG at; } last{}; // the car as it was last found
    auto most = std::max_element(places.begin(), places.end(), [](const Place& a, const Place& b) { return a.n < b.n; });
    // (another car can be about the eye too, a ghost driving through the player's: the player's is the one with the eye where the
    // seat has it. How far the models' own places are off the seat's is learnt while there is one car alone)
    if (float seat[3]; SeatViewShown() && most != places.end() && most->n >= 4 && SeatEye(seat))
    {
        static float off[3] = {}, of[3] = {};
        const auto near_ = [&](const Place& p, float d[3]) { // (some pieces have the car turned half round)
            const auto& m = f.shapes[f.prims[p.first].shapeIndex].k;
            const double unit = 1 / std::max(std::sqrt(m[0][3] * m[0][3] + m[1][3] * m[1][3] + m[2][3] * m[2][3]), 1e-6f);
            float best = 1e30f;
            for (const double way : { 1.0, -1.0 })
            {
                const float e[3] = { float(p.eye[0] * way / unit) - seat[0], float(p.eye[1] / unit) - seat[1], float(p.eye[2] * way / unit) - seat[2] };
                if (const float at = std::fabs(e[0] - off[0]) + std::fabs(e[1] - off[1]) + std::fabs(e[2] - off[2]); at < best)
                    best = at, std::copy_n(e, 3, d);
            }
            return best;
        };
        if (std::fabs(of[0] - (seat[0] > 0 ? 1.0f : -1.0f)) > 0.5f) // (the other side's seat: another car)
            off[0] = off[1] = off[2] = 0, of[0] = seat[0] > 0 ? 1.0f : -1.0f;
        float d[3] = {}, nearest = 1e30f;
        auto pick = places.end();
        size_t many = 0;
        for (auto p = places.begin(); p != places.end(); ++p)
        {
            if (p->n < 4 || p->n * 5 < most->n)
                continue;
            many++;
            float e[3];
            if (const float at = near_(*p, e); at < nearest - 0.01f || (at < nearest + 0.01f && pick != places.end() && p->n > pick->n))
                nearest = std::min(nearest, at), pick = p, std::copy_n(e, 3, d);
        }
        if (static const bool log = getenv("GT4_INSIDE_LOG") != nullptr; log)
            if (static ULONGLONG told = 0; (pick != most && nearest < 0.6f) || GetTickCount64() - told > 2000)
                told = GetTickCount64(), Log("inside: %zu cars about the eye, the most pieces %zu at %.2f %.2f %.2f, taken %zu at %.2f %.2f %.2f, off the seat's %.3f %.3f %.3f (as a rule %.3f %.3f %.3f)", many, most->n, most->eye[0] / 4096, most->eye[1] / 4096, most->eye[2] / 4096,
                                                      pick->n, pick->eye[0] / 4096, pick->eye[1] / 4096, pick->eye[2] / 4096, d[0], d[1], d[2], off[0], off[1], off[2]);
        if (nearest < 0.6f)
        {
            most = pick;
            if (many == 1 || nearest < 0.03f)
                for (int c = 0; c < 3; c++)
                    off[c] += (d[c] - off[c]) * 0.05f;
        }
    }
    if (most != places.end() && most->n >= (SeatViewShown() ? 4u : 12u))
    {
        g_insideRun.push_back(most->first);
        // (a car's model has a scale of its own, 4096 to the metre or somewhat more: its matrix' w is the distance in metres)
        const auto& m = f.shapes[f.prims[most->first].shapeIndex].k;
        const float w = std::sqrt(m[0][3] * m[0][3] + m[1][3] * m[1][3] + m[2][3] * m[2][3]);
        g_insideUnit = w > 1e-6f ? std::clamp(1 / w, 2000.0f, 9000.0f) : 4096.0f;
        for (int c = 0; c < 3; c++)
            g_insideEye[c] = float(most->eye[c] / g_insideUnit);
        if (dash::LooksTurned(g_insideEye)) // (of one car, the Eclipse GT '06, most pieces are the turned ones)
            g_insideEye[0] = -g_insideEye[0], g_insideEye[2] = -g_insideEye[2];
        last = { { g_insideEye[0], g_insideEye[1], g_insideEye[2] }, g_insideUnit, GetTickCount64() };
    }
    // (a frame closed amid a picture leaves the rest to the next: of the car a piece or three alone, too few to tell a car by.
    // They are known by where the eye was in it just now. GT4's black shell showed for a picture)
    else if (SeatViewShown() && last.unit > 0 && GetTickCount64() - last.at < 300)
    {
        double nearest = 0.35;
        for (const Place& p : places)
        {
            const auto& m = f.shapes[f.prims[p.first].shapeIndex].k;
            const float unit = 1 / std::max(std::sqrt(m[0][3] * m[0][3] + m[1][3] * m[1][3] + m[2][3] * m[2][3]), 1e-6f);
            const double x = p.eye[0] / last.unit, y = p.eye[1] / last.unit - last.eye[1], z = p.eye[2] / last.unit;
            const bool same = std::fabs(x - last.eye[0]) + std::fabs(z - last.eye[2]) < 0.2, turn = std::fabs(x + last.eye[0]) + std::fabs(z + last.eye[2]) < 0.2;
            if (std::fabs(unit / last.unit - 1) > 0.01f || std::fabs(y) > 0.15 || !(same || turn))
                continue;
            const float way = same ? 1.0f : -1.0f;
            // (the nearest: its glass has a place of its own, 11 cm higher in a Silvia, and may come first)
            const double off = std::fabs(x * way - last.eye[0]) + std::fabs(y) + std::fabs(z * way - last.eye[2]);
            if (off >= nearest)
                continue;
            nearest = off, g_insideRun.assign(1, p.first), g_insideUnit = last.unit;
            g_insideEye[0] = float(x) * way, g_insideEye[1] = float(y) + last.eye[1], g_insideEye[2] = float(z) * way;
        }
        if (!g_insideRun.empty()) // (looking up, only a few of a car's pieces can be in the picture, for as long as the driver does)
            last.at = GetTickCount64();
    }
    if (g_insideRun.empty())
        return;
    // (some cars' pieces are drawn between with the car turned half round: the same eye, x and z the other way)
    std::vector<uint8_t> turned(f.prims.size(), 0);
    g_insideRun.clear(), g_insideAny = SIZE_MAX;
    const float reach = (std::fabs(g_insideEye[0]) + std::fabs(g_insideEye[1]) + std::fabs(g_insideEye[2]) + 0.5f) * g_insideUnit;
    for (size_t k = 0; k < f.prims.size(); k++)
        if (Gt4Shape(f, f.prims[k]))
        {
            const native::ShapeDraw& sd = f.shapes[f.prims[k].shapeIndex];
            double eye[3];
            if (sd.pre < 1 || sd.pre > 3 || sd.light == 7 || EyeFar(sd, reach) || !EyeOf(sd, eye))
                continue;
            const double x = eye[0] / g_insideUnit, y = eye[1] / g_insideUnit - g_insideEye[1], z = eye[2] / g_insideUnit;
            const bool same = std::fabs(x - g_insideEye[0]) + std::fabs(z - g_insideEye[2]) < 0.02, turn = std::fabs(x + g_insideEye[0]) + std::fabs(z + g_insideEye[2]) < 0.02;
            if (std::fabs(y) < 0.15 && std::min(std::fabs(x - g_insideEye[0]) + std::fabs(z - g_insideEye[2]), std::fabs(x + g_insideEye[0]) + std::fabs(z + g_insideEye[2])) < 0.2)
                g_insideAll.push_back(k);
            if (std::fabs(y) < 0.02 && (same || turn))
                g_insideRun.push_back(k), turned[k] = !same;
        }
    FindWindscreen(f, turned);
    // Whose eyes these are: a closed car's driver is a flat dark figure about the head, an open one's helmet a model of its
    // own, both placed by themselves (not the car's matrix). What is small and right at the eye is that
    g_insideSkip.assign(f.shapes.size(), 0);
    for (size_t k = 0; k < f.prims.size(); k++)
        if (Gt4Shape(f, f.prims[k]))
        {
            const native::ShapeDraw& sd = f.shapes[f.prims[k].shapeIndex];
            double eye[3];
            const double unit = sd.pre >= 1 && sd.pre <= 3 ? 4096.0 : 1.0;
            // (nor is the co-driver always a picture: from the second race on a black figure with a place of its own, unlit and cut out,
            // its middle the car's or its own)
            const bool figure = sd.pre == 1 && sd.light == 0 && (f.prims[k].test & 0xF) == 0xD && std::find(g_insideAll.begin(), g_insideAll.end(), k) == g_insideAll.end();
            if (EyeFar(sd, float((figure ? 3.0 : 1.4) * unit)) || !EyeOf(sd, eye) || std::fabs(eye[0]) + std::fabs(eye[1]) + std::fabs(eye[2]) > (figure ? 3.0 : 1.2) * unit)
                continue;
            float lo[3] = { 1e30f, 1e30f, 1e30f }, hi[3] = { -1e30f, -1e30f, -1e30f };
            for (uint32_t v = 0; v < sd.verts; v++)
            {
                float q[3];
                ShapePoint(sd, v, q);
                for (int c = 0; c < 3; c++)
                    lo[c] = std::min(lo[c], float(q[c] / unit)), hi[c] = std::max(hi[c], float(q[c] / unit));
            }
            double d2 = 0;
            bool small_ = true;
            for (int c = 0; c < 3; c++)
            {
                const double e = eye[c] / unit, off = std::max({ double(lo[c]) - e, e - double(hi[c]), 0.0 });
                d2 += off * off, small_ = small_ && hi[c] - lo[c] < 1.1f;
            }
            // (that flat figure is a picture turned to the camera, four points in its space; a rally car's co-driver is one too, an
            // arm's length to the side, and a cabin's own place for the eye may be well before the driver's)
            const bool picture = sd.pre == 0 && sd.light == 0 && sd.verts == 4 && std::fabs(eye[0]) + std::fabs(eye[1]) + std::fabs(eye[2]) < 1e-3;
            if (small_ && d2 < (picture ? 1.3 * 1.3 : figure ? 1.0 : 0.30 * 0.30))
                g_insideSkip[f.prims[k].shapeIndex] = 1;
        }
    GhostInside(f);
    static const bool plain = getenv("GT4_INSIDE_PLAIN") != nullptr; // (as GT4 draws it)
    static std::vector<float> lights;
    lights.clear();
    for (const size_t k : g_insideRun)
    {
        const native::ShapeDraw& sd = f.shapes[f.prims[k].shapeIndex];
        if (!plain && (!((f.prims[k].prim >> 6) & 1) || (sd.light != 6 && sd.light != 7 && sd.light != 9 && sd.light != 14 && f.prims[k].tex >= 0))) // (the solid, and frames drawn with their glass)
            g_insideSkip[f.prims[k].shapeIndex] = turned[k] ? 3 : 2, g_insideAny = turned[k] ? g_insideAny : std::min(g_insideAny, k);
        if (sd.light == 4 || sd.light == 3) // (its ambient and first light: 20 and 64 on a sunny day, 10 and 30 under street lamps; a few shapes' ambient is their own glow)
        {
            const auto lum = [&](int row) { return 0.299f * sd.k[row][0] + 0.587f * sd.k[row][1] + 0.114f * sd.k[row][2]; };
            lights.push_back(2.0f * lum(10) + (sd.light == 3 ? 2.0f : 1.0f) * lum(11));
        }
    }
    // (an open car's own steering wheel, where the player's is drawn: it turns by a matrix of its own, or is a piece of the
    // car's about that place)
    if (dash::Replacing())
        for (const hal::GsPrim& p : f.prims)
            if (Gt4Shape(f, p) && InsideOf(p.shapeIndex) != 1)
            {
                const native::ShapeDraw& sd = f.shapes[p.shapeIndex];
                const float metre = std::sqrt(sd.k[0][3] * sd.k[0][3] + sd.k[1][3] * sd.k[1][3] + sd.k[2][3] * sd.k[2][3]);
                float lo[3] = { 1e30f, 1e30f, 1e30f }, hi[3] = { -1e30f, -1e30f, -1e30f };
                for (uint32_t v = 0; v < sd.verts; v++)
                {
                    float s[3];
                    ShapePoint(sd, v, s);
                    for (int c = 0; c < 3; c++)
                        lo[c] = std::min(lo[c], s[c] * metre), hi[c] = std::max(hi[c], s[c] * metre);
                }
                if (std::max({ hi[0] - lo[0], hi[1] - lo[1], hi[2] - lo[2] }) > 0.55f)
                    continue;
                const bool cars = InsideOf(p.shapeIndex) >= 2;
                const float side = InsideOf(p.shapeIndex) == 3 ? -1.0f : 1.0f;
                double at[3];
                float mid[3] = { side * (lo[0] + hi[0]) / 2, (lo[1] + hi[1]) / 2, side * (lo[2] + hi[2]) / 2 };
                if (!cars)
                {
                    if (!PlaceInCar(f, p.shapeIndex, at))
                        continue;
                    for (int c = 0; c < 3; c++)
                        mid[c] = float(at[c]);
                }
                if (dash::Replaced(mid))
                    g_insideSkip[p.shapeIndex] = 1;
            }
    // (what the car's 3D dashboard stands for)
    g_insideCabin = SIZE_MAX;
    g_insideTrim.clear();
    std::vector<std::pair<uint32_t, uint32_t>> only;
    const auto pictureOf = [&](const hal::GsPrim& p) { return p.tex >= 0 && size_t(p.tex) < f.textures.size() && f.textures[size_t(p.tex)] ? f.textures[size_t(p.tex)]->hash : 0ull; }; // (0: none)
    const auto keep = [&](size_t k, uint32_t all, const auto& gone) { // the runs of a piece's triangles that stay
        InsideTrim t{ k, {} };
        for (uint32_t n = 0; n < all; n++)
            if (!gone(n))
            {
                if (t.runs.empty() || t.runs.back().first + t.runs.back().second != n * 3)
                    t.runs.push_back({ n * 3, 0 });
                t.runs.back().second += 3;
            }
        if (t.runs.empty())
            g_insideSkip[f.prims[k].shapeIndex] = 1;
        else if (t.runs[0].second < all * 3)
            g_insideTrim.push_back(std::move(t));
    };
    bool guessed = false;
    const auto hides = [&](size_t k) {
        const hal::GsPrim& p = f.prims[k];
        const native::ShapeDraw& sd = f.shapes[p.shapeIndex];
        float q[3];
        ShapePoint(sd, 0, q);
        const float way = (turned[k] ? -1.0f : 1.0f) / g_insideUnit;
        q[0] *= way, q[1] /= g_insideUnit, q[2] *= way;
        const uint64_t as = guessed ? ListedAs(pictureOf(p)) : 0;
        return dash::Hides(as ? as : pictureOf(p), sd.indices / 3, sd.verts, q, &only);
    };
    // (in another of the car's colours these pieces can have other pictures, which the cabin's list does not know. The list by
    // triangles tells them; a cabin without one: which picture stands for which of the list, by the pieces' counts)
    if (const auto c = cabin::Now(); c && c->hiddenTri.empty() && dash::CabinThere())
        guessed = GuessPictures(*c, f, turned, pictureOf);
    for (const size_t k : g_insideRun)
        if (const hal::GsPrim& p = f.prims[k]; hides(k))
        {
            g_insideCabin = std::min(g_insideCabin, k);
            if (only.empty())
                g_insideSkip[p.shapeIndex] = 1;
            else
                keep(k, f.shapes[p.shapeIndex].indices / 3, [&](uint32_t n) { return std::any_of(only.begin(), only.end(), [&](const auto& r) { return n >= r.first && n <= r.second; }); });
        }
    // (and their triangles in the pieces GT4 draws while the car's lamps are lit; and in a colour whose pictures the lists do not know
    // at all: a silver Daihatsu Mira kept GT4's whole black shell before the cabin)
    static const bool byShape = !getenv("GT4_INSIDE_BYSHAPE") || atoi(getenv("GT4_INSIDE_BYSHAPE")); // (tests: 0 needs one piece known by its picture)
    const bool unknown = g_insideCabin == SIZE_MAX;
    if (!unknown || (byShape && dash::CabinThere()))
        if (const auto c = cabin::Now())
            for (const size_t k : g_insideRun)
            {
                const uint32_t at = f.prims[k].shapeIndex;
                if (g_insideSkip[at] == 1)
                    continue;
                if (const std::vector<uint8_t>& gone = LampPiece(c, c->hiddenTri, f.shapes[at], pictureOf(f.prims[k])); !gone.empty())
                {
                    if (unknown)
                        g_insideCabin = std::min(g_insideCabin, k);
                    // (some of its triangles may be gone already, a door mirror's: they are known whatever the picture)
                    std::vector<std::pair<uint32_t, uint32_t>> left{ { 0, f.shapes[at].indices } };
                    if (const auto t = std::find_if(g_insideTrim.begin(), g_insideTrim.end(), [&](const InsideTrim& o) { return o.prim == k; }); t != g_insideTrim.end())
                        left = std::move(t->runs), g_insideTrim.erase(t);
                    keep(k, f.shapes[at].indices / 3, [&](uint32_t n) { return gone[n] != 0 || std::none_of(left.begin(), left.end(), [&](const auto& r) { return n * 3 >= r.first && n * 3 < r.first + r.second; }); });
                }
            }
    // (on dirt and snow GT4 puts an open car's roof up: another body, whose dark inside no open car's list knows. What of it is
    // below the eyes goes, the pillars and the roof's lining stay, as do pieces wholly ahead of the windscreen: wipers)
    if (const auto c = cabin::Now(); c && !c->wheelAt.set && dash::CabinThere() && !dash::OwnFigure())
        for (const size_t k : g_insideRun)
        {
            const hal::GsPrim& p = f.prims[k];
            const native::ShapeDraw& sd = f.shapes[p.shapeIndex];
            if (((p.prim >> 6) & 1) || sd.light < 1 || sd.light > 4 || p.tex < 0 || g_insideSkip[p.shapeIndex] == 1)
                continue;
            // (a 206cc's shares its sheet with the tail lamps: the colour is theirs, most of it black)
            if (const auto look = LiveryTexLook(f, p); !(look.black >= 0.5f && look.solid <= 0.45f) && !(look.solid <= 0.25f && std::max({ look.rgb[0], look.rgb[1], look.rgb[2] }) <= 0.1f))
                continue;
            bool ahead = true;
            for (uint32_t v = 0; v < sd.verts && ahead; v++)
            {
                float q[3];
                ShapePoint(sd, v, q);
                ahead = q[2] * (turned[k] ? -1.0f : 1.0f) / g_insideUnit < g_insideEye[2] - 0.8f;
            }
            if (ahead)
                continue;
            std::vector<std::pair<uint32_t, uint32_t>> left{ { 0, sd.indices } };
            if (const auto t = std::find_if(g_insideTrim.begin(), g_insideTrim.end(), [&](const InsideTrim& o) { return o.prim == k; }); t != g_insideTrim.end())
                left = std::move(t->runs), g_insideTrim.erase(t);
            g_insideCabin = std::min(g_insideCabin, k);
            keep(k, sd.indices / 3, [&](uint32_t n) {
                bool below = true;
                for (uint32_t i = 0; i < 3 && below; i++)
                {
                    float q[3];
                    ShapePoint(sd, (reinterpret_cast<const uint16_t*>(g_meshMirror) + sd.index)[n * 3 + i], q);
                    below = q[1] / g_insideUnit < g_insideEye[1] + 0.06f;
                }
                return below || std::none_of(left.begin(), left.end(), [&](const auto& r) { return n * 3 >= r.first && n * 3 < r.first + r.second; });
            });
        }
    if (g_insideCabin != SIZE_MAX) // (and the few that have a matrix of their own: an Impreza's black plates, which it draws once it moves)
        for (const hal::GsPrim& p : f.prims)
            if (double at[3]; Gt4Shape(f, p) && InsideOf(p.shapeIndex) == 0 && f.shapes[p.shapeIndex].verts <= 64 && (!pictureOf(p) || (pictureOf(p) != dash::Wheel() && pictureOf(p) != dash::Lever())) && dash::Hides(pictureOf(p), f.shapes[p.shapeIndex].indices / 3, f.shapes[p.shapeIndex].verts, nullptr, &only) && only.empty() &&
                PlaceInCar(f, p.shapeIndex, at) && std::fabs(at[0]) < 1 && std::fabs(at[1]) < 1 && std::fabs(at[2]) < 1)
                g_insideSkip[p.shapeIndex] = 1;
    // (and its gear lever and steering wheel, which move by matrices of their own: the 3D dashboard's move by them)
    const auto moving = [&](uint64_t texture, double side0, double side1, double along, uint32_t& shape) {
        shape = UINT32_MAX;
        if (!texture)
            return;
        double foot[3] = {};
        for (const hal::GsPrim& p : f.prims)
            if (double at[3]; Gt4Shape(f, p) && InsideOf(p.shapeIndex) == 0 && p.tex >= 0 && size_t(p.tex) < f.textures.size() && f.textures[size_t(p.tex)] && f.textures[size_t(p.tex)]->hash == texture &&
                PlaceInCar(f, p.shapeIndex, at) && std::fabs(at[0]) >= side0 && std::fabs(at[0]) < side1 && at[1] > 0.2 && at[1] < 1.4 && std::fabs(at[2]) < along) // (a Model T's wheel is over a metre up)
            {
                shape = p.shapeIndex, memcpy(foot, at, sizeof foot);
                break;
            }
        if (shape != UINT32_MAX)
            for (const hal::GsPrim& p : f.prims) // (its shine too)
                if (double at[3]; Gt4Shape(f, p) && InsideOf(p.shapeIndex) == 0 && PlaceInCar(f, p.shapeIndex, at) && std::fabs(at[0] - foot[0]) + std::fabs(at[1] - foot[1]) + std::fabs(at[2] - foot[2]) < 0.003)
                    g_insideSkip[p.shapeIndex] = 1;
    };
    if (static const bool trace = getenv("GT4_INSIDE_LOG") != nullptr; trace) // (what moves by itself in the cabin: a wheel or lever a cabin's .ini may name)
    {
        static std::set<uint64_t> told;
        for (const hal::GsPrim& p : f.prims)
            if (double at[3]; Gt4Shape(f, p) && InsideOf(p.shapeIndex) == 0 && pictureOf(p) && PlaceInCar(f, p.shapeIndex, at) && std::fabs(at[0]) < 0.6 && at[1] > 0.2 && at[1] < 1.4 && std::fabs(at[2]) < 1.3 && told.insert(pictureOf(p)).second)
                Log("inside: moves by itself %016llx at %.3f %.3f %.3f, %u points", (unsigned long long)pictureOf(p), at[0], at[1], at[2], f.shapes[p.shapeIndex].verts);
    }
    moving(dash::Lever(), 0, 0.25, 0.5, g_insideLever);
    moving(dash::Wheel(), 0, 0.6, 1.3, g_insideWheel);
    if (float want[3]; dash::WheelStands(want))
        for (const hal::GsPrim& p : f.prims)
            if (double at[3]; Gt4Shape(f, p) && InsideOf(p.shapeIndex) == 0 && PlaceInCar(f, p.shapeIndex, at) && std::fabs(at[0] - want[0]) + std::fabs(at[1] - want[1]) + std::fabs(at[2] - want[2]) < 0.012)
            {
                g_insideSkip[p.shapeIndex] = 1;
                if (g_insideWheel == UINT32_MAX)
                    g_insideWheel = p.shapeIndex;
            }
    // (and where it is part of the body, in the car's own space: of all GT4's cars one's, the NISMO R34 R-tune's, no cabin's list has.
    // Nothing else of a car lies wholly within the wheel)
    if (float want[3]; dash::WheelStands(want))
        for (const size_t k : g_insideRun)
        {
            const native::ShapeDraw& sd = f.shapes[f.prims[k].shapeIndex];
            if (sd.verts < 8 || sd.indices < 24)
                continue;
            bool within = true;
            for (uint32_t v = 0; v < sd.verts && within; v++)
            {
                float q[3];
                ShapePoint(sd, v, q);
                const float way = (turned[k] ? -1.0f : 1.0f) / g_insideUnit;
                within = std::fabs(q[0] * way - want[0]) < 0.26f && std::fabs(q[1] / g_insideUnit - want[1]) < 0.26f && std::fabs(q[2] * way - want[2]) < 0.14f;
            }
            if (within)
                g_insideSkip[f.prims[k].shapeIndex] = 1;
        }
    // (the driver of ours needs to know where the lever is, and how GT4's own wheel is turned where the dashboard has none)
    if (double at[3]; g_insideLever < f.shapes.size() && PlaceInCar(f, g_insideLever, at))
        dash::LeverIs(at);
    if (float want[3]; dash::WantsWheel(want))
        for (const hal::GsPrim& p : f.prims)
            if (double at[3], w[3][3]; Gt4Shape(f, p) && InsideOf(p.shapeIndex) == 0 && PlaceInCar(f, p.shapeIndex, at, w) && std::fabs(at[0] - want[0]) + std::fabs(at[1] - want[1]) + std::fabs(at[2] - want[2]) < 0.012)
            {
                dash::WheelIs(w[0]);
                break;
            }
    if (g_insideCabin != SIZE_MAX) // and the shine GT4 lays over them: the same triangles once more, blended, at the start or the end of pieces that may have others too
    {
        using Corner = std::array<int, 3>;
        static std::vector<std::array<Corner, 3>> gone;
        gone.clear();
        static std::vector<Corner> at;
        const auto corners = [&](const native::ShapeDraw& sd, size_t k) { // (to half a millimetre)
            const float way = (turned[k] ? -2000.0f : 2000.0f) / g_insideUnit;
            at.resize(sd.verts);
            for (uint32_t v = 0; v < sd.verts; v++)
            {
                float q[3];
                ShapePoint(sd, v, q);
                at[v] = { int(std::lround(q[0] * way)), int(std::lround(q[1] * 2000.0f / g_insideUnit)), int(std::lround(q[2] * way)) };
            }
        };
        const auto triangle = [&](const native::ShapeDraw& sd, uint32_t n) {
            const uint16_t* ix = reinterpret_cast<const uint16_t*>(g_meshMirror) + sd.index + n * 3;
            std::array<Corner, 3> c{};
            for (int v = 0; v < 3; v++)
                if (ix[v] < at.size())
                    c[size_t(v)] = at[ix[v]];
            std::sort(c.begin(), c.end());
            return c;
        };
        for (const size_t k : g_insideRun)
            if (const hal::GsPrim& p = f.prims[k]; hides(k))
            {
                const native::ShapeDraw& sd = f.shapes[p.shapeIndex];
                corners(sd, k);
                for (uint32_t n = 0; n < sd.indices / 3; n++)
                    if (only.empty() || std::any_of(only.begin(), only.end(), [&](const auto& r) { return n >= r.first && n <= r.second; }))
                        gone.push_back(triangle(sd, n));
            }
        std::sort(gone.begin(), gone.end());
        for (const size_t k : g_insideRun)
            if (const hal::GsPrim& p = f.prims[k]; ((p.prim >> 6) & 1) && g_insideSkip[p.shapeIndex] != 1)
            {
                const native::ShapeDraw& sd = f.shapes[p.shapeIndex];
                corners(sd, k);
                if (std::none_of(g_insideTrim.begin(), g_insideTrim.end(), [&](const InsideTrim& t) { return t.prim == k; }))
                    keep(k, sd.indices / 3, [&](uint32_t n) { return std::binary_search(gone.begin(), gone.end(), triangle(sd, n)); });
            }
    }
    // A part of a picture: what of a piece goes may be told by others that are not here (the shine by what it lies on), so it is
    // as it was in the last whole one
    if (f.view < 0 && SeatViewShown() && InsidePictures(f).size() == 1) // (of more, each is looked at by itself)
    {
        static std::unordered_map<uint64_t, std::vector<std::pair<uint32_t, uint32_t>>> kept; // (what stays; one empty run: nothing)
        static size_t whole = 0;
        static int fewer = 0; // (pictures on end with a good deal less of the car: it has changed, then)
        const bool less = g_insideRun.size() * 5 < whole * 4;
        fewer = less ? fewer + 1 : 0;
        const bool edge = g_insideRun.front() <= 8 || f.prims.size() - g_insideRun.back() <= 8;
        const bool cut = edge || (less && fewer < 6);
        const auto keyOf = [&](size_t k) {
            const native::ShapeDraw& sd = f.shapes[f.prims[k].shapeIndex];
            uint32_t q[3];
            memcpy(q, g_meshMirror + sd.mesh, 12);
            uint64_t h = 0xCBF29CE484222325ull;
            for (const uint32_t x : { q[0], q[1], q[2], uint32_t(sd.indices), uint32_t(sd.verts), uint32_t(sd.light), uint32_t((f.prims[k].prim >> 6) & 1) })
                h = (h ^ x) * 0x100000001B3ull;
            return h;
        };
        const auto trimOf = [&](size_t k) { return std::find_if(g_insideTrim.begin(), g_insideTrim.end(), [&](const InsideTrim& t) { return t.prim == k; }); };
        if (!cut)
        {
            whole = g_insideRun.size();
            if (kept.size() > 2000)
                kept.clear();
            for (const size_t k : g_insideRun)
                if (const auto t = trimOf(k); g_insideSkip[f.prims[k].shapeIndex] == 1)
                    kept[keyOf(k)] = { { 0, 0 } };
                else if (t != g_insideTrim.end())
                    kept[keyOf(k)] = t->runs;
                else if (!kept.empty())
                    kept.erase(keyOf(k));
        }
        else
        {
            g_insidePart = edge && g_insideRun.size() * 2 < whole;
            for (const size_t k : g_insideRun)
                if (const auto it = kept.find(keyOf(k)); it != kept.end() && g_insideSkip[f.prims[k].shapeIndex] != 1)
                {
                    if (const auto t = trimOf(k); t != g_insideTrim.end())
                        g_insideTrim.erase(t);
                    if (it->second[0].second == 0)
                        g_insideSkip[f.prims[k].shapeIndex] = 1;
                    else
                        g_insideTrim.push_back({ k, it->second });
                }
        }
    }
    // GT4_HIDE_LOG=1 (tests): a piece of the car seen for the first time, or one that is hidden in one picture and not in the next
    if (static const bool trace = getenv("GT4_HIDE_LOG") != nullptr; trace)
    {
        static std::unordered_map<std::string, std::pair<int, uint64_t>> was; // (skipped or trimmed, its picture)
        static size_t pictures = 0, last = 0;
        pictures++;
        if (last != g_insideRun.size() || pictures == 1)
            Log("hide: picture %zu: %zu pieces of the car, cabin from %zd, unit %.1f", pictures, last = g_insideRun.size(), g_insideCabin == SIZE_MAX ? ptrdiff_t(-1) : ptrdiff_t(g_insideCabin), g_insideUnit);
        for (const size_t k : g_insideRun)
        {
            const hal::GsPrim& p = f.prims[k];
            const native::ShapeDraw& sd = f.shapes[p.shapeIndex];
            float q[3];
            ShapePoint(sd, 0, q);
            char key[96];
            snprintf(key, sizeof key, "%u/%u %.0f %.0f %.0f light %u blend %u", sd.indices / 3, sd.verts, q[0], q[1], q[2], sd.light, (p.prim >> 6) & 1);
            const int now = g_insideSkip[p.shapeIndex] == 1 ? 1 : std::any_of(g_insideTrim.begin(), g_insideTrim.end(), [&](const InsideTrim& t) { return t.prim == k; }) ? 2 : 0;
            const auto [it, fresh] = was.try_emplace(key, now, pictureOf(p));
            if (fresh ? pictures > 60 : it->second.first != now || it->second.second != pictureOf(p))
                Log("hide: picture %zu: piece %zu, %s: %s %d -> %d, texture %016llx -> %016llx", pictures, k, key, fresh ? "new" : "was", it->second.first, now, (unsigned long long)it->second.second, (unsigned long long)pictureOf(p));
            it->second = { now, pictureOf(p) };
        }
    }
    if (SeatLooksBack()) // (the seat and the cabin's back would be all there is to see: as GT4 does it in the bumper view, without the car)
    {
        for (const size_t k : g_insideRun)
            g_insideSkip[f.prims[k].shapeIndex] = 1;
        // (its wheels and what is under it have matrices of their own: the pieces whose middle lies in the car)
        for (const hal::GsPrim& p : f.prims)
            if (double at[3]; Gt4Shape(f, p) && !g_insideSkip[p.shapeIndex] && PlaceInCar(f, p.shapeIndex, at))
            {
                const auto& q = f.shapes[p.shapeIndex].k;
                if (!(std::fabs(at[0]) < 1.1 && at[1] > -0.2 && at[1] < 1.5 && std::fabs(at[2]) < 2.4))
                    continue;
                // (and no larger than such a piece: the sky's middle is here too)
                const native::ShapeDraw& sd = f.shapes[p.shapeIndex];
                const float metre = std::sqrt(q[0][3] * q[0][3] + q[1][3] * q[1][3] + q[2][3] * q[2][3]);
                bool small_ = true;
                for (uint32_t v = 0; v < sd.verts && small_; v++)
                {
                    float s[3];
                    ShapePoint(sd, v, s);
                    small_ = std::max({ std::fabs(s[0]), std::fabs(s[1]), std::fabs(s[2]) }) * metre < 2.6f;
                }
                if (small_)
                    g_insideSkip[p.shapeIndex] = 1;
            }
    }
    if (!lights.empty()) // (the middle one: dark and glowing pieces do not count)
        std::nth_element(lights.begin(), lights.begin() + ptrdiff_t(lights.size() / 2), lights.end());
    float bright = lights.empty() ? 0.6f : std::min(lights[lights.size() / 2] / 100.0f, 1.0f);
    // (a frame closed amid the car has a few of its pieces, maybe the dark ones: the whole cabin was black for a picture. The middle
    // one of the last five pictures, then; tunnels and trees come over more than that)
    if (SeatViewShown() && !g_insideRun.empty())
    {
        static float of[5];
        static size_t n = 0;
        static ULONGLONG at = 0;
        const ULONGLONG now = GetTickCount64();
        if (now - std::exchange(at, now) > 300)
            n = 0;
        if (!lights.empty())
            of[n++ % 5] = bright;
        if (const size_t many = std::min<size_t>(n, 5))
        {
            float in[5];
            std::copy_n(of, many, in), std::sort(in, in + many);
            bright = in[many / 2];
        }
    }
    g_insideBright = bright;
    // (a little with our dashboard, which would float in the dark; else black as GT4 has it: a bare shell is a grey block)
    static const float asked = getenv("GT4_CABIN_LIGHT") ? float(atof(getenv("GT4_CABIN_LIGHT"))) : -1.0f;
    const float cabinLight = asked >= 0 ? asked : dash::Shown() ? 0.2f : 0.0f;
    g_insideLight = cabinLight > 0 ? bright * bright * bright * cabinLight : -1.0f;
    if (static const char* skip = getenv("GT4_INSIDE_SKIP"); skip && !g_insideRun.empty())
    {
        for (const char* c = skip; *c;)
        {
            char* e;
            const size_t a = strtoul(c, &e, 10), b = *e == '-' ? strtoul(e + 1, &e, 10) : a;
            for (size_t n = a; n <= b && n < g_insideRun.size(); n++)
                g_insideSkip[f.prims[g_insideRun[n]].shapeIndex] = 1;
            c = *e ? e + 1 : e;
        }
    }
    // GT4_BODY_DUMP=file (tests): the car's pieces as triangles in its own space (metres), once, 18 s in (GT4_BODY_DUMP_AT)
    static const char* dump = getenv("GT4_BODY_DUMP");
    static const bool tour = getenv("GT4_SEAT_TOUR") != nullptr;
    if (const char* to = tour ? fit::TourDump() : dump && hal::GameSeconds() > (getenv("GT4_BODY_DUMP_AT") ? atof(getenv("GT4_BODY_DUMP_AT")) : 18.0) ? std::exchange(dump, nullptr) : nullptr)
    {
        if (FILE* o = fopen(to, "w"))
        {
            for (const size_t k : g_insideRun)
            {
                const hal::GsPrim& p = f.prims[k];
                const native::ShapeDraw& sd = f.shapes[p.shapeIndex];
                const float way = (turned[k] ? -1.0f : 1.0f) / g_insideUnit;
                const TexLook look = LiveryTexLook(f, p);
                fprintf(o, "s %zu %u %u %u %llx %d %d %016llx %.2f %.2f %.2f %.2f\n", k, sd.light, sd.pre, (p.prim >> 6) & 1, (unsigned long long)p.test, p.tex >= 0 ? f.textures[size_t(p.tex)]->w : 0, p.tex >= 0 ? f.textures[size_t(p.tex)]->h : 0, (unsigned long long)look.hash, look.rgb[0], look.rgb[1], look.rgb[2], look.solid);
                for (uint32_t v = 0; v < sd.verts; v++)
                {
                    float q[3];
                    ShapePoint(sd, v, q);
                    int32_t t[2];
                    memcpy(t, g_meshMirror + sd.mesh + v * native::kVertexBytes + 12, 8);
                    fprintf(o, "v %.4f %.4f %.4f %.4f %.4f\n", q[0] * way, q[1] / g_insideUnit, q[2] * way, t[0] / 4096.0f, t[1] / 4096.0f);
                }
                const uint16_t* ix = reinterpret_cast<const uint16_t*>(g_meshMirror) + sd.index;
                for (uint32_t n = 0; n + 2 < sd.indices; n += 3)
                    fprintf(o, "f %u %u %u\n", ix[n], ix[n + 1], ix[n + 2]);
            }
            fclose(o);
            for (const hal::GsPrim& p : f.prims) // (and what turns or moves by itself in it, the steering wheel: its picture, GT4_LIVERY_DUMP)
                if (double at[3]; Gt4Shape(f, p) && PlaceInCar(f, p.shapeIndex, at) && std::fabs(at[0]) < 0.8 && at[1] > 0.1 && at[1] < 1.3 && std::fabs(at[2]) < 1.2)
                {
                    Log("body dump: own piece at %.2f %.2f %.2f, %u points, picture %016llx", at[0], at[1], at[2], f.shapes[p.shapeIndex].verts, (unsigned long long)LiveryTexLook(f, p).hash);
                    const native::ShapeDraw& o = f.shapes[p.shapeIndex];
                    const float m = std::sqrt(o.k[0][3] * o.k[0][3] + o.k[1][3] * o.k[1][3] + o.k[2][3] * o.k[2][3]);
                    float lo[3] = { 1e30f, 1e30f, 1e30f }, hi[3] = { -1e30f, -1e30f, -1e30f }, q[3];
                    for (uint32_t v = 0; v < o.verts; v++)
                        for (ShapePoint(o, v, q); const int c : { 0, 1, 2 })
                            lo[c] = std::min(lo[c], q[c] * m), hi[c] = std::max(hi[c], q[c] * m);
                    Log("body dump:   its own space %.3f %.3f %.3f .. %.3f %.3f %.3f", lo[0], lo[1], lo[2], hi[0], hi[1], hi[2]);
                }
        }
    }
    static const bool log = getenv("GT4_INSIDE_LOG") != nullptr;
    static ULONGLONG at = 0;
    if (log && !g_insideRun.empty() && GetTickCount64() - at > 4000)
    {
        at = GetTickCount64();
        for (size_t k = 0; k < f.prims.size(); k++)
            if (Gt4Shape(f, f.prims[k]) && std::find(g_insideRun.begin(), g_insideRun.end(), k) == g_insideRun.end())
            {
                const native::ShapeDraw& sd = f.shapes[f.prims[k].shapeIndex];
                double eye[3];
                const double unit = sd.pre >= 1 && sd.pre <= 3 ? 4096.0 : 1.0;
                if (!EyeOf(sd, eye) || std::fabs(eye[0]) + std::fabs(eye[1]) + std::fabs(eye[2]) > 4.0 * unit)
                    continue;
                float lo[3] = { 1e9f, 1e9f, 1e9f }, hi[3] = { -1e9f, -1e9f, -1e9f };
                for (uint32_t v = 0; v < sd.verts && v < 128; v++)
                {
                    float q[3];
                    ShapePoint(sd, v, q);
                    for (int c = 0; c < 3; c++)
                        lo[c] = std::min(lo[c], float(q[c] / unit)), hi[c] = std::max(hi[c], float(q[c] / unit));
                }
                Log("inside: near %zu light %u pre %u cull %u test %llx prim %x verts %u eye %.2f %.2f %.2f box %.2f %.2f %.2f .. %.2f %.2f %.2f tex %ux%u %016llx triangles %u", k, sd.light, sd.pre, sd.cull, (unsigned long long)f.prims[k].test, f.prims[k].prim, sd.verts,
                    eye[0] / unit, eye[1] / unit, eye[2] / unit, lo[0], lo[1], lo[2], hi[0], hi[1], hi[2], f.prims[k].tex >= 0 ? f.textures[size_t(f.prims[k].tex)]->w : 0, f.prims[k].tex >= 0 ? f.textures[size_t(f.prims[k].tex)]->h : 0, (unsigned long long)pictureOf(f.prims[k]), sd.indices / 3);
                // GT4_DRIVER_DUMP=file (tests): these pieces near the eye (the driver, the wheel) as they are: constants, raw vertices, indices,
                // once 15 s in; with GT4_LIVERY_DUMP their textures' pictures too
                if (static const char* dd = getenv("GT4_DRIVER_DUMP"); dd && hal::GameSeconds() > (getenv("GT4_DRIVER_DUMP_AT") ? atof(getenv("GT4_DRIVER_DUMP_AT")) : 15.0))
                {
                    PullMeshes(); // (new this picture: the legs)
                    static FILE* o = fopen(dd, "w");
                    static ULONGLONG round = at; // (one round of this log: one frame's pieces)
                    if (o && round == at)
                    {
                        fprintf(o, "piece %zu pre %u light %u cull %u prim %x mix %.4f tex %016llx %ux%u verts %u indices %u\n", k, sd.pre, sd.light, sd.cull, f.prims[k].prim, sd.mix, (unsigned long long)pictureOf(f.prims[k]),
                                f.prims[k].tex >= 0 ? f.textures[size_t(f.prims[k].tex)]->w : 0, f.prims[k].tex >= 0 ? f.textures[size_t(f.prims[k].tex)]->h : 0, sd.verts, sd.indices);
                        for (int r = 0; r < 7; r++)
                            fprintf(o, "k %g %g %g %g\n", sd.k[r][0], sd.k[r][1], sd.k[r][2], sd.k[r][3]);
                        for (uint32_t v = 0; v < sd.verts * (sd.pre == 4 ? 2u : 1u); v++) // (a mixed piece: its second set after the first)
                        {
                            const uint8_t* at = g_meshMirror + sd.mesh + v * native::kVertexBytes;
                            float fl[10];
                            int32_t in[10];
                            memcpy(fl, at, 40), memcpy(in, at, 40);
                            fprintf(o, "v %g %g %g | %d %d %d | %g %g %g | %d %d %d %d\n", fl[0], fl[1], fl[2], in[0], in[1], in[2], fl[3], fl[4], fl[5], in[6], in[7], in[8], in[9]);
                        }
                        const uint16_t* ix = reinterpret_cast<const uint16_t*>(g_meshMirror) + sd.index;
                        for (uint32_t n = 0; n + 2 < sd.indices; n += 3)
                            fprintf(o, "f %u %u %u\n", ix[n], ix[n + 1], ix[n + 2]);
                        LiveryTexLook(f, f.prims[k]);
                        fflush(o);
                    }
                }
            }
        Log("inside: eye %.3f %.3f %.3f, %zu shapes", double(g_insideEye[0]), double(g_insideEye[1]), double(g_insideEye[2]), g_insideRun.size());
        for (const size_t& k : g_insideRun)
        {
            const hal::GsPrim& p = f.prims[k];
            const native::ShapeDraw& sd = f.shapes[p.shapeIndex];
            float lo[3] = { 1e9f, 1e9f, 1e9f }, hi[3] = { -1e9f, -1e9f, -1e9f };
            for (uint32_t v = 0; v < sd.verts && v < 128; v++)
            {
                float q[3];
                ShapePoint(sd, v, q);
                for (int c = 0; c < 3; c++)
                    lo[c] = std::min(lo[c], q[c] / 4096.0f), hi[c] = std::max(hi[c], q[c] / 4096.0f);
            }
            const TexLook look = LiveryTexLook(f, p);
            Log("inside: shape %zu (%zu) light %u cull %u abe %u test %llx verts %u box %.2f %.2f %.2f .. %.2f %.2f %.2f tex %ux%u %016llx rgb %.2f %.2f %.2f solid %.2f black %.2f tris %u state %u%s", k, size_t(&k - g_insideRun.data()), sd.light, sd.cull, (p.prim >> 6) & 1,
                (unsigned long long)p.test, sd.verts, lo[0], lo[1], lo[2], hi[0], hi[1], hi[2], p.tex >= 0 ? f.textures[size_t(p.tex)]->w : 0, p.tex >= 0 ? f.textures[size_t(p.tex)]->h : 0,
                (unsigned long long)look.hash, look.rgb[0], look.rgb[1], look.rgb[2], look.solid, look.black, sd.indices / 3, uint32_t(g_insideSkip[p.shapeIndex]), std::any_of(g_insideTrim.begin(), g_insideTrim.end(), [&](const InsideTrim& t) { return t.prim == k; }) ? " trimmed" : "");
        }
    }
}
// From the seat the car's pillars and window frames are lit as the inside they are seen from (native_geometry.inl), not as a body
// with scratches or a livery: a shape's constants have room for one of the two, and GT4's black print on them then stayed black
// slivers beside our pillars and door tops. What is lower, the bonnet and the wings, keeps its livery.
static void InsideOverLivery(const hal::GsFrame& f)
{
    static const bool off = getenv("GT4_INSIDE_FIRST") && !atoi(getenv("GT4_INSIDE_FIRST")); // (tests)
    if (off || g_insideSkip.empty())
        return;
    for (const hal::GsPrim& p : f.prims) // (all: pieces in parts are more than g_insideRun knows)
    {
        const uint32_t at = p.shapeIndex;
        if (at >= f.shapes.size() || at >= g_insideSkip.size() || at >= g_liveryBody.size() || g_insideSkip[at] < 2 || g_liveryBody[at] < 0)
            continue;
        const native::ShapeDraw& sd = f.shapes[at];
        const float to = sd.pre >= 1 && sd.pre <= 3 ? 1.0f / g_insideUnit : 1.0f;
        for (uint32_t v = 0; v < sd.verts; v++)
        {
            float q[3];
            ShapePoint(sd, v, q);
            const float up = q[1] * to - g_insideEye[1], along = q[2] * (g_insideSkip[at] == 3 ? -to : to) - g_insideEye[2];
            if (up > -0.05f || (up > -0.32f && std::fabs(along) < 0.85f)) // (and the door tops beside the driver)
            {
                g_liveryBody[at] = -1;
                break;
            }
        }
    }
}

void LiveryBodies(const hal::GsFrame& f, bool listed) // (listed: ListShapes has just been called for it)
{
    g_liveryBody.assign(f.shapes.size(), -1);
    g_liveryClass.assign(f.shapes.size(), 0), g_liveryPaint.assign(f.shapes.size(), 0.0f);
    g_liveryBoxes.clear(), g_liveryCar.clear();
    const bool scratched = g_scratchUploaded && scratches::Any(), painted = g_liveryUploaded && livery::On();
    if (!g_meshMirror || !(scratched || painted))
        return;
    if (!listed)
        ListShapes(f);
    // Knows a body again, and what its shapes are (Sorted): by its shapes' sizes, textures and lighting. Not by their
    // places: one or two of a car's fifty move in nearly every picture, and what a shape is stays the same
    const auto kindOf = [&](const std::vector<size_t>& of) {
        uint64_t look = 14695981039346656037ull;
        const auto mix = [&](uint64_t v) { look = (look ^ v) * 1099511628211ull, look ^= look >> 29; };
        mix(of.size());
        for (const size_t k : of)
        {
            const hal::GsPrim& p = f.prims[k];
            const native::ShapeDraw& sd = f.shapes[p.shapeIndex];
            const bool textured = ((p.prim >> 4) & 1) && p.tex >= 0 && size_t(p.tex) < f.textures.size() && f.textures[size_t(p.tex)];
            mix(textured ? f.textures[size_t(p.tex)]->hash : 0);
            mix(uint64_t(sd.indices) << 32 | uint64_t(sd.verts) << 16 | uint64_t(sd.light) << 8 | uint64_t(p.prim & 0x50) | uint64_t(sd.pre & 15));
        }
        return look;
    };
    static const int only = getenv("GT4_LIVERY_CAR") ? atoi(getenv("GT4_LIVERY_CAR")) : -1;
    const bool editing = livery::EditorOpen();
    struct Body { std::vector<size_t> run; float lo[3], hi[3], w, metre; uint64_t look, key; }; // (metre: metres to the unit; look: kindOf's; key: what its box is known by)
    std::vector<Body> bodies;
    std::vector<size_t> run;
    const auto close = [&] {
        if (run.size() >= 12)
        {
            // (lit: two, four or eight lights, the menus' paint among them; reflected: a sphere map or a box)
            bool lit = false, reflected = false;
            for (const size_t k : run)
            {
                const uint8_t l = f.shapes[f.prims[k].shapeIndex].light;
                lit |= (l >= 1 && l <= 5) || l >= 11, reflected |= l == 6 || l == 9;
            }
            if (lit && reflected)
            {
                Body b{ run, { 1e30f, 1e30f, 1e30f }, { -1e30f, -1e30f, -1e30f }, 0, 1.0f, 0, 0 };
                // a race's cars have whole-number vertices, about 4096 to the metre; the menus' models are in metres
                for (const size_t k : run)
                    if (const uint8_t pre = f.shapes[f.prims[k].shapeIndex].pre; pre >= 1 && pre <= 3)
                        b.metre = 1.0f / livery::kUnitsPerMetre;
                b.look = b.key = kindOf(run);
                // (a livery is laid over the very box, dents and all; for the scratches alone, which keep the first box of a
                // race (below), and for finding the cars, the kind's own does)
                for (size_t n = 0; painted && n < run.size(); n++)
                    b.key = (b.key ^ ShapeKey(f.shapes[f.prims[run[n]].shapeIndex])) * 1099511628211ull, b.key ^= b.key >> 29;
                // (its box worked out once for the same shapes, and each shape's: some of a car's move all the time. With 32
                // cars their points took over a tenth of the renderer's time as soon as one car had a scratch)
                static std::unordered_map<uint64_t, std::array<float, 6>> boxes;
                if (const auto known = boxes.find(b.key); known != boxes.end())
                    memcpy(b.lo, &known->second[0], 12), memcpy(b.hi, &known->second[3], 12);
                else
                {
                    for (const size_t k : run)
                    {
                        const native::ShapeDraw& sd = f.shapes[f.prims[k].shapeIndex];
                        const auto& box = ShapeBounds(sd);
                        for (size_t c = 0; c < 3; c++)
                            b.lo[c] = std::min(b.lo[c], box[c]), b.hi[c] = std::max(b.hi[c], box[3 + c]);
                    }
                    if (boxes.size() > 20000)
                        boxes.clear();
                    boxes[b.key] = { b.lo[0], b.lo[1], b.lo[2], b.hi[0], b.hi[1], b.hi[2] };
                }
                // a car's shape: about as wide to the left as to the right, longer than wide, not half as high again (an aerial counts)
                const float w = b.hi[0] - b.lo[0], h = b.hi[1] - b.lo[1], l = b.hi[2] - b.lo[2];
                if (w > 0 && std::fabs(b.hi[0] + b.lo[0]) < 0.1f * w && l > 1.3f * w && l < 4.0f * w && h < 1.5f * w)
                {
                    // (how far from the camera: the matrix's w at the body's middle)
                    const native::ShapeDraw& s0 = f.shapes[f.prims[run[0]].shapeIndex];
                    b.w = s0.k[0][3] * (b.lo[0] + b.hi[0]) * 0.5f + s0.k[1][3] * (b.lo[1] + b.hi[1]) * 0.5f + s0.k[2][3] * (b.lo[2] + b.hi[2]) * 0.5f + s0.k[3][3];
                    bodies.push_back(std::move(b));
                }
                else if (static const bool why = getenv("GT4_LIVERY_WHY") != nullptr; why) // (tests)
                {
                    static ULONGLONG at = 0;
                    if (GetTickCount64() - at > 1000)
                        at = GetTickCount64(), Log("livery why: no car: %zu shapes, x %.2f..%.2f y %.2f..%.2f z %.2f..%.2f m", run.size(), b.lo[0] * b.metre, b.hi[0] * b.metre, b.lo[1] * b.metre,
                                                   b.hi[1] * b.metre, b.lo[2] * b.metre, b.hi[2] * b.metre);
                }
            }
        }
        run.clear();
    };
    for (const size_t k : g_shapesAt)
    {
        const hal::GsPrim& p = f.prims[k];
        if (!run.empty() && memcmp(f.shapes[f.prims[run.back()].shapeIndex].k, f.shapes[p.shapeIndex].k, 64) != 0)
            close();
        run.push_back(k);
    }
    close();
    // GT4_BEAM_LOG=1 (tests): a picture's shapes that are no body's, by lighting kind, every 3 s (the headlights' beams)
    if (static const bool beams = getenv("GT4_BEAM_LOG") != nullptr; beams)
    {
        static ULONGLONG at = 0;
        if (GetTickCount64() - at > 3000)
        {
            at = GetTickCount64();
            for (size_t k = 0; k < f.prims.size(); k++)
            {
                const hal::GsPrim& p = f.prims[k];
                if (!Gt4Shape(f, p))
                    continue;
                const native::ShapeDraw& sd = f.shapes[p.shapeIndex];
                if (sd.light != 7 && sd.light != 8 && sd.light != 10 && sd.light != 5 && sd.light != 14)
                    continue;
                bool inBody = false;
                for (const Body& b : bodies)
                    inBody |= memcmp(f.shapes[f.prims[b.run[0]].shapeIndex].k, sd.k, 64) == 0;
                LiveryTexLook(f, p); // (GT4_LIVERY_DUMP: its texture's picture too)
                Log("beam log: prim %zu light %u pre %u verts %u alpha %llx tex0 %llx prim %x zw %d inBody %d box %.0f %.0f .. %.0f %.0f", k, sd.light, sd.pre, sd.verts,
                    (unsigned long long)p.alpha, (unsigned long long)p.tex0, p.prim, int(!((p.zbuf >> 32) & 1)), int(inBody), sd.box[0], sd.box[1], sd.box[2], sd.box[3]);
            }
        }
    }
    if (bodies.empty())
        return;
    // the player's car: by its place in the world; while the game gives none (the garage, the showroom), not known
    std::vector<std::pair<size_t, std::array<float, 3>>> places;
    for (const Body& b : bodies)
        places.push_back({ b.run[0], { (b.lo[0] + b.hi[0]) * 0.5f, (b.lo[1] + b.hi[1]) * 0.5f, (b.lo[2] + b.hi[2]) * 0.5f } });
    float error = 0;
    static std::vector<livery::Places> race;
    livery::RacePlaces(race);
    const bool placeKnown = !race.empty();
    std::vector<float> off;
    std::vector<int> who;
    const int player = LiveryPlayerBody(f, places, race, error, off, who);
    int playerLivery = -1;
    unsigned playerSkipped = 0;
    // GT4_LIVERY_LOG=1 (tests): which body is the player's, every 2 s
    static const bool log = getenv("GT4_LIVERY_LOG") != nullptr;
    static ULONGLONG logAt = 0;
    if (log && GetTickCount64() - logAt > 2000)
    {
        logAt = GetTickCount64();
        Log("livery: %zu bodies, player's place %s, player's body %d (%.2f m off), nearest %d", bodies.size(), placeKnown ? "known" : "unknown", player, error,
            int(std::min_element(bodies.begin(), bodies.end(), [](const Body& a, const Body& b) { return (a.w > 0 ? a.w : 1e30f) < (b.w > 0 ? b.w : 1e30f); }) - bodies.begin()));
        for (const Body& b : bodies)
            Log("livery:   body %.2f x %.2f x %.2f m (%zu shapes, first light %u, w %.1f)", (b.hi[0] - b.lo[0]) * b.metre, (b.hi[1] - b.lo[1]) * b.metre,
                (b.hi[2] - b.lo[2]) * b.metre, b.run.size(), f.shapes[f.prims[b.run[0]].shapeIndex].light, b.w);
    }
    for (size_t i = 0; i < bodies.size(); i++)
    {
        const Body& b = bodies[i];
        const float dims[3] = { (b.hi[0] - b.lo[0]) * b.metre, (b.hi[1] - b.lo[1]) * b.metre, (b.hi[2] - b.lo[2]) * b.metre };
        // a livery for the player's car alone goes on the body found to be the player's in a race; elsewhere on a body of
        // its size on the screens that show the player's own cars (not a dealer's: livery.cpp)
        const int id = livery::Match(dims, !placeKnown ? 2 : player >= 0 && off[i] < 1.5f ? 1 : 0);
        if (int(i) == player)
            playerLivery = id;
        const int car = scratched && scratches::Has(who[i]) ? who[i] : -1;
        if ((id < 0 && car < 0) || (only >= 0 && only != int(i)))
            continue;
        // (scratches alone on a car under some 20 of the GS's pixels long: not to be seen, and a body with them is drawn a
        // shape at a time, which 32 cars' made a tenth of the frame rate)
        if (id < 0)
        {
            const native::ShapeDraw& sd = f.shapes[f.prims[b.run[0]].shapeIndex];
            const float across = sqrtf(sd.k[0][0] * sd.k[0][0] + sd.k[1][0] * sd.k[1][0] + sd.k[2][0] * sd.k[2][0]) * fabsf(sd.k[4][0]);
            const float mid[3] = { (b.lo[0] + b.hi[0]) * 0.5f, (b.lo[1] + b.hi[1]) * 0.5f, (b.lo[2] + b.hi[2]) * 0.5f };
            const float w = sd.k[0][3] * mid[0] + sd.k[1][3] * mid[1] + sd.k[2][3] * mid[2] + sd.k[3][3];
            if (w > 0 && across * (b.hi[2] - b.lo[2]) < 20.0f * w)
                continue;
        }
        // Keep Match's -1 for scratches alone. The integer part selects the livery, the fraction
        // is paint brightness (at most 0.98). A decal count does not bound a livery index.
        g_liveryCar.push_back(car);
        const int32_t slot = int32_t(g_liveryBoxes.size() / 8);
        for (int c = 0; c < 3; c++)
            g_liveryBoxes.push_back((b.lo[c] + b.hi[c]) * 0.5f);
        g_liveryBoxes.push_back(float(id));
        for (int c = 0; c < 3; c++)
            g_liveryBoxes.push_back((b.hi[c] - b.lo[c]) * 0.5f);
        g_liveryBoxes.push_back(b.metre);
        // (a dent or a bumper gone changes the box: the scratches stay where they were on the car, by the box it first had)
        if (id < 0)
        {
            static std::array<float, 6> first[scratches::kCars];
            static uint32_t firstOf[scratches::kCars] = {};
            float* box = &g_liveryBoxes[size_t(slot) * 8];
            std::array<float, 6>& was = first[car];
            if (firstOf[car] != scratches::Race())
                firstOf[car] = scratches::Race(), was = { box[0], box[1], box[2], box[4], box[5], box[6] };
            for (int c = 0; c < 3; c++)
                box[c] = was[size_t(c)], box[4 + c] = was[size_t(c) + 3];
        }
        const auto slotOf = [&](size_t shape, uint8_t cls) -> int32_t {
            if (id >= 0)
                return slot;
            if (cls == 2 || cls == 4) // glass and badges
                return -1;
            if (cls == 3 && Ways().quick) // (with quick_shading the reflection runs over them as over the paint: dimming it there took as long as they did)
                return -1;
            // (a body drawn partly so and partly in GT4's own batches spares the GPU and costs the drawing thread more draws: with a graphics
            // card the thread is what a picture waits for, and 24 cars that had touched cost an FX 3 to 4% of its frames.)
            static const bool apart = getenv("GT4_SCRATCH_PANELS") ? atoi(getenv("GT4_SCRATCH_PANELS")) != 0 : GT4_MACOS || WeakGpu() || Ways().quick; // (1, 0: tests)
            if (!apart)
                return slot;
            const auto& sd = f.shapes[shape];
            // Mixed vertices can move outside the first mesh's bounds.
            if (sd.pre >= 4 || sd.verts > 128 || g_scratchBounds[car].Touches(ShapeBounds(sd).data(), &g_liveryBoxes[size_t(slot) * 8]))
                return slot;
            if (car == 0)
                playerSkipped++;
            return -1;
        };
        // (worked out once for a car at each of its levels of detail, known by its shapes' sizes, textures and lighting,
        // kindOf: it took a tenth of a millisecond a car each picture)
        struct Sorted { std::vector<std::pair<uint8_t, float>> shapes; float box, rgb[3]; }; // (rgb: its paint's colour, under 0 not known)
        static std::unordered_map<uint64_t, Sorted> sorted;
        const uint64_t look = b.look;
        static const bool tests = getenv("GT4_LIVERY_WHY") || getenv("GT4_LIVERY_DUMP");
        if (const auto known = sorted.find(look); known != sorted.end() && known->second.shapes.size() == b.run.size() && !tests)
        {
            g_liveryBoxes[size_t(slot) * 8 + 3] = float(id) + known->second.box;
            if (known->second.rgb[0] >= 0)
                scratches::SetPaint(car, known->second.rgb);
            for (size_t k = 0; k < b.run.size(); k++)
            {
                const size_t shape = f.prims[b.run[k]].shapeIndex;
                g_liveryBody[shape] = slotOf(shape, known->second.shapes[k].first), g_liveryClass[shape] = known->second.shapes[k].first, g_liveryPaint[shape] = known->second.shapes[k].second;
            }
            continue;
        }
        // What each shape is. Glass is blended; GT4 draws its reflection layer over the paint (and over shiny lights and
        // chrome), and lights the paint its own way (the shape's light number: on most cars not the lamps', the chrome's or
        // the floor's). Body panels: lit the way most of the reflective surface is, under the reflection layer, and large
        // (0.2 square metres of a texture) whatever is on them (stripes, a second colour, a racing car's logos); a smaller
        // part only smooth (lights, badges and grilles are busy: measured 0.08-0.15) and of about the main colour. Not
        // paint: what is far darker than it (black plastic, windows), and a grey busy part of a coloured car (chrome).
        const double q = b.metre < 0.5f ? 1.0 : double(livery::kUnitsPerMetre); // (whole numbers, or metres to 1 / 4096)
        const auto key = [&](const float* pt) {
            return (uint64_t(int64_t(std::llround(pt[0] * q)) & 0x1FFFFF) << 42) | (uint64_t(int64_t(std::llround(pt[1] * q)) & 0x1FFFFF) << 21) |
                   uint64_t(int64_t(std::llround(pt[2] * q)) & 0x1FFFFF);
        };
        std::unordered_set<uint64_t> shine, window; // (window: the windows' reflections', light 0)
        for (const size_t k : b.run)
            if (const native::ShapeDraw& sd = f.shapes[f.prims[k].shapeIndex]; sd.light == 6 || sd.light == 9 || sd.light == 0)
                for (uint32_t n = 0; n < sd.verts && n < 128; n++)
                {
                    float pt[3];
                    ShapePoint(sd, n, pt);
                    (sd.light == 0 ? window : shine).insert(key(pt));
                }
        struct Seen { uint8_t cls; bool candidate; TexLook look; uint32_t verts, shared, behind; float area, size, sheet, height, gloss, lo[3], hi[3], mid; bool second, window, mirror; }; // (sheet: its whole texture's brightness)
        std::vector<Seen> seen(b.run.size());
        for (size_t i = 0; i < b.run.size(); i++)
        {
            const hal::GsPrim& p = f.prims[b.run[i]];
            const native::ShapeDraw& sd = f.shapes[p.shapeIndex];
            Seen& s = seen[i];
            s.cls = LiveryClass(f, p, sd), s.look = LiveryTexLook(f, p), s.verts = std::min<uint32_t>(sd.verts, 128), s.candidate = false, s.shared = s.behind = 0;
            s.area = s.size = s.sheet = s.height = 0, s.gloss = 1, s.second = s.window = s.mirror = false;
            if (s.cls == 3 || !s.verts)
                continue;
            // (its surface in square metres, and how far across it is: measured once per mesh, known by its place and two
            // of its corners)
            // (and the colour of the part of its texture it shows, black aside: many share one sheet, whose mean says little)
            struct Measured { float area, size, rgb[3], height, gloss, lo[3], hi[3], mid; }; // (height: its surface's mean, in the model's units; gloss: its alpha's, half or more counted as 1; mid: its corner nearest the car's middle line)
            static std::unordered_map<uint64_t, Measured> measured;
            float first[3], last[3];
            ShapePoint(sd, 0, first), ShapePoint(sd, s.verts - 1, last);
            uint64_t mk = 14695981039346656037ull;
            const auto mix = [&](uint32_t v) { mk = (mk ^ v) * 1099511628211ull; };
            mix(uint32_t(s.look.hash)), mix(uint32_t(s.look.hash >> 32)), mix(sd.mesh), mix(uint32_t(sd.index)), mix(uint32_t(sd.indices)), mix(s.verts);
            for (int c = 0; c < 3; c++)
            {
                uint32_t bits[2];
                memcpy(&bits[0], &first[c], 4), memcpy(&bits[1], &last[c], 4);
                mix(bits[0]), mix(bits[1]);
            }
            auto known = measured.find(mk);
            if (known == measured.end())
            {
                if (measured.size() > 20000)
                    measured.clear();
                Measured m = {};
                float pts[128][3], slo[3] = { 1e30f, 1e30f, 1e30f }, shi[3] = { -1e30f, -1e30f, -1e30f };
                for (uint32_t n = 0; n < s.verts; n++)
                {
                    ShapePoint(sd, n, pts[n]);
                    for (int c = 0; c < 3; c++)
                        slo[c] = std::min(slo[c], pts[n][c]), shi[c] = std::max(shi[c], pts[n][c]);
                }
                memcpy(m.lo, slo, sizeof slo), memcpy(m.hi, shi, sizeof shi), m.mid = 1e30f;
                for (uint32_t n = 0; n < s.verts; n++)
                    m.mid = std::min(m.mid, std::fabs(pts[n][0] - (b.lo[0] + b.hi[0]) * 0.5f));
                m.size = std::max({ shi[0] - slo[0], shi[1] - slo[1], shi[2] - slo[2] });
                const uint16_t* ix = reinterpret_cast<const uint16_t*>(g_meshMirror) + sd.index;
                const hal::GsTexture* tx = s.look.rgb[0] >= 0 && p.tex >= 0 && size_t(p.tex) < f.textures.size() ? f.textures[size_t(p.tex)].get() : nullptr;
                if (tx && (!tx->w || !tx->h || tx->pixels.size() < size_t(tx->w) * tx->h))
                    tx = nullptr;
                const auto uv = [&](uint32_t n, float o[2]) { // (shape_math.inl: 4.12 whole numbers, or floats)
                    const uint8_t* at = g_meshMirror + sd.mesh + n * native::kVertexBytes + 12;
                    int32_t whole[2];
                    if (sd.pre == 1 || sd.pre == 2)
                        memcpy(whole, at, 8), o[0] = float(whole[0]) / 4096.0f, o[1] = float(whole[1]) / 4096.0f;
                    else
                        memcpy(o, at, 8);
                };
                double seenAll[3] = {}, seenLit[3] = {}, all = 0, lit = 0, alpha = 0;
                for (uint32_t n = 0; n + 2 < sd.indices; n += 3)
                    if (ix[n] < s.verts && ix[n + 1] < s.verts && ix[n + 2] < s.verts)
                    {
                        float e1[3], e2[3];
                        for (int c = 0; c < 3; c++)
                            e1[c] = pts[ix[n + 1]][c] - pts[ix[n]][c], e2[c] = pts[ix[n + 2]][c] - pts[ix[n]][c];
                        const float piece = 0.5f * std::hypot(e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0]);
                        m.area += piece, m.height += piece * (pts[ix[n]][1] + pts[ix[n + 1]][1] + pts[ix[n + 2]][1]) / 3.0f;
                        float a[2], b2[2], c2[2];
                        if (!tx || !(piece > 0))
                            continue;
                        uv(ix[n], a), uv(ix[n + 1], b2), uv(ix[n + 2], c2);
                        for (int u = 0; u < 6; u++)
                            for (int v = 0; u + v < 6; v++) // (21 points across the triangle)
                            {
                                const float fu = (float(u) + 0.33f) / 6.0f, fv = (float(v) + 0.33f) / 6.0f;
                                const float S = a[0] + (b2[0] - a[0]) * fu + (c2[0] - a[0]) * fv, T = a[1] + (b2[1] - a[1]) * fu + (c2[1] - a[1]) * fv;
                                if (!(std::fabs(S) < 1000.0f && std::fabs(T) < 1000.0f))
                                    continue;
                                const uint32_t px = std::min(uint32_t((S - std::floor(S)) * float(tx->w)), uint32_t(tx->w) - 1), py = std::min(uint32_t((T - std::floor(T)) * float(tx->h)), uint32_t(tx->h) - 1);
                                const uint32_t texel = tx->pixels[size_t(py) * tx->w + px];
                                const float rgb[3] = { float(texel & 255) / 255.0f, float((texel >> 8) & 255) / 255.0f, float((texel >> 16) & 255) / 255.0f };
                                const bool on = std::max({ rgb[0], rgb[1], rgb[2] }) > 0.04f;
                                all += piece, lit += on ? piece : 0, alpha += piece * std::min(float(texel >> 24) / 128.0f, 1.0f);
                                for (int c = 0; c < 3; c++)
                                    seenAll[c] += piece * rgb[c], seenLit[c] += on ? piece * rgb[c] : 0;
                            }
                    }
                for (int c = 0; c < 3; c++)
                    m.rgb[c] = lit > 0.25 * all ? float(seenLit[c] / lit) : all > 0 ? float(seenAll[c] / all) : s.look.rgb[c];
                m.height = m.area > 0 ? m.height / m.area : 0, m.gloss = all > 0 ? float(alpha / all) : 1.0f;
                known = measured.emplace(mk, m).first;
            }
            s.area = known->second.area * b.metre * b.metre, s.size = known->second.size * b.metre;
            s.height = (known->second.height - b.lo[1]) / std::max(b.hi[1] - b.lo[1], 1e-6f); // (0 the box's floor, 1 its top)
            s.gloss = known->second.gloss, s.mid = known->second.mid * b.metre;
            for (int c = 0; c < 3; c++)
                s.lo[c] = (known->second.lo[c] - b.lo[c]) * b.metre, s.hi[c] = (b.hi[c] - known->second.hi[c]) * b.metre; // (from the box's sides, metres)
            if (s.cls == 1 && s.look.rgb[0] >= 0)
                s.sheet = 0.299f * s.look.rgb[0] + 0.587f * s.look.rgb[1] + 0.114f * s.look.rgb[2], memcpy(s.look.rgb, known->second.rgb, sizeof s.look.rgb);
            uint32_t on = 0, behind = 0;
            for (uint32_t n = 0; n < s.verts; n++)
            {
                float pt[3];
                ShapePoint(sd, n, pt);
                on += shine.count(key(pt)) != 0, behind += window.count(key(pt)) != 0;
            }
            s.shared = on, s.behind = behind, s.window = s.verts && behind * 10 >= s.verts * 9; // (the dark layer behind a window)
        }
        // (two colours alike: of about the same hue, and brightness within a factor of two: panels differ by their
        // baked shading, not their hue; black plastic and a dark window are far darker than paint)
        const auto alike = [](const TexLook& a, const TexLook& c, float within = 0.11f) {
            if (a.rgb[0] < 0 || c.rgb[0] < 0)
                return true; // (untextured: its colour is the lighting's)
            const float sa = a.rgb[0] + a.rgb[1] + a.rgb[2] + 0.03f, sc = c.rgb[0] + c.rgb[1] + c.rgb[2] + 0.03f, ratio = sa / sc;
            float hue = 0;
            for (int k = 0; k < 3; k++)
                hue = std::max(hue, std::fabs(a.rgb[k] / sa - c.rgb[k] / sc));
            return hue < within && ratio > 0.5f && ratio < 2.0f;
        };
        // the way the paint is lit (the menus' eight-light kinds, 11 up, as one; 0 is the windows' reflections)
        const auto lum = [](const TexLook& l) { return 0.299f * l.rgb[0] + 0.587f * l.rgb[1] + 0.114f * l.rgb[2]; };
        const auto lightOf = [&](size_t i) { return std::min<uint32_t>(f.shapes[f.prims[b.run[i]].shapeIndex].light, 11); };
        const auto peak = [](const TexLook& l) { return std::max({ l.rgb[0], l.rgb[1], l.rgb[2] }); }; // (a dark red is not black plastic)
        const auto deep = [&](const TexLook& l) { return peak(l) > 0.055f && std::min({ l.rgb[0], l.rgb[1], l.rgb[2] }) < 0.5f * peak(l); }; // (dark, but of a colour)
        float byLight[12] = {};
        std::unordered_map<uint64_t, float> byTexture; // (square metres)
        const auto shiny = [&](const Seen& s) { return s.cls == 1 && !s.window && s.verts && s.shared * 2 >= s.verts; };
        // (all of a panel is under the reflection layer; a floor or a cabin only where it meets one. Not the black of nothing)
        const auto whole = [&](const Seen& s) { return shiny(s) && s.shared * 20 >= s.verts * 19 && (s.look.rgb[0] < 0 || peak(s.look) > 0.008f); };
        for (size_t i = 0; i < seen.size(); i++)
            if (const Seen& s = seen[i]; shiny(s))
            {
                byTexture[s.look.hash] += s.area;
                if (whole(s))
                    byLight[lightOf(i)] += s.area;
            }
        byLight[0] = 0;
        const uint32_t paintLight = uint32_t(std::max_element(byLight, byLight + 12) - byLight);
        const auto large = [&](const Seen& s) {
            const auto it = byTexture.find(s.look.hash);
            return s.look.rgb[0] >= 0 && s.size >= 0.25f && it != byTexture.end() && it->second >= 0.2f;
        };
        for (size_t i = 0; i < seen.size(); i++)
            if (Seen& s = seen[i]; shiny(s) && lightOf(i) == paintLight)
                // (not what only meets a panel and has no solid colour: the layer behind a windscreen, filled with red)
                s.candidate = (s.look.busy < 0.07f || large(s)) && (whole(s) || s.look.rgb[0] < 0 || s.look.solid >= 0.01f || peak(s.look) < 0.1f);
        // the body's main colour: the candidate's whose colour the most of the candidates' surface shares
        const TexLook* main = nullptr;
        float best = 0;
        for (const Seen& s : seen)
            if (s.candidate && whole(s) && s.look.rgb[0] >= 0)
            {
                float share = 0;
                for (const Seen& o : seen)
                    if (o.candidate && whole(o) && o.look.rgb[0] >= 0 && alike(o.look, s.look, 0.06f)) // (strictly: a blue and silver piece is like both)
                        share += o.area;
                if (share > best)
                    best = share, main = &s.look;
            }
        const auto grey = [](const TexLook& l) {
            const float hi = std::max({ l.rgb[0], l.rgb[1], l.rgb[2] }), lo = std::min({ l.rgb[0], l.rgb[1], l.rgb[2] });
            return hi - lo < 0.15f * hi + 0.01f;
        };
        const auto vivid = [](const TexLook& l) {
            TexLook v;
            for (int k = 0; k < 3; k++)
                v.rgb[k] = l.vividRgb[k];
            return v;
        };
        // a car's other colour, or its roof, lit another way: whole, large and smooth, and no black plastic (darker, and grey)
        if (main)
            for (size_t i = 0; i < seen.size(); i++)
                if (Seen& s = seen[i]; !s.candidate && whole(s) && lightOf(i) != 0 && large(s) && s.look.busy < 0.065f &&
                                       (deep(s.look) || alike(s.look, *main) || peak(s.look) > peak(*main)))
                    s.candidate = s.second = true;
                // (a small one of the very paint's colour, not at the car's ends: its mirrors, its sills; not a red car's lamps)
                else if (!s.candidate && whole(s) && lightOf(i) != 0 && s.look.rgb[0] >= 0 && s.look.busy < 0.05f && s.gloss > 0.4f && s.height > (s.look.vivid > 0.9f ? 0.1f : 0.5f) && std::min(s.lo[2], s.hi[2]) > 0.8f &&
                         deep(vivid(s.look)) && s.look.vivid > 0.3f && alike(vivid(s.look), *main, 0.06f))
                    s.candidate = s.second = s.mirror = true;
        // (how far apart two colours' hues are, whatever their brightness)
        const auto apart = [](const TexLook& a, const TexLook& c) {
            const float sa = a.rgb[0] + a.rgb[1] + a.rgb[2] + 0.03f, sc = c.rgb[0] + c.rgb[1] + c.rgb[2] + 0.03f;
            return std::max({ std::fabs(a.rgb[0] / sa - c.rgb[0] / sc), std::fabs(a.rgb[1] / sa - c.rgb[1] / sc), std::fabs(a.rgb[2] / sa - c.rgb[2] / sc) });
        };
        // a small piece in another shade of the paint's colour (a bumper's band, with lettering on it or not). Not a lamp: warm,
        // at an end of the car
        const auto shade = [&](const Seen& s) {
            if (!main || !whole(s) || s.look.rgb[0] < 0 || s.look.busy > 0.15f || s.look.vivid < 0.5f || s.gloss < 0.8f || !deep(s.look) || !deep(*main) || apart(s.look, *main) > 0.2f)
                return false;
            return s.look.rgb[0] < 1.15f * std::max(s.look.rgb[1], s.look.rgb[2]) || std::min(s.lo[2], s.hi[2]) > 0.8f;
        };
        if (main)
            for (size_t i = 0; i < seen.size(); i++)
                if (Seen& s = seen[i]; s.cls == 1 && lightOf(i) == paintLight && shade(s))
                    s.candidate = s.mirror = true;
        const auto panel = [&](const Seen& s) {
            if (!main || alike(s.look, *main))
                return true;
            return large(s) && !(peak(s.look) < 0.15f && peak(s.look) < 0.4f * peak(*main) && !deep(s.look)) && !(s.look.busy > 0.08f && s.sheet < 0.4f && grey(s.look) && !grey(*main));
        };
        // (the paint's own brightness, for lighting the livery as the paint is lit: in the box's livery number's fraction)
        if (main && main->rgb[0] >= 0)
            g_liveryBoxes[size_t(slot) * 8 + 3] = float(id) + std::clamp(std::max({ main->rgb[0], main->rgb[1], main->rgb[2] }), 0.004f, 0.98f);
        // Body parts drawn with the windows (pillars, a window's surround, a closed car's roof panel): see-through shapes
        // whose solid texels are smooth and of the main colour, next to a window's black edge; or large and smooth. Their
        // solid texels are paint, the rest glass (kind 5). A lamp has neither (busy, or no black in it).
        // (a soft top: the largest piece at the top of the car that GT4's reflection does not run over; what is of its colour
        // and not of the paint's, as the cloth round its rear window, goes with it)
        const Seen* top = nullptr;
        for (const Seen& s : seen)
            if (s.cls == 1 && s.height > 0.85f && s.area > 0.3f && s.shared * 2 < s.verts && s.look.rgb[0] >= 0 && peak(s.look) > 0.1f && (!top || s.area > top->area))
                top = &s;
        const auto cloth = [&](const TexLook& l) { return top && main && apart(l, top->look) < 0.03f && apart(l, top->look) < 0.6f * apart(l, *main); };
        std::unordered_map<uint64_t, float> glassArea;
        for (size_t i = 0; i < seen.size(); i++)
            if (seen[i].cls == 2 && lightOf(i) == paintLight)
                glassArea[seen[i].look.hash] += seen[i].area;
        const auto pillar = [&](const Seen& s, bool sameLight) {
            const TexLook& l = s.look;
            if (!main || l.rgb[0] < 0 || l.solid < 0.03f)
                return false;
            TexLook solid;
            for (int k = 0; k < 3; k++)
                solid.rgb[k] = l.solidRgb[k];
            if (cloth(l.vivid > 0.1f ? vivid(l) : solid))
                return false;
            // (a roof or a pillar of another colour: smooth, at a window's black edge, and longer than any lamp)
            if (s.size > 0.8f && l.black >= 0.05f && l.solid >= 0.08f && l.solidBusy < 0.06f && (deep(solid) || peak(solid) > 0.6f * peak(*main)) &&
                (peak(*main) > 0.12f || alike(solid, *main, 0.06f))) // (a near-black car: its soft top is as dark)
                return true;
            // (thin pillars, noisy for that: high on the car, long, in about its own colour)
            if (s.size > 1.2f && s.height > 0.62f && l.black >= 0.05f && l.solid >= 0.05f && l.solidBusy < 0.22f && deep(solid) && alike(solid, *main, 0.2f))
                return true;
            // (on one sheet with dark glass: its bright texels alone)
            // (of the paint's hue; its brightness may differ, a dark paint's frames are drawn lighter)
            const TexLook bright = vivid(l);
            float hue = 0;
            for (int k = 0; k < 3; k++)
                hue = std::max(hue, std::fabs(bright.rgb[k] / (bright.rgb[0] + bright.rgb[1] + bright.rgb[2] + 0.03f) - main->rgb[k] / (main->rgb[0] + main->rgb[1] + main->rgb[2] + 0.03f)));
            if (s.size > 0.8f && s.height > 0.62f && l.vivid >= 0.03f && l.vividBusy < 0.12f && (deep(bright) ? hue < 0.22f : hue < 0.08f && !grey(bright)))
                return true;
            // (a roof with a picture on it: the very top of the car, nearly all solid)
            if (s.height > 0.9f && s.area > 0.3f && l.solid > 0.7f && l.vivid > 0.5f && s.shared * 20 >= s.verts * 19 && !s.behind)
                return true;
            if (!sameLight)
                return false;
            const bool big = glassArea[l.hash] >= 0.2f;
            if (alike(solid, *main))
                return l.solidBusy < (big ? 0.07f : 0.035f) && (big || l.black >= 0.05f);
            return big && l.solid > 0.5f && l.solidBusy < 0.06f && lum(solid) > 0.4f * lum(*main);
        };
        // a window's frame in one sheet with the dark behind the glass: wholly under the reflection layer, high on the car,
        // its bright texels few, smooth and of a paint's colour
        const auto frame = [&](const Seen& s) {
            return main && s.look.rgb[0] >= 0 && s.size > 0.8f && s.height > 0.6f && s.look.vivid >= 0.03f && s.look.vividBusy < 0.12f && s.gloss < 0.6f && peak(s.look) < 0.6f * peak(*main) &&
                   alike(vivid(s.look), *main, 0.2f);
        };
        // black paint (a black roof or bonnet, a two-tone car's lower half): wholly under the reflection layer, and glossy.
        // A grille, a floor, a soft top and bare plastic are not
        const auto blackPaint = [&](const Seen& s) {
            return main && s.look.rgb[0] >= 0 && peak(s.look) > 0.025f && peak(s.look) < 0.16f && peak(s.look) < 0.5f * peak(*main) && s.gloss > 0.45f && s.area >= 0.08f &&
                   s.size >= 0.4f && s.height > 0.15f && s.look.busy < 0.15f &&
                   !(s.area < 0.3f && s.height < 0.65f && (s.lo[2] < 0.25f || s.hi[2] < 0.25f) && s.mid < 0.2f); // (a grille: at the middle of an end)
        };
        // stickers: see-through sheets lit as the paint, or as most cars' is (4), that meet neither a window nor the reflection layer, as they lie on
        // the panels. Little of them in all: a road car's emblems and names
        // (one on a window is glass, as it: most of its corners on a window's surface, to 3 cm; worked out once a sheet)
        const auto onWindow = [&](size_t i) {
            const native::ShapeDraw& sd = f.shapes[f.prims[b.run[i]].shapeIndex];
            float first[3];
            ShapePoint(sd, 0, first);
            uint64_t key = 14695981039346656037ull;
            for (const uint32_t v : { uint32_t(seen[i].look.hash), uint32_t(seen[i].look.hash >> 32), uint32_t(sd.mesh), uint32_t(sd.index), uint32_t(std::lround(first[0] * 4)), uint32_t(std::lround(first[2] * 4)) })
                key = (key ^ v) * 1099511628211ull;
            static std::unordered_map<uint64_t, bool> known;
            if (const auto it = known.find(key); it != known.end())
                return it->second;
            if (known.size() > 8192)
                known.clear();
            const float reach = 0.03f / b.metre;
            const uint16_t* all = reinterpret_cast<const uint16_t*>(g_meshMirror);
            uint32_t on = 0;
            for (uint32_t n = 0; n < seen[i].verts; n++)
            {
                float q[3];
                ShapePoint(sd, n, q);
                bool hit = false;
                for (size_t k = 0; k < seen.size() && !hit; k++)
                {
                    const native::ShapeDraw& w = f.shapes[f.prims[b.run[k]].shapeIndex];
                    if (w.light != 0 || seen[k].height < 0.55f)
                        continue;
                    for (uint32_t t = 0; t + 2 < w.indices && !hit; t += 3)
                    {
                        const uint16_t* ix = all + w.index + t;
                        if (ix[0] >= seen[k].verts || ix[1] >= seen[k].verts || ix[2] >= seen[k].verts)
                            continue;
                        float A[3], B[3], C[3], e1[3], e2[3], d[3];
                        ShapePoint(w, ix[0], A), ShapePoint(w, ix[1], B), ShapePoint(w, ix[2], C);
                        for (int c = 0; c < 3; c++)
                            e1[c] = B[c] - A[c], e2[c] = C[c] - A[c], d[c] = q[c] - A[c];
                        const float nx = e1[1] * e2[2] - e1[2] * e2[1], ny = e1[2] * e2[0] - e1[0] * e2[2], nz = e1[0] * e2[1] - e1[1] * e2[0], len = std::sqrt(nx * nx + ny * ny + nz * nz);
                        if (!(len > 0) || std::fabs(d[0] * nx + d[1] * ny + d[2] * nz) > reach * len)
                            continue;
                        const auto dot = [](const float* x, const float* y) { return x[0] * y[0] + x[1] * y[1] + x[2] * y[2]; };
                        const float a = dot(e1, e1), m = dot(e1, e2), c = dot(e2, e2), u = dot(d, e1), v = dot(d, e2), det = a * c - m * m;
                        const float bu = (c * u - m * v) / det, bv = (a * v - m * u) / det;
                        hit = bu > -0.02f && bv > -0.02f && bu + bv < 1.02f;
                    }
                }
                on += hit;
            }
            return known[key] = on * 2 > seen[i].verts;
        };
        const auto sticker = [&](size_t i) {
            const Seen& s = seen[i];
            if (s.cls != 2 || !s.verts || s.look.rgb[0] < 0 || (lightOf(i) != paintLight && lightOf(i) != 4) || s.shared * 2 >= s.verts || s.behind * 2 >= s.verts)
                return false;
            // (at an end of the car: a pair of lamps' covers, none of it near the middle; a grille's mesh, dark)
            const float length = (b.hi[2] - b.lo[2]) * b.metre;
            if (s.lo[2] > 0.88f * length || s.hi[2] > 0.88f * length)
                if ((s.size > 0.8f && s.mid > 0.3f) || (s.look.vivid < 0.1f && s.look.solid > 0.5f))
                    return false;
            // (nor a solid piece drawn again see-through: a soft top)
            for (const Seen& o : seen)
                if (o.cls == 1 && o.look.hash == s.look.hash && o.verts == s.verts && std::fabs(o.area - s.area) < 0.01f * s.area)
                    return false;
            return !onWindow(i);
        };
        float stickers = 0;
        std::vector<uint8_t> stuck(seen.size());
        for (size_t i = 0; i < seen.size(); i++)
            if (sticker(i))
                stuck[i] = 1, stickers += seen[i].area;
        // a racing car's (one with stickers) small panels in a team's other colour. A lamp is at an end, and not across its middle
        const auto team = [&](const Seen& s) {
            return main && stickers >= 0.3f && s.look.rgb[0] >= 0 && s.look.busy < 0.16f && s.look.vivid > 0.45f && s.gloss > 0.8f && s.size > 0.3f &&
                   (std::min(s.lo[2], s.hi[2]) > 0.8f || (s.lo[2] < 0.8f && s.mid < 0.2f && s.size > 0.8f));
        };
        for (size_t i = 0; i < b.run.size(); i++)
        {
            Seen& s = seen[i];
            float own = 0; // (its own paint's brightness, where it is not the main's)
            if (stuck[i])
                s.cls = stickers >= 0.3f ? 6 : 4;
            else if (s.cls == 2 && lightOf(i) != 0 && pillar(s, lightOf(i) == paintLight))
                s.cls = 5;
            if (s.candidate)
                s.cls = (!s.mirror && !panel(s)) || (!whole(s) && cloth(s.look)) ? 1 : whole(s) ? 0 : 7;
            if (s.cls == 1 && !s.window && lightOf(i) != 0 && whole(s))
            {
                if (blackPaint(s) && s.gloss >= (frame(s) ? 0.6f : 0.0f))
                    s.cls = 0, own = peak(s.look);
                else if (frame(s))
                    s.cls = 7, own = peak(vivid(s.look));
                else if (lightOf(i) == paintLight && team(s))
                    s.cls = 0, own = peak(s.look);
            }
            // a badge: a small piece of trim (under 25 cm), not of a lamp's warm colour (an indicator's amber, a tail lamp's
            // red): left as it is unless asked for
            if (s.cls == 1)
            {
                const float* rgb = s.look.rgb;
                const bool warm = rgb[0] >= 0 && rgb[0] > 1.15f * rgb[1] && rgb[0] > 1.4f * rgb[2] && rgb[0] - rgb[2] > 0.08f;
                if (s.verts && s.size < 0.25f && !warm)
                    s.cls = 4;
            }
            const hal::GsPrim& p = f.prims[b.run[i]];
            g_liveryBody[p.shapeIndex] = slotOf(p.shapeIndex, s.cls), g_liveryClass[p.shapeIndex] = s.cls;
            // (the brightness its shading is taken against: the main paint's, or its own where it is of another colour, as
            // beside a bright stripe a dark blue side would else pass for a shadow)
            g_liveryPaint[p.shapeIndex] = own > 0 ? std::clamp(std::min(own, peak(*main)), 0.004f, 0.98f) : (s.cls == 0 || s.cls == 7) && main && s.look.rgb[0] >= 0 && !alike(s.look, *main) ? std::clamp(std::min(peak(s.look), peak(*main)), 0.004f, 0.98f) : 0.0f;
            // (never brighter than the main: GT4 fills what a window covers with any colour, bright green on one roof)
            static const bool why = getenv("GT4_LIVERY_WHY") != nullptr; // (tests: each shape's numbers, once a picture every 3 s)
            static ULONGLONG whyAt = 0;
            if (why && (i > 0 || GetTickCount64() - whyAt > 3000))
            {
                if (i == 0)
                    whyAt = GetTickCount64(), Log("livery why: main colour %.2f %.2f %.2f", main ? main->rgb[0] : -1.0f, main ? main->rgb[1] : -1.0f, main ? main->rgb[2] : -1.0f);
                if (whyAt && GetTickCount64() - whyAt < 50)
                    Log("livery why: shape %zu light %u verts %u shared %u class %u candidate %d busy %.3f rgb %.2f %.2f %.2f area %.3f size %.2f tex %016llx solid %.3f black %.3f of %.2f %.2f %.2f busy %.3f height %.2f gloss %.2f behind %u vivid %.3f of %.2f %.2f %.2f busy %.3f", i, f.shapes[p.shapeIndex].light, s.verts,
                        s.shared, s.cls, int(s.candidate), s.look.busy, s.look.rgb[0], s.look.rgb[1], s.look.rgb[2], s.area, s.size, (unsigned long long)s.look.hash, s.look.solid, s.look.black, s.look.solidRgb[0], s.look.solidRgb[1], s.look.solidRgb[2], s.look.solidBusy, s.height, s.gloss, s.behind, s.look.vivid, s.look.vividRgb[0], s.look.vividRgb[1], s.look.vividRgb[2], s.look.vividBusy);
            }
        }
        if (sorted.size() > 512)
            sorted.clear();
        Sorted& keep = sorted[look];
        keep.box = g_liveryBoxes[size_t(slot) * 8 + 3] - float(id), keep.shapes.clear();
        for (int c = 0; c < 3; c++)
            keep.rgb[c] = main ? main->rgb[c] : -1.0f;
        if (keep.rgb[0] >= 0)
            scratches::SetPaint(car, keep.rgb);
        for (const size_t k : b.run)
            keep.shapes.push_back({ g_liveryClass[f.prims[k].shapeIndex], g_liveryPaint[f.prims[k].shapeIndex] });
    }
    if (log && playerSkipped)
    {
        static uint32_t reported = 0;
        if (reported != scratches::Race())
            reported = scratches::Race(), Log("livery: scratch bounds skipped %u shapes on car 0", playerSkipped);
    }
    // the player's headlights in the colour painted on them: the front fifth of the body's box on the picture (with room
    // round it), and in it the additive flare sprites' middles and GT4's lamp glows (tint shapes outside any body)
    g_beamSprites.clear(), g_beamShapes.clear();
    float tint[3];
    if (player >= 0 && playerLivery >= 0 && livery::HeadlightTint(playerLivery, tint))
    {
        const Body& b = bodies[size_t(player)];
        const hal::GsPrim& p0 = f.prims[b.run[0]];
        const native::ShapeDraw& s0 = f.shapes[p0.shapeIndex];
        const float ox = float(int32_t(p0.xyoffset & 0xFFFF)) / 16.0f, oy = float(int32_t((p0.xyoffset >> 32) & 0xFFFF)) / 16.0f;
        float lo[2] = { 1e30f, 1e30f }, hi[2] = { -1e30f, -1e30f };
        bool seen = false;
        for (int corner = 0; corner < 8; corner++)
        {
            const float q[3] = { corner & 1 ? b.hi[0] : b.lo[0], corner & 2 ? b.hi[1] : b.lo[1], b.lo[2] + (corner & 4 ? 0.2f : 0.0f) * (b.hi[2] - b.lo[2]) };
            const auto row = [&](int c) { return s0.k[0][c] * q[0] + s0.k[1][c] * q[1] + s0.k[2][c] * q[2] + s0.k[3][c]; };
            const float w = row(3);
            if (w <= 0.01f)
                continue;
            const float gx = row(0) / w * s0.k[4][0] + s0.k[5][0] - ox, gy = row(1) / w * s0.k[4][1] + s0.k[5][1] - oy;
            lo[0] = std::min(lo[0], gx), hi[0] = std::max(hi[0], gx), lo[1] = std::min(lo[1], gy), hi[1] = std::max(hi[1], gy), seen = true;
        }
        if (seen)
        {
            const float room = 0.5f * std::max(hi[0] - lo[0], hi[1] - lo[1]);
            lo[0] -= room, lo[1] -= room, hi[0] += room, hi[1] += room;
            const std::array<float, 3> colour = { tint[0], tint[1], tint[2] };
            for (size_t k = 0; k < f.prims.size(); k++)
            {
                const hal::GsPrim& p = f.prims[k];
                const bool additive = ((p.prim >> 6) & 1) && ((p.alpha >> 2) & 3) == 2 && ((p.alpha >> 6) & 3) == 1; // ((Cs - 0) * x + Cd)
                if (p.type == 6 && additive)
                {
                    const float cx = (p.v[0].x + p.v[1].x) * 0.5f, cy = (p.v[0].y + p.v[1].y) * 0.5f;
                    if (cx >= lo[0] && cx <= hi[0] && cy >= lo[1] && cy <= hi[1])
                        g_beamSprites[uint32_t(k)] = colour;
                }
                else if (Gt4Shape(f, p) && f.shapes[p.shapeIndex].light == 7 && g_liveryBody[p.shapeIndex] < 0)
                {
                    const native::ShapeDraw& sd = f.shapes[p.shapeIndex];
                    const float px = float(int32_t(p.xyoffset & 0xFFFF)) / 16.0f, py = float(int32_t((p.xyoffset >> 32) & 0xFFFF)) / 16.0f;
                    const float cx = (sd.box[0] + sd.box[2]) * 0.5f - px, cy = (sd.box[1] + sd.box[3]) * 0.5f - py;
                    if (cx >= lo[0] && cx <= hi[0] && cy >= lo[1] && cy <= hi[1])
                        g_beamShapes[p.shapeIndex] = colour;
                }
            }
        }
    }
    // the editor: the player's car, or where that is not known the one nearest the camera
    if (editing)
    {
        int target = player;
        if (target < 0 && !placeKnown)
            for (size_t i = 0; i < bodies.size(); i++)
                if (bodies[i].w > 0 && (target < 0 || bodies[i].w < bodies[size_t(target)].w))
                    target = int(i);
        if (target >= 0)
        {
            const Body& b = bodies[size_t(target)];
            const float dims[3] = { (b.hi[0] - b.lo[0]) * b.metre, (b.hi[1] - b.lo[1]) * b.metre, (b.hi[2] - b.lo[2]) * b.metre };
            livery::EditorTarget(dims, placeKnown);
            float u, v;
            if (livery::EditorTakeClick(u, v))
                LiveryPick(f, b.run, b.lo, b.hi, u, v, livery::EditorPickClasses());
        }
    }
}
