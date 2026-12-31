// Texture packs (hal/texpack.h): the pictures drawn in place of the game's textures. A picture is read, shrunk
// and put into an upload buffer by two threads when a draw first wants it (the game's own texture shows until
// then), copied to the card at the start of a later picture, and let go when the packs hold more than their
// share of the video memory (the longest unseen first).
struct PackPicture
{
    enum : uint8_t { kNone, kAsked, kLive, kBad } state = kNone;
    ComPtr<ID3D12Resource> tex;
    UINT srv = 0;
    uint64_t lastUse = 0, bytes = 0;
};
std::vector<PackPicture> g_packs; // by hal::PackFile's numbers
// The cars' photos come the same way (hal/rygar/car_photos.h), on top of the packs' share: kPhotoPack and the photo's number
std::vector<PackPicture> g_photoPictures;
constexpr size_t kPhotosKept = 48; // 2 MB each
PackPicture& PackAt(int n) { return n >= hal::rygar::kPhotoPack ? g_photoPictures[size_t(n - hal::rygar::kPhotoPack)] : g_packs[size_t(n)]; }
bool g_packMissed = false; // a draw's picture was still being read
uint64_t g_packBytes = 0;         // in the live ones
std::atomic<int64_t> g_packPending{ 0 }; // bytes read and not copied yet
struct PackReady
{
    int picture = -1;
    ComPtr<ID3D12Resource> tex, from;
    std::vector<D3D12_PLACED_SUBRESOURCE_FOOTPRINT> at;
    UINT levels = 0;
    DXGI_FORMAT format = DXGI_FORMAT_UNKNOWN;
    uint64_t bytes = 0;
};
std::mutex g_packMutex;
std::condition_variable g_packWork;
std::deque<int> g_packAsked;
std::vector<PackReady> g_packReady;

// gt4.ini's texture_packs, and GT4_PACK_MB (test runs): the video memory they may hold
uint64_t PackBudget()
{
    static const uint64_t budget = [] {
        if (const char* e = getenv("GT4_PACK_MB"))
            return uint64_t(std::max(1, atoi(e))) << 20;
        const uint64_t b = PresenterVideoMemoryBudget();
        const uint32_t mb = b ? uint32_t(b >> 20) : 2048;
        Log("texture packs: %u MB of video memory for the game", mb);
        return uint64_t(std::clamp(mb / 3, 256u, 4096u)) << 20;
    }();
    return budget;
}

void PackLoop()
{
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
    for (;;)
    {
        PackReady r;
        {
            std::unique_lock lock(g_packMutex);
            // (what is read waits in this process's memory, 32-bit: no more than 96 MB of it)
            g_packWork.wait(lock, [] { return !g_packAsked.empty() && g_packPending.load() < (96 << 20); });
            r.picture = g_packAsked.back(), g_packAsked.pop_back(); // the newest first: it is on the screen now
        }
        const bool photo = r.picture >= hal::rygar::kPhotoPack;
        const std::filesystem::path file = photo ? "a car's photo" : hal::PackFile(r.picture);
        PackImage im;
        const char* why = "";
        bool ok = false;
        try
        {
            ok = photo ? hal::rygar::PhotoLoad(r.picture - hal::rygar::kPhotoPack, im, why) : LoadPackImage(file, 2048, im, why);
            if (const int a = photo ? -1 : hal::PackAlpha(r.picture); ok && a >= 0 && im.format == DXGI_FORMAT_R8G8B8A8_UNORM)
                for (const PackLevel& l : im.levels)
                    for (size_t k = l.at + 3; k < l.at + size_t(l.pitch) * l.rows; k += 4) im.bytes[k] = uint8_t(a);
        }
        catch (const std::bad_alloc&)
        {
            why = "no memory left for it";
        }
        if (ok)
        {
            D3D12_HEAP_PROPERTIES hp{ D3D12_HEAP_TYPE_DEFAULT };
            D3D12_RESOURCE_DESC rd{};
            rd.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
            rd.Width = im.levels[0].w, rd.Height = im.levels[0].h;
            rd.DepthOrArraySize = 1, rd.MipLevels = UINT16(im.levels.size());
            rd.Format = im.format;
            rd.SampleDesc.Count = 1;
            r.levels = rd.MipLevels, r.format = im.format, r.at.resize(r.levels);
            UINT64 size = 0;
            g_r.device->GetCopyableFootprints(&rd, 0, r.levels, 0, r.at.data(), nullptr, nullptr, &size);
            r.bytes = g_r.device->GetResourceAllocationInfo(0, 1, &rd).SizeInBytes;
            ok = SUCCEEDED(g_r.device->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd, D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(&r.tex)));
            PresenterName(r.tex, L"a texture pack's picture");
            uint8_t* p = nullptr;
            if (ok)
                r.from = Buffer(size, D3D12_HEAP_TYPE_UPLOAD);
            ok = ok && r.from && SUCCEEDED(r.from->Map(0, nullptr, reinterpret_cast<void**>(&p)));
            if (ok)
            {
                for (UINT k = 0; k < r.levels; k++)
                {
                    const PackLevel& l = im.levels[k];
                    for (UINT y = 0; y < l.rows; y++)
                        memcpy(p + r.at[k].Offset + size_t(y) * r.at[k].Footprint.RowPitch, im.bytes.data() + l.at + size_t(y) * l.pitch, l.pitch);
                }
                r.from->Unmap(0, nullptr);
            }
            else
                why = "no memory left for it";
        }
        if (!ok)
        {
            static std::atomic<int> told{ 0 };
            if (told++ < 20)
                Log("texture packs: %s left out: %s", file.filename().u8string().c_str(), why);
            r.tex = nullptr, r.from = nullptr, r.bytes = 0;
        }
        std::lock_guard lock(g_packMutex);
        g_packPending += int64_t(r.bytes);
        g_packReady.push_back(std::move(r));
    }
}

