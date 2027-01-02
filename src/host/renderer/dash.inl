// Cars raced open that GT4 has with a roof alone (the Hyundai HCD6: "open", cockpit_cabin.h), seen from outside: their roofs taken
// off, and our 3D cabin in them, as there is nothing of GT4's under the roof. No other car has our cabin in the views from outside
// nor in the showrooms: made to be seen from its seat, it stood out of the bodywork there (a Tuscan's roof, a March's); GT4's
// own inside is what shows through their windows. A car is known by its pieces' matrix: all of one car's share it. Of a piece, the triangles that stay are its
// first run in its own shape and a shape more for each other run, drawn right after it.
namespace
{
using Hidden = cabin::Cabin::Hidden;
const Hidden* Matching(const std::vector<Hidden>& list, uint64_t texture, const native::ShapeDraw& sd, const float first[3])
{
    for (const Hidden& r : list)
        if (r.texture == texture && (!r.triangles || r.triangles == sd.indices / 3) && (!r.points || r.points == sd.verts) &&
            (!r.placed || std::fabs(first[0] / livery::kUnitsPerMetre - r.at[0]) + std::fabs(first[1] / livery::kUnitsPerMetre - r.at[1]) + std::fabs(first[2] / livery::kUnitsPerMetre - r.at[2]) < 0.15f)) // (alike pieces elsewhere: far apart)
            return &r;
    return nullptr;
}
}
// A car's paint, for our parts in it: its body's largest lit solid piece, whose light (GT4's colours on it, the way it is lit)
// ours take; SIZE_MAX: none such
static size_t PaintOf(const hal::GsFrame& f, const std::vector<size_t>& of)
{
    size_t best = SIZE_MAX;
    uint32_t most = 0;
    const auto lit = [&](const hal::GsPrim& p) {
        if (!Gt4Shape(f, p) || ((p.prim >> 6) & 1) || f.shapes[p.shapeIndex].light < 1 || f.shapes[p.shapeIndex].light > 4)
            return false;
        // (a lamp that is on glows by itself, 137 where the paint has 8 .. 20: a white car's door mirrors shone at night)
        const auto& k = f.shapes[p.shapeIndex].k;
        return !(k[10][0] + k[10][1] + k[10][2] > 135.0f);
    };
    const auto bright = [&](const hal::GsPrim& p) { // (a black shell's light is black: not the paint's)
        float sum = 0;
        for (int i = 10; i < 14; i++)
            for (int c = 0; c < 3; c++)
                sum += std::max(f.shapes[p.shapeIndex].k[i][c], 0.0f);
        return sum;
    };
    float top = 0;
    for (const size_t k : of)
        if (lit(f.prims[k]))
            top = std::max(top, bright(f.prims[k]));
    for (const size_t k : of)
        if (const hal::GsPrim& p = f.prims[k]; lit(p) && f.shapes[p.shapeIndex].indices > most && bright(p) >= top * 0.5f)
            most = f.shapes[p.shapeIndex].indices, best = k;
    return best;
}
static void Painted(native::ShapeDraw& s, const native::ShapeDraw& body)
{
    s.light = body.light;
    for (int i = 7; i < 16; i++)
        for (int c = 0; c < 4; c++)
            s.k[i][c] = body.k[i][c];
}

// The colour GT4's textures give a car's body: the one most of its paint has (each triangle's texel, by its size), and how much that
// reflects (of 128; 0: not at all); false: none seen
static bool BodyTint(const hal::GsFrame& f, const std::vector<size_t>& of, float tint[3], float* shine = nullptr)
{
    static std::unordered_map<uint64_t, std::array<float, 6>> known;
    static std::array<float, 3> last = {}; // (a two-tone car keeps the one it has when a piece of it comes or goes)
    const auto picture = [&](const hal::GsPrim& p) { return p.tex >= 0 && size_t(p.tex) < f.textures.size() ? f.textures[size_t(p.tex)].get() : nullptr; };
    const auto painted = [&](size_t k) {
        const hal::GsPrim& p = f.prims[k];
        return Gt4Shape(f, p) && !((p.prim >> 6) & 1) && ((p.prim >> 4) & 1) && f.shapes[p.shapeIndex].light >= 1 && f.shapes[p.shapeIndex].light <= 4 && picture(p);
    };
    if (!g_meshMirror)
        return false;
    using Samples = std::vector<std::array<float, 6>>; // (each triangle's texel, its size, alpha and height)
    const auto sample = [&](size_t k, Samples& seen) {
        const native::ShapeDraw& sd = f.shapes[f.prims[k].shapeIndex];
        const hal::GsTexture& t = *picture(f.prims[k]);
        if (!t.w || !t.h || t.pixels.size() < size_t(t.w) * t.h)
            return;
        const uint16_t* ix = reinterpret_cast<const uint16_t*>(g_meshMirror) + sd.index;
        for (uint32_t n = 0; n + 2 < sd.indices; n += 3)
        {
            float q[3][3], uv[2] = {};
            if (ix[n] >= sd.verts || ix[n + 1] >= sd.verts || ix[n + 2] >= sd.verts)
                continue;
            for (int i = 0; i < 3; i++)
            {
                ShapePoint(sd, ix[n + uint32_t(i)], q[i]);
                float at[2];
                memcpy(at, g_meshMirror + sd.mesh + ix[n + uint32_t(i)] * native::kVertexBytes + 12, 8);
                if (sd.pre == 1 || sd.pre == 2) // (whole numbers, as shape_math.inl has them)
                {
                    int32_t whole[2];
                    memcpy(whole, at, 8);
                    at[0] = float(whole[0]) / 4096, at[1] = float(whole[1]) / 4096;
                }
                uv[0] += at[0] / 3, uv[1] += at[1] / 3;
            }
            double c[3];
            for (int i = 0; i < 3; i++)
                c[i] = double(q[1][(i + 1) % 3] - q[0][(i + 1) % 3]) * (q[2][(i + 2) % 3] - q[0][(i + 2) % 3]) - double(q[1][(i + 2) % 3] - q[0][(i + 2) % 3]) * (q[2][(i + 1) % 3] - q[0][(i + 1) % 3]);
            if (!(std::fabs(uv[0]) < 64 && std::fabs(uv[1]) < 64))
                continue;
            const uint32_t x = std::min(uint32_t((uv[0] - std::floor(uv[0])) * float(t.w)), t.w - 1), y = std::min(uint32_t((uv[1] - std::floor(uv[1])) * float(t.h)), t.h - 1);
            const uint32_t px = t.pixels[size_t(y) * t.w + x];
            seen.push_back({ float(px & 255) / 128, float(px >> 8 & 255) / 128, float(px >> 16 & 255) / 128, float(std::sqrt(c[0] * c[0] + c[1] * c[1] + c[2] * c[2])), float(px >> 24), (q[0][1] + q[1][1] + q[2][1]) / 3 });
        }
    };
    const auto pieceOf = [&](size_t k) {
        const native::ShapeDraw& sd = f.shapes[f.prims[k].shapeIndex];
        return picture(f.prims[k])->hash * 0x9E3779B97F4A7C15ull ^ (uint64_t(sd.indices) << 32 | sd.verts);
    };
    // From the seat GT4 draws a part of the body only, where the trim may be more than the paint: what the whole car said when it was
    // seen from outside (before each race) stands, told by its pictures; without that, all the pieces seen from the seat so far count
    static std::unordered_map<uint64_t, std::pair<std::array<float, 6>, size_t>> outside; // (a picture: its car's colour, of how many samples)
    static std::unordered_set<uint64_t> shared; // (pictures seen on cars of two colours, trim the same in all: they say nothing)
    static std::unordered_map<uint64_t, Samples> own;
    static std::unordered_map<uint64_t, int> ownPictures;
    static uint64_t ownKey = 0;
    uint64_t key = 0; // (a car in its colour: by its pictures)
    if (shine)
    {
        size_t many = 0, same = 0;
        for (const size_t k : of)
            if (painted(k))
                many++, same += ownPictures.count(picture(f.prims[k])->hash);
        if (!many)
            return false;
        std::map<std::array<float, 6>, size_t> votes;
        size_t say = 0;
        for (const size_t k : of)
            if (painted(k) && !shared.count(picture(f.prims[k])->hash))
            {
                say++;
                if (const auto at = outside.find(picture(f.prims[k])->hash); at != outside.end())
                    votes[at->second.first]++;
            }
        const auto most = std::max_element(votes.begin(), votes.end(), [](const auto& a, const auto& b) { return a.second < b.second; });
        if (most != votes.end() && most->second * 2 > say)
        {
            std::copy(most->first.begin(), most->first.begin() + 3, tint);
            shine[0] = most->first[4], shine[1] = most->first[5];
            return most->first[3] > 0;
        }
        if (same * 2 < many || own.size() > 600) // (another car, or another paint)
            own.clear(), ownPictures.clear(), ownKey = 0;
        for (const size_t k : of)
            if (painted(k))
                if (const auto [at, fresh] = own.try_emplace(pieceOf(k)); fresh)
                    sample(k, at->second), ownPictures[picture(f.prims[k])->hash]++, ownKey ^= at->first * 0xD6E8FEB86659FD93ull;
        key = ownKey ^ 1;
    }
    else
        for (const size_t k : of)
            if (painted(k))
                key ^= picture(f.prims[k])->hash * 0x9E3779B97F4A7C15ull;
    if (!key)
        return false;
    auto it = known.find(key);
    if (it == known.end())
    {
        Samples seen;
        if (shine)
            for (const auto& [piece, s] : own)
                seen.insert(seen.end(), s.begin(), s.end());
        else
            for (const size_t k : of)
                if (painted(k))
                    sample(k, seen);
        std::array<float, 6> best = {};
        // (what has no alpha is cut out: the unused of a picture, filled with any colour, as the Move's blue)
        const auto cut = [](const std::array<float, 6>& s) { return s[4] < 8; };
        float every = 0, gone = 0;
        for (const auto& s : seen)
            every += s[3], gone += cut(s) ? s[3] : 0;
        if (gone < every * 0.8f)
            std::erase_if(seen, cut);
        const auto dark = [](const std::array<float, 6>& s) { return std::max({ s[0], s[1], s[2] }) < 0.24f; };
        float all = 1e-9f, light = 0; // (black is trim, glass and the shell inside too: the paint only where nearly all is)
        for (const auto& s : seen)
            all += s[3], light += dark(s) ? 0 : s[3];
        if (light > all * 0.12f)
            std::erase_if(seen, dark);
        // (the paint is what is below the windows: a roof and its posts may have another, as the Carol's)
        std::vector<float> high;
        for (const auto& s : seen)
            high.push_back(s[5]);
        std::sort(high.begin(), high.end());
        if (!high.empty())
        {
            const float foot = high[high.size() / 50], top = high[high.size() - 1 - high.size() / 50];
            for (auto& s : seen)
                if (s[5] > foot + (top - foot) * 0.70f)
                    s[3] *= 0.4f;
        }
        std::vector<std::array<float, 4>> ways;
        for (size_t a = 0; a < seen.size(); a += seen.size() / 80 + 1) // (the colour with the most alike)
        {
            std::array<float, 5> sum = {};
            // (GT4 shades its paint in the picture: a pale one spreads over more than a dark one)
            const float margin = 0.16f * std::max(seen[a][0] + seen[a][1] + seen[a][2], 1.0f);
            for (const auto& s : seen)
                if (std::fabs(s[0] - seen[a][0]) + std::fabs(s[1] - seen[a][1]) + std::fabs(s[2] - seen[a][2]) < margin)
                {
                    for (int c = 0; c < 3; c++)
                        sum[size_t(c)] += s[size_t(c)] * s[3];
                    sum[3] += s[3];
                }
            const float w = std::max(sum[3], 1e-9f);
            if (std::fabs(sum[0] / w - last[0]) + std::fabs(sum[1] / w - last[1]) + std::fabs(sum[2] / w - last[2]) < 0.05f)
                for (float& s : sum)
                    s *= 1.4f;
            if (const float hi = std::max({ sum[0], sum[1], sum[2] }); hi > 0.2f * sum[3] && hi - std::min({ sum[0], sum[1], sum[2] }) > hi * 0.35f) // (a colour is paint; grey may be bumpers and trim)
                for (float& s : sum)
                    s *= 2.0f;
            ways.push_back({ sum[0], sum[1], sum[2], sum[3] });
            if (sum[3] > best[3])
                std::copy(sum.begin(), sum.end(), best.begin());
        }
        // (two shades of one colour that nearly tie: the lighter one, the other is GT4's shading)
        const auto hue = [](const auto& w) { const float h = std::max({ w[0], w[1], w[2], 1e-9f }); return std::array<float, 4>{ w[0] / h, w[1] / h, w[2] / h, h / std::max(w[3], 1e-9f) }; };
        if (const auto b = hue(best); b[3] > (std::min({ b[0], b[1], b[2] }) < 0.65f ? 0.15f : 0.34f)) // (a grey one darker than that is a black car)
            for (const auto& w : ways)
                if (const auto q = hue(w); w[3] > best[3] * 0.5f && std::fabs(q[0] - b[0]) + std::fabs(q[1] - b[1]) + std::fabs(q[2] - b[2]) < 0.2f && q[3] > std::max(b[3], hue(best)[3]) * 1.2f)
                    for (int c = 0; c < 3; c++)
                        best[size_t(c)] = w[size_t(c)] / w[3] * best[3];
        for (int c = 0; c < 3 && best[3] > 0; c++)
            best[size_t(c)] = std::max(best[size_t(c)] / best[3], 0.03f);
        // (one of GT4's reflection layers leaves out paint whose alpha is 128 and more, the other takes all: a value for each)
        float much = 0, by = 0, whole = 0, wholeBy = 0;
        for (const auto& s : seen)
        {
            const float a = std::sqrt(s[0] * s[0] + s[1] * s[1] + s[2] * s[2]), b = std::sqrt(best[0] * best[0] + best[1] * best[1] + best[2] * best[2]);
            if (!(a * b > 0 && s[0] * best[0] + s[1] * best[1] + s[2] * best[2] > 0.96f * a * b))
                continue;
            whole += s[3], wholeBy += s[3] * std::min(s[4], 127.0f);
            if (s[4] >= 8 && s[4] < 128)
                much += s[3], by += s[3] * s[4];
        }
        best[4] = much > 0.05f * whole ? by / much : 0, best[5] = whole > 0 ? wholeBy / whole : 0;
        if (std::max({ best[0], best[1], best[2] }) < 0.14f) // (a black car's metal still shows its shape)
            best[0] = best[1] = best[2] = 0.14f;
        last = { best[0], best[1], best[2] };
        if (static const bool log = getenv("GT4_INSIDE_LOG") != nullptr; log)
        {
            all = 0;
            std::map<int, float> kinds; // (each of the colours seen, and how much of the body)
            for (const auto& s : seen)
                all += s[3], kinds[int(s[0] * 5) * 10000 + int(s[1] * 5) * 100 + int(s[2] * 5)] += s[3];
            std::map<int, float> al;
            for (const auto& s : seen)
                al[int(s[4]) / 16 * 16] += s[3];
            for (const auto& [a, much2] : al)
                Log("inside: alpha %d %.0f%%", a, much2 / all * 100);
            for (const auto& [kind, much] : kinds)
                if (much > all * 0.03f)
                    Log("inside: %.1f %.1f %.1f %.0f%%", kind / 10000 / 5.0, kind / 100 % 100 / 5.0, kind % 100 / 5.0, much / all * 100);
            Log("inside: the body's colour %.2f %.2f %.2f, reflects %.0f / %.0f, %.0f%% of %zu", best[0], best[1], best[2], best[4], best[5], best[3] / std::max(all, 1e-9f) * 100, seen.size());
        }
        if (known.size() > 512)
            known.clear();
        it = known.emplace(key, best).first;
        if (!shine && best[3] > 0)
        {
            if (outside.size() > 4096)
                outside.clear(), shared.clear();
            for (const size_t k : of)
                if (painted(k))
                {
                    const uint64_t hash = picture(f.prims[k])->hash;
                    auto& at = outside[hash];
                    if (at.second && std::min(at.second, seen.size()) * 2 > std::max(at.second, seen.size()) && std::fabs(at.first[0] - best[0]) + std::fabs(at.first[1] - best[1]) + std::fabs(at.first[2] - best[2]) > 0.3f)
                        shared.insert(hash);
                    if (at.second < seen.size())
                        at = { best, seen.size() };
                }
        }
    }
    for (int c = 0; c < 3; c++)
        tint[c] = it->second[size_t(c)];
    if (shine)
        shine[0] = it->second[4], shine[1] = it->second[5];
    return it->second[3] > 0;
}

