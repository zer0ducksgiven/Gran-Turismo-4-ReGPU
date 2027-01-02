// ---- native shapes (src/native) ----
// PsoFor's key bits: a shape, and its culling (0 none, 1 back faces, 2 front faces)
inline uint32_t NativeKey(uint32_t cull) { return kNativeBit | cull << 25; }
ComPtr<ID3D12Resource> g_meshRing;
std::vector<uint8_t> g_driverBytes; // the drivers' smoother arms this picture (driver.inl SmoothDrivers), sent below
uint8_t* g_meshMirror = nullptr; // the same bytes for the CPU (the cars' triangles for the ray-traced shadows)
constexpr uint32_t kMaxShapeIds = 65536;
ComPtr<ID3D12Resource> g_shapeIds;       // static {0..kMaxShapeIds-1} per-instance SHAPEID buffer on IA slot 1
ComPtr<ID3D12CommandSignature> g_shapeSig; // pure DRAW_INDEXED indirect signature (no root args -> vkCmdDrawIndexedIndirect)

bool EnsureShapeIndirect(ID3D12GraphicsCommandList* list)
{
    static bool failed = false;
    if (failed)
        return false;
    if (!g_shapeIds)
    {
        D3D12_HEAP_PROPERTIES hp{ D3D12_HEAP_TYPE_DEFAULT };
        D3D12_RESOURCE_DESC rd{};
        rd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
        rd.Width = UINT64(kMaxShapeIds) * sizeof(uint32_t);
        rd.Height = rd.DepthOrArraySize = rd.MipLevels = 1;
        rd.SampleDesc.Count = 1;
        rd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
        if (FAILED(g_r.device->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd, D3D12_RESOURCE_STATE_COMMON, nullptr, IID_PPV_ARGS(&g_shapeIds))))
        {
            failed = true;
            return false;
        }
        uint8_t* at = nullptr;
        const auto [from, off] = RingAlloc(rd.Width, at);
        auto* ids = reinterpret_cast<uint32_t*>(at);
        for (uint32_t i = 0; i < kMaxShapeIds; i++)
            ids[i] = i;
        Noted(list, __LINE__)->CopyBufferRegion(g_shapeIds.Get(), 0, from, off, rd.Width);
        D3D12_RESOURCE_BARRIER b{};
        b.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        b.Transition = { g_shapeIds.Get(), 0, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_VERTEX_AND_CONSTANT_BUFFER };
        g_cnt.worked = true, NoteBarrier(), Noted(list, __LINE__)->ResourceBarrier(1, &b);
    }
    if (!g_shapeSig)
    {
        D3D12_INDIRECT_ARGUMENT_DESC a{};
        a.Type = D3D12_INDIRECT_ARGUMENT_TYPE_DRAW_INDEXED;
        D3D12_COMMAND_SIGNATURE_DESC d{ sizeof(D3D12_DRAW_INDEXED_ARGUMENTS), 1, &a, 0 };
        if (FAILED(g_r.device->CreateCommandSignature(&d, nullptr, IID_PPV_ARGS(&g_shapeSig))))
        {
            failed = true;
            return false;
        }
    }
    return true;
}