// more photos than are on a few pages: those unseen the longest go
void PhotosLetGo()
{
    for (;;)
    {
        size_t live = 0;
        PackPicture* oldest = nullptr;
        for (PackPicture& k : g_photoPictures)
            if (k.state == PackPicture::kLive)
                live++, oldest = !oldest || k.lastUse < oldest->lastUse ? &k : oldest;
        if (live <= kPhotosKept || oldest->lastUse + 120 >= g_r.number)
            return;
        g_r.uploads[g_r.frame].push_back(std::move(oldest->tex));
        g_r.deadSrv[g_r.frame].push_back(oldest->srv);
        *oldest = {};
    }
}

// Start of a picture: what the threads have read copied to the card, and the share of memory kept to
void PackUploads(ID3D12GraphicsCommandList* list)
{
    static std::vector<PackReady> ready;
    ready.clear();
    if (g_packs.empty() && g_photoPictures.empty())
        return;
    {
        std::lock_guard lock(g_packMutex);
        uint64_t bytes = 0; // (32 MB a picture: more would hold it up)
        size_t n = 0;
        for (; n < g_packReady.size() && (n == 0 || bytes + g_packReady[n].bytes <= (32u << 20)); n++)
            bytes += g_packReady[n].bytes, ready.push_back(std::move(g_packReady[n]));
        g_packReady.erase(g_packReady.begin(), g_packReady.begin() + ptrdiff_t(n));
        g_packPending -= int64_t(bytes);
    }
    if (!ready.empty())
        g_packWork.notify_all();
    for (PackReady& r : ready)
    {
        PackPicture& k = PackAt(r.picture);
        const bool photo = r.picture >= hal::rygar::kPhotoPack;
        if (!r.tex)
        {
            k.state = PackPicture::kBad;
            if (photo)
                hal::rygar::PhotoBad(r.picture - hal::rygar::kPhotoPack);
            continue;
        }
        for (UINT n = 0; n < r.levels; n++)
        {
            D3D12_TEXTURE_COPY_LOCATION dst{ r.tex.Get(), D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX };
            dst.SubresourceIndex = n;
            D3D12_TEXTURE_COPY_LOCATION src{ r.from.Get(), D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT };
            src.PlacedFootprint = r.at[n];
            g_cnt.worked = true, g_cnt.copies++, Noted(list, __LINE__)->CopyTextureRegion(&dst, 0, 0, 0, &src, nullptr);
        }
        D3D12_RESOURCE_BARRIER b{};
        b.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        b.Transition.pResource = r.tex.Get();
        b.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
        b.Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_DEST;
        b.Transition.StateAfter = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
        NoteBarrier(), Noted(list, __LINE__)->ResourceBarrier(1, &b);
        g_r.uploads[g_r.frame].push_back(std::move(r.from));
        k.srv = AllocSrv();
        D3D12_SHADER_RESOURCE_VIEW_DESC sd{};
        sd.Format = r.format;
        sd.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
        sd.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
        sd.Texture2D.MipLevels = r.levels;
        g_r.device->CreateShaderResourceView(r.tex.Get(), &sd, SrvCpu(k.srv));
        k.tex = std::move(r.tex), k.bytes = r.bytes, k.lastUse = g_r.number, k.state = PackPicture::kLive;
        g_packBytes += photo ? 0 : k.bytes;
    }
    PhotosLetGo();
    // (no more than a quarter of the views either: the game's own textures need theirs)
    static size_t live = 0;
    for (const PackReady& r : ready)
        live += r.picture < hal::rygar::kPhotoPack && g_packs[size_t(r.picture)].state == PackPicture::kLive;
    if (g_packBytes <= PackBudget() && live <= kSrvs / 4)
        return;
    static std::vector<std::pair<uint64_t, uint32_t>> order;
    order.clear();
    for (size_t i = 0; i < g_packs.size(); i++)
        if (g_packs[i].state == PackPicture::kLive && g_packs[i].lastUse + 120 < g_r.number)
            order.push_back({ g_packs[i].lastUse, uint32_t(i) });
    std::sort(order.begin(), order.end());
    size_t gone = 0;
    for (const auto& [use, i] : order)
    {
        if (g_packBytes <= PackBudget() * 3 / 4 && live <= kSrvs * 3 / 16)
            break;
        PackPicture& k = g_packs[i];
        g_r.uploads[g_r.frame].push_back(std::move(k.tex));
        g_r.deadSrv[g_r.frame].push_back(k.srv);
        g_packBytes -= k.bytes, live--, gone++;
        k = {};
    }
    static int told = 0;
    if (gone && told < 20)
        told++, Log("texture packs: %zu pictures let go, %zu kept (%llu MB)", gone, live, (unsigned long long)(g_packBytes >> 20));
}