// The body's colour is best seen on the whole car: learnt from outside (before the race, in the other views) for the cockpit view,
// while the player's car has a racing interior, whose bare metal is painted so
static void LearnPaint(const hal::GsFrame& f)
{
    static ULONGLONG at = 0;
    if (SeatViewShown() || GetTickCount64() - at < 150)
        return;
    at = GetTickCount64();
    std::vector<std::pair<const float*, std::vector<size_t>>> bodies; // (a body: pieces with one matrix)
    for (size_t k = 0; k < f.prims.size(); k++)
        if (const hal::GsPrim& p = f.prims[k]; Gt4Shape(f, p))
        {
            const native::ShapeDraw& sd = f.shapes[p.shapeIndex];
            if (sd.pre < 1 || sd.pre > 3 || sd.k[3][3] > 40)
                continue;
            auto b = std::find_if(bodies.rbegin(), bodies.rend(), [&](const auto& o) { return memcmp(o.first, sd.k, 64) == 0; });
            if (b == bodies.rend())
                bodies.push_back({ &sd.k[0][0], {} }), b = bodies.rbegin();
            b->second.push_back(k);
        }
    float tint[3];
    for (const auto& [k, of] : bodies)
        if (of.size() >= 24)
            BodyTint(f, of, tint);
}

// What a piece is to our cabins. It goes by the piece's mesh and picture alone, and most of a picture's thousands of pieces are
// the course's: looked up once, then remembered until its place in the mesh ring is written again
struct PieceKind
{
    uint64_t texture = 0;
    uint32_t mesh = ~0u, indices = 0, seen = 0; // (seen: g_meshWrites when it was looked at)
    uint16_t verts = 0;
    uint8_t pre = 0;
    bool ours = false, lamp = false, always = false;
    int model = -1;
    const Hidden *roof = nullptr, *out = nullptr;
    const float* line = nullptr;
    std::shared_ptr<const Hidden> own; // (a lamp's: out)
};
static PieceKind KindOf(const std::shared_ptr<const cabin::Cabin>& c, const std::vector<cabin::Opened>& always, const native::ShapeDraw& sd, uint64_t t)
{
    PieceKind r;
    r.texture = t, r.mesh = sd.mesh, r.indices = sd.indices, r.seen = g_meshWrites, r.verts = sd.verts, r.pre = sd.pre;
    float first[3];
    ShapePoint(sd, 0, first);
    if (c)
    {
        r.ours = Matching(c->hidden, t, sd, first) != nullptr;
        r.out = Matching(c->open ? c->hidden : c->outside, t, sd, first), r.ours |= r.out != nullptr; // (an open car's whole inside is ours: its own hide)
        if (c->open)
            r.roof = Matching(c->roof, t, sd, first), r.ours |= r.roof != nullptr;
        else if (!r.ours && sd.verts <= 64) // (a piece drawn while the lamps are lit)
            if (const std::vector<uint8_t>& gone = LampPiece(c, c->outsideTri, sd, t); !gone.empty())
            {
                auto h = std::make_shared<Hidden>();
                for (uint32_t n = 0; n < gone.size(); n++)
                    if (gone[n])
                        h->only.push_back({ n, n });
                r.own = h, r.out = h.get(), r.ours = r.lamp = true;
            }
    }
    if (c && c->open && Matching(c->squash, t, sd, first))
        r.line = c->squashLine, r.ours = true;
    for (size_t n = 0; n < always.size() && !r.always; n++)
    {
        if (const Hidden* q = Matching(always[n].roof, t, sd, first))
            r.roof = q, r.always = true;
        else if (Matching(always[n].squash, t, sd, first))
            r.line = always[n].line, r.always = true;
    }
    r.model = t && !r.ours ? cabin::ModelOf(t, sd.indices / 3, sd.verts) : -1; // (another model with a cabin of ours)
    return r;
}

// (whether a picture is any cabin's at all, asked once for each: 1 another model's, 2 the player's car's or an open roof's, wanted however far off)
static uint8_t CabinPicture(const std::shared_ptr<const cabin::Cabin>& c, const std::vector<cabin::Opened>& always, uint64_t t)
{
    const auto in = [&](const std::vector<Hidden>& list) { return std::any_of(list.begin(), list.end(), [&](const Hidden& h) { return h.texture == t; }); };
    uint8_t r = cabin::ModelPicture(t) ? 1 : 0;
    if ((c && (in(c->hidden) || in(c->outside) || in(c->roof) || in(c->squash))) || std::any_of(always.begin(), always.end(), [&](const cabin::Opened& o) { return in(o.roof) || in(o.squash); }))
        r |= 2;
    return r;
}
constexpr float kCabinsReach = 60.0f; // metres: further off no cabin is drawn, only a roof may be gone

