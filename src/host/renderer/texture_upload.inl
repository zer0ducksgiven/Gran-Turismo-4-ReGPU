// the copy of a texture's pixels into its new resource, from the ring
struct MipPlan { UINT n = 0; struct { UINT w = 0, h = 0, pitch = 0; UINT64 at = 0; } l[8]; UINT64 bytes = 0; };
void RecordUpload(ID3D12GraphicsCommandList* list, ID3D12Resource* tex, ID3D12Resource* from, UINT64 off, UINT tw, UINT th, UINT pitch, const MipPlan* plan = nullptr, int bytes = 4)
{
    const DXGI_FORMAT format = bytes == 2 ? DXGI_FORMAT_R8G8_UNORM : DXGI_FORMAT_R8G8B8A8_UNORM;
    FirstUse(list, tex);
    for (UINT k = 1; plan && k < plan->n; k++)
    {
        D3D12_TEXTURE_COPY_LOCATION md{ tex, D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX }, ms{ from, D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT };
        md.SubresourceIndex = k;
        ms.PlacedFootprint.Offset = off + plan->l[k].at;
        ms.PlacedFootprint.Footprint = { format, plan->l[k].w, plan->l[k].h, 1, plan->l[k].pitch };
        g_cnt.copies++, Noted(list, __LINE__)->CopyTextureRegion(&md, 0, 0, 0, &ms, nullptr);
    }
    D3D12_TEXTURE_COPY_LOCATION dst{ tex, D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX };
    D3D12_TEXTURE_COPY_LOCATION src{ from, D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT };
    src.PlacedFootprint.Offset = off;
    src.PlacedFootprint.Footprint = { format, tw, th, 1, pitch };
    g_cnt.worked = true, g_cnt.copies++, Noted(list, __LINE__)->CopyTextureRegion(&dst, 0, 0, 0, &src, nullptr);
    D3D12_RESOURCE_BARRIER b{};
    b.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    b.Transition.pResource = tex;
    b.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    b.Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_DEST;
    b.Transition.StateAfter = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
    NoteBarrier(), Noted(list, __LINE__)->ResourceBarrier(1, &b);
}