void PackThreads()
{
    static const bool started = [] {
        for (int k = 0; k < 2; k++)
            std::thread(PackLoop).detach();
        return true;
    }();
    (void)started;
}

// The photo on a card (0: none yet)
UINT PhotoFor(int card)
{
    const int n = hal::rygar::PhotoOf(card);
    if (n < 0)
        return 0;
    if (size_t(n) >= g_photoPictures.size())
        g_photoPictures.resize(size_t(n) + 1);
    PackThreads();
    PackPicture& k = g_photoPictures[size_t(n)];
    k.lastUse = g_r.number;
    if (k.state == PackPicture::kNone)
    {
        k.state = PackPicture::kAsked;
        std::lock_guard lock(g_packMutex);
        g_packAsked.push_back(hal::rygar::kPhotoPack + n);
        g_packWork.notify_one();
    }
    return k.state == PackPicture::kLive ? k.srv : 0;
}

// The pack picture for a texture the game draws (0: none, or not read yet), asked for the first time
UINT PackFor(int n)
{
    if (!GetSettings().texturePacks)
        return 0;
    if (g_packs.empty())
    {
        g_packs.resize(size_t(hal::PackCount()));
        Log("texture packs: up to %llu MB of video memory", (unsigned long long)(PackBudget() >> 20));
        PackThreads();
    }
    PackPicture& k = g_packs[size_t(n)];
    k.lastUse = g_r.number;
    if (k.state == PackPicture::kLive)
        return k.srv;
    // (its share full of what is on the screen: the rest stay the game's own)
    if (k.state == PackPicture::kNone && g_packBytes < PackBudget())
    {
        k.state = PackPicture::kAsked;
        std::lock_guard lock(g_packMutex);
        g_packAsked.push_back(n);
        g_packWork.notify_one();
    }
    g_packMissed |= k.state == PackPicture::kAsked;
    return 0;
}