static void OutsideCabins(hal::GsFrame& f)
{
    if (!g_meshMirror || !g_meshRing || !cabin::On())
        return;
    auto c = cabin::Now(); // (the player's car's)
    if (c && c->stripped)
        LearnPaint(f);
    if (c && !c->open)
        c = nullptr;
    const auto& always = cabin::AlwaysOpen();
    if (!c && always.empty())
        return;
    const bool seat = SeatViewShown();
    const auto pictureOf = [&](const hal::GsPrim& p) { return p.tex >= 0 && size_t(p.tex) < f.textures.size() && f.textures[size_t(p.tex)] ? f.textures[size_t(p.tex)]->hash : 0ull; };
    struct Hit { size_t prim; const Hidden* roof; const Hidden* out; bool always; const float* line = nullptr; }; // (always: its roof is one always open; line: pressed flat onto it)
    // (a car is known by its textured pieces: GT4's untextured ones, black insides and shine, are alike in many cars)
    struct Car { std::array<float, 16> k; std::vector<Hit> hits; float lo[3], hi[3]; bool ours = false, opened = false; int oursBy = 0; size_t last = 0, base = SIZE_MAX; int model = -1, modelBy = 0; std::shared_ptr<const cabin::Cabin> other; };
    std::vector<Car> cars;
    std::deque<Hidden> lamps;
    std::vector<std::shared_ptr<const Hidden>> held; // (the lamps' lists this picture uses)
    static std::vector<PieceKind> kinds(1u << 14);
    static std::shared_ptr<const cabin::Cabin> kindsOf;
    if (kindsOf != c)
        kinds.assign(kinds.size(), {});
    struct Asked { uint64_t picture; uint8_t whose; bool set; };
    static std::vector<Asked> cabins(1u << 14); // CabinPicture's answers, each at the first free place from its hash's low bits on
    static size_t askedOf = 0;
    if (kindsOf != c || askedOf > cabins.size() / 2)
        cabins.assign(cabins.size(), {}), askedOf = 0;
    kindsOf = c;
    static std::vector<std::pair<uint64_t, uint8_t>> hashes; // the frame's pictures'
    hashes.resize(f.textures.size());
    const auto known = [&](uint64_t t) {
        size_t at = size_t(t) & (cabins.size() - 1);
        while (cabins[at].set && cabins[at].picture != t)
            at = (at + 1) & (cabins.size() - 1);
        Asked& a = cabins[at];
        if (!a.set)
            a = { t, CabinPicture(c, always, t), true }, askedOf++;
        return std::pair{ t, a.whose };
    };
    for (size_t n = 0; n < hashes.size(); n++)
        hashes[n] = known(f.textures[n] ? f.textures[n]->hash : 0);
    const auto none = known(0);
    const bool lampsToo = c && !c->open;
    const float nearReach = kCabinsReach;
    static std::vector<uint32_t> near_; // GT4's pieces within it
    near_.clear();
    // (the car a matrix is: those found, by a few of its numbers)
    static std::vector<int16_t> byMatrix;
    byMatrix.assign(256, -1);
    const auto slotOf = [](const void* k) { uint64_t a[8]; memcpy(a, k, 64); return size_t(((a[0] ^ a[3] * 3 ^ a[6] * 5 ^ a[7] * 7) * 0x9E3779B97F4A7C15ull) >> 56); };
    const auto carOf = [&](const void* k) {
        size_t at = slotOf(k);
        for (; byMatrix[at] >= 0; at = (at + 1) & 255)
            if (memcmp(cars[size_t(byMatrix[at])].k.data(), k, 64) == 0)
                return std::pair{ int(byMatrix[at]), at };
        return std::pair{ -1, at };
    };
    for (size_t k = 0; k < f.prims.size(); k++)
    {
        const hal::GsPrim& p = f.prims[k];
        if (!Gt4Shape(f, p))
            continue;
        const native::ShapeDraw& sd = f.shapes[p.shapeIndex];
        const bool close = sd.k[3][3] < nearReach;
        if (close)
            near_.push_back(uint32_t(k));
        const auto [t, whose] = p.tex >= 0 && size_t(p.tex) < hashes.size() ? hashes[size_t(p.tex)] : none;
        if (!(whose & (close ? 3 : 2)) && !(close && lampsToo && sd.verts <= 64 && sd.pre >= 1 && sd.pre <= 3))
            continue;
        PieceKind& kind = kinds[size_t((sd.mesh ^ t ^ uint64_t(sd.indices) << 20) * 0x9E3779B97F4A7C15ull >> 50)];
        if (kind.mesh != sd.mesh || kind.texture != t || kind.indices != sd.indices || kind.verts != sd.verts || kind.pre != sd.pre ||
            MeshWritten(sd.mesh, uint32_t(sd.verts) * native::kVertexBytes) > kind.seen)
            kind = KindOf(c, always, sd, t);
        const Hidden *const roof = kind.roof, *const out = kind.out;
        const bool ours = kind.ours, lamp = kind.lamp, alwaysOpen = kind.always; // (ours: a piece of the player's car's model)
        const float* const line = kind.line;
        const int model = kind.model;
        if (!ours && !roof && model < 0)
            continue;
        if (kind.own)
            held.push_back(kind.own);
        auto [which, slot] = carOf(sd.k);
        if (which < 0)
        {
            if (cars.size() >= 200) // (three grids' worth)
                continue;
            which = int(cars.size()), byMatrix[slot] = int16_t(which);
            memcpy(cars.emplace_back(Car{ {}, {}, { 1e30f, 1e30f, 1e30f }, { -1e30f, -1e30f, -1e30f } }).k.data(), sd.k, 64);
        }
        Car* const car = &cars[size_t(which)];
        if (model >= 0)
        {
            if (car->model < 0 || car->model == model)
                car->model = model, car->modelBy++;
            else if (--car->modelBy <= 0) // (votes: the most pieces' model)
                car->model = model, car->modelBy = 1;
        }
        if (!ours && !roof && !line)
            continue;
        car->oursBy += ours && !lamp && t != 0, car->opened |= alwaysOpen && t != 0;
        car->hits.push_back({ k, roof, out, alwaysOpen, line });
    }
    int alike = 0; // cars of the player's model
    for (Car& x : cars) // (one piece alike is not enough: some textures many cars share)
        x.ours = x.oursBy >= 3, alike += x.ours;
    for (Car& x : cars)
    {
        if (x.ours && alike > 1) // (where each is, to tell the player's by)
            for (const Hit& h : x.hits)
            {
                const native::ShapeDraw& sd = f.shapes[f.prims[h.prim].shapeIndex];
                for (uint32_t n = 0; n < sd.verts && n < 64; n++)
                {
                    float q[3];
                    ShapePoint(sd, n, q);
                    for (int a = 0; a < 3; a++)
                        x.lo[a] = std::min(x.lo[a], q[a]), x.hi[a] = std::max(x.hi[a], q[a]);
                }
            }
        if (x.ours || x.modelBy < 2 || !x.opened) // (the computer's car of one always open)
            x.model = -1;
        std::erase_if(x.hits, [&](const Hit& h) { return h.always ? !x.opened : !x.ours; });
    }
    std::erase_if(cars, [](const Car& x) { return x.hits.empty() && x.model < 0; });
    if (cars.empty())
        return;
    byMatrix.assign(256, -1);
    for (size_t n = 0; n < cars.size(); n++)
        byMatrix[carOf(cars[n].k.data()).second] = int16_t(n);
    // each car's last piece, and one of its pieces drawn solid and in depth, whose state ours take
    for (const size_t k : near_)
        if (const hal::GsPrim& p = f.prims[k]; true)
            if (const int which = carOf(f.shapes[p.shapeIndex].k).first; which >= 0)
                {
                    Car& x = cars[size_t(which)];
                    x.last = k;
                    if (x.base == SIZE_MAX && !((p.prim >> 6) & 1) && ((p.test >> 16) & 7) == 5 && !((p.zbuf >> 32) & 1) && f.shapes[p.shapeIndex].light != 7)
                        x.base = k;
                }
    // which is the player's: of the player's model the one at the player's place
    int player = -1;
    {
        std::vector<std::pair<size_t, std::array<float, 3>>> places;
        std::vector<int> of;
        for (size_t n = 0; n < cars.size(); n++)
            if (cars[n].ours && !cars[n].hits.empty())
                places.push_back({ cars[n].hits[0].prim, { (cars[n].lo[0] + cars[n].hi[0]) * 0.5f, (cars[n].lo[1] + cars[n].hi[1]) * 0.5f, (cars[n].lo[2] + cars[n].hi[2]) * 0.5f } }), of.push_back(int(n));
        if (places.size() == 1)
            player = of[0];
        else if (places.size() > 1)
        {
            static std::vector<livery::Places> race;
            livery::RacePlaces(race);
            float error = 0;
            std::vector<float> off;
            std::vector<int> who;
            ListShapes(f);
            const int b = LiveryPlayerBody(f, places, race, error, off, who);
            player = b >= 0 ? of[size_t(b)] : -1;
        }
    }
    constexpr float reach = 40; // (metres)
    // the computer's cars always open, near enough: their cabins, once read and among the meshes
    {
        std::vector<std::shared_ptr<const cabin::Cabin>> want;
        for (Car& x : cars)
            if (!x.ours && x.model >= 0 && x.base != SIZE_MAX && x.k[15] < reach && !(seat && x.k[15] < 1.5f))
                if ((x.other = cabin::Model(x.model)))
                    want.push_back(x.other);
        if (!want.empty())
            dash::OthersWanted(want);
    }
    static std::vector<dash::Part> parts;
    parts.clear();
    std::vector<std::pair<size_t, hal::GsPrim>> more; // (after this prim: these)
    static std::vector<int> pictures; // (each picture's in the frame's textures)
    pictures.assign(4096, -1); // (the driver's from 3072: cockpit_dash.cpp)
    for (size_t n = 0; n < cars.size(); n++)
    {
        Car& x = cars[n];
        const float* k = x.k.data(); // ([row][col], 4 x 4)
        const float distance = k[15]; // (its middle's w: metres from the camera)
        const bool mine = int(n) == player;
        // a hard top's back pressed flat onto the open car's deck, its own view too: each piece's matrix, its height over the deck's
        // line kept at line[4] (in the car's units: y' = s y + (1 - s)(a + b z))
        if (const double per = std::sqrt(double(k[3]) * k[3] + double(k[7]) * k[7] + double(k[11]) * k[11]); per > 0)
            for (const Hit& hit : x.hits)
                if (hit.line && (mine || hit.always))
                {
                    const float* L = hit.line;
                    const float units = float(1.0 / per), b = (L[3] - L[1]) / std::max(L[2] - L[0], 1e-3f), a = L[1] - b * L[0], keep = L[4];
                    auto& K = f.shapes[f.prims[hit.prim].shapeIndex].k;
                    for (int col = 0; col < 4; col++)
                    {
                        const float y = K[1][col];
                        K[1][col] = keep * y, K[2][col] += (1 - keep) * b * y, K[3][col] += (1 - keep) * a * units * y;
                    }
                }
        if (seat && distance < 1.5f) // (the car the eye is in: the cockpit view's own)
            continue;
        bool drawn = x.ours && x.base != SIZE_MAX && (mine ? distance < 60.0f : distance < reach);
        static std::vector<dash::Part> theirs;
        const auto here = [&] { // (its pictures, sent little by little: GT4's own inside till they are there)
            static std::vector<std::shared_ptr<const hal::GsTexture>> want;
            static std::vector<int> asked;
            want.clear(), asked.clear();
            for (const dash::Part& p : theirs)
                if (p.picture >= 0 && std::find(asked.begin(), asked.end(), p.picture) == asked.end())
                    asked.push_back(p.picture), want.push_back(dash::Picture(p.picture));
            return WarmTextures(want);
        };
        if (x.other && dash::OtherParts(x.other.get(), theirs, g_insideBright) && !theirs.empty() && here())
        {
            // GT4's inside of it where it shows through the windows: by its own cabin's list
            const auto& list = x.other->open ? x.other->hidden : x.other->outside;
            for (const size_t k : near_)
                if (const hal::GsPrim& p = f.prims[k]; memcmp(x.k.data(), f.shapes[p.shapeIndex].k, 64) == 0)
                {
                    float first[3];
                    ShapePoint(f.shapes[p.shapeIndex], 0, first);
                    if (const Hidden* h = Matching(list, pictureOf(p), f.shapes[p.shapeIndex], first))
                        x.hits.push_back({ k, nullptr, h, false });
                    else if (const std::vector<uint8_t>& gone = LampPiece(x.other, x.other->outsideTri, f.shapes[p.shapeIndex], pictureOf(p)); !gone.empty())
                    {
                        Hidden& h2 = lamps.emplace_back();
                        for (uint32_t t = 0; t < gone.size(); t++)
                            if (gone[t])
                                h2.only.push_back({ t, t });
                        x.hits.push_back({ k, nullptr, &h2, false });
                    }
                }
            drawn = true;
        }
        const std::vector<dash::Part>& its = x.other ? theirs : parts;
        // the roof: the player's car raced open, any of those always open
        for (const Hit& hit : x.hits)
        {
            const Hidden* lists[2] = { hit.roof && (mine || hit.always) ? hit.roof : nullptr, drawn ? hit.out : nullptr };
            if (!lists[0] && !lists[1])
                continue;
            const auto gone = [&](uint32_t t) {
                for (const Hidden* h : lists)
                    if (h && (h->only.empty() || std::any_of(h->only.begin(), h->only.end(), [&](const auto& r) { return t >= r.first && t <= r.second; })))
                        return true;
                return false;
            };
            const hal::GsPrim p = f.prims[hit.prim];
            native::ShapeDraw& sd = f.shapes[p.shapeIndex];
            const uint32_t all = sd.indices / 3;
            std::vector<std::pair<uint32_t, uint32_t>> runs; // (first index, how many)
            for (uint32_t t = 0; t < all; t++)
                if (!gone(t))
                {
                    if (runs.empty() || runs.back().first + runs.back().second != t * 3)
                        runs.push_back({ t * 3, 0 });
                    runs.back().second += 3;
                }
            const native::ShapeDraw whole = sd;
            if (runs.empty())
            {
                sd.indices = 0;
                continue;
            }
            for (size_t r = 0; r < runs.size(); r++)
            {
                native::ShapeDraw q = whole;
                q.index += runs[r].first, q.indices = runs[r].second;
                if (r == 0)
                {
                    f.shapes[p.shapeIndex] = q;
                    continue;
                }
                hal::GsPrim m = p;
                m.shapeIndex = uint32_t(f.shapes.size());
                f.shapes.push_back(q), more.push_back({ hit.prim, m });
            }
        }
        if (!drawn)
            continue;
        if (!x.other && parts.empty())
            dash::OutsideParts(parts, g_insideBright);
        if (its.empty())
            continue;
        // our cabin's parts, in the car's place: the part's space to the car's units (as many to the metre as its matrix says),
        // then the car's matrix
        const hal::GsPrim base = f.prims[x.base];
        const native::ShapeDraw car = f.shapes[base.shapeIndex];
        const double perUnit = std::sqrt(double(car.k[0][3]) * car.k[0][3] + double(car.k[1][3]) * car.k[1][3] + double(car.k[2][3]) * car.k[2][3]);
        if (!(perUnit > 0))
            continue;
        const float unit = float(1.0 / perUnit);
        size_t body = SIZE_MAX;
        float bodyPaint[3] = { 1, 1, 1 };
        if (std::any_of(its.begin(), its.end(), [](const dash::Part& p) { return p.paint; }))
        {
            std::vector<size_t> of;
            for (const size_t k : near_)
                if (memcmp(x.k.data(), f.shapes[f.prims[k].shapeIndex].k, 64) == 0)
                    of.push_back(k);
            body = PaintOf(f, of);
            BodyTint(f, of, bodyPaint);
        }
        const native::ShapeDraw bodyShape = body != SIZE_MAX ? f.shapes[f.prims[body].shapeIndex] : car;
        for (const dash::Part& p : its)
        {
            native::ShapeDraw s = car;
            for (int col = 0; col < 4; col++)
                for (int i = 0; i < 4; i++)
                    s.k[i][col] = unit * (p.at[0][i] * car.k[0][col] + p.at[1][i] * car.k[1][col] + p.at[2][i] * car.k[2][col]) + (i == 3 ? car.k[3][col] : 0);
            float ways[3][3] = {};
            for (int i = 0; i < 3; i++)
                for (int col = 0; col < 3; col++)
                    ways[i][col] = p.at[col][i];
            s.k[6][0] = s.k[6][1] = s.k[6][2] = 3.0e37f;
            for (int i = 7; i < 23; i++)
                s.k[i][0] = s.k[i][1] = s.k[i][2] = s.k[i][3] = 0;
            if (p.own > 0)
            {
                s.light = 7;
                for (int col = 0; col < 3; col++)
                    s.k[7][col] = p.own, s.k[8][col] = 255;
                s.k[7][3] = 1, s.k[8][3] = 255;
            }
            else
            {
                static const double way[3][3] = { { 0.18, 0.80, -0.57 }, { -0.25, 0.35, 0.90 }, { 0.10, 0.78, 0.62 } };
                s.light = 2;
                const double size = std::sqrt(double(p.at[0][0]) * p.at[0][0] + double(p.at[1][0]) * p.at[1][0] + double(p.at[2][0]) * p.at[2][0]);
                for (int m = 0; m < 3; m++)
                    for (int i = 0; i < 3; i++)
                        s.k[7 + i][m] = float((ways[i][0] * way[m][0] + ways[i][1] * way[m][1] + ways[i][2] * way[m][2]) / size);
                for (int col = 0; col < 3; col++)
                    s.k[10][col] = p.dark[col], s.k[11][col] = p.key[col], s.k[12][col] = p.fill[col], s.k[13][col] = p.shine[col], s.k[15][col] = 255;
                s.k[10][3] = 128, s.k[15][3] = 255;
                if (p.paint && body != SIZE_MAX)
                {
                    Painted(s, bodyShape);
                    for (int i = 10; i < 15 && p.body; i++)
                        for (int col = 0; col < 3; col++)
                            s.k[i][col] *= bodyPaint[col];
                }
            }
            s.pre = 0, s.cull = 0, s.clips = 0, s.pad = kOursMark, s.alphaMin = 128, s.mix = 0;
            s.mesh = kDashAt + p.mesh, s.index = (kDashAt + p.index) / 2, s.indices = p.indices, s.verts = uint16_t(p.verts);
            s.z = s.q = 0;
            hal::GsPrim q = base;
            q.shapeIndex = uint32_t(f.shapes.size());
            q.prim &= ~0x70u;
            q.tex = q.fbTex = q.memIdx = q.memPal = q.memIdxFbp = q.memClutFbp = q.pack = -1;
            if (p.picture >= 0)
            {
                if (size_t(p.picture) >= pictures.size())
                    pictures.resize(size_t(p.picture) + 1, -1);
                int& at = pictures[size_t(p.picture)];
                if (at < 0)
                {
                    const auto t = dash::Picture(p.picture);
                    if (!t)
                        continue;
                    at = int(f.textures.size()), f.textures.push_back(t);
                }
                q.prim |= 0x10, q.tex = at;
                const hal::GsTexture& t = *f.textures[size_t(q.tex)];
                q.tex0 = (q.tex0 & 0x3FFFull) | 16ull << 14 | uint64_t(std::bit_width(t.w - 1)) << 26 | uint64_t(std::bit_width(t.h - 1)) << 30 | 1ull << 34;
                q.tex1 = 1ull << 5 | 1ull << 6, q.clamp = p.repeat ? 0 : 5;
            }
            q.test = 5ull << 16;
            if (p.blend)
                q.prim |= 0x40, q.alpha = 0x44, q.test |= 1 | 5 << 1 | 6 << 4;
            else if (p.cut)
                q.test |= 1 | 5 << 1 | 64 << 4;
            q.v[0].x = q.v[0].y = 0, q.v[1].x = float(((q.scissor >> 16) & 0x7FF) + 1), q.v[1].y = float(((q.scissor >> 48) & 0x7FF) + 1);
            s.box[0] = s.box[1] = 0, s.box[2] = s.box[3] = 4096;
            f.shapes.push_back(s), more.push_back({ x.last, q });
        }
    }
    if (static const bool trace = getenv("GT4_ROOF_LOG") != nullptr; trace)
        if (static ULONGLONG at = 0; GetTickCount64() - at > 2000)
        {
            at = GetTickCount64();
            Log("outside cabins: %zu cars of the models, the player's %d, %zu prims added, parts %zu", cars.size(), player, more.size(), parts.size());
            for (const Car& x : cars)
                Log("outside cabins:   ours %d, %zu pieces, %.1f m, base %zd, model %d (%d), its cabin %s", int(x.ours), x.hits.size(), x.k[15], x.base == SIZE_MAX ? -1 : ptrdiff_t(x.base), x.model, x.modelBy, x.other ? x.other->name.c_str() : "-");
            if (player >= 0) // (GT4_ROOF_BOX=x0,y0,z0,x1,y1,z1 metres: the player's car's pieces that reach into it)
                if (const char* e = getenv("GT4_ROOF_BOX"))
                {
                    float b[6] = {};
                    sscanf(e, "%f,%f,%f,%f,%f,%f", &b[0], &b[1], &b[2], &b[3], &b[4], &b[5]);
                    for (const hal::GsPrim& p : f.prims)
                        if (Gt4Shape(f, p) && memcmp(cars[size_t(player)].k.data(), f.shapes[p.shapeIndex].k, 64) == 0)
                        {
                            const native::ShapeDraw& sd = f.shapes[p.shapeIndex];
                            float lo[3] = { 1e9f, 1e9f, 1e9f }, hi[3] = { -1e9f, -1e9f, -1e9f };
                            for (uint32_t v = 0; v < sd.verts; v++)
                            {
                                float q[3];
                                ShapePoint(sd, v, q);
                                for (int a = 0; a < 3; a++)
                                    lo[a] = std::min(lo[a], q[a] / livery::kUnitsPerMetre), hi[a] = std::max(hi[a], q[a] / livery::kUnitsPerMetre);
                            }
                            if (hi[0] > b[0] && lo[0] < b[3] && hi[1] > b[1] && lo[1] < b[4] && hi[2] > b[2] && lo[2] < b[5])
                                Log("outside cabins:     %016llx/%u/%u blend %d, %.2f %.2f %.2f .. %.2f %.2f %.2f", (unsigned long long)pictureOf(p), sd.indices / 3, sd.verts, int((p.prim >> 6) & 1), lo[0], lo[1], lo[2], hi[0], hi[1], hi[2]);
                        }
                }
        }
    // (put in from the end back, each prim behind moved once; of those after the same one the last comes first)
    std::stable_sort(more.begin(), more.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    size_t from = f.prims.size();
    f.prims.resize(from + more.size());
    for (size_t left = more.size(), to = f.prims.size(); left > 0;)
    {
        const size_t k = more[left - 1].first;
        size_t first = left;
        while (first > 0 && more[first - 1].first == k)
            first--;
        while (from > k + 1)
            f.prims[--to] = f.prims[--from];
        for (size_t n = first; n < left; n++)
            f.prims[--to] = more[n].second;
        left = first;
    }
}

// GT4's drawing of the world behind for the cockpit's mirrors (hal/mirrors.h), known by its rectangle: out of the scene and
// into a picture and a Z buffer of its own, where the mirrors' glasses find it, this picture's or the last one that had it.
// GT4's vertex programs on the CPU, for the car's own pieces in its door mirrors
namespace vertex
{
typedef uint32_t uint;
static const float (*g_k)[4];
#define SH_OUT(n) float& n
#define SH_K(i, j) g_k[(i) < 8 ? (i) : (i) - 1][j]
#define SH_F(b) std::bit_cast<float>(uint32_t(b))
#define SH_I(b) float(int32_t(b))
#define SH_BITS(f) std::bit_cast<uint32_t>(f)
#define SH_IBITS(f) uint32_t(int32_t(f))
#include "native/shape_math.inl"
#undef SH_OUT
#undef SH_K
#undef SH_F
#undef SH_I
#undef SH_BITS
#undef SH_IBITS
}
// The player's own car, which GT4 draws in its mirror's world too, seen from the driver's eyes: taken out of that picture (the
// door mirrors see the car from where they are) and kept for their glasses, its points in the car (dash::OwnCar)
struct OwnLook { hal::GsPrim prim; std::shared_ptr<const hal::GsTexture> tex; };
static std::vector<OwnLook> g_ownLook; // OwnCar's pieces' registers and textures
// The other cars in that picture, near enough for the mirrors to ask how far off they are (mirror_reach.h): a car's body is many
// pieces drawn from one place. car, unit: a piece of the own one
template <class F>
static std::vector<mirror_reach::Car> CarsBehind(const hal::GsFrame& f, const native::ShapeDraw& car, float unit, const F& there)
{
    struct Body { double at[3], back[2]; int n; };
    static std::vector<Body> bodies;
    bodies.clear();
    for (const hal::GsPrim& p : f.prims)
    {
        if (!there(p))
            continue;
        const native::ShapeDraw& sd = f.shapes[p.shapeIndex];
        double at[3], ways[3][3];
        if (sd.pre < 1 || sd.pre > 3 || sd.light == 0 || !PlaceIn(car, unit, sd, at, ways) || !(at[2] > -4 && at[2] < 18 && std::fabs(at[0]) < 15 && std::fabs(at[1]) < 4))
            continue;
        const auto same = std::find_if(bodies.begin(), bodies.end(), [&](const Body& b) { return std::fabs(b.at[0] - at[0]) + std::fabs(b.at[1] - at[1]) + std::fabs(b.at[2] - at[2]) < 0.02; });
        if (same != bodies.end())
            same->n++;
        else if (const double l = std::hypot(ways[2][0], ways[2][2]); l > 1e-12 && bodies.size() < 256)
            bodies.push_back({ { at[0], at[1], at[2] }, { ways[2][0] / l, ways[2][2] / l }, 1 });
    }
    std::stable_sort(bodies.begin(), bodies.end(), [](const Body& a, const Body& b) { return a.n > b.n; });
    std::vector<mirror_reach::Car> out;
    for (const Body& b : bodies) // (the wheels and the driver have places of their own, within their car)
        if (b.n >= 4 && std::none_of(out.begin(), out.end(), [&](const mirror_reach::Car& c) { return std::hypot(c.at[0] - b.at[0], c.at[2] - b.at[2]) < 1.7; }))
            out.push_back({ { float(b.at[0]), float(b.at[1]), float(b.at[2]) }, { float(b.back[0]), float(b.back[1]) } });
    if (static const bool trace = getenv("GT4_MIRROR_LOG") != nullptr; trace)
        if (static int told = 0; told++ % 120 == 0)
            for (const mirror_reach::Car& c : out)
                Log("cockpit mirrors: a car at %.2f %.2f %.2f, its back to %.2f %.2f", c.at[0], c.at[1], c.at[2], c.back[0], c.back[1]);
    return out;
}
static void OwnCarAside(hal::GsFrame& f, uint64_t mark)
{
    struct Place { double eye[3]; size_t first, n; };
    static std::vector<Place> places;
    places.clear();
    const auto there = [&](const hal::GsPrim& p) { return !p.IsLocalCopy() && (p.scissor & 0x07FF07FF07FF07FFull) == mark && Gt4Shape(f, p); };
    const auto eyeAt = [&](const hal::GsPrim& p, double eye[3]) {
        const native::ShapeDraw& sd = f.shapes[p.shapeIndex];
        return sd.pre >= 1 && sd.pre <= 3 && sd.light != 0 && !EyeFar(sd, 4.1f * 4096) && EyeOf(sd, eye) && std::fabs(eye[0]) < 1.2 * 4096 && eye[1] > 0 && eye[1] < 2.5 * 4096 && std::fabs(eye[2]) < 3.0 * 4096;
    };
    double eye[3];
    for (size_t k = 0; k < f.prims.size(); k++)
        if (there(f.prims[k]) && eyeAt(f.prims[k], eye))
        {
            const auto at = std::find_if(places.begin(), places.end(), [&](const Place& p) { return std::fabs(p.eye[0] - eye[0]) + std::fabs(p.eye[1] - eye[1]) + std::fabs(p.eye[2] - eye[2]) < 0.02 * 4096; });
            if (at != places.end())
                at->n++;
            else if (places.size() < 64)
                places.push_back({ { eye[0], eye[1], eye[2] }, k, 1 });
        }
    const auto most = std::max_element(places.begin(), places.end(), [](const Place& a, const Place& b) { return a.n < b.n; });
    if (most == places.end() || most->n < 4)
        return;
    const native::ShapeDraw car = f.shapes[f.prims[most->first].shapeIndex];
    const float w = std::sqrt(car.k[0][3] * car.k[0][3] + car.k[1][3] * car.k[1][3] + car.k[2][3] * car.k[2][3]), unit = w > 1e-6f ? std::clamp(1 / w, 2000.0f, 9000.0f) : 4096.0f;
    static std::vector<dash::CarPiece> pieces;
    pieces.clear(), g_ownLook.clear();
    std::erase_if(f.prims, [&](const hal::GsPrim& p) {
        if (!there(p))
            return false;
        const native::ShapeDraw& sd = f.shapes[p.shapeIndex];
        double at[3], ways[3][3];
        if (!PlaceIn(car, unit, sd, at, ways) || std::fabs(at[0]) > 1.3 || std::fabs(at[1]) > 1.8 || std::fabs(at[2]) > 3.5)
            return false; // (the world, or another car)
        static const bool trace = getenv("GT4_MIRROR_LOG") != nullptr;
        if (static int told = 0; trace && sd.light == 0 && told++ < 60)
            Log("cockpit mirrors: unlit near: pre %u tris %u at %.2f %.2f %.2f prim %x tex %d", sd.pre, sd.indices / 3, at[0], at[1], at[2], p.prim, p.tex);
        if (sd.light == 0 && (sd.pre < 1 || sd.pre > 3))
            return false; // (the world, or another car)
        if (sd.pre > 3 || sd.verts > 1024 || p.tex >= int(f.textures.size()))
            return true;
        dash::CarPiece piece;
        piece.oneSided = sd.cull != 0, piece.over = ((p.prim >> 6) & 1) != 0;
        piece.points.resize(sd.verts);
        native::ShapeDraw lit = sd;
        for (uint32_t v = 0; v < sd.verts; v++)
        {
            dash::CarPoint& o = piece.points[v];
            float q[3];
            ShapePoint(sd, v, q);
            const auto place = [&](const float a[3], bool way, float to[3]) {
                for (int c = 0; c < 3; c++)
                    to[c] = float((way ? 0 : at[c]) + a[0] * ways[0][c] + a[1] * ways[1][c] + a[2] * ways[2][c]);
            };
            place(q, false, o.p);
            uint32_t b[10];
            memcpy(b, g_meshMirror + sd.mesh + v * native::kVertexBytes, 40);
            const bool reflects = sd.light == 6 || sd.light == 9;
            const uint32_t* nb = b + (reflects ? 3 : 6);
            const bool whole = sd.pre == 2 || (sd.pre == 3 && reflects);
            const float n[3] = { whole ? float(int32_t(nb[0])) : std::bit_cast<float>(nb[0]), whole ? float(int32_t(nb[1])) : std::bit_cast<float>(nb[1]), whole ? float(int32_t(nb[2])) : std::bit_cast<float>(nb[2]) };
            place(n, true, o.n);
            if (reflects) // (what shines in it, seen from the mirror's side, not the driver's seat)
            {
                const float from[3] = { std::copysign(0.95f, o.p[0]) - float(at[0]), 0.9f - float(at[1]), -0.6f - float(at[2]) };
                for (int c = 0; c < 3; c++) // (the ways are square to each other)
                {
                    const double l = ways[c][0] * ways[c][0] + ways[c][1] * ways[c][1] + ways[c][2] * ways[c][2];
                    lit.k[10][c] = float((from[0] * ways[c][0] + from[1] * ways[c][1] + from[2] * ways[c][2]) / std::max(l, 1e-20));
                }
            }
            vertex::g_k = lit.k;
            float X, Y, Z, W, S, T, c[4];
            vertex::ShShape(sd.pre, sd.light, b[0], b[1], b[2], b[3], b[4], b[5], b[6], b[7], b[8], b[9], X, Y, Z, W, S, T, c[0], c[1], c[2], c[3]);
            o.s = std::isfinite(S) ? S : 0, o.t = std::isfinite(T) ? T : 0;
            for (int i = 0; i < 4; i++)
                o.c[i] = std::isfinite(c[i]) ? int32_t(std::clamp(c[i], 0.0f, 255.0f)) : 0;
        }
        const uint16_t* ix = reinterpret_cast<const uint16_t*>(g_meshMirror) + sd.index;
        for (uint32_t n = 0; n + 2 < sd.indices; n += 3)
            if (ix[n] < sd.verts && ix[n + 1] < sd.verts && ix[n + 2] < sd.verts)
                piece.order.insert(piece.order.end(), ix + n, ix + n + 3);
        pieces.push_back(std::move(piece));
        g_ownLook.push_back({ p, p.tex >= 0 ? f.textures[size_t(p.tex)] : nullptr });
        return true;
    });
    if (static const bool trace = getenv("GT4_MIRROR_LOG") != nullptr; trace)
        if (static int told = 0; told++ % 120 == 0)
            Log("cockpit mirrors: %zu pieces of the own car", pieces.size());
    dash::OwnCar(std::move(pieces), CarsBehind(f, car, unit, there));
}
void MirrorPrims(hal::GsFrame& f)
{
    if (!Cockpits()) // (here and below: each looks at every one of a picture's prims, 5 % of a race's frame rate in all on an old PC)
        return;
    using namespace mirrors;
    constexpr uint64_t mark = uint64_t(kLeft) | uint64_t(kLeft + kWide - 1) << 16 | uint64_t(kTop) << 32 | uint64_t(kTop + kHigh - 1) << 48;
    // A frame can close amid the picture (its rest is then the first thing in the next) and can hold the start of another after
    // that: each is wiped where it begins and nowhere else, or the sky and the road, which come first, were gone for a picture.
    // Another has begun when the view ahead was drawn since, a thousand of the game's shapes; at night it draws some hundred
    // others amid one, none of them shapes
    static size_t since = SIZE_MAX / 2; // (the game's shapes since the last of the world behind, of the frames before too)
    if (!Drawn())
    {
        since = SIZE_MAX / 2;
        return;
    }
    static std::vector<size_t> begins;
    begins.clear();
    size_t n = 0;
    for (size_t k = 0; k < f.prims.size(); k++)
    {
        hal::GsPrim& p = f.prims[k];
        if (p.IsLocalCopy() || (p.scissor & 0x07FF07FF07FF07FFull) != mark)
        {
            since += Gt4Shape(f, p);
            continue;
        }
        if (since > 200)
            begins.push_back(k);
        since = 0, n++;
        p.frame = (p.frame & ~0x1FFull) | kFramePage, p.zbuf = (p.zbuf & ~0x1FFull) | kDepthPage;
    }
    if (static const bool trace = getenv("GT4_MIRROR_LOG") != nullptr; trace && n)
        if (static int told = 0; told++ % 120 == 0 || begins.size() != 1)
            Log("cockpit mirrors: %zu of %zu primitives are the world behind, %zu pictures begin, the first at %zd, view %d", n, f.prims.size(), begins.size(), begins.empty() ? ptrdiff_t(-1) : ptrdiff_t(begins[0]), int(f.view));
    // (nothing nearer or brighter left of the last one)
    for (size_t b = begins.size(); b-- > 0;)
    {
        hal::GsPrim c = f.prims[begins[b]];
        c.type = 6, c.count = 2, c.prim = 6, c.tex = c.fbTex = c.memIdx = c.memPal = c.memIdxFbp = c.memClutFbp = c.pack = -1;
        c.frame &= 0xFFFFFFFFull, c.zbuf &= 0xFFFFFFFFull, c.test = 1ull << 16 | 1ull << 17, c.batch = 0;
        for (int k = 0; k < 2; k++)
            c.v[k] = {}, c.v[k].x = float(k ? kLeft + kWide : kLeft), c.v[k].y = float(k ? kTop + kHigh : kTop), c.v[k].z = 0, c.v[k].rgba = 0x80000000u, c.v[k].q = 1;
        f.prims.insert(f.prims.begin() + ptrdiff_t(begins[b]), c);
    }
}
// (apart from it: MirrorPrims may run ahead on a thread of its own, GsPrepareWith, and this uses what the renderer draws with)
void MirrorOwnCar(hal::GsFrame& f)
{
    if (!Cockpits() || !mirrors::Drawn())
        return;
    using namespace mirrors;
    OwnCarAside(f, uint64_t(kLeft) | uint64_t(kLeft + kWide - 1) << 16 | uint64_t(kTop) << 32 | uint64_t(kTop + kHigh - 1) << 48);
}

// The sun over the car the eye is in (cabin_sun.inl): from the picture's own view to the car's space, and that to the map
struct SunWays { bool on = false, again = false; float at[3][4], strong[3]; };
static SunWays g_sunWays;
static SunWays SunOver(const hal::GsFrame& f, bool turned)
{
    if (!g_sunDraws.empty()) // (a frame's other pictures: as the first)
    {
        SunWays same = g_sunWays;
        same.again = true;
        return same;
    }
    SunWays w;
    static const float asked = getenv("GT4_CABIN_SUN") ? float(atof(getenv("GT4_CABIN_SUN"))) : -1.0f;
    const float much = asked >= 0 ? asked : GetSettings().cockpitSun ? 1.0f : 0.0f;
    float v[3]; // (x right, y up, z ahead)
    if (much <= 0 || g_insideRun.empty() || !SsLightSunGet(MultiviewCount() > 1 ? f.view : -1, v))
        return w;
    const auto& k = f.shapes[f.prims[g_insideRun[0]].shapeIndex].k;
    double z[3], x[3], y[3];
    const auto unit = [](double* a) { const double l = std::max(std::sqrt(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]), 1e-12); for (int i = 0; i < 3; i++) a[i] /= l; };
    const auto dot = [](const double* a, const double* b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; };
    for (int i = 0; i < 3; i++)
        z[i] = k[i][3], x[i] = k[i][0] * (k[4][0] < 0 ? -1.0 : 1.0), y[i] = k[i][1] * (k[4][1] < 0 ? 1.0 : -1.0);
    unit(z);
    const double xz = dot(x, z), yz = dot(y, z);
    for (int i = 0; i < 3; i++)
        x[i] -= xz * z[i], y[i] -= yz * z[i];
    unit(x), unit(y);
    double s[3]; // towards the sun, the car's space
    for (int i = 0; i < 3; i++)
        s[i] = (x[i] * v[0] + y[i] * v[1] + z[i] * v[2]) * (turned && i != 1 ? -1.0 : 1.0);
    if (static const char* at = getenv("GT4_CABIN_SUN_AT"); at) // (tests: towards the sun in the car, "x,y,z")
        sscanf(at, "%lf,%lf,%lf", &s[0], &s[1], &s[2]);
    unit(s);
    static const bool log = getenv("GT4_CABIN_SUN_LOG") != nullptr;
    if (static uint64_t n = 0; log && n++ % 60 == 0)
        Log("cabin sun: view %d: %.3f %.3f %.3f in the view, %.3f %.3f %.3f in the car, light %.3f", f.view, v[0], v[1], v[2], s[0], s[1], s[2], g_insideBright);
    // (GT4 darkens a car under trees and bridges and in tunnels, to a quarter .. 0.58 of its full light: no sun there)
    const float day = std::clamp((g_insideBright - 0.60f) / 0.35f, 0.0f, 1.0f), up = std::clamp(float(s[1]) * 4.0f, 0.0f, 1.0f);
    if (day * up <= 0)
        return w;
    // the map's ways: across, up and away from the sun
    double a[3] = { s[2], 0, -s[0] }, b[3];
    unit(a);
    b[0] = s[1] * a[2] - s[2] * a[1], b[1] = s[2] * a[0] - s[0] * a[2], b[2] = s[0] * a[1] - s[1] * a[0];
    const double mid[3] = { 0, 0.6, double(g_insideEye[2]) - 0.15 };
    constexpr double kAcross = 3.0, kDeep = 4.0;
    for (int i = 0; i < 3; i++)
        w.at[0][i] = float(a[i] / kAcross), w.at[1][i] = float(b[i] / kAcross), w.at[2][i] = float(-s[i] / kDeep);
    w.at[0][3] = float(0.5 - dot(a, mid) / kAcross), w.at[1][3] = float(0.5 - dot(b, mid) / kAcross), w.at[2][3] = float(0.5 + dot(s, mid) / kDeep);
    // (a low sun's is warmer)
    const float low = 1 - std::clamp(float(s[1]) * 1.6f, 0.0f, 1.0f);
    w.on = true, w.strong[0] = much * day * up, w.strong[1] = w.strong[0] * (0.95f - 0.12f * low), w.strong[2] = w.strong[0] * (0.86f - 0.30f * low);
    g_sunWays = w;
    return w;
}
static void SunOnPart(const SunWays& w, const dash::Part& p, const native::ShapeDraw& s, size_t shape)
{
    if (p.mirror || p.car >= 0)
        return;
    const bool detail = p.stuff && GetSettings().cockpitDetail;
    const bool lit = w.on && !p.lever && !p.wheel; // (an open car's, moving with GT4's: their place in the map is not known)
    if (!lit && !detail)
        return;
    SunLit l;
    if (detail && s.light == 2)
    {
        const float way = std::sqrt(s.k[7][0] * s.k[7][0] + s.k[8][0] * s.k[8][0] + s.k[9][0] * s.k[9][0]);
        for (int i = 0; i < 3; i++)
            l.key[i] = way > 1e-6f ? s.k[7 + i][0] / way * std::clamp(g_insideBright, 0.02f, 1.0f) : 0.0f;
        l.stuff = p.stuff, l.gloss = p.gloss;
    }
    if (!lit)
    {
        if (s.light == 2)
            g_sunOf.resize(std::max(g_sunOf.size(), shape + 1), -1), g_sunOf[shape] = int32_t(g_sunLit.size()), g_sunLit.push_back(l);
        return;
    }
    for (int r = 0; r < 3; r++) // (the part's points to the car's, those to the map)
        for (int c = 0; c < 4; c++)
            l.at[r][c] = w.at[r][0] * p.at[0][c] + w.at[r][1] * p.at[1][c] + w.at[r][2] * p.at[2][c] + (c == 3 ? w.at[r][3] : 0);
    if (!p.blend && !p.cut && !w.again)
    {
        SunDraw d;
        std::memcpy(d.at, l.at, sizeof d.at);
        d.mesh = kDashAt + p.mesh, d.index = (kDashAt + p.index) / 2, d.indices = p.indices;
        g_sunDraws.push_back(d);
    }
    if (s.light != 2)
        return;
    for (int c = 0; c < 3; c++)
        l.colour[c] = s.k[11][c] / 255 * 2.3f * w.strong[c] * p.sun;
    g_sunOf.resize(std::max(g_sunOf.size(), shape + 1), -1);
    g_sunOf[shape] = int32_t(g_sunLit.size()), g_sunLit.push_back(l);
}