// The sharp UI's sheets of lettering (hud_art.h, up to 40 MB each) go to the GPU on a thread of their own, over a copy
// queue: made and copied here, one took the renderer 5-8 ms, two at the World Map's opening 16. Until a sheet is
// there (a few pictures) the game's own letters stay. They are kept apart from the textures TrimTextures counts:
// in with them, three sheets filled half its room and were thrown out and made again from page to page.
struct ArtJob
{
    ComPtr<ID3D12Resource> tex;
    uint8_t alphaMin = 0;
    int bytes = 4; // a texel: 1 white with its alpha, 2 grey with its alpha (GsSrv gives them back as colours), 4 RGBA
    std::atomic<int> state{ 0 }; // 0: on its way, 1: there, 2: failed (TextureFor makes it after all)
};
// What a texel takes: nearly all sheets are white or grey letters, and RGBA for them was 120 MB in a race; of the game's
// own textures half are grey
int ArtBytes(const hal::GsTexture& tx)
{
#if GT4_MACOS // (its views have no channels to choose)
    return 4;
#endif
    if (!SaveMemory(32))
        return 4;
    uint32_t colour = 0, dark = 0; // (any texel whose channels differ; that is not white)
    for (const uint32_t c : tx.pixels)
        colour |= (c ^ (c >> 8)) & 0xFFFF, dark |= ~c & 0xFF;
    return colour ? 4 : dark ? 2 : 1;
}
// Lines of grey as grey and alpha
void FillGrey(uint8_t* at, size_t pitch, const uint32_t* from, size_t stride, uint32_t w, uint32_t h)
{
    for (uint32_t y = 0; y < h; y++, at += pitch, from += stride)
        for (uint32_t x = 0; x < w; x++)
            reinterpret_cast<uint16_t*>(at)[x] = uint16_t((from[x] & 0xFF) | (from[x] >> 16 & 0xFF00));
}
constexpr size_t kArtLeast = 1u << 18; // (texels: smaller ones are made where they are drawn)
void ArtUpload(const hal::GsTexture& tx, ArtJob& job)
{
    static ComPtr<ID3D12CommandQueue> queue;
    static ComPtr<ID3D12CommandAllocator> alloc;
    static ComPtr<ID3D12GraphicsCommandList> list;
    static ComPtr<ID3D12Fence> fence;
    static uint64_t value = 0;
    static HANDLE event = nullptr;
    const auto t0 = std::chrono::steady_clock::now();
    ID3D12Device* const d = g_r.device;
    const auto ok = [&]() -> bool {
        if (!queue)
        {
            const D3D12_COMMAND_QUEUE_DESC qd{ D3D12_COMMAND_LIST_TYPE_COPY };
            if (FAILED(d->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_COPY, IID_PPV_ARGS(&alloc))) ||
                FAILED(d->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_COPY, alloc.Get(), nullptr, IID_PPV_ARGS(&list))) ||
                FAILED(d->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&fence))) || !(event = CreateEventW(nullptr, FALSE, FALSE, nullptr)) ||
                FAILED(list->Close()) || FAILED(d->CreateCommandQueue(&qd, IID_PPV_ARGS(&queue))))
                return false;
        }
        const int bytes = job.bytes = ArtBytes(tx);
        const DXGI_FORMAT format = bytes == 1 ? DXGI_FORMAT_R8_UNORM : bytes == 2 ? DXGI_FORMAT_R8G8_UNORM : DXGI_FORMAT_R8G8B8A8_UNORM;
        const UINT pitch = (tx.w * bytes + 255) & ~255u;
        D3D12_HEAP_PROPERTIES hp{ D3D12_HEAP_TYPE_DEFAULT }, up{ D3D12_HEAP_TYPE_UPLOAD };
        D3D12_RESOURCE_DESC rd{};
        rd.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
        rd.Width = tx.w, rd.Height = tx.h, rd.DepthOrArraySize = rd.MipLevels = 1, rd.Format = format, rd.SampleDesc.Count = 1;
        D3D12_RESOURCE_DESC bd{};
        bd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
        bd.Width = UINT64(pitch) * tx.h, bd.Height = bd.DepthOrArraySize = bd.MipLevels = 1, bd.SampleDesc.Count = 1, bd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
        // (COMMON: what a copy queue leaves it in, and any picture may read it from there without a barrier)
        ComPtr<ID3D12Resource> from;
        uint8_t* p = nullptr;
        if (FAILED(d->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd, D3D12_RESOURCE_STATE_COMMON, nullptr, IID_PPV_ARGS(&job.tex))) ||
            FAILED(d->CreateCommittedResource(&up, D3D12_HEAP_FLAG_NONE, &bd, D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, IID_PPV_ARGS(&from))) ||
            FAILED(from->Map(0, nullptr, reinterpret_cast<void**>(&p))))
            return false;
        PresenterName(job.tex, L"a sheet of lettering"), PresenterName(from, L"a sheet of lettering on its way");
        if (bytes == 2)
            FillGrey(p, pitch, tx.pixels.data(), tx.w, tx.w, tx.h);
        else for (uint32_t y = 0; y < tx.h; y++)
        {
            const uint32_t* const from = &tx.pixels[size_t(y) * tx.w];
            uint8_t* const to = p + size_t(y) * pitch;
            if (bytes == 4)
                memcpy(to, from, tx.w * 4);
            else
                for (uint32_t x = 0; x < tx.w; x++)
                    to[x] = uint8_t(from[x] >> 24);
        }
        // (opened only now: left open by a return above, the next sheets' resets would all fail)
        if (FAILED(alloc->Reset()) || FAILED(list->Reset(alloc.Get(), nullptr)))
            return false;
        D3D12_TEXTURE_COPY_LOCATION dst{ job.tex.Get(), D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX }, src{ from.Get(), D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT };
        src.PlacedFootprint.Footprint = { format, tx.w, tx.h, 1, pitch };
        list->CopyTextureRegion(&dst, 0, 0, 0, &src, nullptr);
        if (FAILED(list->Close()))
            return false;
        ID3D12CommandList* const l[] = { list.Get() };
        queue->ExecuteCommandLists(1, l);
        if (FAILED(queue->Signal(fence.Get(), ++value)) || FAILED(fence->SetEventOnCompletion(value, event)))
            return false;
        WaitForSingleObject(event, INFINITE);
        return d->GetDeviceRemovedReason() == S_OK;
    }();
    if (ok)
        job.alphaMin = LeastAlpha(tx);
    else if (d->GetDeviceRemovedReason() == S_OK)
        job.tex.Reset();
    Log("gs renderer: %ux%u of lettering (%d bytes a texel) %s in %.1f ms", tx.w, tx.h, job.bytes, ok ? "uploaded" : "not uploaded", std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
    job.state.store(ok ? 1 : 2, std::memory_order_release);
}
UINT TextureFor(const hal::GsTexture& tx, ID3D12GraphicsCommandList* list);
struct Art { std::shared_ptr<ArtJob> job; UINT srv = 0; uint64_t lastUse = 0, bytes = 0; };
std::unordered_map<uint64_t, Art> g_arts;
uint64_t g_artHeld = 0;
std::unordered_set<uint64_t> g_artGone; // (ArtTrim's)
std::mutex g_artOne;
// The sheets of 4 MB and more (the menus' coloured ones: 32 MB; the grey: 33) not drawn with since picture `before`, let go. Drawn
// with again one is made there and then, so that the game's own letters never show again: 5-8 ms, so a grey one that came back,
// as a race's own may each lap, stays
void ArtTrim(uint64_t before)
{
    std::vector<ComPtr<ID3D12Resource>> dead;
    for (auto it = g_arts.begin(); it != g_arts.end();)
    {
        Art& a = it->second;
        if (!a.srv || (a.job->bytes != 4 && g_artGone.count(it->first)) || a.bytes < (4u << 20) || a.lastUse >= before || !renderer::CanRetire(a.srv, a.lastUse, g_r.number, kFrames))
        {
            ++it;
            continue;
        }
        g_artHeld -= a.bytes, g_artGone.insert(it->first);
        g_r.freeSrv.push_back(a.srv), dead.push_back(std::move(a.job->tex));
        it = g_arts.erase(it);
    }
    if (!dead.empty())
        Log("gs renderer: %zu sheets of lettering let go", dead.size()), ReleaseLater(std::move(dead));
}
// a redrawn picture's texture: 0 while it is on its way
UINT ArtFor(const hal::GsTexture& tx, ID3D12GraphicsCommandList* list)
{
    static const bool here = getenv("GT4_ART_HERE") != nullptr; // (tests: as it was)
    if (here || tx.pixels.size() < kArtLeast)
        return TextureFor(tx, list);
    auto& arts = g_arts;
    uint64_t& held = g_artHeld;
    Art& a = arts[tx.hash];
    a.lastUse = g_r.number;
    if (a.srv)
        return g_texAlphaMin = a.job->alphaMin, g_texMips = g_texCut = false, a.srv;
    if (!a.job)
    {
        // over the room (as TrimTextures has it, 192 to 384 MB), the longest unused goes first
        static const uint64_t room = std::clamp<uint64_t>(uint64_t(PresenterVideoMemoryBudget()) / 16, 192ull << 20, 384ull << 20);
        a.bytes = uint64_t(tx.pixels.size()) * 4, held += a.bytes;
        while (held > room)
        {
            auto old = arts.end();
            for (auto it = arts.begin(); it != arts.end(); ++it)
                if (it->first != tx.hash && it->second.job && it->second.job->state.load(std::memory_order_acquire) && it->second.lastUse + kFrames < g_r.number &&
                    (!it->second.srv || renderer::CanRetire(it->second.srv, it->second.lastUse, g_r.number, kFrames)) && (old == arts.end() || it->second.lastUse < old->second.lastUse))
                    old = it;
            if (old == arts.end())
                break;
            held -= old->second.bytes;
            if (old->second.srv)
                g_r.freeSrv.push_back(old->second.srv);
            std::vector<ComPtr<ID3D12Resource>> dead;
            dead.push_back(std::move(old->second.job->tex));
            ReleaseLater(std::move(dead));
            arts.erase(old);
        }
        // the pixels are copied for the thread (hud_art.cpp lets go of its own as others are drawn): 40 MB, 4 ms; so it
        // asks for them held instead
        auto job = std::make_shared<ArtJob>();
        arts[tx.hash].job = job;
        if (g_artGone.erase(tx.hash))
        {
            {
                std::lock_guard lock(g_artOne);
                ArtUpload(tx, *job);
            }
            return ArtFor(tx, list);
        }
        hal::HudArtHold(&tx);
        std::thread([job, px = &tx] {
            hal::BackgroundThread();
            {
                std::lock_guard lock(g_artOne);
                ArtUpload(*px, *job);
            }
            hal::HudArtFree(px);
        }).detach();
        return 0;
    }
    const int state = a.job->state.load(std::memory_order_acquire);
    if (state == 2)
        return held -= a.bytes, a.bytes = 0, TextureFor(tx, list);
    if (state == 0)
        return 0;
    a.srv = AllocSrv();
    GsSrv(a.job->tex.Get(), a.srv, a.job->bytes);
    return g_texAlphaMin = a.job->alphaMin, g_texMips = g_texCut = false, a.srv;
}