// The meshes the VU1 thread has put in its ring since the last picture, taken (and put in the CPU's copy, g_meshMirror)
// before the picture's own work reads them (driver.inl's smoother drivers: their legs are new each picture); UploadMeshes sends them
std::vector<native::MeshUpload> g_meshUps;
std::vector<uint8_t> g_meshUpData;
// Which of the mesh ring's 64 KB blocks were written when (the uploads' count then): what was learnt of a mesh holds until its
// blocks are written again
static uint32_t g_meshWrites = 1, g_meshBlock[(native::kMeshRing >> 16) + 1];
static uint32_t MeshWritten(uint32_t at, uint32_t bytes)
{
    uint32_t last = 0;
    for (uint32_t b = at >> 16, end = std::min((at + std::max(bytes, 1u) - 1) >> 16, uint32_t(std::size(g_meshBlock)) - 1); b <= end; b++)
        last = std::max(last, g_meshBlock[b]);
    return last;
}
void PullMeshes()
{
    static std::vector<native::MeshUpload> ups;
    static std::vector<uint8_t> data;
    native::TakeUploads(ups, data);
    if (ups.empty())
        return;
    if (!g_meshMirror)
        g_meshMirror = static_cast<uint8_t*>(VirtualAlloc(nullptr, native::kMeshRing, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    const uint32_t base = uint32_t(g_meshUpData.size());
    g_meshWrites++;
    for (native::MeshUpload u : ups)
    {
        for (uint32_t b = u.at >> 16, end = std::min((u.at + std::max(u.bytes, 1u) - 1) >> 16, uint32_t(std::size(g_meshBlock)) - 1); b <= end; b++)
            g_meshBlock[b] = g_meshWrites;
        if (g_meshMirror)
            memcpy(g_meshMirror + u.at, data.data() + u.from, u.bytes);
        u.from += base, g_meshUps.push_back(u);
    }
    // (nothing waits as a rule: these are all there are, and go on without another copy)
    if (g_meshUpData.empty())
        g_meshUpData.swap(data);
    else
        g_meshUpData.insert(g_meshUpData.end(), data.begin(), data.end());
}
// The mesh buffer's memory. Of its 200 MB a race fills a few dozen: the rest is room for the decals, the paint of four liveries
// and a cockpit that few races have. So it is made as a reserved resource, every tile backed at first by one shared 64 KB zero
// tile (meshes is bound by its bare address as a root SRV, where an unmapped tile page-faults on Windows Radeon drivers instead
// of reading as 0), and given memory of its own where something is first written, kMeshChunk at a time.
bool g_meshReserved = false;
scratches::ScratchBounds g_scratchBounds[scratches::kCars];
bool g_liveryUploaded = false, g_scratchUploaded = false;
constexpr UINT64 kMeshChunk = 2ull << 20, kMeshHeap = 8ull << 20;
std::vector<bool> g_meshHas; // by chunk
// Whether nothing was ever written there, so that it reads as 0
bool MeshBlank(UINT64 at, UINT64 bytes)
{
    if (!g_meshReserved || !bytes)
        return false;
    for (UINT64 k = at / kMeshChunk; k <= (at + bytes - 1) / kMeshChunk; k++)
        if (k < g_meshHas.size() && g_meshHas[k])
            return false;
    return true;
}
void MeshRoom(UINT64 at, UINT64 bytes)
{
#if !GT4_MACOS // (all of it is there from the start)
    if (!g_meshReserved || !bytes)
        return;
    std::vector<bool>& has = g_meshHas;
    static std::vector<ComPtr<ID3D12Heap>> heaps;
    static UINT64 used = kMeshHeap; // of the last one
    const UINT64 whole = (g_meshRing->GetDesc().Width + 65535) >> 16; // tiles
    for (UINT64 k = at / kMeshChunk; k <= (at + bytes - 1) / kMeshChunk; k++)
    {
        if (has.size() <= k)
            has.resize(k + 1);
        if (has[k])
            continue;
        if (used >= kMeshHeap)
        {
            D3D12_HEAP_DESC hd{};
            hd.SizeInBytes = kMeshHeap;
            hd.Properties.Type = D3D12_HEAP_TYPE_DEFAULT;
            hd.Flags = D3D12_HEAP_FLAG_ALLOW_ONLY_BUFFERS;
            ComPtr<ID3D12Heap> heap;
            if (const HRESULT hr = g_r.device->CreateHeap(&hd, IID_PPV_ARGS(&heap)); FAILED(hr))
                return PresenterGpuFailure("making memory for the meshes", hr);
            PresenterName(heap, L"the meshes' memory");
            heaps.push_back(std::move(heap)), used = 0;
        }
        const D3D12_TILED_RESOURCE_COORDINATE from{ UINT(k * (kMeshChunk >> 16)), 0, 0, 0 };
        const UINT tiles = UINT(std::min<UINT64>(kMeshChunk >> 16, whole - from.X));
        const D3D12_TILE_REGION_SIZE size{ tiles, FALSE, 0, 0, 0 };
        const D3D12_TILE_RANGE_FLAGS flags = D3D12_TILE_RANGE_FLAG_NONE;
        const UINT heapTile = UINT(used >> 16);
        // (in the queue's order: after the pictures before, which read nothing there, and before this one)
        RenderQueue()->UpdateTileMappings(g_meshRing.Get(), 1, &from, &size, heaps.back().Get(), 1, &flags, &heapTile, &tiles, D3D12_TILE_MAPPING_FLAG_NONE);
        has[k] = true, used += kMeshChunk;
    }
#endif
}
void MeshCopy(ID3D12GraphicsCommandList* list, int line, UINT64 at, ID3D12Resource* from, UINT64 off, UINT64 bytes)
{
    MeshRoom(at, bytes);
    Noted(list, line)->CopyBufferRegion(g_meshRing.Get(), at, from, off, bytes);
}
#include "cabin_sun.inl"
void UploadMeshes(ID3D12GraphicsCommandList* list)
{
    std::vector<native::MeshUpload>& ups = g_meshUps;
    std::vector<uint8_t>& data = g_meshUpData;
    constexpr D3D12_RESOURCE_STATES kRead = D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE | D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE | D3D12_RESOURCE_STATE_INDEX_BUFFER;
    static D3D12_RESOURCE_STATES state = D3D12_RESOURCE_STATE_COPY_DEST;
    if (!g_meshRing)
    {
        static bool unavailable = getenv("GT4_TEST_NO_MESH") != nullptr;
        if (unavailable)
            return;
        D3D12_HEAP_PROPERTIES hp{ D3D12_HEAP_TYPE_DEFAULT };
        D3D12_RESOURCE_DESC rd{};
        rd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
        // (the decals' table and atlas after the meshes: livery.h; then the cockpit dashboard's, and the sun's map in it: cabin_sun.inl)
        // (and as far past its end as the shader can ask, whatever the index, a second set of vertices after the first: it has the
        // buffer's bare address, and past the memory there the GPU would hang; rounded to full 64 KB tiles)
        rd.Width = (kSunAt + kSunBytes + (65536 + 128) * native::kVertexBytes + 65535) & ~65535ull;
        rd.Height = rd.DepthOrArraySize = rd.MipLevels = 1;
        rd.SampleDesc.Count = 1;
        rd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
#if !GT4_MACOS
        D3D12_FEATURE_DATA_D3D12_OPTIONS can{};
        g_meshReserved = SaveMemory(4) && SUCCEEDED(g_r.device->CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS, &can, sizeof can)) && can.TiledResourcesTier >= D3D12_TILED_RESOURCES_TIER_2 &&
            SUCCEEDED(g_r.device->CreateReservedResource(&rd, D3D12_RESOURCE_STATE_COMMON, nullptr, IID_PPV_ARGS(&g_meshRing)));
        if (g_meshReserved)
        {
            static ComPtr<ID3D12Heap> zeroHeap;
            D3D12_HEAP_DESC hd{};
            hd.SizeInBytes = 65536;
            hd.Properties.Type = D3D12_HEAP_TYPE_DEFAULT;
            hd.Flags = D3D12_HEAP_FLAG_ALLOW_ONLY_BUFFERS;
            if (FAILED(g_r.device->CreateHeap(&hd, IID_PPV_ARGS(&zeroHeap))))
            {
                g_meshRing.Reset();
                g_meshReserved = false;
            }
            else
            {
                PresenterName(zeroHeap, L"the mesh ring's zero tile");
                const UINT whole = UINT(rd.Width >> 16);
                const D3D12_TILED_RESOURCE_COORDINATE from{ 0, 0, 0, 0 };
                const D3D12_TILE_REGION_SIZE size{ whole, FALSE, 0, 0, 0 };
                const D3D12_TILE_RANGE_FLAGS flag = D3D12_TILE_RANGE_FLAG_REUSE_SINGLE_TILE;
                const UINT heapTile = 0;
                RenderQueue()->UpdateTileMappings(g_meshRing.Get(), 1, &from, &size, zeroHeap.Get(), 1, &flag, &heapTile, &whole, D3D12_TILE_MAPPING_FLAG_NONE);
                D3D12_RESOURCE_DESC zd = rd;
                zd.Width = 65536;
                ComPtr<ID3D12Resource> zeroBuf;
                if (SUCCEEDED(g_r.device->CreatePlacedResource(zeroHeap.Get(), 0, &zd, D3D12_RESOURCE_STATE_COMMON, nullptr, IID_PPV_ARGS(&zeroBuf))))
                {
                    uint8_t* z = nullptr;
                    const auto [src, off] = RingAlloc(65536, z);
                    memset(z, 0, 65536);
                    Noted(list, __LINE__)->CopyBufferRegion(zeroBuf.Get(), 0, src, off, 65536);
                    D3D12_RESOURCE_BARRIER ab{};
                    ab.Type = D3D12_RESOURCE_BARRIER_TYPE_ALIASING;
                    ab.Aliasing = { zeroBuf.Get(), g_meshRing.Get() };
                    NoteBarrier(), Noted(list, __LINE__)->ResourceBarrier(1, &ab);
                    g_r.uploads[g_r.frame].push_back(std::move(zeroBuf));
                    g_cnt.worked = true;
                }
                if (getenv("GT4_LIVERY_LOG"))
                    Log("native: mesh ring reserved (%u tiles backed by zero tile)", whole);
            }
        }
#endif
        if (!g_meshReserved && FAILED(g_r.device->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd, D3D12_RESOURCE_STATE_COMMON, nullptr, IID_PPV_ARGS(&g_meshRing))))
        {
            unavailable = true;
            Log("native: GPU mesh allocation failed, using VU1 for geometry");
            return;
        }
        PresenterName(g_meshRing, L"the mesh ring");
        state = D3D12_RESOURCE_STATE_COMMON;
    }
    PullMeshes();
    const auto to = [&](D3D12_RESOURCE_STATES s) {
        if (state == s)
            return;
        D3D12_RESOURCE_BARRIER b{};
        b.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        b.Transition = { g_meshRing.Get(), 0, state, s };
        NoteBarrier(), Noted(list, __LINE__)->ResourceBarrier(1, &b);
        state = s;
    };
    if (!ups.empty())
    {
        uint8_t* at;
        const auto [from, off] = RingAlloc(data.size(), at);
        memcpy(at, data.data(), data.size());
        to(D3D12_RESOURCE_STATE_COPY_DEST);
        for (const native::MeshUpload& u : ups)
            g_cnt.worked = true, MeshCopy(list, __LINE__, u.at, from, off + u.from, u.bytes);
        ups.clear(), data.clear();
    }
    // the livery's decals: the table when it changed, the atlas when its pictures did
    static uint32_t liveryTable = 0, liveryAtlas = 0;
    uint32_t tv = 0, av = 0;
    if (livery::Blob(tv, av))
    {
        for (const bool atlas : { false, true })
        {
            uint32_t& seen = atlas ? liveryAtlas : liveryTable;
            if ((atlas ? av : tv) == seen)
                continue;
            seen = atlas ? av : tv;
            const size_t start = atlas ? livery::kHeaderBytes : 0, bytes = atlas ? livery::kBlobBytes - livery::kHeaderBytes : livery::kHeaderBytes;
            uint8_t* at;
            const auto [from, off] = RingAlloc(bytes, at);
            livery::Copy(at, start, bytes);
            to(D3D12_RESOURCE_STATE_COPY_DEST);
            g_cnt.worked = true, MeshCopy(list, __LINE__, native::kMeshRing + start, from, off, bytes);
        }
        g_liveryUploaded = liveryTable != 0;
    }
    // the cars' scratches: those that changed since the last picture (16 KB a car), and the cars' colours
    static uint32_t scratchSeen[scratches::kCars] = {}, scratchHead = 0;
    if (static bool ever = false; ever |= scratches::Any())
    {
        static std::vector<uint8_t> made(scratches::kCarBytes);
        for (int car = -1; car < scratches::kCars; car++)
        {
            if (car < 0 ? !scratches::TakeHead(scratchHead, made.data()) : !scratches::Take(car, scratchSeen[car], made.data()))
                continue;
            if (car >= 0)
            {
                auto& bounds = g_scratchBounds[car];
                bounds = {};
                for (uint32_t n = 0; n < scratches::kCarBytes / 4; n++)
                    if (made[n * 4]) // low byte is wear, next byte is the other car
                        bounds.Add(n / (scratches::kCols * scratches::kRows), n % scratches::kCols, n / scratches::kCols % scratches::kRows);
            }
            const size_t start = car < 0 ? 0 : scratches::kHeadBytes + size_t(car) * scratches::kCarBytes, bytes = car < 0 ? scratches::kHeadBytes : scratches::kCarBytes;
            uint8_t* at;
            const auto [from, off] = RingAlloc(bytes, at);
            memcpy(at, made.data(), bytes);
            to(D3D12_RESOURCE_STATE_COPY_DEST);
            g_cnt.worked = true, MeshCopy(list, __LINE__, native::kMeshRing + livery::kScratchOffset + start, from, off, bytes);
        }
        g_scratchUploaded = true;
    }
    // the cockpit dashboard's meshes
    static uint32_t dashMade = 0;
    static std::vector<uint8_t> dashMeshes;
    if (dash::Meshes(dashMeshes, dashMade))
    {
        uint8_t* at;
        const auto [from, off] = RingAlloc(dashMeshes.size(), at);
        memcpy(at, dashMeshes.data(), dashMeshes.size());
        to(D3D12_RESOURCE_STATE_COPY_DEST);
        g_cnt.worked = true, MeshCopy(list, __LINE__, native::kMeshRing + livery::kBytes, from, off, dashMeshes.size());
    }
    // the drivers' figures and smoother arms (driver.inl), this picture's: most of their 900 KB is as it was in the last one, and
    // only the pages that changed are sent (writing them all over PCIe took a sixth of this thread's time)
    if (!g_driverBytes.empty())
    {
        constexpr size_t kPage = 4096;
        static std::vector<uint8_t> there; // (what the mesh buffer has)
        const size_t size = g_driverBytes.size(), known = there.size();
        if (known < size)
            there.resize(size);
        const auto same = [&](size_t p) { return p + std::min(kPage, size - p) <= known && !memcmp(there.data() + p, g_driverBytes.data() + p, std::min(kPage, size - p)); };
        for (size_t p = 0; p < size;)
        {
            if (same(p))
            {
                p += kPage;
                continue;
            }
            const size_t start = p;
            do
                p += kPage;
            while (p < size && !same(p));
            const size_t bytes = std::min(p, size) - start;
            memcpy(there.data() + start, g_driverBytes.data() + start, bytes);
            uint8_t* at;
            const auto [from, off] = RingAlloc(bytes, at);
            memcpy(at, g_driverBytes.data() + start, bytes);
            to(D3D12_RESOURCE_STATE_COPY_DEST);
            g_cnt.worked = true, MeshCopy(list, __LINE__, native::kMeshRing + livery::kBytes + dash::kBytes - (4u << 20) + start, from, off, bytes);
        }
    }
    // the paint faces painted on since the last picture (1 MB each)
    for (uint64_t dirty = livery::TakePaintDirty(); dirty; dirty &= dirty - 1)
    {
        const size_t face = size_t(std::countr_zero(dirty));
        // (its colours, and how metallic it is)
        for (const auto& [start, bytes] : { std::pair{ livery::kPaintOffset + face * livery::kPaintFaceBytes, size_t(livery::kPaintFaceBytes) },
                                            std::pair{ livery::kMetalOffset + face * livery::kMetalFaceBytes, size_t(livery::kMetalFaceBytes) } })
        {
            // (all of them come once at boot, unpainted: 75 MB of zeros. What nothing was written to reads as that already)
            if (MeshBlank(native::kMeshRing + start, bytes) && livery::AllZero(start, bytes))
                continue;
            uint8_t* at;
            const auto [from, off] = RingAlloc(bytes, at);
            livery::Copy(at, start, bytes);
            to(D3D12_RESOURCE_STATE_COPY_DEST);
            g_cnt.worked = true, MeshCopy(list, __LINE__, native::kMeshRing + start, from, off, bytes);
        }
    }
    DrawSun(list, kRead, to);
    to(kRead);
}