// The car's windows as the glass they are, seen from inside: GT4 has them as see-through pieces with the pillars and frames
// printed on them, drawn from outside alone. Their whole shapes, before the cabin's lists take triangles away
struct Pane { native::ShapeDraw shape; hal::GsPrim prim; bool half; };
static std::vector<Pane> g_panes;
static bool g_panesDrawn = false; // (in the last picture: a cut one with few of the car's pieces has no cabin, and so no glass)
// GT4 sometimes closes a frame amid the car: that picture has none of the windows, or one, and the glass was gone for it. Those of
// the last whole one stand in, each where the pieces are now that lay with it then (by their meshes)
struct PaneWas { Pane pane; std::vector<uint32_t> with; };
static void PanesStandIn(const hal::GsFrame& f)
{
    static std::vector<PaneWas> was;
    static ULONGLONG at = 0;
    static size_t whole = 0, cut = 0; // (the car's pieces in a whole picture, and in the cut one before this: the rest of it comes
    // next, over the same picture, and has its glass already)
    constexpr size_t kPose = sizeof(float) * 4 * 5; // (k's first rows: where the piece is, and the view)
    if (g_insideRun.empty())
        return;
    const ULONGLONG now = GetTickCount64();
    const size_t run = g_insideRun.size(), last = std::exchange(cut, 0), before = std::exchange(g_panesDrawn, false) ? last : 0;
    if (before && run < whole && before + run <= whole + 2 && now - at <= 250)
    {
        g_panes.clear();
        return;
    }
    if ((g_panes.size() >= was.size() && run + 2 >= whole) || now - at > 250)
    {
        whole = run, at = now, was.clear();
        for (const Pane& pane : g_panes)
        {
            PaneWas w{ pane, {} };
            for (const size_t k : g_insideRun)
                if (const native::ShapeDraw& s = f.shapes[f.prims[k].shapeIndex]; s.pre == pane.shape.pre && std::memcmp(s.k, pane.shape.k, kPose) == 0)
                    w.with.push_back(s.mesh);
            std::sort(w.with.begin(), w.with.end());
            was.push_back(std::move(w));
        }
        return;
    }
    if (run + 2 < whole)
        cut = run;
    for (const PaneWas& w : was)
    {
        if (std::any_of(g_panes.begin(), g_panes.end(), [&](const Pane& p) { return p.shape.mesh == w.pane.shape.mesh && p.shape.index == w.pane.shape.index; }))
            continue;
        for (const size_t k : g_insideRun)
        {
            const native::ShapeDraw& s = f.shapes[f.prims[k].shapeIndex];
            if (s.pre != w.pane.shape.pre || !std::binary_search(w.with.begin(), w.with.end(), s.mesh))
                continue;
            Pane p = w.pane;
            std::memcpy(p.shape.k, s.k, kPose);
            const hal::GsPrim& now_ = f.prims[k]; // (the buffers of this picture: they are taken in turn)
            p.prim.frame = (p.prim.frame & ~0x1FFull) | (now_.frame & 0x1FF), p.prim.zbuf = now_.zbuf, p.prim.scissor = now_.scissor, p.prim.xyoffset = now_.xyoffset;
            g_panes.push_back(p);
            break;
        }
    }
    if (static const bool trace = getenv("GT4_INSIDE_LOG") != nullptr; trace)
        Log("glass: %zu of %zu pieces stand in a cut picture (%zu in the run)", g_panes.size(), was.size(), g_insideRun.size());
}
static void CollectPanes(const hal::GsFrame& f)
{
    g_panes.clear();
    dash::DeckTop top;
    if (g_insideCabin == SIZE_MAX || !GetSettings().cockpitGlass || !dash::Deck(top))
        return;
    for (const size_t k : g_insideRun)
    {
        const hal::GsPrim& p = f.prims[k];
        const native::ShapeDraw& sd = f.shapes[p.shapeIndex];
        if (!((p.prim >> 6) & 1) || sd.light < 1 || sd.light > 4 || p.tex < 0 || sd.pre > 2 || sd.indices < 6)
            continue;
        const float to = sd.pre ? 1.0f / g_insideUnit : 1.0f;
        float hi = -1e9f, wide = 0;
        for (uint32_t v = 0; v < sd.verts; v++)
        {
            float q[3];
            ShapePoint(sd, v, q);
            hi = std::max(hi, q[1] * to), wide = std::max(wide, std::fabs(q[0] * to));
        }
        if (hi < top.y + 0.12f || wide < 0.3f) // (not by the eye's height: the head moves, and a pane came and went with it)
            continue;
        g_panes.push_back({ sd, p, InsideOf(p.shapeIndex) == 3 });
    }
    static const bool trace = getenv("GT4_INSIDE_LOG") != nullptr;
    if (static size_t was = 0; trace && was != g_panes.size())
        Log("glass: %zu pieces were %zu, of %zu in the run; view %d, %zu prims in the picture", g_panes.size(), was, g_insideRun.size(), f.view, f.prims.size()), was = g_panes.size();
    PanesStandIn(f);
}
// The panes put after the car's pieces. The shader (gs.hlsl, kind 10) wants: the dashboard's top, how bright it is outside
static void PanePictures(hal::GsFrame& f, const SunWays& sun, bool turned, std::vector<hal::GsPrim>& out)
{
    static const float much = getenv("GT4_CABIN_GLASS") ? float(atof(getenv("GT4_CABIN_GLASS"))) : 1.0f; // (tests: 0 none, 5 plain to see)
    dash::DeckTop top;
    if (much <= 0 || g_panes.empty() || !dash::Deck(top))
        return;
    if (static const bool trace = getenv("GT4_INSIDE_LOG") != nullptr; trace)
        if (static const void* of = nullptr; of != top.picture.get())
            of = top.picture.get(), Log("glass: %zu window pieces, light %.2f, outside %.2f, sun %d", g_panes.size(), top.light, g_insideBright, int(sun.on));
    g_panesDrawn = true;
    float sky[3];
    const bool daylight = SsLightSunGet(MultiviewCount() > 1 ? f.view : -1, sky); // (a night course has no sun)
    const int picture = int(f.textures.size());
    f.textures.push_back(top.picture);
    for (const Pane& pane : g_panes)
    {
        native::ShapeDraw s = pane.shape;
        const float unit = s.pre ? 1.0f / g_insideUnit : 1.0f, way = pane.half != turned ? -1.0f : 1.0f;
        SunLit l;
        for (int r = 0; r < 3 && sun.on; r++)
            for (int c = 0; c < 4; c++)
                l.at[r][c] = sun.at[r][c] * (c == 3 ? 1.0f : c == 1 ? unit : unit * way);
        for (int c = 0; c < 3; c++)
            l.colour[c] = sun.on ? sun.strong[c] : 0.0f;
        l.key[0] = top.y, l.key[1] = top.back, l.key[2] = top.front;
        l.stuff = float(cabin::Live::kPane), l.gloss = unit * way;
        // (lit: one colour all over: how light the dashboard is, and outside; how much of the effect in its alpha)
        for (int i = 7; i < 23; i++)
            s.k[i][0] = s.k[i][1] = s.k[i][2] = s.k[i][3] = 0;
        // (it is the sky that lights a dashboard's top. At night there is none, and the cabin is drawn lighter than it would be, to
        // be seen at all: a trace, the same under each street lamp, or the glass would flash with them)
        const float real = daylight ? std::clamp(g_insideBright, 0.02f, 1.0f) : 0.32f;
        s.k[10][0] = top.light * real * real * 255, s.k[10][1] = real * 255, s.k[15][0] = s.k[15][1] = s.k[15][2] = 255;
        s.k[10][3] = std::min(much * 20, 127.0f), s.k[15][3] = 255;
        s.light = 2, s.cull = 0, s.clips = 0, s.pad = kOursMark, s.alphaMin = 0;
        hal::GsPrim q = pane.prim;
        q.shapeIndex = uint32_t(f.shapes.size());
        q.prim = (q.prim & ~0x70u) | 0x50;
        q.tex = picture, q.fbTex = q.memIdx = q.memPal = q.memIdxFbp = q.memClutFbp = q.pack = -1;
        q.tex0 = (q.tex0 & 0x3FFFull) | 16ull << 14 | uint64_t(std::bit_width(top.picture->w - 1)) << 26 | uint64_t(std::bit_width(top.picture->h - 1)) << 30 | 1ull << 34, q.tex1 = 1ull << 5 | 1ull << 6, q.clamp = 5;
        q.alpha = 0x44, q.test = 5ull << 16, q.zbuf |= 1ull << 32;
        g_sunOf.resize(std::max(g_sunOf.size(), f.shapes.size() + 1), -1);
        g_sunOf[f.shapes.size()] = int32_t(g_sunLit.size()), g_sunLit.push_back(l);
        f.shapes.push_back(s), out.push_back(q);
    }
}