// A texture for TEX0, decoded from local memory: 32/24/16-bit colour, and 8/4-bit indices through the CLUT.
UINT TextureFor(const hal::GsTexture& tx, ID3D12GraphicsCommandList* list)
{
    // keyed by content: one frame can hold several snapshots of the same TEX0 (glyph caches)
    const uint32_t tw = tx.w, th = tx.h;
    const std::vector<uint32_t>& pixels = tx.pixels;
    const uint64_t hash = tx.hash, key = tx.hash;
    auto it = g_r.textures.find(key);
    if (it != g_r.textures.end() && it->second.hash == hash)
    {
        it->second.lastUse = g_r.number;
        g_texAlphaMin = it->second.alphaMin, g_texMips = it->second.mips, g_texCut = it->second.cutout;
        return it->second.srv;
    }
    const auto texT0 = std::chrono::steady_clock::now();
    struct TexTime { std::chrono::steady_clock::time_point t0; ~TexTime() { g_hitch.texMs += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count(); } } texTime{ texT0 };
    Texture& t = ReserveTexture(key);
    g_hitch.textures++, g_hitch.uploadKb += tw * th * 4 / 1024;
    t.hash = hash;
    g_texAlphaMin = t.alphaMin = LeastAlpha(tx), g_texMips = t.mips = false, g_texCut = t.cutout = false;
    const auto ms = [](std::chrono::steady_clock::time_point a) { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - a).count(); };
    auto c0 = std::chrono::steady_clock::now();
    const int each = std::max(ArtBytes(tx), 2);
    t.tex = GsTexture2D(tw, th, 1, each), t.in = HeapOf(t.tex.Get());
    g_texBytes += uint64_t(tw) * th * each - t.bytes, t.bytes = tw * th * each;
    g_hitch.createMs += ms(c0);
    if (!t.srv)
        t.srv = AllocSrv();
    GsSrv(t.tex.Get(), t.srv, each);
    const UINT pitch = (tw * each + 255) & ~255u;
    c0 = std::chrono::steady_clock::now();
    uint8_t* p;
    const auto [from, off] = RingAlloc(UINT64(pitch) * th, p);
    g_hitch.bufMs += ms(c0);
    c0 = std::chrono::steady_clock::now();
    if (each == 2)
        FillGrey(p, pitch, pixels.data(), tw, tw, th);
    else
        for (uint32_t y = 0; y < th; y++)
            memcpy(p + size_t(y) * pitch, &pixels[size_t(y) * tw], tw * 4);
    g_hitch.copyMs += ms(c0);
    RecordUpload(list, t.tex.Get(), from, off, tw, th, pitch, nullptr, each);
    return t.srv;
}
