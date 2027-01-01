#include "hal/cockpit_seat.h"
#include "native/shape.h"
#include "native/mesh_window.h"

#include <atomic>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <map>
#include <mutex>
#include <emmintrin.h>

#include "hal/gif.h"
#include "hal/kernel.h"
#include "host/log.h"
#include "native/shape_decode.h"
#include "native/geometry_cache.h"
#include "hal/aes_hash.h"

namespace hal { void GifShape(const native::ShapeDraw& s); } // src/hal/gif.cpp

namespace native
{
namespace
{
std::atomic<bool> g_allowed{ false };

struct Mesh
{
    uint64_t hash[2] = {};
    uint64_t at = 0; // absolute byte position, including wraps
    uint32_t offset = 0, bytes = 0;
    uint32_t indices = 0;
    float lo[3], hi[3];   // its box, as the vertex shader reads the positions
    uint8_t alpha[2] = {}; // the colour slot's least and greatest w, when it is a colour's
    bool used = false;
};
static_assert(sizeof(Mesh) == 64);
constexpr uint32_t kSets = 1u << 14, kWays = 4; // 65536 slots: some 25,000 meshes are live in the ring in a race of 128 different cars
// (with 16384 a quarter of its look-ups found theirs pushed out, and 5 MB of meshes went up again every picture)
Mesh* g_mesh = new Mesh[size_t(kSets) * kWays];
// the first half of each one's hash beside its set's others': a lookup that finds its mesh reads one line of these and
// that mesh's, not the whole set's
alignas(64) uint64_t g_meshTag[size_t(kSets) * kWays];
MeshWindow g_window(getenv("GT4_MESH_MB") ? uint32_t(std::clamp(atoi(getenv("GT4_MESH_MB")), 1, 64)) << 20 : 32u << 20); // (half of the room kMeshRing leaves: races of 24 and 64 cars are as fast, and it all fills)

std::mutex g_upM;
std::vector<MeshUpload> g_up;
std::vector<uint8_t> g_upData;

// Three independent 128-bit SSE2 accumulators (pos, tex, col) so vertex streams hash in parallel
// instead of serialising on one accumulator; finalised into a 128-bit hash.
struct HashLane
{
    __m128i a, key, step;
    __forceinline void Add(__m128i x)
    {
        const __m128i d = _mm_xor_si128(x, key);
        a = _mm_add_epi64(_mm_xor_si128(a, x), _mm_mul_epu32(d, _mm_shuffle_epi32(d, _MM_SHUFFLE(2, 3, 0, 1))));
        key = _mm_add_epi32(key, step);
    }
};

struct MeshHash
{
    HashLane h0{
        _mm_set_epi32(int(0x9E3779B9), int(0x7F4A7C15), int(0xC2B2AE3D), int(0x27D4EB4F)),
        _mm_set_epi32(int(0x165667B1), int(0x9E3779F9), int(0x85EBCA77), int(0xC2B2AE63)),
        _mm_set_epi32(int(0x2F73B4E5), int(0x9E3779B1), int(0x7C9DCCA7), int(0x85EBCA6B)),
    };
    HashLane h1{
        _mm_set_epi32(int(0x243F6A88), int(0x85A308D3), int(0x13198A2E), int(0x03707344)),
        _mm_set_epi32(int(0xA4093822), int(0x299F31D0), int(0x082EFA98), int(0xEC4E6C89)),
        _mm_set_epi32(int(0x452821E6), int(0x38D01377), int(0xBE5466CF), int(0x34E90C6C)),
    };
    HashLane h2{
        _mm_set_epi32(int(0xC0AC29B7), int(0xC97C50DD), int(0x3F84D5B5), int(0xB5470917)),
        _mm_set_epi32(int(0x9216D5D9), int(0x8979FB1B), int(0xD1310BA6), int(0x98DFB5AC)),
        _mm_set_epi32(int(0x2FFD72DB), int(0xD01ADFB7), int(0xB8E1AFED), int(0x6A267E96)),
    };
    static uint64_t Mix64(uint64_t h)
    {
        h = (h ^ (h >> 33)) * 0xFF51AFD7ED558CCDull;
        h = (h ^ (h >> 33)) * 0xC4CEB9FE1A85EC53ull;
        return h ^ (h >> 33);
    }
    void End(uint64_t out[2]) const
    {
        uint64_t v0[2], v1[2], v2[2];
        _mm_storeu_si128(reinterpret_cast<__m128i*>(v0), h0.a);
        _mm_storeu_si128(reinterpret_cast<__m128i*>(v1), h1.a);
        _mm_storeu_si128(reinterpret_cast<__m128i*>(v2), h2.a);
        const uint64_t a = Mix64(v0[0] ^ (v1[0] << 19 | v1[0] >> 45) ^ (v2[0] << 41 | v2[0] >> 23));
        const uint64_t b = Mix64(v0[1] ^ (v1[1] << 29 | v1[1] >> 35) ^ (v2[1] << 13 | v2[1] >> 51) ^ 0x9E3779B97F4A7C15ull);
        out[0] = (a ^ (b << 23 | b >> 41)) | 1;
        out[1] = Mix64(b ^ (a << 37 | a >> 27));
    }
};

// Culling folded into the indices: each mesh keeps its triangles three ways (as they are; turned the other way,
// their second and third corners swapped so the first stays; and both, side by side) and every shape draws with
// the one pipeline that keeps clockwise triangles. A shape culled the other way takes the turned list, one not
// culled the pair, of which exactly one is kept: the same triangles, in the same order, with no pipeline change
// between shapes that differ in culling (on the FX they were a fifth of the renderer's driver time).
// GT4_SHAPE_CULL=0: a list each, a pipeline for each culling, as before (test)
const bool g_foldCull = !getenv("GT4_SHAPE_CULL") || atoi(getenv("GT4_SHAPE_CULL")) != 0;
}
bool FoldedCull() { return g_foldCull; }
void FoldCull(ShapeDraw& s)
{
    if (!s.whole)
        return;
    const uint32_t base = (s.mesh + (((s.pre >= 4 ? s.verts * 2u : s.verts) * kVertexBytes + 15) & ~15u)) / 2;
    if (s.cull == 2)
        s.index += s.whole;
    else if (s.cull == 0)
        s.index = base + s.whole * 2 + (s.index - base) * 2, s.indices *= 2;
    s.cull = 1, s.whole = 0;
}
namespace
{

// a mesh's vertices and strips into `h` (MeshHash)
template <class Hash>
__forceinline void HashMesh(Hash& h, const uint8_t* mem, const ShapeCall& c)
{
    const __m128i xyz = _mm_set_epi32(0, -1, -1, -1);
    if (c.pre < 4 && c.top + 0x80 + c.verts <= 0x400)
    {
        const __m128i* p0 = reinterpret_cast<const __m128i*>(mem + c.top * 16);
        const __m128i* p1 = p0 + 0x40;
        const __m128i* p2 = p0 + 0x80;
        for (uint32_t n = 0; n < c.verts; n++)
        {
            h.h0.Add(_mm_and_si128(_mm_load_si128(p0 + n), xyz));
            h.h1.Add(_mm_and_si128(_mm_load_si128(p1 + n), xyz));
            h.h2.Add(_mm_load_si128(p2 + n));
        }
    }
    else if (c.pre >= 4 && c.top + 0xA0 + c.verts <= 0x400)
    {
        const __m128i* p0 = reinterpret_cast<const __m128i*>(mem + c.top * 16);
        const __m128i* p1 = p0 + 0x40;
        const __m128i* p2 = p0 + 0x80;
        const __m128i* q0 = p0 + 0x20;
        const __m128i* q1 = p0 + 0x60;
        const __m128i* q2 = p0 + 0xA0;
        for (uint32_t n = 0; n < c.verts; n++)
        {
            h.h0.Add(_mm_and_si128(_mm_load_si128(p0 + n), xyz));
            h.h1.Add(_mm_and_si128(_mm_load_si128(p1 + n), xyz));
            h.h2.Add(_mm_load_si128(p2 + n));
            h.h0.Add(_mm_and_si128(_mm_load_si128(q0 + n), xyz));
            h.h1.Add(_mm_and_si128(_mm_load_si128(q1 + n), xyz));
            h.h2.Add(_mm_load_si128(q2 + n));
        }
    }
    else
    {
        const auto q = [&](uint32_t a) { return _mm_load_si128(reinterpret_cast<const __m128i*>(Q(mem, a))); };
        for (uint32_t n = 0; n < c.verts; n++)
        {
            h.h0.Add(_mm_and_si128(q(c.top + n), xyz));
            h.h1.Add(_mm_and_si128(q(c.top + 0x40 + n), xyz));
            h.h2.Add(q(c.top + 0x80 + n));
            if (c.pre >= 4) // (the second set)
            {
                h.h0.Add(_mm_and_si128(q(c.top + 32 + n), xyz));
                h.h1.Add(_mm_and_si128(q(c.top + 0x60 + n), xyz));
                h.h2.Add(q(c.top + 0xA0 + n));
            }
        }
    }
    const uint32_t stripTag = 0x100u | (c.pre ? 0x200u : 0u) | (c.pre >= 4 ? 0x400u : 0u) | (HoldsSt(c) ? 0x800u : 0u);
    for (uint32_t n = 0; n < c.strips; n++)
        h.h0.Add(_mm_cvtsi32_si128(int(c.strip[n] | stripTag)));
}
#if GT4_AES_HASH
// the same with the processor's AES instructions (hal/aes_hash.h)
GT4_AES_TARGET void HashMeshAes(const uint8_t* mem, const ShapeCall& c, uint64_t hash[2])
{
    const __m128i xyz = _mm_set_epi32(0, -1, -1, -1);
    __m128i a = hal::aeshash::Seed(0), b = hal::aeshash::Seed(1), d = hal::aeshash::Seed(2);
    const auto run = [&](uint32_t top) GT4_AES_TARGET {
        if (top + 0x80 + c.verts <= 0x400)
        {
            const __m128i* p = reinterpret_cast<const __m128i*>(mem + top * 16);
            for (const __m128i* end = p + c.verts; p != end; p++)
            {
                a = _mm_aesenc_si128(a, _mm_and_si128(_mm_load_si128(p), xyz));
                b = _mm_aesenc_si128(b, _mm_and_si128(_mm_load_si128(p + 0x40), xyz));
                d = _mm_aesenc_si128(d, _mm_load_si128(p + 0x80));
            }
            return;
        }
        const auto q = [&](uint32_t at) { return _mm_load_si128(reinterpret_cast<const __m128i*>(Q(mem, at))); };
        for (uint32_t n = 0; n < c.verts; n++)
        {
            a = _mm_aesenc_si128(a, _mm_and_si128(q(top + n), xyz));
            b = _mm_aesenc_si128(b, _mm_and_si128(q(top + 0x40 + n), xyz));
            d = _mm_aesenc_si128(d, q(top + 0x80 + n));
        }
    };
    run(c.top);
    if (c.pre >= 4) // (the second set)
        run(c.top + 0x20);
    const uint32_t kind = 0x100u | (c.pre ? 0x200u : 0u) | (c.pre >= 4 ? 0x400u : 0u) | (HoldsSt(c) ? 0x800u : 0u);
    __m128i e = _mm_set_epi32(int(kind), int(c.verts), int(c.strips), 0);
    for (uint32_t n = 0; n < c.strips; n++)
        e = _mm_aesenc_si128(e, _mm_cvtsi32_si128(int(c.strip[n])));
    _mm_storeu_si128(reinterpret_cast<__m128i*>(hash), hal::aeshash::End(a, b, d, e));
    hash[0] |= 1;
}
#endif

// the mesh in the ring: found, or put there
const Mesh* LookupMesh(const uint8_t* mem, const ShapeCall& c)
{
    uint64_t hash[2];
#if GT4_AES_HASH
    static const bool aes = hal::aeshash::On(1);
    if (aes)
        HashMeshAes(mem, c, hash);
    else
#endif
    {
        MeshHash h;
        HashMesh(h, mem, c);
        h.End(hash);
    }
    Mesh* set = g_mesh + size_t(uint32_t(hash[0] >> 20) & (kSets - 1)) * kWays;
    uint64_t* const tag = g_meshTag + (set - g_mesh);
    for (uint32_t w = 0; w < kWays; w++)
        if (tag[w] == hash[0])
            if (Mesh& m = set[w]; m.used && m.hash[0] == hash[0] && m.hash[1] == hash[1] && g_window.Live(m.at))
                return &m;
    Mesh* old = set;
    for (uint32_t w = 0; w < kWays; w++)
    {
        Mesh& m = set[w];
        const bool live = m.used && g_window.Live(m.at);
        if (live && m.hash[0] == hash[0] && m.hash[1] == hash[1])
            return &m;
        if (!live)
            m.used = false;
        if (old->used && (!m.used || m.at < old->at))
            old = &m;
    }
    Mesh& m = *old;
    const uint32_t stored = c.pre >= 4 ? c.verts * 2 : c.verts; // (two sets to mix: the second after the first)
    const uint32_t vb = (stored * kVertexBytes + 15) & ~15u;
    uint32_t tris = 0;
    for (uint32_t n = 0; n < c.strips; n++)
        tris += c.strip[n] - 2u;
    const uint32_t bytes = (vb + tris * (g_foldCull ? 24 : 6) + 15) & ~15u;
    std::lock_guard lock(g_upM);
    // If drawing stalls, keep all promised uploads. The caller can still run
    // this program on the CPU since no VU or GS state has been changed yet.
    if (g_upData.size() + bytes > g_window.Capacity() * 3 / 4 || !g_window.Allocate(bytes, m.at))
        return nullptr;
    m.hash[0] = hash[0], m.hash[1] = hash[1], m.used = true, m.indices = tris * 3;
    tag[old - set] = hash[0];
    m.offset = uint32_t(m.at % g_window.Capacity()), m.bytes = bytes;
    const size_t from = g_upData.size();
    g_upData.resize(from + bytes);
    const uint32_t at = m.offset;
    if (!g_up.empty() && g_up.back().at + g_up.back().bytes == at && g_up.back().from + g_up.back().bytes == from)
        g_up.back().bytes += bytes;
    else
        g_up.push_back({ at, uint32_t(from), bytes });
    uint8_t* d = g_upData.data() + from;
    __m128 lo = _mm_set1_ps(1e30f), hi = _mm_set1_ps(-1e30f);
    for (uint32_t n = 0; n < stored; n++)
    {
        const uint32_t a = n < c.verts ? n : 32 + n - c.verts;
        const uint8_t* p = Q(mem, c.top + a);
        memcpy(d + n * 40, p, 12), memcpy(d + n * 40 + 12, Q(mem, c.top + 0x40 + a), 12), memcpy(d + n * 40 + 24, Q(mem, c.top + 0x80 + a), 16);
        const __m128 v = c.pre && c.pre < 4 ? _mm_cvtepi32_ps(_mm_load_si128(reinterpret_cast<const __m128i*>(p))) : _mm_load_ps(reinterpret_cast<const float*>(p));
        lo = _mm_min_ps(lo, v), hi = _mm_max_ps(hi, v);
    }
    float f[4];
    _mm_storeu_ps(f, lo), memcpy(m.lo, f, 12);
    _mm_storeu_ps(f, hi), memcpy(m.hi, f, 12);
    uint32_t a0 = 255, a1 = 0;
    for (uint32_t n = 0; n < stored; n++)
    {
        uint32_t w;
        memcpy(&w, d + n * 40 + 36, 4);
        a0 = (std::min)(a0, (std::min)(w, 255u)), a1 = (std::max)(a1, (std::min)(w, 255u));
    }
    if (HoldsSt(c))
        for (uint32_t n = 0, first = 0; n < c.strips; first += c.strip[n++])
        {
            float from[2] = { 1e30f, 1e30f }, to[2] = { -1e30f, -1e30f };
            for (uint32_t v = first; v < first + c.strip[n]; v++)
                for (int axis = 0; axis < 2; axis++)
                {
                    float at;
                    memcpy(&at, d + v * 40 + 12 + axis * 4, 4);
                    if (c.pre) // (whole numbers, 4096 to a tile: shape_math.inl)
                    {
                        int32_t whole;
                        memcpy(&whole, &at, 4);
                        at = float(whole) * (1.0f / 4096.0f);
                    }
                    from[axis] = (std::min)(from[axis], at), to[axis] = (std::max)(to[axis], at);
                }
            const uint32_t box = StripBox(from, to);
            for (uint32_t v = first; v < first + c.strip[n]; v++)
                memcpy(d + v * 40 + 20, &box, 4);
        }
    m.alpha[0] = uint8_t(a0), m.alpha[1] = uint8_t(a1);
    // every triangle turned as its strip's first
    uint16_t* x = reinterpret_cast<uint16_t*>(d + vb);
    uint32_t a = 0;
    for (uint32_t n = 0; n < c.strips; a += c.strip[n++])
        for (uint32_t i = 2; i < c.strip[n]; i++, x += 3)
        {
            const uint16_t v = uint16_t(a + i);
            x[0] = uint16_t(v - 2 + (i & 1)), x[1] = uint16_t(v - 1 - (i & 1)), x[2] = v;
        }
    if (g_foldCull)
    {
        const uint16_t* t = reinterpret_cast<const uint16_t*>(d + vb);
        uint16_t* r = x;           // turned
        uint16_t* both = x + tris * 3; // each as it is, then turned
        for (uint32_t n = 0; n < tris; n++, t += 3, r += 3, both += 6)
        {
            r[0] = t[0], r[1] = t[2], r[2] = t[1];
            both[0] = t[0], both[1] = t[1], both[2] = t[2], both[3] = t[0], both[4] = t[2], both[5] = t[1];
        }
    }
    return &m;
}

const Mesh* MeshFor(const uint8_t* mem, const ShapeCall& c)
{
    // Opt-in only: GeometrySnapshot's 3.22 MB direct-mapped byte-compare cache is slower than
    // 128-bit SSE LookupMesh on cache-constrained CPUs.
    static const bool cache = hal::arch::Explicit("GT4_ARCH_GEOMETRY") &&
                              !(getenv("GT4_VU_WORKERS") && atoi(getenv("GT4_VU_WORKERS")) > 1);
    if (!cache || !GeometrySnapshot::Fits(c))
        return LookupMesh(mem, c);
    // Single native VU producer, as for g_mesh. A slot can be reused
    // before its old bytes leave the ring, so check both generations.
    struct Slot
    {
        GeometrySnapshot saved;
        const Mesh* mesh = nullptr;
        uint64_t at = 0;
    };
    static auto* slots = new Slot[1024];
    uint32_t first, last;
    memcpy(&first, Q(mem, c.top), 4);
    memcpy(&last, Q(mem, c.top + c.verts - 1) + 4, 4);
    Slot& slot = slots[((first ^ (last * 31) ^ c.verts) * 0x9E3779B9u) >> 22];
    const Mesh* m = slot.mesh;
    if (m && m->used && m->at == slot.at && g_window.Live(m->at) && slot.saved.Matches(mem, c))
        return m;
    m = LookupMesh(mem, c);
    if (m)
    {
        slot.saved.Capture(mem, c);
        slot.mesh = m;
        slot.at = m->at;
    }
    return m;
}

// flat shading (PRIM.IIP 0) takes each triangle's last vertex's colour: the same when there is only one
bool OneColour(const uint8_t* mem, const ShapeCall& c)
{
    if ((c.light != 0 && c.light != 7 && c.light != 8) || c.pre >= 4)
        return false;
    const __m128i first = _mm_load_si128(reinterpret_cast<const __m128i*>(Q(mem, c.top + 0x80)));
    if (c.top + 0x80 + c.verts <= 0x400)
    {
        const __m128i* p = reinterpret_cast<const __m128i*>(mem + (c.top + 0x80) * 16);
        for (uint32_t n = 1; n < c.verts; n++)
            if (_mm_movemask_epi8(_mm_cmpeq_epi32(first, _mm_load_si128(p + n))) != 0xFFFF)
                return false;
        return true;
    }
    for (uint32_t n = 1; n < c.verts; n++)
        if (_mm_movemask_epi8(_mm_cmpeq_epi32(first, _mm_load_si128(reinterpret_cast<const __m128i*>(Q(mem, c.top + 0x80 + n))))) != 0xFFFF)
            return false;
    return true;
}

struct Count { uint32_t taken = 0, left = 0, unseen = 0, flat = 0; } g_n;

// its box on the screen from the mesh's corners; false: wholly outside the view volume (nothing to draw)
bool Box(const ShapeCall& c, const Mesh& m, ShapeDraw& s, bool& behind)
{
    const __m128 r0 = _mm_load_ps(c.k[0]);
    const __m128 r1 = _mm_load_ps(c.k[1]);
    const __m128 r2 = _mm_load_ps(c.k[2]);
    const __m128 r3 = _mm_load_ps(c.k[3]);
    const __m128 vx[2] = { _mm_mul_ps(r0, _mm_set1_ps(m.lo[0])), _mm_mul_ps(r0, _mm_set1_ps(m.hi[0])) };
    const __m128 vy[2] = { _mm_mul_ps(r1, _mm_set1_ps(m.lo[1])), _mm_mul_ps(r1, _mm_set1_ps(m.hi[1])) };
    const __m128 vz[2] = { _mm_add_ps(_mm_mul_ps(r2, _mm_set1_ps(m.lo[2])), r3),
                           _mm_add_ps(_mm_mul_ps(r2, _mm_set1_ps(m.hi[2])), r3) };
    const __m128 xy[4] = {
        _mm_add_ps(vx[0], vy[0]), _mm_add_ps(vx[1], vy[0]),
        _mm_add_ps(vx[0], vy[1]), _mm_add_ps(vx[1], vy[1]),
    };
    alignas(16) float corners[8][4];
    uint32_t out = 0x3F;
    for (int n = 0; n < 8; n++)
    {
        float* v = corners[n];
        _mm_store_ps(v, _mm_add_ps(xy[n & 3], vz[n >> 2]));
        out &= (v[0] > v[3] ? 1u : 0) | (v[0] < -v[3] ? 2u : 0) | (v[1] > v[3] ? 4u : 0) | (v[1] < -v[3] ? 8u : 0) | (v[2] > v[3] ? 16u : 0) | (v[2] < -v[3] ? 32u : 0);
    }
    if (c.clips && out)
        return false;
    float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
    s.z = s.q = 0;
    for (int n = 0; n < 8; n++)
    {
        const float* v = corners[n];
        if (!(v[3] > 1e-4f))
        {
            behind = true;
            continue;
        }
        const float q = 1.0f / v[3], x = v[0] * q * c.k[4][0] + c.k[5][0], y = v[1] * q * c.k[4][1] + c.k[5][1];
        x0 = (std::min)(x0, x), x1 = (std::max)(x1, x), y0 = (std::min)(y0, y), y1 = (std::max)(y1, y);
        s.z = v[2] * q * c.k[4][2] + c.k[5][2], s.q = q;
    }
    if (behind || !(x0 > -1e6f && x1 < 1e6f && y0 > -1e6f && y1 < 1e6f))
        x0 = y0 = 0.0f, x1 = y1 = 4096.0f;
    s.box[0] = x0, s.box[1] = y0, s.box[2] = x1, s.box[3] = y1;
    return true;
}
}

// The least alpha a vertex of it can get (shape_math.inl): the light terms are never negative
int AlphaMin(const ShapeCall& c, const Mesh& m)
{
    const float (*l)[4] = c.k + 8;
    const float lo = float(m.alpha[0]), hi = float(m.alpha[1]);
    float a = 0.0f;
    switch (c.light)
    {
    case 0: a = lo; break;
    case 1: case 2: case 3: case 4:
        a = l[3][3];
        for (int i = 4; i < 8; i++)
            if (!(l[i][3] >= 0.0f))
                return 0;
        a = (std::min)(a, l[8][3]);
        break;
    case 5: case 14: a = 127.0f; break;
    case 11: case 12: case 13:
        a = l[3][3];
        for (int i = 4; i < 15; i++)
            if ((i < 8 || i > 10) && !(l[i][3] >= 0.0f))
                return 0;
        a = (std::min)(a, l[15][3]);
        break;
    case 6: case 9: a = lo * ((std::min)(l[4][3], l[4][3] - l[5][3])); break; // (the fresnel term is -1 to 0)
    case 7: a = (std::min)((std::min)(lo * l[0][3], hi * l[0][3]) + l[2][3], l[1][3]); break;
    case 8: a = l[4][3]; break;
    }
    return a > 1.0f ? (a < 255.0f ? int(a - 0.01f) : 255) : 0;
}

void Allow(bool on) { g_allowed.store(on, std::memory_order_relaxed); }

// GT4_NATIVE=0: never; 2: every other second (to compare)
bool On()
{
    static const int mode = getenv("GT4_NATIVE") ? atoi(getenv("GT4_NATIVE")) : getenv("GT4_VU_WORKERS") && atoi(getenv("GT4_VU_WORKERS")) ? 0 : 1;
    return mode && g_allowed.load(std::memory_order_relaxed) && (mode != 2 || (int(hal::GameSeconds()) & 1));
}

static bool CarUnits(const ShapeCall& c)
{
    return c.k[0][3] * c.k[0][3] + c.k[1][3] * c.k[1][3] + c.k[2][3] * c.k[2][3] < 0.0008f * 0.0008f;
}

bool TryShape(uint8_t* mem, hal::Vu1& vu, uint32_t entry)
{
    static thread_local ShapeCall c;
    static const bool log = getenv("GT4_NATIVE_LOG") != nullptr;
    if (!DecodeCall(mem, vu.top, vu.itop, entry, &vu.vf[0].f[0], c))
    {
        if (log) // the programs still run on the CPU, each once
        {
            static std::map<uint32_t, uint32_t> seen;
            if (const uint32_t n = ++seen[entry << 16 | (entry >= 0x39D && entry < 0x3D9 ? vu.itop : 0)]; n == 1 || n == 10000)
                Log("native: program %03X itop %03X left to the old way (%u times)", entry, vu.itop, n);
        }
        return g_n.left++, false;
    }
    // flat art (the HUD, menus: no perspective in the matrix) keeps the old way, which draws it sharper (ui_upscale)
    if (c.k[0][3] == 0.0f && c.k[1][3] == 0.0f && c.k[2][3] == 0.0f)
        return g_n.flat++, false;
    // the packet it would have sent: a strip of ST, RGBAQ, XYZF2, gouraud, STQ coordinates
    uint32_t tag[4];
    memcpy(tag, Q(mem, c.top + 0xC0), 16);
    const uint32_t prim = tag[1] >> 15 & 0x7FF;
    if ((tag[0] & 0x7FFF) != c.verts || (tag[1] >> 28) != 3 || (tag[1] >> 26 & 3) != 0 || !(tag[1] >> 14 & 1) || (tag[2] & 0xFFF) != 0x412 || (prim & 7) != 4 || (prim & 0x100) || (!(prim & 8) && !OneColour(mem, c)))
    {
        static unsigned told = 0;
        if (told < 12)
            told++, Log("native: a packet left to the old way: tag %08X %08X %08X, %u vertices, program %03X", tag[0], tag[1], tag[2], c.verts, entry);
        return g_n.left++, false;
    }
    const Mesh* mesh = c.nothing ? nullptr : MeshFor(mem, c);
    if (!mesh && !c.nothing)
    {
        static unsigned pressure = 0;
        if (pressure++ < 3)
            Log("native: mesh ring busy, keeping queued draws and running this shape on VU1");
        return g_n.left++, false;
    }
    ShapeDraw s{}; // (the light's unused rows too: frames are compared, InBetweenPlan)
    bool behind = false;
    const bool visible = mesh && Box(c, *mesh, s, behind);
    // VU1 clips before calculating fog for the new vertices. A vertex at
    // or behind the eye has no usable projected fog value for noperspective
    // interpolation on the GPU (negative W reverses the gradient and can
    // push fog below 0, matching the pixel shader's fog-off sentinel and
    // flashing bright patches on the road). Fall back on every profile
    // before emitting any registers or GIF commands.
    // (not a car's or its driver's in the cockpit view: the own car is all around the eye, and the renderer hides, lights
    // and mirrors its pieces as shapes, livery.inl InsideCar, dash.inl OwnCarAside. A car's units are told by their size, the
    // matrix's w in metres: 1/4096 m or a little more, the courses' 1/500. The courses' have a pre and at times a light too:
    // with those let through, a patch of sky went black for a picture now and then)
    if (visible && behind && c.clips && (prim & 32) && !(SeatViewShown() && CarUnits(c)))
        return g_n.left++, false;
    // The low sun's shine on the road is first drawn into a 64 x 64 picture, then stretched over the whole
    // screen. With some of its shapes clipped by VU1 (above: cut corners truncated to 1/16 pixel) and their
    // neighbours by the GPU (exact), the shared edges had hairline gaps, and each pinhole became a dark speck
    // on the road, several in a line (Motegi at dusk). In a picture that small every shape goes the one way.
    if (visible && c.clips && std::fabs(c.k[4][0]) < 40.0f) // (half the picture's width: the screen's is 320)
        return g_n.left++, false;
    if (c.loads)
    {
        memcpy(&vu.vf[28], c.k[0], 64);
        memcpy(&vu.vf[25], c.k[4], 16), memcpy(&vu.vf[26], c.k[5], 16), memcpy(&vu.vf[24], c.k[6], 16), memcpy(&vu.vf[23], c.k[7], 16);
    }
    if (c.state)
        hal::GifPath1(mem, (c.top + 0xD9) & 0x3FF);
    g_n.taken++;
    if (c.nothing)
        return g_n.unseen++, true;
    const Mesh& m = *mesh;
    if (visible)
    {
        memcpy(s.k, c.k, 7 * 16);
        if (const uint32_t lightRows = LightRows(c.light))
            memcpy(s.k + 7, c.k + 8, lightRows * 16);
        s.mix = c.mix; // retain the VU clipping limits in k[6]
        s.mesh = m.offset, s.indices = m.indices;
        s.ticket = g_window.Pin(m.offset, m.bytes);
        s.index = (s.mesh + (((c.pre >= 4 ? c.verts * 2 : c.verts) * kVertexBytes + 15) & ~15u)) / 2;
        s.pre = uint8_t(c.pre), s.light = uint8_t(c.light), s.cull = 0, s.clips = c.clips;
        // (the culling programs judge the facing before the viewport, whose y runs the other way; here the
        // triangles that stay: 1 clockwise on the screen, 2 the others)
        if (c.cull)
            s.cull = uint8_t((c.k[4][0] * c.k[4][1] > 0.0f) == (c.cull == 1) ? 1 : 2);
        s.whole = g_foldCull ? m.indices : 0; // (FoldCull, later)
        s.prim = prim, s.verts = uint16_t(c.verts), s.alphaMin = uint8_t(AlphaMin(c, m));
        s.boxed = HoldsSt(c);
        hal::GifShape(s);
    }
    else
        g_n.unseen++;
    if (log)
    {
        static double next = 5;
        if (const double now = hal::GameSeconds(); now >= next)
        {
            next = now + 5;
            static uint64_t head = 0;
            Log("native: %u shapes, %u of them out of sight, %u starts left to the old way (and %u flat ones), %u KB of new meshes in 5 s", g_n.taken, g_n.unseen, g_n.left, g_n.flat, unsigned((g_window.Head() - head) / 1024));
            head = g_window.Head(), g_n = {};
        }
    }
    return true;
}

void RetireMeshes(uint64_t ticket) { g_window.Retire(ticket); }

void TakeUploads(std::vector<MeshUpload>& list, std::vector<uint8_t>& data)
{
    list.clear(), data.clear();
    std::lock_guard lock(g_upM);
    list.swap(g_up), data.swap(g_upData);
}
}