// The frame's shape constants copied to the GPU's own memory first (recorded here, run once the picture's draws
// have filled `from` in): every small draw reads its 256 bytes before it can start, and over PCIe that showed
D3D12_GPU_VIRTUAL_ADDRESS ShapeConstants(ID3D12GraphicsCommandList* list, ID3D12Resource* from, UINT64 off, UINT64 bytes, int which = 0)
{
    // (graphics in the processor read either from the same memory: the copy would only cost them. GT4_NATIVE_CB=0, 1: tests)
    static const bool direct = getenv("GT4_NATIVE_CB") ? atoi(getenv("GT4_NATIVE_CB")) == 0 : SharedMemoryGpu();
    static struct { ComPtr<ID3D12Resource> buf; UINT64 size = 0; } own[2][kFrames]; // (which 1: the merged shapes' indices)
    auto& o = own[which][g_r.frame];
    if (direct)
        return from->GetGPUVirtualAddress() + off;
    if (o.size < bytes)
    {
        if (o.buf)
            g_r.uploads[g_r.frame].push_back(o.buf);
        o.size = std::max<UINT64>(bytes * 2, 1u << 20);
        D3D12_HEAP_PROPERTIES hp{ D3D12_HEAP_TYPE_DEFAULT };
        D3D12_RESOURCE_DESC rd{};
        rd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
        rd.Width = o.size;
        rd.Height = rd.DepthOrArraySize = rd.MipLevels = 1;
        rd.SampleDesc.Count = 1;
        rd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
        o.buf.Reset();
        if (FAILED(g_r.device->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd, D3D12_RESOURCE_STATE_COMMON, nullptr, IID_PPV_ARGS(&o.buf))))
        {
            o.size = 0;
            return from->GetGPUVirtualAddress() + off;
        }
        PresenterName(o.buf, L"the shapes' constants");
    }
    // (a buffer: COMMON at the start of every command list, promoted to COPY_DEST by the copy)
    Noted(list, __LINE__)->CopyBufferRegion(o.buf.Get(), 0, from, off, bytes);
    D3D12_RESOURCE_BARRIER b{};
    b.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    b.Transition = { o.buf.Get(), 0, D3D12_RESOURCE_STATE_COPY_DEST, which ? D3D12_RESOURCE_STATE_INDEX_BUFFER : D3D12_RESOURCE_STATE_VERTEX_AND_CONSTANT_BUFFER | D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE };
    g_cnt.worked = true, NoteBarrier(), Noted(list, __LINE__)->ResourceBarrier(1, &b);
    return o.buf->GetGPUVirtualAddress();
}

