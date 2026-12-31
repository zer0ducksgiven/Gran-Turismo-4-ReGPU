// A car's photo (hal/rygar/car_photos.h): between its two marks the game draws the car over the whole picture. It is drawn here
// on black, and the same again on white, into a target and a Z buffer of its own, which have as many samples whatever the
// settings, and both come back once the GPU has them. GT4 paints the car's buffer black, copies the page into it, and that back
// after the car: none of these is done. A car whose marks are not both in this picture, and an in-between picture's, is left out.
constexpr UINT kPhotoAcross = 4; // samples a GS pixel
struct
{
    bool on = false, skip = false; // between the marks; what is there is left out
    uint32_t fbp = 0;
    size_t from = 0; // the first mark
    Target t;
    Depth z;
} g_photo;
struct PhotoShot
{
    int shot = 0, have = 0; // the picture on black, then the one on white
    UINT w = 0, h = 0, pitch = 0;
    ComPtr<ID3D12Resource> buf[2];
} g_photoShots[kFrames];

// Not taken after all. The copies into its buffers are recorded: they stay until the GPU is through with this picture
void PhotoDrop(PhotoShot& s)
{
    for (ComPtr<ID3D12Resource>& b : s.buf)
        if (b)
            g_r.uploads[g_r.frame].push_back(std::move(b));
    hal::rygar::PhotoAgain(s.shot);
    s = {};
}

bool PhotoInto(uint32_t fbp) { return g_photo.on && fbp == g_photo.fbp; }
bool PhotoSkips(const hal::GsPrim& p)
{
    if (!g_photo.on || g_photo.skip || p.type != 6)
        return g_photo.on && g_photo.skip;
    const bool into = uint32_t(p.frame & 0x1FF) * 32 == g_photo.fbp;
    if (!((p.prim >> 4) & 1)) // (another sets its alpha and clears its depths)
        return into && (p.frame >> 32 & 0xFFFFFF) != 0xFFFFFF;
    return p.fbTex >= 0 && into != (uint32_t(p.fbTex) == g_photo.fbp);
}

// where the car goes is what most of a shot is drawn into; and how many lines of that are seen
UINT PhotoLines(const hal::GsFrame& f, size_t from, size_t end)
{
    std::map<uint32_t, std::pair<size_t, UINT>> into;
    for (size_t k = from; k < end; k++)
        if (const hal::GsPrim& p = f.prims[k]; p.type != kDeadPrim && !p.IsLocalCopy())
        {
            auto& [n, l] = into[uint32_t(p.frame & 0x1FF) * 32];
            n++, l = std::max(l, UINT((p.scissor >> 48) & 0x7FF) + 1);
        }
    const auto most = std::max_element(into.begin(), into.end(), [](const auto& a, const auto& b) { return a.second.first < b.second.first; });
    if (most == into.end())
        return 0;
    g_photo.fbp = most->first;
    return most->second.second > 256 ? 448 : 224;
}
void PhotoGround(ID3D12GraphicsCommandList* list, float ground)
{
    const float clear[4] = { ground, ground, ground, 1 }, none[4] = {};
    TransitionBoth(list, g_photo.t, D3D12_RESOURCE_STATE_RENDER_TARGET);
    list->OMSetRenderTargets(0, nullptr, FALSE, nullptr);
    Noted(list, __LINE__)->ClearRenderTargetView(Rtv(g_photo.t.rtv), clear, 0, nullptr), Noted(list, __LINE__)->ClearRenderTargetView(Rtv(g_photo.t.abRtv), none, 0, nullptr);
    Noted(list, __LINE__)->ClearDepthStencilView(Dsv(g_photo.z.dsv), D3D12_CLEAR_FLAG_DEPTH, 0.0f, 0, 0, nullptr);
    g_photo.t.writes++;
    g_bound.Forget();
}
bool PhotoOpen(const hal::GsFrame& f, size_t from, size_t end, int shot, ID3D12GraphicsCommandList* list)
{
    PhotoShot& s = g_photoShots[g_r.frame];
    const UINT lines = s.shot ? 0 : PhotoLines(f, from, end);
    if (!lines)
        return false;
    const Grid grid{ float(kPhotoAcross), float(lines > 224 ? kPhotoAcross : kPhotoAcross * 2) };
    if (!g_photo.t.tex || g_photo.t.sy != grid.y)
    {
        g_makeGrid = grid;
        if (!g_photo.t.tex)
            g_photo.t = MakeTarget(list, 640, lines);
        else
            g_photo.t.sx = grid.x, g_photo.t.sy = grid.y, ResizeTarget(list, g_photo.t, ExtentW(639), ExtentH(lines - 1), false);
        if (g_photo.z.tex)
            g_r.uploads[g_r.frame].push_back(g_photo.z.tex);
        g_photo.z = MakeDepth(list, g_photo.t.w, g_photo.t.h, g_photo.z.tex ? g_photo.z.dsv : ~0u, grid);
        g_makeGrid = {};
    }
    s.shot = shot, s.have = 0, s.w = 640 * kPhotoAcross, s.h = UINT(float(lines) * grid.y), s.pitch = (s.w * 4 + 255) & ~255u;
    const D3D12_HEAP_PROPERTIES hp{ D3D12_HEAP_TYPE_READBACK };
    D3D12_RESOURCE_DESC rd{};
    rd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    rd.Width = UINT64(s.pitch) * s.h;
    rd.Height = rd.DepthOrArraySize = rd.MipLevels = 1;
    rd.SampleDesc.Count = 1;
    rd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    for (ComPtr<ID3D12Resource>& b : s.buf)
        if (FAILED(g_r.device->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd, D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(&b))))
        {
            Log("rygar: car photos: no memory for one");
            return false;
        }
    g_packMissed = false;
    PhotoGround(list, 0.0f);
    return true;
}