// The cockpit view's dashboard (host/cockpit_dash.h) put among the picture's shapes, right after the car's own: its parts as
// native shapes of our own meshes, which lie in the mesh buffer after GT4's and the livery's (kDashAt).
// The instruments lit with the car's lamps, in Rygar Edition's night (envlight.h). That is laid over the finished world, and the
// dials with it: so what is lit of them is drawn once more behind the world's mark, added to what is there, as the cars' lamps are (gs.cpp, LampsAgain)
struct DialLit { native::ShapeDraw shape; hal::GsPrim prim; std::shared_ptr<const hal::GsTexture> tex; };
struct DialsLit { uint32_t first = 0; std::vector<DialLit> all; }; // one picture's; first: the first one's shape as it stands in the world
static std::vector<DialsLit> g_dialsLit;                            // this frame's
static void DialKeep(DialsLit& to, const hal::GsFrame& f, const native::ShapeDraw& s, const hal::GsPrim& q, const dash::Part& p)
{
    DialLit d{ s, q, q.tex >= 0 ? f.textures[size_t(q.tex)] : nullptr };
    if (p.nightPicture >= 0)
        if (auto t = dash::Picture(p.nightPicture))
            d.tex = std::move(t);
    for (int c = 0; c < 3; c++)
        d.shape.k[7][c] = p.night[c];
    // (a millimetre nearer, for depths that are not to the last bit the same, with msaa. Z is a W + b, the depth a + b / W)
    float along = 0, length = 0, (&k)[23][4] = d.shape.k;
    for (int r = 0; r < 3; r++)
        along += k[r][2] * k[r][3], length += k[r][3] * k[r][3];
    if (length > 0)
        k[3][2] += (k[3][2] - along / length * k[3][3]) * 0.0015f;
    const bool cut = (q.prim >> 6) & 1;                  // over what is there by its picture's alpha
    d.prim.prim |= 0x40, d.prim.alpha = cut ? 0x48ull : 0x68ull | 128ull << 32; // Cs As + Cd, or all of Cs + Cd
    d.prim.zbuf |= 1ull << 32;                           // no depth of its own
    if (to.all.empty())
        to.first = q.shapeIndex;
    to.all.push_back(std::move(d));
}
static void LitDials(hal::GsFrame& f)
{
    static DialsLit kept; // (a frame can end between the car and the mark: the next one begins with it)
    static ULONGLONG keptAt = 0;
    const ULONGLONG now = GetTickCount64();
    std::vector<std::pair<size_t, const DialsLit*>> at;
    static std::vector<float> strong;
    strong.clear();
    const DialsLit* last = now - keptAt < 100 && !kept.all.empty() ? &kept : nullptr;
    for (size_t k = 0, next = 0; k < f.prims.size(); k++)
    {
        const hal::GsPrim& p = f.prims[k];
        if (p.type == native::kPrimShape && next < g_dialsLit.size() && p.shapeIndex == g_dialsLit[next].first)
            last = &g_dialsLit[next++];
        else if (p.Mark() == hal::GsPrim::kMarkWorldDrawn)
        {
            if (const float s = last ? envlight::Dials(p.MarkId()) : 0.0f; s > 0)
                at.push_back({ k + 1, last }), strong.push_back(s);
            last = nullptr;
        }
    }
    for (size_t n = at.size(); n-- > 0;)
    {
        static std::vector<hal::GsPrim> add;
        add.clear();
        for (const DialLit& d : at[n].second->all)
        {
            hal::GsPrim q = d.prim;
            q.shapeIndex = uint32_t(f.shapes.size());
            if (d.tex)
            {
                const auto t = std::find(f.textures.begin(), f.textures.end(), d.tex);
                q.tex = int(t - f.textures.begin());
                if (t == f.textures.end())
                    f.textures.push_back(d.tex);
            }
            f.shapes.push_back(d.shape), add.push_back(q);
            for (int c = 0; c < 3; c++)
                f.shapes.back().k[7][c] *= strong[n];
        }
        f.prims.insert(f.prims.begin() + ptrdiff_t(at[n].first), add.begin(), add.end());
        for (size_t& k : g_insideRun)
            k += k >= at[n].first ? add.size() : 0;
        if (g_insideCabin != SIZE_MAX && g_insideCabin >= at[n].first)
            g_insideCabin += add.size();
    }
    g_insideSkip.resize(std::max(g_insideSkip.size(), f.shapes.size()), 0);
    if (last && last != &kept) // (its mark is still to come)
        kept = *last, keptAt = now;
    else if (!last)
        keptAt = 0;
}
static void CockpitPicture(hal::GsFrame& f) // (InsideCar has looked at it)
{
    // pieces of which only some triangles stay: the first run of them in its own shape, a shape more for each other one
    static std::vector<std::pair<size_t, hal::GsPrim>> more;
    more.clear();
    // GT4 paints pillars and frames on its windows' glass: from the seat they were grey ghosts beside our cabin's own (the glass's
    // shine is another piece, and stays). Some are black pictures with the rest cut out, unlit, and not blended (the post of the
    // Toyota 2000GT's front quarter windows, a flat bar across them from in here)
    static const bool posts = !getenv("GT4_INSIDE_POSTS") || atoi(getenv("GT4_INSIDE_POSTS")); // (tests: 0 leaves these)
    if (g_insideCabin != SIZE_MAX)
        for (const size_t k : g_insideRun)
        {
            const hal::GsPrim& p = f.prims[k];
            const native::ShapeDraw& sd = f.shapes[p.shapeIndex];
            if (sd.light > 4 || p.tex < 0 || InsideOf(p.shapeIndex) < 2)
                continue;
            if (!((p.prim >> 6) & 1) && (!posts || sd.light != 0 || !(p.test & 1) || LiveryTexLook(f, p).solid > 0.25f))
                continue;
            const float to = sd.pre >= 1 && sd.pre <= 3 ? 1.0f / g_insideUnit : 1.0f;
            for (uint32_t v = 0; v < sd.verts; v++)
            {
                float q[3];
                ShapePoint(sd, v, q);
                if (q[1] * to > g_insideEye[1] - 0.05f)
                {
                    if (static const bool trace = getenv("GT4_INSIDE_LOG") != nullptr; trace && !((p.prim >> 6) & 1))
                        if (static std::unordered_set<uint32_t> seen; seen.insert(sd.indices).second)
                            Log("inside: post: a cut-out piece of %u triangles is left out, picture %016llx", sd.indices / 3, (unsigned long long)LiveryTexLook(f, p).hash);
                    g_insideSkip[p.shapeIndex] = 1;
                    break;
                }
            }
        }
    CollectPanes(f);
    for (const InsideTrim& s : g_insideTrim)
    {
        const hal::GsPrim p = f.prims[s.prim];
        const native::ShapeDraw whole = f.shapes[p.shapeIndex];
        for (size_t n = 0; n < s.runs.size(); n++)
        {
            native::ShapeDraw q = whole;
            q.index += s.runs[n].first, q.indices = s.runs[n].second;
            if (n == 0)
            {
                f.shapes[p.shapeIndex] = q;
                continue;
            }
            const uint8_t inside = InsideOf(p.shapeIndex);
            hal::GsPrim r = p;
            r.shapeIndex = uint32_t(f.shapes.size());
            f.shapes.push_back(q), more.push_back({ s.prim, r });
            g_insideSkip.resize(f.shapes.size(), 0), g_insideSkip[r.shapeIndex] = inside;
        }
    }
    g_insideTrim.clear();
    // GT4 draws its bodywork's outer side alone, so from the seat the road shone through wings and bonnet wherever our cabin does not
    // reach them: their inner sides too, black about the cabin and with the paint ahead of the windscreen (gs.hlsl). What is seen past the cabin is then the glass or the inside of the bodywork
    static const bool backs = !getenv("GT4_BODY_BACKS") || atoi(getenv("GT4_BODY_BACKS")) != 0; // (tests: 0 none)
    if (backs)
    {
        if (!dash::DoorMirrorsAt(g_backMirrors)) // (a mirror's thin shell has nothing to hide)
            g_backMirrors[0] = 1e9f;
        const auto back = [&](size_t k, const hal::GsPrim& p) {
            const native::ShapeDraw& sd = f.shapes[p.shapeIndex];
            // (the solid ones, and the paint's shine over them: blended, where they have marked the picture, DATE)
            const bool shine = ((p.prim >> 6) & 1) && sd.light == 6 && ((p.test >> 14) & 1) && InsideOf(p.shapeIndex) != 1;
            if (!shine && (InsideOf(p.shapeIndex) < 2 || ((p.prim >> 6) & 1) || ((p.zbuf >> 32) & 1)))
                return;
            if (!sd.cull || sd.pad || !((p.test >> 16) & 1))
                return;
            native::ShapeDraw q = sd;
            q.cull = uint8_t(3 - q.cull), q.pad = uint8_t(kBackMark + (InsideOf(p.shapeIndex) == 3) + (!shine && p.tex >= 0 && LiveryTexLook(f, p).solid < 0.75f) * 4);
            hal::GsPrim r = p;
            r.shapeIndex = uint32_t(f.shapes.size());
            f.shapes.push_back(q), more.push_back({ k, r });
        };
        for (const size_t k : g_insideRun)
            back(k, hal::GsPrim(f.prims[k]));
        for (size_t n = 0, all = more.size(); n < all; n++)
            if (f.shapes[more[n].second.shapeIndex].pad == 0)
                back(more[n].first, hal::GsPrim(more[n].second));
        g_insideSkip.resize(f.shapes.size(), 0);
    }
    size_t cabinAt = SIZE_MAX, cabinMany = 0;
    struct Last // (however this ends)
    {
        hal::GsFrame& f;
        size_t &at, &many;
        ~Last()
        {
            std::stable_sort(more.begin(), more.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
            for (const auto& [k, p] : more)
                f.prims.insert(f.prims.begin() + ptrdiff_t(k + 1 + (k >= at ? many : 0)), p);
        }
    } last{ f, cabinAt, cabinMany };
    // (a frame closed amid the car, its picture in two parts: the cabin is drawn once, with the one that has more of the car to
    // tell its light and paint by)
    static bool drew = false, amid = false;
    const bool rest = drew && amid && !g_insideRun.empty() && g_insideRun.front() <= 8;
    amid = !g_insideRun.empty() && f.view < 0 && f.prims.size() - g_insideRun.back() <= 8;
    if (g_insideRun.empty() || SeatLooksBack())
        return;
    if (f.view < 0 && (rest || g_insidePart))
    {
        drew = rest;
        return;
    }
    // (some cars' first few pieces come in small frames of their own before the rest, the Caterham's: the cabin waits for that one)
    // Known by a few small ones and then the rest: few pieces for longer are the driver looking up, where the cabin went for a second
    if (static size_t most = 0, small_ = 0; f.view < 0)
    {
        static bool parts = false;
        most = std::max(g_insideRun.size(), most - (most > 0));
        if (g_insideRun.size() * 4 < most)
        {
            if (++small_ > 3)
                parts = false;
            if (parts)
                return;
        }
        else
        {
            if (small_)
                parts = small_ <= 3;
            small_ = 0;
        }
    }
    drew = true;
    // a solid piece of the car that is tested and written as depth goes: ours are drawn as it is
    // (a car made from a mod's model, hal/mod_car4.cpp, has its solid ones blended too: then what is lit as paint is)
    size_t like = SIZE_MAX;
    for (const bool blended : { false, true })
        for (const size_t k : g_insideRun)
            if (const hal::GsPrim& p = f.prims[k]; like == SIZE_MAX && InsideOf(p.shapeIndex) == 2 && (blended ? f.shapes[p.shapeIndex].light == 4 : !((p.prim >> 6) & 1)) && ((p.test >> 16) & 7) == 5 && !((p.zbuf >> 32) & 1) && f.shapes[p.shapeIndex].light != 7)
                like = k;
    // (looking up, all of the car that is in the picture can be glass, or what the cabin's list takes away: a Colt '02. Ours take
    // the place, the target and the scissor from it alone)
    if (like == SIZE_MAX && g_insideAny < f.prims.size())
        like = g_insideAny;
    if (like == SIZE_MAX)
        return;
    static std::vector<dash::Part> parts;
    bool turned = false;
    dash::Parts(parts, g_insideEye, g_insideBright, turned);
    float inRoom[3];
    const bool room = dash::Room(inRoom, turned);
    // GT4_INSIDE_LOG=1 (tests): how many of the bodywork's points are in that room: before a crash and after it the same
    if (static const bool trace = getenv("GT4_INSIDE_LOG") != nullptr; trace && room)
        if (static int pictures = 0; ++pictures == 60 || pictures == 3000)
            for (const size_t k : g_insideRun)
            {
                const native::ShapeDraw& sd = f.shapes[f.prims[k].shapeIndex];
                const uint8_t in = InsideOf(f.prims[k].shapeIndex);
                if (in < 2 || f.prims[k].tex < 0)
                    continue;
                const float unit = sd.pre >= 1 && sd.pre <= 3 ? 1.0f / g_insideUnit : 1.0f;
                int many = 0;
                float deep = 0, at[3] = {};
                for (uint32_t n = 0; n < sd.indices; n++)
                {
                    float q[3];
                    ShapePoint(sd, (reinterpret_cast<const uint16_t*>(g_meshMirror) + sd.index)[n], q);
                    q[0] *= unit, q[1] *= unit, q[2] *= in == 3 ? -unit : unit;
                    const float up = q[1] - inRoom[1], over = std::max(up, 0.0f), x = inRoom[0] - 0.9f * over - std::fabs(q[0]);
                    const float z = q[2] - inRoom[2] - (up < -0.12f ? -0.45f : 1.5f * over), back = inRoom[2] + 1.1f - q[2];
                    if (up <= -0.64f || up >= 0.25f || x <= 0 || z <= 0 || back <= 0)
                        continue;
                    many++;
                    if (const float d = std::min({ x, z, back }); d > deep)
                        deep = d, std::copy_n(q, 3, at);
                }
                if (many)
                    Log("inside: room: picture %d: piece light %u of %u triangles: %d corners in it, %.2f m deep at %.2f %.2f %.2f, picture %016llx", pictures, sd.light, sd.indices / 3, many, deep, at[0], at[1], at[2],
                        (unsigned long long)LiveryTexLook(f, f.prims[k]).hash);
            }
    bool liningPainted = false;
    if (static const bool plain = getenv("GT4_INSIDE_TRIM") && !atoi(getenv("GT4_INSIDE_TRIM")); plain || !dash::Lining(g_insideLining, liningPainted)) // (tests: 0 leaves the printed pillars black)
        g_insideLining[0] = g_insideLining[1] = g_insideLining[2] = 0;
    if (parts.empty())
        return;
    const SunWays sun = SunOver(f, turned);
    hal::GsPrim base = f.prims[like];
    base.zbuf &= ~(1ull << 32);
    const native::ShapeDraw car = f.shapes[base.shapeIndex];
    // Depths: all of it nearer than anything of the car's (its blank shell lies just here), yet in its own order: a depth
    // falls with 1 / w, so this is one more plane for the matrix' z column
    const unsigned zpsm = unsigned((base.zbuf >> 24) & 0xF);
    const double zmax = zpsm == 0 ? 4294967295.0 : zpsm == 1 ? 16777215.0 : 65535.0;
    const double metre = g_insideUnit * std::sqrt(double(car.k[0][3]) * car.k[0][3] + double(car.k[1][3]) * car.k[1][3] + double(car.k[2][3]) * car.k[2][3]); // w's
    if (!(metre > 0) || car.k[4][2] == 0)
        return;
    const float za = float((zmax * 0.94 - car.k[5][2]) / car.k[4][2]), zb = float(zmax * 0.05 * 0.06 * metre / car.k[4][2]); // (up to 0.99 at 6 cm: a driver low in the seat, an RX-7's, has an elbow at 12)
    static std::vector<int> pictures; // each part's in the frame's textures
    pictures.assign(4096, -1); // (the driver's from 3072: cockpit_dash.cpp)
    static std::vector<hal::GsPrim> prims, cabin;
    prims.clear(), cabin.clear();
    const float side = turned ? -1.0f : 1.0f;
    const size_t body = std::any_of(parts.begin(), parts.end(), [](const dash::Part& p) { return p.paint; }) ? PaintOf(f, g_insideRun) : SIZE_MAX;
    const native::ShapeDraw bodyShape = body != SIZE_MAX ? f.shapes[f.prims[body].shapeIndex] : f.shapes[f.prims[like].shapeIndex];
    // the door mirrors' own colour: GT4's textures hold it, another for each of the car's paints
    float doorPaint[3] = { 1, 1, 1 };
    {
        uint32_t n = 0, points = 0;
        float at[3], uv[7][2];
        const float way = side / g_insideUnit;
        static struct { float rgb[3], at[3]; uint32_t n, points; } was{}; // (of the last picture: the piece may be in a frame's other part)
        const int many = dash::MirrorPaint(n, points, at, uv);
        if (many > 0 && was.n == n && was.points == points && !memcmp(was.at, at, sizeof at))
            memcpy(doorPaint, was.rgb, sizeof doorPaint);
        if (many > 0)
            for (const size_t k : g_insideRun)
            {
                const hal::GsPrim& p = f.prims[k];
                const native::ShapeDraw& sd = f.shapes[p.shapeIndex];
                if (sd.indices / 3 > n || sd.verts != points || p.tex < 0 || size_t(p.tex) >= f.textures.size() || !f.textures[size_t(p.tex)])
                    continue;
                float q[3];
                ShapePoint(sd, 0, q);
                const hal::GsTexture& t = *f.textures[size_t(p.tex)];
                const float flip = q[0] * way * at[0] < 0 ? -way : way; // (some pieces are drawn with the car turned half round; of some a part is hidden already)
                if (std::fabs(q[0] * flip - at[0]) + std::fabs(q[1] / g_insideUnit - at[1]) + std::fabs(q[2] * flip - at[2]) > 0.015f || !t.w || t.pixels.size() < size_t(t.w) * t.h)
                    continue;
                std::array<std::array<float, 4>, 7> seen; // (how bright, and the colour: the middle one of them counts)
                for (int m = 0; m < many; m++)
                {
                    float sum[3] = {};
                    for (int i = 0; i < 9; i++)
                    {
                        const uint32_t x = uint32_t(std::clamp(int(uv[m][0] * float(t.w)) + i % 3 - 1, 0, int(t.w) - 1)), y = uint32_t(std::clamp(int(uv[m][1] * float(t.h)) + i / 3 - 1, 0, int(t.h) - 1));
                        for (int c = 0; c < 3; c++)
                            sum[c] += float((t.pixels[size_t(y) * t.w + x] >> (8 * c)) & 255) / 9;
                    }
                    seen[size_t(m)] = { sum[0] + sum[1] + sum[2], sum[0], sum[1], sum[2] };
                }
                std::sort(seen.begin(), seen.begin() + many);
                for (int c = 0; c < 3; c++)
                    doorPaint[c] = std::max(seen[size_t(many / 2)][size_t(c) + 1] / 128, 0.03f);
                memcpy(was.rgb, doorPaint, sizeof doorPaint), memcpy(was.at, at, sizeof at), was.n = n, was.points = points;
                break;
            }
    }
    float bodyShine = 0, shineOf[2] = {};
    float bodyPaint[3] = { doorPaint[0], doorPaint[1], doorPaint[2] };
    if (body != SIZE_MAX)
        BodyTint(f, g_insideRun, bodyPaint, shineOf);
    // (what the body reflects: GT4's own layer over it, the picture of what is round the car, drawn over our painted metal too)
    size_t reflects = SIZE_MAX;
    uint32_t layers[2] = {}; // (its triangles: of the layer that leaves out alpha 128 and more, of the one that takes all)
    for (const size_t k : g_insideRun)
        if (const hal::GsPrim& p = f.prims[k]; Gt4Shape(f, p) && f.shapes[p.shapeIndex].light == 6 && p.fbTex >= 0 && (p.alpha & 0xFF) == 0x58 &&
            (layers[(p.test >> 14 & 1) == 0] += f.shapes[p.shapeIndex].indices / 3, reflects == SIZE_MAX || f.shapes[p.shapeIndex].indices > f.shapes[f.prims[reflects].shapeIndex].indices))
            reflects = k;
    // (each piece is in one of the two; what the paint takes on the whole. Eased, as pieces of the car come and go)
    const float layered = float(layers[0] + layers[1]);
    bodyShine = layered > 0 ? (shineOf[0] * float(layers[0]) + shineOf[1] * float(layers[1])) / layered : 0;
    {
        static float eased[4] = {};
        static ULONGLONG seen = 0;
        const ULONGLONG now = GetTickCount64();
        float to[4] = { bodyPaint[0], bodyPaint[1], bodyPaint[2], bodyShine };
        const float by = now - seen > 500 ? 1.0f : 0.04f;
        for (int c = 0; c < 4; c++)
            eased[c] += (to[c] - eased[c]) * by;
        seen = now;
        std::copy(eased, eased + 3, bodyPaint), bodyShine = eased[3];
        for (int c = 0; c < 3 && liningPainted; c++)
            g_insideLining[c] *= bodyPaint[c];
    }
    const hal::GsPrim reflection = reflects != SIZE_MAX ? f.prims[reflects] : hal::GsPrim{};
    const native::ShapeDraw reflectionShape = reflects != SIZE_MAX ? f.shapes[reflection.shapeIndex] : native::ShapeDraw{};
    if (static const bool log = getenv("GT4_INSIDE_LOG") != nullptr; log)
        if (static ULONGLONG at = 0; GetTickCount64() - at > 5000)
        {
            at = GetTickCount64();
            Log("inside: the body's colour: shine %.0f, layers %u %u", bodyShine, layers[0], layers[1]);
            for (int i = 7; i < 16; i++)
                Log("inside: paint k%d light %u: %.2f %.2f %.2f %.2f | reflection %d: %.3f %.3f %.3f %.3f", i, bodyShape.light, bodyShape.k[i][0], bodyShape.k[i][1], bodyShape.k[i][2], bodyShape.k[i][3], reflects != SIZE_MAX,
                    reflectionShape.k[i][0], reflectionShape.k[i][1], reflectionShape.k[i][2], reflectionShape.k[i][3]);
        }
    DialsLit dials;
    for (const dash::Part& p : parts)
    {
        native::ShapeDraw s = car;
        // the part's space to the car's units, then the car's matrix
        for (int c = 0; c < 4; c++)
        {
            for (int i = 0; i < 4; i++)
                s.k[i][c] = g_insideUnit * (side * p.at[0][i] * car.k[0][c] + p.at[1][i] * car.k[1][c] + side * p.at[2][i] * car.k[2][c]) + (i == 3 ? car.k[3][c] : 0);
        }
        for (int i = 0; i < 4 && !p.cabin; i++) // (the car's 3D dashboard has its depth among the car's pieces)
            s.k[i][2] = za * s.k[i][3] + (i == 3 ? zb : 0);
        float ways[3][3] = {}; // the part's own ways in the car, for the light on it
        for (int i = 0; i < 3; i++)
            for (int c = 0; c < 3; c++)
                ways[i][c] = p.at[c][i];
        if (p.lever || p.wheel)
        {
            const uint32_t by = p.lever ? g_insideLever : g_insideWheel;
            if (by >= f.shapes.size())
                continue;
            if (double at[3], w[3][3]; PlaceInCar(f, by, at, w))
                for (int i = 0; i < 3; i++)
                {
                    const double l = std::max(std::sqrt(w[i][0] * w[i][0] + w[i][1] * w[i][1] + w[i][2] * w[i][2]), 1e-12);
                    for (int c = 0; c < 3; c++)
                        ways[i][c] = float(w[i][c] / l) * (c == 1 ? 1.0f : side);
                }
            const auto& k = f.shapes[by].k;
            const float unit = 1.0f / std::max(std::sqrt(k[0][3] * k[0][3] + k[1][3] * k[1][3] + k[2][3] * k[2][3]), 1e-9f); // (its units to the metre)
            for (int i = 0; i < 4; i++)
                for (int c = 0; c < 4; c++)
                    s.k[i][c] = k[i][c] * (i < 3 ? unit : 1.0f);
        }
        s.k[6][0] = s.k[6][1] = s.k[6][2] = 3.0e37f; // (the limits: none)
        for (int i = 7; i < 23; i++)
            s.k[i][0] = s.k[i][1] = s.k[i][2] = s.k[i][3] = 0;
        if (p.own > 0)
        {
            s.light = 7; // (its colour times the first row, at most the second)
            for (int c = 0; c < 3; c++)
                s.k[7][c] = p.own, s.k[8][c] = 255;
            s.k[7][3] = 1, s.k[8][3] = 255;
        }
        else
        {
            // light through the windscreen from above, a little of it back from behind the driver, and its shine
            static const double way[3][3] = { { 0.18, 0.80, -0.57 }, { -0.25, 0.35, 0.90 }, { 0.10, 0.78, 0.62 } };
            s.light = 2;
            const double size = std::sqrt(double(p.at[0][0]) * p.at[0][0] + double(p.at[1][0]) * p.at[1][0] + double(p.at[2][0]) * p.at[2][0]);
            for (int n = 0; n < 3; n++)
                for (int i = 0; i < 3; i++)
                    s.k[7 + i][n] = float((ways[i][0] * way[n][0] + ways[i][1] * way[n][1] + ways[i][2] * way[n][2]) / size);
            for (int c = 0; c < 3; c++)
                s.k[10][c] = p.dark[c], s.k[11][c] = p.key[c], s.k[12][c] = p.fill[c], s.k[13][c] = p.shine[c], s.k[15][c] = 255;
            s.k[10][3] = 128, s.k[15][3] = 255;
            if (p.paint && body != SIZE_MAX)
            {
                Painted(s, bodyShape);
                for (int i = 10; i < 15 && (p.door || p.body); i++)
                    for (int c = 0; c < 3; c++)
                        s.k[i][c] *= p.door ? doorPaint[c] : bodyPaint[c];
            }
        }
        s.pre = 0, s.cull = 0, s.clips = 0, s.pad = kOursMark, s.alphaMin = 128, s.mix = 0;
        s.mesh = kDashAt + p.mesh, s.index = (kDashAt + p.index) / 2, s.indices = p.indices, s.verts = uint16_t(p.verts);
        s.z = s.q = 0;
        hal::GsPrim q = base;
        q.shapeIndex = uint32_t(f.shapes.size());
        q.prim &= ~0x70u; // (no texture, fog or blending)
        q.tex = q.fbTex = q.memIdx = q.memPal = q.memIdxFbp = q.memClutFbp = q.pack = -1;
        if (p.picture >= 0)
        {
            if (size_t(p.picture) >= pictures.size())
                continue;
            int& at = pictures[size_t(p.picture)];
            if (at < 0)
            {
                const auto t = dash::Picture(p.picture);
                if (!t)
                    continue;
                at = int(f.textures.size()), f.textures.push_back(t);
            }
            q.prim |= 0x10, q.tex = at;
            const hal::GsTexture& t = *f.textures[size_t(q.tex)];
            // (32-bit, the colours multiplied, its alpha used; smooth, not repeated)
            q.tex0 = (q.tex0 & 0x3FFFull) | 16ull << 14 | uint64_t(std::bit_width(t.w - 1)) << 26 | uint64_t(std::bit_width(t.h - 1)) << 30 | 1ull << 34;
            q.tex1 = 1ull << 5 | 1ull << 6, q.clamp = p.repeat ? 0 : 5;
        }
        if (p.car >= 0) // (the car itself in a door mirror: as GT4 draws that piece)
        {
            if (size_t(p.car) >= g_ownLook.size())
                continue;
            const OwnLook& look = g_ownLook[size_t(p.car)];
            q.prim |= look.prim.prim & 0x50, q.tex0 = look.prim.tex0, q.tex1 = look.prim.tex1, q.clamp = look.prim.clamp, q.alpha = look.prim.alpha, q.texa = look.prim.texa, q.pack = look.prim.pack;
            q.zbuf |= look.prim.zbuf & 1ull << 32;
            if (look.tex)
                q.tex = int(f.textures.size()), f.textures.push_back(look.tex);
            else if (look.prim.fbTex >= 0)
                q.fbTex = look.prim.fbTex;
            else
                q.prim &= ~0x10u;
        }
        if (p.mirror) // (a glass: the world behind, its colours alone; its points' places there are GS pixels / 1024)
            q.prim |= 0x10, q.fbTex = int(mirrors::kFramePage * 32), q.tex0 = uint64_t(mirrors::kFramePage * 32) | 10ull << 14 | 10ull << 26 | 10ull << 30, q.tex1 = 1ull << 5 | 1ull << 6, q.clamp = 5, q.pack = -1;
        q.test = 5ull << 16; // (depth: as near or nearer)
        if (p.car >= 0)
            q.test |= g_ownLook[size_t(p.car)].prim.test & 0x3FFF, s.alphaMin = 0;
        if (p.blend)
            q.prim |= 0x40, q.alpha = 0x44, q.test |= 1 | 5 << 1 | 6 << 4; // (over what is there by its alpha; nothing at all where it is clear)
        else if (p.cut)
            q.test |= 1 | 5 << 1 | 64 << 4;
        q.v[0].x = q.v[0].y = 0, q.v[1].x = float(((q.scissor >> 16) & 0x7FF) + 1), q.v[1].y = float(((q.scissor >> 48) & 0x7FF) + 1);
        s.box[0] = s.box[1] = 0, s.box[2] = s.box[3] = 4096;
        if (p.cabin)
            SunOnPart(sun, p, s, f.shapes.size());
        const bool shines = p.body && p.coat && p.cabin && !p.blend && !p.cut && reflects != SIZE_MAX && bodyShine > 0;
        if (shines) // (as GT4's paint: its alpha is how much of the reflection it takes)
            s.k[10][3] = std::min(bodyShine, 127.0f), s.k[11][3] = s.k[12][3] = s.k[13][3] = s.k[14][3] = 0, s.k[15][3] = 127, s.alphaMin = 0;
        if (p.own > 0 && p.night[0] + p.night[1] + p.night[2] > 0)
            DialKeep(dials, f, s, q, p);
        f.shapes.push_back(s), (p.cabin ? cabin : prims).push_back(q);
        if (shines)
        {
            const float way[3] = { side, 1, side };
            s.light = 6, s.mesh = kDashAt + p.coat;
            for (int i = 0; i < 3; i++)
                for (int c = 0; c < 4; c++)
                    s.k[7 + i][c] = way[i] * reflectionShape.k[7 + i][c];
            for (int c = 0; c < 3; c++) // (the eye, in metres)
                s.k[10][c] = way[c] * reflectionShape.k[10][c] / g_insideUnit;
            s.k[10][3] = 0;
            for (int i = 11; i < 16; i++)
                for (int c = 0; c < 4; c++)
                    s.k[i][c] = reflectionShape.k[i][c];
            hal::GsPrim over = reflection;
            over.shapeIndex = uint32_t(f.shapes.size());
            memcpy(over.v, q.v, sizeof q.v);
            f.shapes.push_back(s), cabin.push_back(over);
        }
    }
    if (!cabin.empty())
    {
        static std::vector<hal::GsPrim> panes;
        panes.clear();
        PanePictures(f, sun, turned, panes);
        prims.insert(prims.begin(), panes.begin(), panes.end());
    }
    if (!dials.all.empty())
        g_dialsLit.push_back(std::move(dials));
    g_insideSkip.resize(f.shapes.size(), 0);
    f.prims.insert(f.prims.begin() + ptrdiff_t(*std::max_element(g_insideRun.begin(), g_insideRun.end())) + 1, prims.begin(), prims.end());
    // (the 3D dashboard where the car's own was: what is see-through at its edges, as the steering wheel, comes after it)
    if (!cabin.empty())
    {
        cabinAt = g_insideCabin < f.prims.size() ? g_insideCabin : *std::min_element(g_insideRun.begin(), g_insideRun.end()), cabinMany = cabin.size();
        f.prims.insert(f.prims.begin() + ptrdiff_t(cabinAt), cabin.begin(), cabin.end());
    }
}

// The world behind (MirrorPrims) is a thousand primitives and more, among which nothing of the cockpit's, nor a car near enough
// to see into, need be looked for: out of the picture's list while that is done, and back where it was. Each run of it leaves
// its first one, the picture's clearing, to mark the place
struct WorldBehindAside
{
    hal::GsFrame& f;
    static std::vector<hal::GsPrim>& Kept() { static std::vector<hal::GsPrim> kept; return kept; }
    static std::vector<size_t>& Many() { static std::vector<size_t> many; return many; } // how many each run has
    static bool Behind(const hal::GsPrim& p) { return !p.IsLocalCopy() && (p.frame & 0x1FF) == mirrors::kFramePage; }
    static bool Mark(const hal::GsPrim& p) { return Behind(p) && p.type == 6; }
    explicit WorldBehindAside(hal::GsFrame& f) : f(f)
    {
        Kept().clear(), Many().clear();
        if (!mirrors::Drawn())
            return;
        size_t to = 0, n = f.prims.size();
        for (size_t k = 0; k < n;)
        {
            const bool mark = Mark(f.prims[k]);
            if (to != k)
                f.prims[to] = std::move(f.prims[k]);
            to++, k++;
            if (!mark)
                continue;
            const size_t before = Kept().size();
            for (; k < n && Behind(f.prims[k]) && !Mark(f.prims[k]); k++)
                Kept().push_back(std::move(f.prims[k]));
            Many().push_back(Kept().size() - before);
        }
        f.prims.erase(f.prims.begin() + ptrdiff_t(to), f.prims.end());
    }
    ~WorldBehindAside()
    {
        if (Kept().empty())
            return;
        size_t run = Many().size(), from = Kept().size(), k = f.prims.size(), to = k + from;
        std::vector<std::pair<size_t, size_t>> moved; // (after the primitive at .first: .second more)
        f.prims.resize(to);
        while (k-- > 0) // (from the back: each goes to its new place once)
        {
            const bool mark = run > 0 && Mark(f.prims[k]);
            if (mark)
            {
                run--, moved.push_back({ k, Many()[run] });
                for (size_t n = Many()[run]; n-- > 0;)
                    f.prims[--to] = std::move(Kept()[--from]);
            }
            if (--to != k)
                f.prims[to] = std::move(f.prims[k]);
        }
        const auto now = [&](size_t& at) {
            size_t more = 0;
            for (const auto& [k, n] : moved)
                more += at > k ? n : 0;
            at += more;
        };
        for (size_t& at : g_insideRun)
            now(at);
        if (g_insideCabin != SIZE_MAX)
            now(g_insideCabin);
    }
};
// The people in closed cars are flat black figures, a picture turned to the camera: a rally car's co-driver, and the driver
// himself where a cabin's own place for the eye is before his. Near enough to touch they are this car's: left out
static void FiguresAside(hal::GsFrame& f)
{
    static const bool trace = getenv("GT4_INSIDE_LOG") != nullptr;
    if (trace)
    {
        static std::unordered_set<uint64_t> seen;
        if (static ULONGLONG since = 0; GetTickCount64() - since > 3000)
            since = GetTickCount64(), seen.clear();
        for (const hal::GsPrim& p : f.prims)
            if (p.type >= 2 && p.type <= 5 && p.tex >= 0 && size_t(p.tex) < f.textures.size() && f.textures[size_t(p.tex)])
                if (const float q = std::max({ p.v[0].q, p.v[1].q, p.v[2].q }); q > 0.7f && q != 1.0f && seen.insert(f.textures[size_t(p.tex)]->hash * 8 + uint64_t(p.type)).second)
                    Log("inside: flat type %d prim %x test %llx tex %016llx %ux%u at %.0f %.0f .. %.0f %.0f q %.3f", int(p.type), p.prim, (unsigned long long)p.test, (unsigned long long)f.textures[size_t(p.tex)]->hash, f.textures[size_t(p.tex)]->w, f.textures[size_t(p.tex)]->h,
                        double(p.v[0].x), double(p.v[0].y), double(p.v[2].x), double(p.v[2].y), double(q));
    }
    static std::vector<uint8_t> is; // (which of the frame's pictures are it: there may be several)
    is.assign(f.textures.size(), 0);
    bool any = false;
    for (size_t k = 0; k < is.size(); k++)
        if (f.textures[k] && f.textures[k]->hash == 0x72ecb0da5cea8eaeull)
            is[k] = 1, any = true;
    if (!any)
        return;
    for (hal::GsPrim& p : f.prims)
        if ((p.type == 3 || p.type == 4 || p.type == 5) && p.tex >= 0 && size_t(p.tex) < is.size() && is[size_t(p.tex)] &&
            std::max({ p.v[0].q, p.v[1].q, p.v[2].q }) > 1 / 1.3f) // (q: one over the metres ahead)
            p.type = kDeadPrim;
}
void CockpitDash(hal::GsFrame& f)
{
    if (!Cockpits())
        return;
    const WorldBehindAside aside(f);
    OutsideCabins(f);
    g_sunOf.clear(), g_sunLit.clear(), g_sunDraws.clear(), g_dialsLit.clear();
    g_insideFor = nullptr;
    if (!SeatViewShown() || !g_meshRing)
        return;
    FiguresAside(f);
    InsideCar(f);
    // (any of a frame's pictures may be the one shown, the display's buffers being taken in turn: each gets its own cabin)
    std::vector<size_t> from = InsidePictures(f);
    // GT4_CUT_TEST=n (tests): as if each frame had closed after the first n of the car's pieces; -n: before the last n; one in four stays whole
    if (static const int cut = getenv("GT4_CUT_TEST") ? std::clamp(atoi(getenv("GT4_CUT_TEST")), -60, 60) : 0; cut && from.size() == 1 && g_insideRun.size() > 61)
        if (static unsigned frames = 0; ++frames & 3)
            from.push_back(g_insideRun[size_t(cut > 0 ? cut : ptrdiff_t(g_insideRun.size()) + cut)]);
    if (static const bool trace = getenv("GT4_INSIDE_LOG") != nullptr; trace)
    {
        static std::unordered_set<uint64_t> seen;
        if (static ULONGLONG since = 0; GetTickCount64() - since > 1500)
        {
            since = GetTickCount64(), seen.clear();
            for (const hal::GsPrim& p : f.prims)
                if (Gt4Shape(f, p))
                {
                    const native::ShapeDraw& sd = f.shapes[p.shapeIndex];
                    const float m = std::sqrt(sd.k[0][3] * sd.k[0][3] + sd.k[1][3] * sd.k[1][3] + sd.k[2][3] * sd.k[2][3]);
                    double eye[3];
                    if (!EyeOf(sd, eye))
                        continue;
                    float near_ = 1e30f, away = 0, lo[3] = { 1e30f, 1e30f, 1e30f }, hi[3] = { -1e30f, -1e30f, -1e30f };
                    for (uint32_t v = 0; v < sd.verts; v++)
                    {
                        float q[3], d = 0;
                        ShapePoint(sd, v, q);
                        for (int c = 0; c < 3; c++)
                        {
                            const float at = float(q[c] - eye[c]) * m;
                            d += at * at, lo[c] = std::min(lo[c], at), hi[c] = std::max(hi[c], at);
                        }
                        near_ = std::min(near_, d), away = std::max(away, d);
                    }
                    if (away < 1.7f * 1.7f || (near_ < 0.9f * 0.9f && InsideOf(p.shapeIndex) != 1))
                        Log("inside: reach state %d scale %.4f light %u pre %u test %llx prim %x verts %u from the eye %.2f .. %.2f box %.2f %.2f %.2f .. %.2f %.2f %.2f tex %016llx", int(InsideOf(p.shapeIndex)), double(m), sd.light, sd.pre, (unsigned long long)p.test, p.prim, sd.verts,
                            std::sqrt(double(near_)), std::sqrt(double(away)), double(lo[0]), double(lo[1]), double(lo[2]), double(hi[0]), double(hi[1]), double(hi[2]), p.tex >= 0 ? (unsigned long long)f.textures[size_t(p.tex)]->hash : 0ull);
                }
        }
    }
    if (from.size() == 1)
        CockpitPicture(f);
    else
    {
        std::vector<hal::GsPrim> all = std::move(f.prims), done;
        std::vector<uint8_t> skip;
        std::vector<size_t> run;
        done.reserve(all.size() + from.size() * 200);
        for (size_t n = 0; n < from.size(); n++)
        {
            f.prims.assign(all.begin() + ptrdiff_t(from[n]), n + 1 < from.size() ? all.begin() + ptrdiff_t(from[n + 1]) : all.end());
            InsideCar(f);
            CockpitPicture(f);
            for (const size_t k : g_insideRun)
                run.push_back(done.size() + k);
            skip.resize(std::max(skip.size(), g_insideSkip.size()), 0);
            for (size_t k = 0; k < g_insideSkip.size(); k++)
                if (g_insideSkip[k])
                    skip[k] = g_insideSkip[k];
            done.insert(done.end(), f.prims.begin(), f.prims.end());
        }
        f.prims = std::move(done), g_insideSkip = std::move(skip), g_insideRun = std::move(run);
    }
    LitDials(f);
    g_insideFor = &f; // (DrawPicture need not look again)
}