constexpr size_t kShapeBytes = 512; // a shape's constants in the picture's upload memory (a constant buffer starts at a multiple of 256)
#include "livery.inl"

// Keep the VU transform separate from the viewport. The GS receives
// truncated screen coordinates and integer depth after perspective division.
void BakeShape(const hal::GsFrame& f, const hal::GsPrim& p, const native::ShapeDraw& s, const VertexRun& r, float* out)
{
    const bool textured = r.textured;
    const float dy = (f.smode2 & 3) == 3 ? (float((p.xyoffset >> 32) & 0xF) - 8.0f) / 16.0f : 0.0f;
    const float ox = float(int32_t(p.xyoffset & 0xFFFF)) / 16.0f, oy = float(int32_t((p.xyoffset >> 32) & 0xFFFF)) / 16.0f;
    static_assert(26 * 4 * sizeof(float) <= kShapeBytes);
    // Copy rows 0..22 straight into upload memory once (avoiding a 416-byte stack bounce copy).
    memcpy(out, s.k, sizeof s.k);
    // (written only, never read back: slow memory)
    for (int j = 0; j < 4; j++)
        out[6 * 4 + j] = native::SanitizeVuLimit(s.k[6][j]);
    out[23 * 4 + 0] = s.k[4][0], out[23 * 4 + 1] = s.k[4][1], out[23 * 4 + 2] = s.k[4][2], out[23 * 4 + 3] = 1.0f / r.zmax;
    out[24 * 4 + 0] = s.k[5][0], out[24 * 4 + 1] = s.k[5][1], out[24 * 4 + 2] = s.k[5][2], out[24 * 4 + 3] = r.zNear;
    out[25 * 4 + 0] = 0.5f - ox, out[25 * 4 + 1] = 0.5f - oy + dy;
    out[25 * 4 + 2] = 2.0f / float(kTargetW), out[25 * 4 + 3] = -2.0f / float(kTargetH);
    const float tw = float(1u << ((p.tex0 >> 26) & 0xF)), th = float(1u << ((p.tex0 >> 30) & 0xF));
    out[4 * 4 + 0] = s.k[4][3], out[4 * 4 + 1] = s.k[5][3], out[4 * 4 + 2] = native::SanitizeVuLimit(s.k[6][3]), out[4 * 4 + 3] = s.mix;
    out[5 * 4 + 0] = r.fbW > 0 ? tw / r.fbW : 1.0f, out[5 * 4 + 1] = r.fbW > 0 ? th / r.fbH : 1.0f;
    memcpy(out + 5 * 4 + 2, &s.mesh, 4);
    const uint32_t index = p.shapeIndex;
    const int32_t body = index < g_liveryBody.size() ? g_liveryBody[index] : -1;
    const bool inside = index < g_insideSkip.size() && g_insideSkip[index] >= 2;
    // (a mesh of ours starts as a copy of one of GT4's shapes, but its points do not hold the part of the picture they show: a 1
    // is there, and with sharp_textures each of a cabin's pictures was one row of itself, its dials streaks from top to bottom)
    const uint32_t boxed = s.pad == kOursMark ? 0 : s.boxed;
    const uint32_t flags = s.pre | uint32_t(s.light) << 8 | boxed << 14 | uint32_t(s.lamp) << 15 | uint32_t(s.clips) << 16 | ((p.prim >> 5) & 1) << 17 | uint32_t(s.verts & 127) << 18 | uint32_t(textured) << 25 |
                           uint32_t(body >= 0) << 26 | uint32_t(body >= 0 ? g_liveryClass[index] & 7 : 0) << 27 | uint32_t(inside) << 30 | uint32_t(s.pad >= kBackMark) << 31;
    memcpy(out + 5 * 4 + 3, &flags, 4);
    // the player's headlights' glow in the colour painted on them: the tint's scale, limit and offset (rows 7-9) times it
    if (s.light == 7 && !g_beamShapes.empty())
        if (const auto it = g_beamShapes.find(index); it != g_beamShapes.end())
            for (int r = 7; r <= 9; r++)
                for (int c = 0; c < 3; c++)
                    out[r * 4 + c] = s.k[r][c] * it->second[size_t(c)];
    if (s.pad >= kBackMark) // (up to which height, from how far ahead of the driver's eye it has its paint; metres to the unit; which way is ahead, twice that for a cut-out picture; where the door mirrors are, which have none)
    {
        const float way = s.pad & 1 ? 1.0f : -1.0f;
        const float at[8] = { g_backMirrors[0], g_insideEye[1] - 0.10f, 0.95f - g_insideEye[2], s.pre >= 1 && s.pre <= 3 ? 1.0f / g_insideUnit : 1.0f, s.pad & 4 ? way * 2 : way, g_backMirrors[1], -way * g_backMirrors[2], g_backMirrors[3] };
        memcpy(out + 26 * 4, at, sizeof at);
        return;
    }
    const bool sunny = SunOn(index);
    if (body < 0 && !inside && !sunny)
        return;
    alignas(16) float k[32][4]; // (rows 26 to 31 are for these alone; 0 to 22 as the shape has them, to reckon by)
    memcpy(k, s.k, sizeof s.k), memset(k[26], 0, sizeof k - 26 * 16);
    static_assert(sizeof k <= kShapeBytes);
    if (body >= 0) // (the livery: the body's box in rows 26 and 27, after the viewport)
    {
        memcpy(k[26], &g_liveryBoxes[size_t(body) * 8], 32);
        if (index < g_liveryPaint.size() && g_liveryPaint[index] > 0)
            k[26][3] = std::floor(k[26][3] + 0.001f) + g_liveryPaint[index];
        if (static const bool log = getenv("GT4_LIVERY_LOG") != nullptr; log && g_liveryCar[size_t(body)] >= 0)
        {
            static std::atomic_flag told = ATOMIC_FLAG_INIT;
            if (!told.test_and_set())
                Log("livery: scratched car %d, shader livery %.0f", g_liveryCar[size_t(body)], std::floor(k[26][3] + 0.001f));
        }
        // where the eye is: the point whose VU x, y and w are all 0 (so its clip ones too), in metres from the box's middle
        const float* box = k[26];
        double a[3], b[3], d[3], eye[3];
        for (int i = 0; i < 3; i++)
            a[i] = k[i][0], b[i] = k[i][1], d[i] = k[i][3];
        const auto cross = [](const double* u, const double* v, double* o) { o[0] = u[1] * v[2] - u[2] * v[1], o[1] = u[2] * v[0] - u[0] * v[2], o[2] = u[0] * v[1] - u[1] * v[0]; };
        double bd[3], da[3], ab[3];
        cross(b, d, bd), cross(d, a, da), cross(a, b, ab);
        const double det = a[0] * bd[0] + a[1] * bd[1] + a[2] * bd[2];
        for (int i = 0; i < 3; i++)
            eye[i] = det != 0 ? -(k[3][0] * bd[i] + k[3][1] * da[i] + k[3][3] * ab[i]) / det : 0, k[28][i] = float((eye[i] - box[i]) * k[27][3]);
        const bool normals = (s.light >= 1 && s.light <= 4) || (s.light >= 11 && s.light <= 13);
        const float l[3] = { k[7][0], k[8][0], k[9][0] }, len = normals ? std::sqrt(l[0] * l[0] + l[1] * l[1] + l[2] * l[2]) : 0.0f;
        k[28][3] = normals, k[29][3] = float(len > 1e-3f) + 2.0f * float(g_liveryCar[size_t(body)] + 1); // (and whose scratches it has: 0 none, 1 + the car)
        for (int i = 0; i < 3; i++)
            k[29][i] = len > 1e-3f ? l[i] / len : 0.0f;
    }
    else if (inside) // (the cabin: its points and the eye in metres, how light it is)
    {
        const float unit = s.pre >= 1 && s.pre <= 3 ? 1.0f / g_insideUnit : 1.0f;
        for (int i = 0; i < 4; i++)
            k[26][i] = i == 3 ? g_insideLight : 0.0f, k[27][i] = unit, k[28][i] = i == 3 ? float((s.light >= 1 && s.light <= 4) || (s.light >= 11 && s.light <= 13)) : i == 1 || g_insideSkip[index] == 2 ? g_insideEye[i] : -g_insideEye[i], k[29][i] = i == 3 && ((p.prim >> 6) & 1) ? 1.0f : 0.0f;
        for (int i = 0; i < 3; i++) // (times row 27's w in the shader)
            k[27][i] = g_insideLining[i] / unit;
        k[29][0] = g_insideSkip[index] == 2 ? 1.0f : -1.0f; // (which way is ahead: -z, or turned)
    }
    else // (the cabin's part in the sun: cabin_sun.inl)
    {
        const SunLit& s2 = g_sunLit[size_t(g_sunOf[index])];
        memcpy(k[26], s2.at, sizeof s2.at), memcpy(k[29], s2.colour, sizeof s2.colour);
        const uint32_t map = kSunAt;
        memcpy(&k[29][3], &map, 4);
        // the eye in the part's own space, where VU x, y and w are all 0 (as for the livery, above); what the part is made of
        const float (*q)[4] = k;
        const double a[3] = { q[0][0], q[1][0], q[2][0] }, b[3] = { q[0][1], q[1][1], q[2][1] }, d[3] = { q[0][3], q[1][3], q[2][3] };
        const auto cross = [](const double* u, const double* v, double* o) { o[0] = u[1] * v[2] - u[2] * v[1], o[1] = u[2] * v[0] - u[0] * v[2], o[2] = u[0] * v[1] - u[1] * v[0]; };
        double bd[3], da[3], ab[3];
        cross(b, d, bd), cross(d, a, da), cross(a, b, ab);
        const double det = a[0] * bd[0] + a[1] * bd[1] + a[2] * bd[2];
        for (int i = 0; i < 3; i++)
            k[30][i] = det != 0 ? float(-(q[3][0] * bd[i] + q[3][1] * da[i] + q[3][3] * ab[i]) / det) : 0.0f, k[31][i] = s2.key[i];
        k[30][3] = det != 0 ? s2.stuff : 0.0f, k[31][3] = s2.gloss;
    }
    memcpy(out + 26 * 4, k[26], 6 * 16);
}