// The mark at `at`. Returns where the picture goes on: behind the first mark again for the one on white
size_t PhotoMark(const hal::GsFrame& f, size_t at, ID3D12GraphicsCommandList* list, bool shadow)
{
    const int shot = int(f.prims[at].MarkId() >> 1);
    PhotoShot& s = g_photoShots[g_r.frame];
    if (!(f.prims[at].MarkId() & 1)) // it begins
    {
        size_t end = at + 1;
        while (end < f.prims.size() && f.prims[end].Mark() != hal::GsPrim::kMarkPhoto)
            end++;
        g_photo.on = true, g_photo.from = at;
        g_photo.skip = shadow || end == f.prims.size() || !PhotoOpen(f, at + 1, end, shot, list);
        if (g_photo.skip && !shadow)
            s.shot == shot ? PhotoDrop(s) : hal::rygar::PhotoAgain(shot);
        return at;
    }
    const bool shooting = g_photo.on && !g_photo.skip;
    g_photo.on = shooting && s.have == 0;
    if (!shooting)
        return at;
    TransitionBoth(list, g_photo.t, D3D12_RESOURCE_STATE_COPY_SOURCE);
    D3D12_TEXTURE_COPY_LOCATION dst{ s.buf[s.have].Get(), D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT }, src{ g_photo.t.tex.Get(), D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX };
    dst.PlacedFootprint.Footprint = { DXGI_FORMAT_R8G8B8A8_UNORM, s.w, s.h, 1, s.pitch };
    const D3D12_BOX box{ 0, 0, 0, s.w, s.h, 1 };
    g_cnt.worked = true, g_cnt.copies++, Noted(list, __LINE__)->CopyTextureRegion(&dst, 0, 0, 0, &src, &box);
    if (++s.have == 1)
    {
        PhotoGround(list, 1.0f);
        return g_photo.from;
    }
    if (g_packMissed) // (a texture pack's pictures were still being read)
        PhotoDrop(s);
    return at;
}
// A picture begins: in the middle of a car, when the one before ended there
void PhotoBegin(const hal::GsFrame& f)
{
    g_photo.on = false;
    if (!hal::rygar::PhotosTaking())
        return;
    const auto first = std::find_if(f.prims.begin(), f.prims.end(), [](const hal::GsPrim& p) { return p.Mark() == hal::GsPrim::kMarkPhoto; });
    g_photo.on = g_photo.skip = first != f.prims.end() && (first->MarkId() & 1);
}
// (this slot's picture is done)
void PhotosDone()
{
    PhotoShot& s = g_photoShots[g_r.frame];
    if (!s.shot || s.have < 2)
        return;
    std::vector<uint8_t> px[2];
    for (int k = 0; k < 2; k++)
    {
        void* m = nullptr;
        const D3D12_RANGE range{ 0, SIZE_T(s.pitch) * s.h }, written{};
        if (FAILED(s.buf[k]->Map(0, &range, &m)))
            return PhotoDrop(s);
        px[k].resize(size_t(s.w) * s.h * 4);
        for (UINT y = 0; y < s.h; y++)
            memcpy(px[k].data() + size_t(y) * s.w * 4, static_cast<const uint8_t*>(m) + size_t(y) * s.pitch, size_t(s.w) * 4);
        s.buf[k]->Unmap(0, &written);
    }
    hal::rygar::PhotoTaken(s.shot, s.w, s.h, std::move(px[0]), std::move(px[1]));
    s = {};
}
