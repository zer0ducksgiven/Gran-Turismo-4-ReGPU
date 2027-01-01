// A race picture's last two passes over the whole scene come one after the other: the sun's glare (a small target
// stretched over it, added times the scene's own alpha) and a level taken off everything (Cd * 0x7F >> 7). Both
// read the target and write all of it: done by one draw here, the second's arithmetic after the first's in the
// shader (OWN_BLEND). The first's primitives carry it in composite. GT4_DARKEN=0: never, 2: every other second.
void FoldDarken(hal::GsFrame& f)
{
    static const int mode = getenv("GT4_DARKEN") ? atoi(getenv("GT4_DARKEN")) : int(GetSettings().profile == Profile::Enhanced);
    if (!mode || (mode == 2 && (int(hal::GameSeconds()) & 1)))
        return;
    std::vector<hal::GsPrim>& v = f.prims;
    const size_t n = v.size();
    hal::GsPrim* const data = v.data();
    for (size_t i = 1; i < n; i++)
    {
        const hal::GsPrim& d = data[i];
        if (d.type != 6 || ((d.prim >> 4) & 5) != 4 || (d.alpha & 0xFF) != 0xA9) // a sprite, blended, no texture: (Cd - 0) * FIX + 0
            continue;
        size_t end = i + 1;
        while (end < n && data[end].type == 6 && data[end].prim == d.prim && data[end].alpha == d.alpha && data[end].frame == d.frame && data[end].test == d.test && data[end].scissor == d.scissor && data[end].v[1].rgba == d.v[1].rgba)
            end++;
        const hal::GsPrim& g = data[i - 1];
        size_t from = i;
        while (from > 0 && data[from - 1].type == 6 && data[from - 1].prim == g.prim && data[from - 1].tex0 == g.tex0 && data[from - 1].alpha == g.alpha && data[from - 1].frame == g.frame && data[from - 1].test == g.test &&
               data[from - 1].scissor == g.scissor && data[from - 1].fbTex == g.fbTex)
            from--;
        const auto plain = [](const hal::GsPrim& p) { return !(p.test & 0x4001) && (!((p.test >> 16) & 1) || ((p.test >> 17) & 3) == 1) && ((p.zbuf >> 32) & 1); };
        if (from < i && ((g.prim >> 4) & 5) == 5 && (g.alpha & 0xFF) == 0x58 && g.fbTex >= 0 && uint32_t(g.fbTex) != uint32_t(g.frame & 0x1FF) * 32 && g.frame == d.frame && !(g.frame >> 32) &&
            ((g.frame >> 24) & 0x3F) == 0 && g.scissor == d.scissor && plain(g) && plain(d))
        {
            float a[2][4];
            for (int w = 0; w < 2; w++)
            {
                float* o = a[w];
                o[0] = o[1] = 1e9f, o[2] = o[3] = -1e9f;
                for (size_t k = w ? i : from; k < (w ? end : i); k++)
                    for (int c = 0; c < 2; c++)
                        o[0] = std::min(o[0], v[k].v[c].x), o[1] = std::min(o[1], v[k].v[c].y), o[2] = std::max(o[2], v[k].v[c].x), o[3] = std::max(o[3], v[k].v[c].y);
            }
            if (!memcmp(a[0], a[1], sizeof a[0]))
            {
                for (size_t k = from; k < i; k++)
                {
                    v[k].darken = true;
                    v[k].composite.fix = uint8_t(d.alpha >> 32);
                    v[k].composite.alpha = uint8_t(d.v[1].rgba >> 24);
                }
                for (size_t k = i; k < end; k++) // (left out, not taken out of the list: that moves everything after it)
                    v[k].type = kDeadPrim;
                static bool told = false;
                if (!told)
                    told = true, Log("gs renderer: the glare and the darkening after it in one pass");
                i--;
                continue;
            }
        }
        i = end - 1;
    }
}

// What a picture draws for nothing is left out:
//  - the scene's depths, copied to a half and then a quarter of the size for the spray and the smoke to be tested against, on
//    a track and at a moment with neither (nothing later in the picture uses the copy; the next picture makes its own);
//  - a display buffer cleared, and what little is drawn there, before the finished scene is put over all of it.
// GT4_DROP_DEAD=0: drawn, 2: in turn each second.
void DropDead(hal::GsFrame& f)
{
    static const int mode = getenv("GT4_DROP_DEAD") ? atoi(getenv("GT4_DROP_DEAD")) : 1;
    if (!mode || (mode == 2 && (int(hal::GameSeconds()) & 1)))
        return;
    std::vector<hal::GsPrim>& v = f.prims;
    const size_t n = v.size();
    hal::GsPrim* const data = v.data();
    const auto fbpOf = [](const hal::GsPrim& p) { return uint32_t(p.frame & 0x1FF) * 32; };
    const auto usesZ = [](const hal::GsPrim& p) { return ((p.test >> 16) & 1) && (((p.test >> 17) & 3) != 1 || !((p.zbuf >> 32) & 1)); };
    const auto zFormat = [](const hal::GsPrim& p) { return ((p.frame >> 24) & 0x30) == 0x30; };
    static const bool dropLog = getenv("GT4_DROP_LOG") != nullptr;
    size_t dropped = 0;
    // Single O(N) backward pass: track the 512 possible target FBP indices (blocks / 32) read, Z-tested/written,
    // or blended by any surviving primitive after the current run. `liveColor` tracks colour/local-copy reads alone
    // (a Z-format sprite with fbTex < 0 cannot execute zcopy and never writes the depth buffer, so Z-tests alone do not
    // keep it alive). A Z-copy run whose destination is not live is dropped immediately without adding its own reads,
    // so chained dead copies (1/2 -> 1/4) cascade out together.
    uint64_t live[8]{}, liveColor[8]{};
    const auto markIdx = [&](uint32_t idx, bool color = true) {
        live[idx >> 6] |= 1ull << (idx & 63);
        if (color)
            liveColor[idx >> 6] |= 1ull << (idx & 63);
    };
    const auto markBlocks = [&](int blocks) {
        if (blocks >= 0 && (blocks & 31) == 0 && uint32_t(blocks >> 5) < 512)
            markIdx(uint32_t(blocks >> 5), true);
    };
    const auto markPrim = [&](const hal::GsPrim& q) {
        if (q.type == kDeadPrim)
            return;
        if (q.IsLocalCopy())
        {
            if (q.Mark())
                return;
            const uint32_t b = uint32_t(q.tex0 & 0x3FFF);
            if ((b & 31) == 0)
                markIdx(b >> 5, true);
        }
        else
        {
            if (q.fbTex >= 0)
                markBlocks(q.fbTex);
            if (q.memIdxFbp >= 0)
                markBlocks(q.memIdxFbp);
            if (q.memClutFbp >= 0)
                markBlocks(q.memClutFbp);
            if (q.darken && q.composite.scene >= 0)
                markBlocks(q.composite.scene);
        }
        if (usesZ(q))
            markIdx(uint32_t(q.zbuf & 0x1FF), false);
        if (!zFormat(q) && ((q.prim >> 6) & 1))
            markIdx(uint32_t(q.frame & 0x1FF), true);
    };
    for (size_t e = n; e > 0;)
    {
        size_t a = e - 1;
        const hal::GsPrim& p = data[a];
        // (depths copied as depths; from a buffer nothing was drawn to as colours they come as a texture of local memory)
        if (p.type != 6 || !zFormat(p) || !((p.prim >> 4) & 1) || ((p.tex0 >> 20) & 0x30) != 0x30 || p.Mem() || !((p.zbuf >> 32) & 1))
        {
            markPrim(p);
            e = a;
            continue;
        }
        while (a > 0 && data[a - 1].type == 6 && data[a - 1].frame == p.frame && ((data[a - 1].tex0 ^ p.tex0) & 0x3FFFFFF) == 0 && ((data[a - 1].prim ^ p.prim) & 0x7F0) == 0)
            a--;
        bool hasFbTex = false;
        for (size_t k = a; k < e && !hasFbTex; k++)
            hasFbTex = data[k].fbTex >= 0;
        const uint32_t toIdx = uint32_t(p.frame & 0x1FF);
        const uint64_t* const bits = hasFbTex ? live : liveColor;
        if ((bits[toIdx >> 6] >> (toIdx & 63)) & 1)
        {
            const bool depthOnly = hasFbTex && !((liveColor[toIdx >> 6] >> (toIdx & 63)) & 1);
            for (size_t k = a; k < e; k++)
            {
                if (depthOnly)
                    data[k].regBits |= kZCopyOnly;
                markPrim(data[k]);
            }
        }
        else
        {
            for (size_t k = a; k < e; k++)
                data[k].type = kDeadPrim;
            dropped += e - a;
        }
        e = a;
    }
    // Zero-RGB additive-by-Ad glare runs (Cs = floor(tex * 0 / 128) = 0, so Cs*Ad + Cd == Cd leaves RGB unchanged)
    // whose written alpha is completely overwritten before anything reads that target's alpha (e.g. sun glare on a
    // night/overcast race, followed by the scene darken pass).
    {
        static const bool envDebug = getenv("GT4_ENV_DEBUG") != nullptr;
        const auto plainNoZ = [](const hal::GsPrim& p) { return !(p.test & 0x4001) && (!((p.test >> 16) & 1) || ((p.test >> 17) & 3) == 1) && ((p.zbuf >> 32) & 1); };
        const auto boxArea = [&](size_t a, size_t e, float* o) {
            o[0] = o[1] = 1e9f, o[2] = o[3] = -1e9f;
            float area = 0;
            for (size_t k = a; k < e; k++)
            {
                const float dy = (f.smode2 & 3) == 3 ? (float((data[k].xyoffset >> 32) & 0xF) - 8.0f) / 16.0f : 0.0f;
                for (int c = 0; c < 2; c++)
                    o[0] = std::min(o[0], data[k].v[c].x), o[1] = std::min(o[1], data[k].v[c].y + dy), o[2] = std::max(o[2], data[k].v[c].x), o[3] = std::max(o[3], data[k].v[c].y + dy);
                area += (data[k].v[1].x - data[k].v[0].x) * (data[k].v[1].y - data[k].v[0].y);
            }
            return area;
        };
        for (size_t i = 0; i < n; i++)
        {
            const hal::GsPrim& g = data[i];
            if (g.type != 6 || g.darken || ((g.prim >> 4) & 7) != 5 || (g.alpha & 0xFF) != 0x58 || ((g.tex0 >> 35) & 3) != 0 || (g.v[1].rgba & 0xFFFFFF) != 0 ||
                (g.frame >> 32) != 0 || ((g.frame >> 24) & 0x3F) != 0 || !plainNoZ(g))
                continue;
            size_t gEnd = i + 1;
            bool allZero = g.v[1].x > g.v[0].x && g.v[1].y > g.v[0].y;
            while (gEnd < n && data[gEnd].type == 6 && !data[gEnd].darken && data[gEnd].prim == g.prim && data[gEnd].tex0 == g.tex0 && data[gEnd].alpha == g.alpha &&
                   data[gEnd].frame == g.frame && data[gEnd].test == g.test && data[gEnd].scissor == g.scissor && data[gEnd].fbTex == g.fbTex)
            {
                if ((data[gEnd].v[1].rgba & 0xFFFFFF) != 0 || data[gEnd].v[1].x <= data[gEnd].v[0].x || data[gEnd].v[1].y <= data[gEnd].v[0].y)
                    allZero = false;
                gEnd++;
            }
            const uint32_t to = fbpOf(g);
            if (allZero)
            {
                float gb[4];
                boxArea(i, gEnd, gb);
                for (size_t k = gEnd; k < n; k++)
                {
                    const hal::GsPrim& q = data[k];
                    if (q.type == kDeadPrim)
                        continue;
                    if (q.IsLocalCopy())
                    {
                        // kMarkCourseDrawn (envGround) only reads depth; kMarkWorldDrawn (envApply) passes scene alpha through unchanged (unless debug).
                        const uint32_t m = q.Mark();
                        if (m == hal::GsPrim::kMarkCourseDrawn || (m == hal::GsPrim::kMarkWorldDrawn && !envDebug))
                            continue;
                        break;
                    }
                    if (q.ReadsTarget(to))
                        break;
                    if (fbpOf(q) != to)
                        continue;
                    if ((q.test >> 14) & 1) // DATE reads alpha
                        break;
                    const bool usesAd = ((q.prim >> 6) & 1) && (((q.alpha >> 4) & 3) == 1);
                    if (usesAd)
                        break;
                    // Check if this run unconditionally overwrites alpha over at least gb with the same scissor
                    if (q.type == 6 && !q.darken && (q.frame >> 56) != 0xFF && ((q.frame >> 24) & 0xF) != 1 && q.scissor == g.scissor && plainNoZ(q))
                    {
                        size_t oEnd = k + 1;
                        while (oEnd < n && data[oEnd].type == 6 && !data[oEnd].darken && data[oEnd].frame == q.frame && data[oEnd].prim == q.prim &&
                               data[oEnd].alpha == q.alpha && data[oEnd].test == q.test && data[oEnd].scissor == q.scissor && data[oEnd].fbTex == q.fbTex)
                            oEnd++;
                        float ob[4];
                        const float oArea = boxArea(k, oEnd, ob);
                        if (ob[0] <= gb[0] + 0.01f && ob[1] <= gb[1] + 0.01f && ob[2] >= gb[2] - 0.01f && ob[3] >= gb[3] - 0.01f &&
                            std::fabs(oArea - (ob[2] - ob[0]) * (ob[3] - ob[1])) < 1.0f)
                        {
                            for (size_t d = i; d < gEnd; d++)
                                data[d].type = kDeadPrim;
                            dropped += gEnd - i;
                            break;
                        }
                    }
                }
            }
            i = gEnd - 1;
        }
    }
    // the picture's first run: a fill of the display buffer
    if (n && data[0].type == 6 && !((data[0].prim >> 4) & 1) && !((data[0].prim >> 6) & 1) && !((data[0].test >> 16) & 1) && !(data[0].test & 0x4001) && uint32_t(data[0].frame >> 32) == 0)
    {
        const uint32_t to = fbpOf(data[0]);
        const auto boxOf = [&](size_t a, size_t e, float* o) {
            o[0] = o[1] = 1e9f, o[2] = o[3] = -1e9f;
            for (size_t k = a; k < e; k++)
            {
                const float dy = (f.smode2 & 3) == 3 ? (float((data[k].xyoffset >> 32) & 0xF) - 8.0f) / 16.0f : 0.0f; // (PrimVertices)
                for (int c = 0; c < 2; c++)
                    o[0] = std::min(o[0], data[k].v[c].x), o[1] = std::min(o[1], data[k].v[c].y + dy), o[2] = std::max(o[2], data[k].v[c].x), o[3] = std::max(o[3], data[k].v[c].y + dy);
            }
        };
        size_t fill = 1;
        while (fill < n && data[fill].frame == data[0].frame && data[fill].type == 6 && data[fill].prim == data[0].prim)
            fill++;
        for (size_t k = fill; k < n; k++)
        {
            if (data[k].type == kDeadPrim) // (FoldDarken's or dropped Z-copy)
                continue;
            // (a Z buffer at the same place is another texture here: GT4 keeps its depths in the display buffer not being drawn)
            const bool read = data[k].ReadsTarget(to, false);
            if (!read && fbpOf(data[k]) != to)
                continue;
            if (read || (usesZ(data[k]) && !((data[k].zbuf >> 32) & 1)) || data[k].type != 6)
            {
                if (static int told = 0; dropLog && hal::GameSeconds() > 10 && told++ < 6)
                    Log("dropdead: FBP %u stopped at %zu: read %d z %d type %d fbTex %d prim %llX zbuf %llX test %llX", to, k, read, usesZ(data[k]), data[k].type, data[k].fbTex, (unsigned long long)data[k].prim, (unsigned long long)data[k].zbuf, (unsigned long long)data[k].test);
                break;
            }
            // (opaque, every pixel, the same channels: over it all)
            if (data[k].memPal >= 0 && data[k].fbTex >= 0 && !((data[k].prim >> 6) & 1) && !(data[k].test & 0x4001) && ((data[k].frame ^ data[0].frame) & 0xFFFFFFFF3F000000ull) == 0)
            {
                size_t end = k + 1;
                while (end < n && data[end].frame == data[k].frame && data[end].type == 6 && data[end].fbTex == data[k].fbTex && data[end].memPal >= 0 && data[end].prim == data[k].prim)
                    end++;
                float a[4], b[4];
                boxOf(0, fill, a), boxOf(k, end, b);
                const uint64_t sc = data[k].scissor;
                float area = 0;
                for (size_t q = k; q < end; q++)
                    area += (data[q].v[1].x - data[q].v[0].x) * (data[q].v[1].y - data[q].v[0].y);
                if (b[0] <= a[0] + 0.01f && b[1] <= a[1] + 0.01f && b[2] >= a[2] - 0.01f && b[3] >= a[3] - 0.01f && std::fabs(area - (b[2] - b[0]) * (b[3] - b[1])) < 1.0f && (sc & 0x7FF) == 0 && ((sc >> 32) & 0x7FF) == 0 &&
                    float((sc >> 16) & 0x7FF) + 0.51f >= a[2] && float((sc >> 48) & 0x7FF) + 0.51f >= a[3])
                {
                    for (size_t q = 0; q < k; q++)
                        if (data[q].type != kDeadPrim && fbpOf(data[q]) == to && !zFormat(data[q]))
                            data[q].type = kDeadPrim, dropped++;
                }
                else if (static int told = 0; dropLog && hal::GameSeconds() > 10 && told++ < 6)
                    Log("dropdead: FBP %u fill %.3f,%.3f-%.3f,%.3f scene %.3f,%.3f-%.3f,%.3f area %.1f scissor %llX, %zu between", to, a[0], a[1], a[2], a[3], b[0], b[1], b[2], b[3], area, (unsigned long long)sc, k - fill);
                break;
            }
        }
    }
    if (dropped)
    {
        static int told = 0;
        if (told < 3)
            told++, Log("gs renderer: %zu primitives whose results nothing uses left out of a picture", dropped);
    }
}

// The light flares' tests, a night race's 60 or so a picture, one lamp after another: two patches into the scene's alpha
// (cleared, then set where the lamp isn't hidden), the patch copied to a scratch buffer, made smaller there, and put as one
// pixel into the picture the game reads back. Each lamp's patches broke off the pass over the whole scene, and a tile based
// GPU loads and stores all of it for that (the M1 at native scale: ~70 MB each way, 60 times a picture). A lamp's test
// touches only its own patch of the scene, so the patches of lamps that don't overlap are drawn together, before their
// copies; those that do keep their order. The same draws, each reading what it read before. GT4_LAMP_ORDER=0: as they come,
// 2: in turn each second.
void LampOrder(hal::GsFrame& f)
{
    static const int mode = getenv("GT4_LAMP_ORDER") ? atoi(getenv("GT4_LAMP_ORDER")) : int(GT4_LAMP_ORDER_DEFAULT);
    if (!mode || (mode == 2 && (int(hal::GameSeconds()) & 1)))
        return;
    std::vector<hal::GsPrim>& v = f.prims;
    const auto textured = [](const hal::GsPrim& p) { return ((p.prim >> 4) & 1) != 0; };
    struct Lamp
    {
        size_t at, count;
        float x0, y0, x1, y1; // the patches, and what the copy reads
        unsigned layer;
    };
    // one lamp's test from v[i] on: how many primitives (0: none)
    const auto lampAt = [&](size_t i, Lamp& l) -> size_t {
        if (i + 5 > v.size())
            return 0;
        const hal::GsPrim &clear = v[i], &set = v[i + 1], &copy = v[i + 2];
        // (the scene's alpha alone, no depths written)
        if (clear.type != 6 || set.type != 6 || copy.type != 6 || uint32_t(clear.frame >> 32) != 0x00FFFFFF || set.frame != clear.frame || set.zbuf != clear.zbuf || set.scissor != clear.scissor || textured(clear) ||
            textured(set) || !((clear.zbuf >> 32) & 1) || ((clear.prim | set.prim) & 0x40) || ((clear.test | set.test) & 0x4001) || ((clear.test >> 17) & 3) != 1 || ((set.test >> 17) & 3) != 2)
            return 0;
        const uint32_t scene = clear.Destination(), scratch = copy.Destination();
        if (!textured(copy) || copy.Mem() || copy.fbTex != int(scene) || scratch == scene || !((copy.zbuf >> 32) & 1) || ((copy.frame >> 16) & 0x3F) != 1)
            return 0;
        size_t n = i + 3;
        while (n < v.size() && n < i + 12 && v[n].type == 6 && textured(v[n]) && !v[n].Mem() && v[n].fbTex == int(scratch) && v[n].Destination() == scratch && ((v[n].zbuf >> 32) & 1))
            n++;
        if (n == i + 3 || n >= v.size())
            return 0;
        const hal::GsPrim& out = v[n];
        if (out.type != 6 || !textured(out) || out.Mem() || out.fbTex != int(scratch) || out.Destination() == scratch || out.Destination() == scene || !((out.zbuf >> 32) & 1) || ((out.frame >> 16) & 0x3F) != 1)
            return 0;
        l.x0 = l.y0 = 1e9f, l.x1 = l.y1 = -1e9f;
        const auto take = [&](float x, float y) { l.x0 = std::min(l.x0, x), l.y0 = std::min(l.y0, y), l.x1 = std::max(l.x1, x), l.y1 = std::max(l.y1, y); };
        for (int c = 0; c < 2; c++)
        {
            take(clear.v[c].x, clear.v[c].y), take(set.v[c].x, set.v[c].y);
            const bool fst = (copy.prim >> 8) & 1;
            if (!fst && !(copy.v[c].q > 0.0f))
                return 0;
            const float tw = float(1u << ((copy.tex0 >> 26) & 0xF)), th = float(1u << ((copy.tex0 >> 30) & 0xF));
            take(fst ? copy.v[c].s : copy.v[c].s / copy.v[c].q * tw, fst ? copy.v[c].t : copy.v[c].t / copy.v[c].q * th);
        }
        if (!(l.x1 - l.x0 < 64.0f && l.y1 - l.y0 < 64.0f))
            return 0;
        l.x0 -= 2.0f, l.y0 -= 2.0f, l.x1 += 2.0f, l.y1 += 2.0f; // (the filter's neighbours, and a line's half)
        l.at = i, l.count = n + 1 - i;
        return l.count;
    };
    static std::vector<Lamp> lamps;
    static std::vector<hal::GsPrim> was;
    for (size_t i = 0; i + 5 <= v.size();)
    {
        // (cheap to pass over: a sprite that writes alpha alone starts one)
        if (v[i].type != 6 || uint32_t(v[i].frame >> 32) != 0x00FFFFFF)
        {
            i++;
            continue;
        }
        lamps.clear();
        size_t end = i;
        unsigned layers = 0;
        for (Lamp l; lampAt(end, l) && (lamps.empty() || v[end].frame == v[i].frame);)
        {
            l.layer = 0;
            for (const Lamp& o : lamps)
                if (o.x0 < l.x1 && l.x0 < o.x1 && o.y0 < l.y1 && l.y0 < o.y1)
                    l.layer = std::max(l.layer, o.layer + 1);
            layers = std::max(layers, l.layer + 1);
            lamps.push_back(l), end += l.count;
        }
        if (lamps.size() < 2)
        {
            i = std::max(end, i + 1);
            continue;
        }
        if (layers < lamps.size())
        {
            was.assign(v.begin() + ptrdiff_t(i), v.begin() + ptrdiff_t(end));
            size_t to = i;
            for (unsigned k = 0; k < layers; k++)
            {
                for (size_t part = 0; part < 2; part++) // (the clears, then the patches: one run each)
                    for (const Lamp& l : lamps)
                        if (l.layer == k)
                            v[to++] = was[l.at - i + part];
                for (const Lamp& l : lamps)
                    if (l.layer == k)
                        for (size_t n = 2; n < l.count; n++)
                            v[to++] = was[l.at - i + n];
            }
        }
        if (static size_t most = 0; lamps.size() > most + 7)
            most = lamps.size(), Log("gs renderer: %zu light tests drawn in %u rounds", lamps.size(), layers);
        i = end;
    }
}

// The glare over the scene reads a small picture (the sun's shine) drawn just before it: the pass over the whole scene ended
// for that picture, and one began again after it, the scene stored and loaded once each on a tile based GPU. The small
// picture's draws read nothing of the scene, so they go before the scene's first here, when nothing between them has to do
// with its memory; then the glare is drawn in the scene's own open pass (g_glareInPlace: DrawPicture reads the scene where it
// draws rather than changing textures). GT4_SHINE_FIRST=0: as they come.
bool g_glareInPlace = false; // (this picture's GsFrame::shineFirst)
void ShineFirst(hal::GsFrame& f)
{
    f.shineFirst = false;
#if GT4_MACOS
    if (!GT4_AB_SWITCH("GT4_SHINE_FIRST", true) || hal::InBetweens() || GetSettings().ssLighting)
        return;
    std::vector<hal::GsPrim>& v = f.prims;
    const auto zOf = [](const hal::GsPrim& p) { return uint32_t(p.zbuf & 0x1FF) * 32; };
    const auto not_ = [](int why, size_t at) { static const bool log = getenv("GT4_DROP_LOG") != nullptr; static int told = 0; if (log && hal::GameSeconds() > 10 && told++ < 20) Log("shine first: not, %d at %zu", why, at); };
    size_t g = 0;
    while (g < v.size() && !(v[g].darken && v[g].type == 6 && v[g].fbTex >= 0 && v[g].composite.scene < 0))
        g++;
    if (g == v.size())
        return;
    const uint32_t shine = uint32_t(v[g].fbTex);
    size_t a = g;
    while (a > 0 && (v[a - 1].type == hal::GsPrim::kDeadPrim || (!v[a - 1].IsLocalCopy() && v[a - 1].type != hal::GsPrim::kCurvePass && v[a - 1].Destination() == shine)))
        a--;
    while (a < g && v[a].type == hal::GsPrim::kDeadPrim)
        a++;
    if (a == g)
        return not_(1, g);
    // the GS memory a primitive's target takes, by its scissor (32 blocks a page of 64 x 32 pixels)
    const auto endOf = [](const hal::GsPrim& p, uint32_t base) { return base + std::max<uint32_t>(uint32_t(p.frame >> 16) & 0x3F, 1) * ((uint32_t(p.scissor >> 48) & 0x7FF) / 32 + 1) * 32; };
    uint32_t from = ~0u, to = 0;
    for (size_t k = a; k < g; k++)
    {
        const hal::GsPrim& p = v[k];
        if (p.type == hal::GsPrim::kDeadPrim)
            continue;
        if (p.fbTex >= 0 || p.Mem() || p.type > 6)
            return not_(2, k); // (reads a target)
        from = std::min({ from, shine, zOf(p) }), to = std::max({ to, endOf(p, shine), endOf(p, zOf(p)) });
    }
    size_t s = 0;
    while (s < a && (v[s].type == hal::GsPrim::kDeadPrim || v[s].IsLocalCopy() || v[s].frame != v[g].frame))
        s++;
    if (s >= a)
        return not_(3, a);
    const auto within = [&](int b) { return b >= 0 && uint32_t(b) >= from && uint32_t(b) < to; };
    for (size_t k = s; k < a; k++)
    {
        const hal::GsPrim& p = v[k];
        if (p.type == hal::GsPrim::kDeadPrim || p.Mark())
            continue;
        if (p.IsLocalCopy() || p.type == hal::GsPrim::kCurvePass)
            return not_(4, k);
        const uint32_t d = p.Destination(), z = zOf(p);
        const bool zUsed = !((p.zbuf >> 32) & 1) || (((p.test >> 16) & 1) && ((p.test >> 17) & 3) != 1);
        if (within(p.fbTex) || within(p.memIdxFbp) || within(p.memClutFbp) || (d < to && endOf(p, d) > from) || (zUsed && z < to && endOf(p, z) > from))
            return not_(5, k);
    }
    std::rotate(v.begin() + ptrdiff_t(s), v.begin() + ptrdiff_t(a), v.begin() + ptrdiff_t(g));
    f.shineFirst = true;
    static bool told = false;
    if (!std::exchange(told, true))
        Log("gs renderer: the glare's picture (FBP %u) drawn before the scene, %zu primitives past", shine, a - s);
#endif
}

// The showroom's car, smoothed: GT4 draws it four times, each a fraction of a pixel aside, and averages them. For each it puts
// the background into a buffer S, all of it, draws the car and its shadow there, and blends all of S into another, A, by 1,
// 1/2, 1/3 and 1/4. Away from the car the four are the same picture: S holds it from the first, and an average of equals is
// what A holds already (Cd + (Cs - Cd) * F). So from the second on, the background and the blend are drawn only where the car
// and its shadow are, in any of the four (kBoxed): the same pixels in every buffer, 4 of the showroom's 19 ms at the
// M1's screen. The dealers' also draws the car's reflection so, twice, and does some for nothing, which goes:
//  - a background put under one that covers it whole;
//  - an average copied into S and from there, whole, back over itself: only its alpha changes.
// GT4_CAR_BOX=0: all as GT4 draws it (the default on Windows, but for graphics in the processor).
bool CarBoxOn()
{
#if GT4_MACOS
    return GT4_AB_SWITCH("GT4_CAR_BOX", true);
#else
    return GT4_AB_SWITCH("GT4_CAR_BOX", WeakGpu());
#endif
}
void CarBox(hal::GsFrame& f)
{
    if (!CarBoxOn() || hal::InBetweens() || GetSettings().ssLighting || f.view >= 0 || MultiviewCount() > 1)
        return;
    std::vector<hal::GsPrim>& v = f.prims;
    static const bool log = getenv("GT4_DROP_LOG") != nullptr;
    static int told = 0;
    const auto drawn = [](const hal::GsPrim& p) { return p.type != hal::GsPrim::kDeadPrim && !p.IsLocalCopy() && p.type != hal::GsPrim::kCurvePass && !p.darken; };
    // side by side over all of the scissor?
    struct Cover { float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f, area = 0; };
    const auto add = [](Cover& c, const hal::GsPrim& p) {
        c.x0 = std::min(c.x0, p.v[0].x), c.y0 = std::min(c.y0, p.v[0].y), c.x1 = std::max(c.x1, p.v[1].x), c.y1 = std::max(c.y1, p.v[1].y);
        c.area += (p.v[1].x - p.v[0].x) * (p.v[1].y - p.v[0].y);
    };
    const auto whole = [](const Cover& c, uint64_t scissor) {
        const float w = float((scissor >> 16) & 0x7FF) + 1, h = float((scissor >> 48) & 0x7FF) + 1;
        return !(scissor & 0x7FF) && !((scissor >> 32) & 0x7FF) && c.x0 <= -0.4f && c.y0 <= -0.4f && c.x1 >= w - 0.6f && c.y1 >= h - 0.6f && c.area >= w * h - 0.5f;
    };
    // [i, end): S whole into another buffer, texel for pixel, blended by FIX (or as it is)
    const auto blended = [&](size_t i, bool opaque = false) -> size_t {
        const hal::GsPrim& p = v[i];
        if (!drawn(p) || p.type != 6 || p.fbTex < 0 || p.Mem() || ((p.prim >> 4) & 0x17) != (opaque ? 0x11u : 0x15u) || (p.test & 0x4001) || (p.frame >> 32) ||
            (opaque ? !((p.zbuf >> 32) & 1) || (((p.test >> 16) & 1) && ((p.test >> 17) & 3) != 1) : uint32_t(p.alpha & 0xFF) != 0x64 || (uint32_t(p.alpha >> 32) & 0xFF) > 0x80 || ((p.test >> 16) & 1)) ||
            uint32_t(p.fbTex) == p.Destination() || ((p.frame >> 24) & 0x3F) || ((p.tex0 >> 20) & 0x3F) > (opaque ? 1u : 0u) || ((p.tex0 >> 34) & 7) != 1 || (p.tex1 & 0x20) || (p.regBits & 0x3C))
            return i;
        Cover c;
        size_t e = i;
        for (; e < v.size() && v[e].type == 6 && v[e].frame == p.frame && v[e].fbTex == p.fbTex && v[e].alpha == p.alpha && v[e].prim == p.prim && v[e].tex0 == p.tex0 && v[e].test == p.test && v[e].scissor == p.scissor && !v[e].darken; e++)
        {
            for (int n = 0; n < 2; n++)
                if (std::fabs(v[e].v[n].s - (v[e].v[n].x + 0.5f)) > 0.01f || std::fabs(v[e].v[n].t - (v[e].v[n].y + 0.5f)) > 0.01f || v[e].v[n].rgba != 0x80808080u)
                    return i;
            add(c, v[e]);
        }
        return whole(c, p.scissor) ? e : i;
    };
    // a sample: S's background [begin, ground), its car up to blend, the blend up to end; its shadow, put over the screen by
    // the sprite `over` (0: none), and where that is
    struct Sample { size_t begin, ground, blend, end, over; float box[4]; };
    static std::vector<Sample> samples;
    samples.clear();
    uint32_t S = ~0u, A = ~0u;
    const auto done = [&] {
        if (samples.size() > 1)
        {
            // where any of them differs from the background
            float box[4] = { 1e9f, 1e9f, -1e9f, -1e9f };
            const auto grow = [&](const hal::GsPrim& p) {
                for (int n = 0; n < p.count; n++)
                    box[0] = std::min(box[0], p.v[n].x), box[1] = std::min(box[1], p.v[n].y), box[2] = std::max(box[2], p.v[n].x), box[3] = std::max(box[3], p.v[n].y);
            };
            for (const Sample& s : samples)
                if (s.over)
                    box[0] = std::min(box[0], s.box[0]), box[1] = std::min(box[1], s.box[1]), box[2] = std::max(box[2], s.box[2]), box[3] = std::max(box[3], s.box[3]);
            for (const Sample& s : samples)
                for (size_t k = s.ground; k < s.blend; k++)
                    if (k != s.over && drawn(v[k]) && v[k].Destination() == S)
                        grow(v[k]);
            const uint64_t sc = v[samples[0].blend].scissor;
            const auto cut = [](float x, float most) { return uint64_t(std::clamp(x, 0.0f, most)); }; // (in 4 pixels, four or more to spare)
            const uint64_t x0 = cut(std::floor(box[0] / 4.0f) - 1, 255), y0 = cut(std::floor(box[1] / 4.0f) - 1, 255), x1 = cut(std::ceil(box[2] / 4.0f) + 2, 255), y1 = cut(std::ceil(box[3] / 4.0f) + 2, 255);
            if (box[0] <= box[2] && ((sc >> 16) & 0x7FF) < 1020 && ((sc >> 48) & 0x7FF) < 1020 && x1 > x0 && y1 > y0)
            {
                const uint64_t packed = x0 << 32 | y0 << 40 | x1 << 48 | y1 << 56;
                const auto within = [&](size_t k) { v[k].fogcol = (v[k].fogcol & 0xFFFFFFFFu) | packed, v[k].regBits |= kBoxed; };
                for (size_t n = 0; n < samples.size(); n++)
                {
                    const Sample& s = samples[n];
                    if (s.over)
                        within(s.over);
                    for (size_t k = s.begin; n && k < s.ground; k++)
                        within(k);
                    for (size_t k = s.blend; n && k < s.end; k++)
                        within(k);
                }
                static double said = -1; // (GT4_DROP_LOG: every other second)
                if (said < 0 || (log && hal::GameSeconds() > said + 2))
                    said = hal::GameSeconds(), Log("gs renderer: the showroom car's %zu samples over the background only in %u,%u-%u,%u (FBP %u into %u)", samples.size(), unsigned(x0 * 4), unsigned(y0 * 4), unsigned(x1 * 4), unsigned(y1 * 4), S, A);
            }
        }
        samples.clear(), S = A = ~0u;
    };
    // v[k] puts a shadow over all of S: a buffer cleared to nothing since g and drawn into, blended by its alpha, which leaves
    // S as it was wherever that is 0. Where it is not, into s.box.
    const auto shadow = [&](size_t g, size_t k, Sample& s) -> size_t {
        const hal::GsPrim& p = v[k];
        const float w = p.v[1].s - p.v[0].s, h = p.v[1].t - p.v[0].t;
        if (((p.prim >> 4) & 0x17) != 0x15 || uint32_t(p.alpha & 0xFF) != 0x44 || uint32_t(p.frame >> 32) != 0xFF000000u || (p.test & 0x4001) || !((p.zbuf >> 32) & 1) || ((p.test >> 17) & 3) != 1 || ((p.tex0 >> 20) & 0x3F) || ((p.tex0 >> 34) & 7) != 1 || p.Mem() ||
            w <= 0 || h <= 0)
            return 5;
        float at[4] = { 1e9f, 1e9f, -1e9f, -1e9f };
        Cover clear;
        bool any = false;
        for (size_t n = g; n < k; n++)
        {
            const hal::GsPrim& q = v[n];
            if (!drawn(q) || int(q.Destination()) != p.fbTex)
                continue;
            if (!any && q.type == 6 && !((q.prim >> 4) & 0x7) && !(q.frame >> 32) && !(q.test & 0x4001) && (!((q.test >> 16) & 1) || ((q.test >> 17) & 3) == 1) && !q.v[1].rgba)
            {
                add(clear, q);
                continue;
            }
            if (!any && !whole(clear, q.scissor))
                return 6;
            any = true;
            for (int c = 0; c < q.count; c++)
                at[0] = std::min(at[0], q.v[c].x), at[1] = std::min(at[1], q.v[c].y), at[2] = std::max(at[2], q.v[c].x), at[3] = std::max(at[3], q.v[c].y);
        }
        if (!any)
            return 7;
        const float sx = (p.v[1].x - p.v[0].x) / w, sy = (p.v[1].y - p.v[0].y) / h;
        const auto X = [&](float x) { return p.v[0].x + (x + 0.5f - p.v[0].s) * sx; };
        const auto Y = [&](float y) { return p.v[0].y + (y + 0.5f - p.v[0].t) * sy; };
        s.over = k, s.box[0] = X(at[0] - 2), s.box[1] = Y(at[1] - 2), s.box[2] = X(at[2] + 2), s.box[3] = Y(at[3] + 2); // (smoothed over a texel)
        return 0;
    };
    // is all that v[m] drew in buffer s drawn over from v[k] on, before anything reads it?
    const auto rewritten = [&](size_t k, uint32_t s, size_t m) {
        for (; k < v.size(); k++)
        {
            const hal::GsPrim& p = v[k];
            if (p.type == hal::GsPrim::kDeadPrim)
                continue;
            if (!drawn(p) || p.ReadsTarget(s) || (((p.test >> 16) & 1) && uint32_t(p.zbuf & 0x1FF) * 32 == s))
                return false;
            if (p.Destination() == s)
                return p.scissor == v[m].scissor && !((p.frame ^ v[m].frame) & 0x3F0000) && blended(k, true) != k;
        }
        return false;
    };
    // [i, e): S over all of A again, where S is A's own copy (made just before) with one alpha. The alpha alone, then.
    const auto roundTrip = [&](size_t i, size_t e) {
        const uint32_t s = uint32_t(v[i].fbTex), a = v[i].Destination();
        size_t n = i;
        Cover c;
        while (n > 0 && drawn(v[n - 1]) && v[n - 1].type == 6 && v[n - 1].Destination() == s && uint32_t(v[n - 1].frame >> 32) == 0x00FFFFFFu && !((v[n - 1].prim >> 4) & 0x7) && !(v[n - 1].test & 0x14001) && v[n - 1].scissor == v[i].scissor &&
               v[n - 1].v[1].rgba == v[i - 1].v[1].rgba && !((v[n - 1].frame >> 24) & 0x3F))
            add(c, v[--n]);
        if (n == i || i - n != e - i || !whole(c, v[i].scissor))
            return false;
        size_t m = n;
        while (m > 0 && v[m - 1].type == 6 && v[m - 1].Destination() == s && v[m - 1].fbTex == int(a))
            m--;
        if (m == n || v[m].scissor != v[i].scissor || blended(m, true) != n)
            return false;
        for (size_t k = 0; k < e - i; k++)
        {
            v[i + k] = v[n + k];
            v[i + k].frame = (v[i + k].frame & ~0x1FFull) | a / 32, v[i + k].zbuf |= 1ull << 32;
        }
        if (rewritten(e, s, m))
            for (size_t k = m; k < i; k++)
                v[k].type = hal::GsPrim::kDeadPrim;
        return true;
    };
    size_t from = 0;
    for (size_t i = 0; i < v.size(); i++)
    {
        const size_t e = blended(i);
        if (e == i)
            continue;
        const uint32_t s = uint32_t(v[i].fbTex), a = v[i].Destination(), fix = uint32_t(v[i].alpha >> 32) & 0xFF;
        const uint64_t scissor = v[i].scissor;
        if (fix == 0x80 && roundTrip(i, e))
        {
            done();
            from = e, i = e - 1;
            continue;
        }
        const uint32_t zbp = uint32_t(v[i].zbuf & 0x1FF);
        // the background: all of S's colours, its alpha and the depths, by sprites that keep nothing of what it held
        size_t b = from, why = 0;
        while (b < i && !(drawn(v[b]) && v[b].Destination() == s))
            b++;
        const auto isGround = [&](const hal::GsPrim& p) {
            return drawn(p) && p.type == 6 && p.Destination() == s && p.scissor == scissor && !((p.prim >> 6) & 1) && !((p.prim >> 5) & 1) && !(p.test & 0x4001) && (!((p.test >> 16) & 1) || ((p.test >> 17) & 3) == 1) && !p.Mem() && p.fbTex != int(s) &&
                   p.fbTex != int(a);
        };
        // (the first sample may stand behind other pictures drawn in S: from the last background before the blend)
        if (samples.empty())
        {
            size_t k = i;
            for (; k > from; k--)
                if (isGround(v[k - 1]))
                    break;
            for (b = k; b > from && isGround(v[b - 1]); b--) {}
        }
        // (one of them alone all over it, in colour, alpha and depth: those before it are never seen)
        for (size_t k = b, n; k < i && isGround(v[k]); k = n)
        {
            Cover c;
            const auto over = [&](const hal::GsPrim& p) {
                return isGround(p) && !(p.frame >> 32) && !((p.frame >> 24) & 0x3F) && ((p.test >> 16) & 1) && !((p.zbuf >> 32) & 1) && uint32_t(p.zbuf & 0x1FF) == zbp && p.v[0].z == 0 && p.v[1].z == 0;
            };
            for (n = k; n < i && over(v[n]) && v[n].prim == v[k].prim && v[n].fbTex == v[k].fbTex; n++)
                add(c, v[n]);
            if (n == k)
                n = k + 1;
            else if (whole(c, scissor))
            {
                bool only = true;
                for (size_t q = b; q < k; q++)
                    only = only && (((v[q].zbuf >> 32) & 1) || !((v[q].test >> 16) & 1) || uint32_t(v[q].zbuf & 0x1FF) == zbp);
                if (!only)
                    break;
                for (; b < k; b++)
                    v[b].type = hal::GsPrim::kDeadPrim;
            }
        }
        Cover colour, alpha, depth;
        size_t g = b;
        for (; g < i && isGround(v[g]); g++)
        {
            const uint32_t mask = uint32_t(v[g].frame >> 32);
            if (!(mask & 0x00FFFFFF))
                add(colour, v[g]);
            if (!(mask >> 24) && !((v[g].frame >> 24) & 0x3F)) // (as the last to write it leaves it: one value, over all of it)
            {
                if ((v[g].prim >> 4) & 1)
                    alpha = {};
                else
                    add(alpha, v[g]);
            }
            if (((v[g].test >> 16) & 1) && !((v[g].zbuf >> 32) & 1) && uint32_t(v[g].zbuf & 0x1FF) == zbp && v[g].v[0].z == 0 && v[g].v[1].z == 0)
                add(depth, v[g]);
        }
        if (!whole(colour, scissor) || !whole(alpha, scissor) || !whole(depth, scissor))
            why = 1;
        // between: S's car, and its shadow in a buffer of its own; nothing that has to do with A, or reads S, or writes what
        // the background is read from
        Sample one{ b, g, i, e, 0, {} };
        for (size_t k = g; k < i && !why; k++)
        {
            const hal::GsPrim& p = v[k];
            if (p.type == hal::GsPrim::kDeadPrim)
                continue;
            const uint32_t d = p.Destination();
            const bool depths = ((p.test >> 16) & 1) && !((p.zbuf >> 32) & 1) && uint32_t(p.zbuf & 0x1FF) == zbp;
            if (!drawn(p) || p.ReadsTarget(s) || p.ReadsTarget(a) || d == a || (d == s ? p.scissor != scissor : depths))
                why = 2;
            else if (d == s && p.fbTex >= 0 && p.type == 6)
                why = one.over ? 3 : shadow(g, k, one);
            for (size_t n = b; n < g && !why; n++)
                if (v[n].fbTex == int(d))
                    why = 4;
        }
        // the same background as the last sample's, draw for draw
        if (!samples.empty())
        {
            const Sample& l = samples.back();
            bool same = s == S && a == A && fix < 0x80 && g - b == l.ground - l.begin;
            for (size_t n = 0; same && n < g - b; n++)
            {
                const hal::GsPrim &p = v[b + n], &q = v[l.begin + n];
                same = p.fbTex == q.fbTex && p.tex == q.tex && (!((p.prim >> 4) & 1) || (!((p.tex0 ^ q.tex0) & (((p.tex0 >> 20) & 0x3F) <= 1 ? 0x1FFFFFFFFFull : ~0ull)) && // (the CLUT's fields: no matter without one)
                        p.clamp == q.clamp && p.tex1 == q.tex1)) && !((p.frame ^ q.frame) & 0x00FFFFFFFFFFFFFFull) && p.xyoffset == q.xyoffset && !((p.prim ^ q.prim) & 0x7FF) &&
                       p.test == q.test && p.zbuf == q.zbuf;
                for (int c = 0; same && c < 2; c++)
                    same = p.v[c].x == q.v[c].x && p.v[c].y == q.v[c].y && p.v[c].z == q.v[c].z && p.v[c].s == q.v[c].s && p.v[c].t == q.v[c].t && p.v[c].rgba == q.v[c].rgba;
            }
            for (size_t k = l.end; same && k < b; k++) // (nothing between them)
                same = v[k].type == hal::GsPrim::kDeadPrim;
            if (!same)
                done();
        }
        if (log && told++ < 60)
            Log("car box: blend at %zu of %u into %u by %02X: ground %zu-%zu, %zu before it, why %zu", i, s, a, fix, b, g, samples.size(), why);
        if (why)
            done();
        else if (!samples.empty() || fix == 0x80)
            S = s, A = a, samples.push_back(one);
        from = e, i = e - 1;
    }
    done();
}

// The player's wheels turning (func_00453BB0): in one buffer GT4 stretches the rim (lines 0 to 63) to twice its height (lines
// 64 to 191), draws it again turned on every other line, and shrinks that back over the rim; again with half the angle, up to
// six times. Read as a target drawing itself, that was a pass and copies for each of the three draws, 11 passes a wheel, in the
// middle of the scene, each over all of the buffer's target (2816 x 2748 where the game had drawn a bigger picture before).
// Here the stretched ones and the rims go into two pictures of their own, of just this size (WheelPicture; FRAME's bits 9 to
// 15 say which, kStretched or kRim, and so do fbTex's bits 16 and up where one is read): two passes a step and no copy, the
// last rim alone into the buffer. The turned one's corners read a few lines past the rim's 64: those go into its picture too
// (Past). A wheel whose texture is under 64 wide (one further off) has all of it that much smaller. And all of it goes before the scene, or behind the last that has to do with the buffer.
// GT4_OWN_WHEELS=0: as GT4 draws it; GT4_WHEELS_FIRST=0: where GT4 draws it.
bool OwnWheelsOn()
{
    return GT4_AB_SWITCH("GT4_OWN_WHEELS", true); // (a picture 1.23 -> 1.12 ms on an RTX 4070, Tsukuba)
}
void OwnWheels(hal::GsFrame& f)
{
    const auto Past = [](float size) { return size * (94.0f / 64.0f); }; // (within three pages: 96 blocks)
    if (f.wheels || !OwnWheelsOn() || hal::InBetweens() || GetSettings().ssLighting || f.view >= 0 || MultiviewCount() > 1)
        return;
    std::vector<hal::GsPrim>& v = f.prims;
    // a draw of the chain: all of 64 x 192 (size x 3 size), opaque, no tests, whole colours
    const auto plain = [](const hal::GsPrim& p, int type, uint32_t size) {
        return p.type == type && !p.darken && !p.Mem() && p.memPal < 0 && p.memIdxFbp < 0 && p.memClutFbp < 0 && ((p.prim >> 4) & 1) && !((p.prim >> 6) & 1) && ((p.frame >> 16) & 0x3F) == 1 && ((p.frame >> 24) & 0x3F) == 0 && !(p.frame >> 32) &&
               p.scissor == (uint64_t(3 * size - 1) << 48 | uint64_t(size - 1) << 16) && !(p.test & 1) && !((p.test >> 14) & 1) && ((p.zbuf >> 32) & 1) && (!((p.test >> 16) & 1) || ((p.test >> 17) & 3) == 1);
    };
    const auto lines = [](const hal::GsPrim& p) { return (p.regBits >> 4) & 3; }; // (SCANMSK)
    struct Chain { size_t a, b, to; float top; uint32_t size; };
    static std::vector<Chain> chains;
    chains.clear();
    for (size_t i = 0; i < v.size(); i++)
    {
        const uint32_t size = uint32_t(v[i].scissor >> 16 & 0x7FF) + 1;
        if ((size != 64 && size != 32 && size != 16) || !plain(v[i], 5, size) || lines(v[i]) || v[i].fbTex >= 0 || v[i].tex < 0)
            continue;
        const uint64_t frame = v[i].frame;
        const uint32_t d = v[i].Destination();
        size_t b = i, k = i;
        const float whole = float(size);
        float top = whole; // (where the stretched one begins: over the rim's last half line, which the turned one then reads)
        for (bool first = true;; first = false)
        {
            // stretched, over all of its half; turned, on every other line; shrunk
            const auto reads = [&](const hal::GsPrim& p) { return first ? p.fbTex < 0 && p.tex == v[i].tex && p.tex0 == v[i].tex0 : p.fbTex == int(d); };
            float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
            size_t n = k;
            for (; n < v.size() && v[n].frame == frame && plain(v[n], 5, size) && !lines(v[n]) && reads(v[n]); n++)
                for (int c = 0; c < v[n].count; c++)
                    x0 = std::min(x0, v[n].v[c].x), y0 = std::min(y0, v[n].v[c].y), x1 = std::max(x1, v[n].v[c].x), y1 = std::max(y1, v[n].v[c].y);
            if (n != k + 2 || x0 > 0.0f || y0 > whole - 0.5f || y0 < whole - 1.5f || x1 < whole - 1.0f || y1 < 3.0f * whole - 1.0f)
                break;
            const size_t turned = n;
            float past = 0;
            for (; n < v.size() && v[n].frame == frame && plain(v[n], 5, size) && lines(v[n]) && reads(v[n]); n++)
                for (int c = 0; c < v[n].count; c++)
                    past = std::max(past, v[n].v[c].t);
            if (n != turned + 2 || n >= v.size() || (!first && !(past < Past(whole) - 1)))
                break;
            const hal::GsPrim& s = v[n];
            if (s.frame != frame || !plain(s, 6, size) || lines(s) || s.fbTex != int(d) || s.count != 2 || !((s.prim >> 8) & 1) || s.v[0].y > 0.0f || s.v[0].y < -1.0f || s.v[1].y > whole || s.v[1].y < whole - 1.0f || s.v[0].x > 0.0f || s.v[1].x < whole - 1.0f ||
                s.v[0].t != whole || s.v[1].t != 3.0f * whole)
                break;
            b = k = n + 1, top = std::min(top, y0);
        }
        if (b == i)
            continue;
        // whoever reads it afterwards reads the rim alone
        bool rim = true;
        for (size_t n = b; n < v.size() && rim; n++)
        {
            const hal::GsPrim& p = v[n];
            if (p.type == hal::GsPrim::kDeadPrim || p.Mark())
                continue;
            if (!p.IsLocalCopy() && p.type != hal::GsPrim::kCurvePass && p.Destination() == d)
                break;
            rim = !p.ReadsTarget(d) || (!p.IsLocalCopy() && p.memIdxFbp != int(d) && p.memClutFbp != int(d) && (1u << ((p.tex0 >> 26) & 0xF)) <= size && (1u << ((p.tex0 >> 30) & 0xF)) <= size);
        }
        if (!rim)
        {
            i = b - 1;
            continue;
        }
        size_t to = i;
        if (GT4_AB_SWITCH("GT4_WHEELS_FIRST", true))
        {
            // (the rim and the lines past it are 96 blocks; the rest is no longer drawn into the buffer)
            for (; to > 0; to--)
            {
                const hal::GsPrim& p = v[to - 1];
                if (p.type == hal::GsPrim::kDeadPrim || p.Mark())
                    continue;
                if (p.IsLocalCopy() || p.type == hal::GsPrim::kCurvePass || (p.Destination() >= d && p.Destination() < d + 96) || p.ReadsTarget(d) || (((p.prim >> 4) & 1) && p.fbTex >= int(d) && p.fbTex < int(d + 96)))
                    break;
            }
            // (where a pass ends anyway)
            for (; to > 0 && to < i && v[to].frame == v[to - 1].frame; to++) {}
        }
        chains.push_back({ i, b, to, top, size });
        i = b - 1;
    }
    if (chains.empty())
        return;
    for (const hal::GsPrim& p : v)
        if (p.type != hal::GsPrim::kDeadPrim && !p.IsLocalCopy() && (((p.frame >> 9) & 0x7F) >= kRim || (p.fbTex >= 0 && uint32_t(p.fbTex) >> 16 >= kRim)))
            return;
    for (const Chain& c : chains)
        for (size_t k = c.a; k < c.b; k++)
        {
            hal::GsPrim& p = v[k];
            if (p.fbTex >= 0)
                p.fbTex |= int((p.type == 6 ? kStretched : kRim) << 16);
            if (k + 1 < c.b)
                p.frame |= uint64_t(p.type == 6 ? kRim : kStretched) << 9;
        }
    f.wheels = true;
    static std::vector<hal::GsPrim> sorted; // (`passing` held)
    sorted.clear(), sorted.reserve(v.size());
    size_t skip = 0;
    for (size_t i = 0; i < v.size(); i++)
    {
        for (const Chain& c : chains)
            if (c.to == i)
                for (size_t k = c.a; k < c.b; k++)
                {
                    sorted.push_back(v[k]);
                    if (v[k].type != 6 || k + 1 == c.b)
                        continue;
                    hal::GsPrim& p = sorted.emplace_back(v[k]); // (the lines past the rim, as they are)
                    p.v[0].y = c.top, p.v[0].t = c.top + 0.5f;
                    p.v[1].y = Past(float(c.size)) - 0.5f, p.v[1].t = Past(float(c.size));
                }
        while (skip < chains.size() && i >= chains[skip].b)
            skip++;
        if (skip < chains.size() && i >= chains[skip].a)
            continue;
        sorted.push_back(v[i]);
    }
    v.swap(sorted);
    static bool told = false;
    if (!told)
        told = true, Log("gs renderer: %zu wheels' blur (FBP %u) in pictures of their own, from draw %zu to %zu", chains.size(), chains[0].a < v.size() ? unsigned(v[chains[0].to].frame & 0x1FF) * 32 : 0, chains[0].a, chains[0].to);
}

// The glare and the darkening (FoldDarken) are the last thing done to the scene; then it is copied into the display buffer,
// through the colour curves (FoldCurves). With the window's own lines a pixel of the one is a pixel of the other, so one
// pass does all of it: the glare's draw, into the display buffer, reading the scene. The scene itself stays without its
// glare, which nothing sees: the next picture starts it afresh. The glare's primitives carry the scene
// and the copy's colour in composite. GT4_FOLD_SCENE=0: never, 2: every other second.
bool SameGrids(uint32_t scene, uint32_t display);
void FoldScene(hal::GsFrame& f)
{
    static const int mode = getenv("GT4_FOLD_SCENE") ? atoi(getenv("GT4_FOLD_SCENE")) : 1;
    if (!mode || (mode == 2 && (int(hal::GameSeconds()) & 1)) || hal::InBetweens() || GetSettings().ssLighting)
        return;
    std::vector<hal::GsPrim>& v = f.prims;
    const auto no = [&](int why, size_t at) { static const bool log = getenv("GT4_DROP_LOG") != nullptr; static int told = 0; if (log && hal::GameSeconds() > 10 && told++ < 30) Log("foldscene: not, %d at %zu of %zu (view %d)", why, at, f.prims.size(), int(f.view)); };
    const auto fbpOf = [](const hal::GsPrim& p) { return uint32_t(p.frame & 0x1FF) * 32; };
    const auto dyOf = [&](const hal::GsPrim& p) { return (f.smode2 & 3) == 3 ? (float((p.xyoffset >> 32) & 0xF) - 8.0f) / 16.0f : 0.0f; }; // (PrimVertices)
    size_t g = 0;
    while (g < v.size() && !(v[g].type == 6 && v[g].darken && v[g].composite.scene < 0))
        g++;
    if (g == v.size())
        return;
    const uint32_t scene = fbpOf(v[g]);
    size_t gEnd = g;
    while (gEnd < v.size() && v[gEnd].type == 6 && v[gEnd].darken && v[gEnd].composite == v[g].composite && v[gEnd].frame == v[g].frame)
        gEnd++;
    size_t c = gEnd;
    while (c < v.size() && (v[c].type == kDeadPrim || (!v[c].ReadsTarget(scene, false) && fbpOf(v[c]) != scene)))
        c++;
    if (c == v.size() || v[c].type != 6 || uint32_t(v[c].fbTex) != scene || v[c].memPal < 0 || ((v[c].prim >> 5) & 3) || (v[c].test & 0x4001) || !((v[c].zbuf >> 32) & 1) || ((v[c].tex0 >> 35) & 3) != 0 ||
        ((v[c].frame >> 24) & 0xF) != 1 || (v[c].frame >> 32) || fbpOf(v[c]) == scene)
        return no(1, c);
    // Moving glare to the final copy must preserve its source. A local
    // transfer or an intervening render can replace it before the copy.
    for (size_t j = g; j < gEnd; ++j)
        for (size_t k = gEnd; k < c; ++k)
            if (v[k].type != kDeadPrim && v[j].ReadsTarget(v[k].Destination()))
                return no(6, k);
    size_t cEnd = c;
    float box[4] = { 1e9f, 1e9f, -1e9f, -1e9f }, area = 0;
    for (; cEnd < v.size() && v[cEnd].type == 6 && v[cEnd].frame == v[c].frame && uint32_t(v[cEnd].fbTex) == scene && v[cEnd].memPal == v[c].memPal && v[cEnd].prim == v[c].prim; cEnd++)
    {
        const hal::GsPrim& p = v[cEnd];
        const float dy = dyOf(p), tw = float(1u << ((p.tex0 >> 26) & 0xF)), th = float(1u << ((p.tex0 >> 30) & 0xF));
        for (int n = 0; n < 2; n++)
        {
            // (texel under pixel: straight across, two lines to one)
            const bool fst = (p.prim >> 8) & 1; // (UVs: texels already)
            const float q = !fst && p.v[n].q ? p.v[n].q : 1.0f, u = p.v[n].s * (fst ? 1.0f : tw) / q, w = p.v[n].t * (fst ? 1.0f : th) / q;
            if (std::fabs(u - (p.v[n].x + 0.5f)) > 0.02f || std::fabs(w - 2.0f * (p.v[n].y + 0.5f + dy)) > 0.02f || (p.v[n].rgba & 0xFFFFFF) != (v[c].v[1].rgba & 0xFFFFFF))
            {
                if (static int told = 0; told++ < 2)
                    Log("gs renderer: the scene's copy not folded: texel %.3f,%.3f at pixel %.3f,%.3f (dy %.3f)", u, w, p.v[n].x, p.v[n].y, dy);
                return no(2, c);
            }
            box[0] = std::min(box[0], p.v[n].x), box[1] = std::min(box[1], p.v[n].y + dy), box[2] = std::max(box[2], p.v[n].x), box[3] = std::max(box[3], p.v[n].y + dy);
        }
        area += (p.v[1].x - p.v[0].x) * (p.v[1].y - p.v[0].y);
    }
    for (size_t k = cEnd; k < v.size(); k++) // (the scene read again, or drawn on)
        if (v[k].type != kDeadPrim && (v[k].ReadsTarget(scene, false) || fbpOf(v[k]) == scene))
            return no(3, c);
    const uint32_t display = fbpOf(v[c]);
    for (const hal::GsPrim& p : v)
        if (p.memIdxFbp == int(scene) || p.memClutFbp == int(scene) || p.memIdxFbp == int(display) || p.memClutFbp == int(display))
            return no(4, c); // (whole samples then: not pixel for pixel)
    float gb[4] = { 1e9f, 1e9f, -1e9f, -1e9f }, gArea = 0;
    for (size_t k = g; k < gEnd; k++)
    {
        const float dy = dyOf(v[k]);
        for (int n = 0; n < 2; n++)
            gb[0] = std::min(gb[0], v[k].v[n].x), gb[1] = std::min(gb[1], v[k].v[n].y + dy), gb[2] = std::max(gb[2], v[k].v[n].x), gb[3] = std::max(gb[3], v[k].v[n].y + dy);
        gArea += (v[k].v[1].x - v[k].v[0].x) * (v[k].v[1].y - v[k].v[0].y);
    }
    const auto line = [](float y) { return (y + 0.5f) * 0.5f - 0.5f; }; // a scene line's place in the display buffer
    if (std::fabs(gb[0] - box[0]) > 0.01f || std::fabs(line(gb[1]) - box[1]) > 0.01f || std::fabs(gb[2] - box[2]) > 0.01f || std::fabs(line(gb[3]) - box[3]) > 0.01f ||
        std::fabs(area - (box[2] - box[0]) * (box[3] - box[1])) > 1.0f || std::fabs(gArea - (gb[2] - gb[0]) * (gb[3] - gb[1])) > 1.0f || !SameGrids(scene, display))
        return no(5, c);
    static std::vector<hal::GsPrim> moved;
    moved.assign(v.begin() + ptrdiff_t(g), v.begin() + ptrdiff_t(gEnd));
    const hal::GsPrim to = v[c];
    for (hal::GsPrim& p : moved)
    {
        const float dy = dyOf(p), dt = dyOf(to);
        for (int n = 0; n < 2; n++)
            p.v[n].y = line(p.v[n].y + dy) - dt;
        p.frame = to.frame, p.zbuf = to.zbuf, p.xyoffset = to.xyoffset, p.scissor = to.scissor, p.test = to.test, p.memPal = to.memPal;
        p.composite.scene = int16_t(scene), p.composite.rgb = to.v[1].rgba & 0xFFFFFF;
    }
    // the copy's place taken by the glare's draw, the glare's own left out
    for (size_t k = g; k < gEnd; k++)
        v[k].type = kDeadPrim;
    const size_t n = std::min(moved.size(), cEnd - c);
    std::copy(moved.begin(), moved.begin() + ptrdiff_t(n), v.begin() + ptrdiff_t(c));
    if (n < moved.size())
        v.insert(v.begin() + ptrdiff_t(c + n), moved.begin() + ptrdiff_t(n), moved.end());
    for (size_t k = c + n; k < cEnd; k++)
        v[k].type = kDeadPrim;
    static bool told = false;
    if (!std::exchange(told, true))
        Log("gs renderer: the glare, the darkening and the colour curves in the one pass that puts the scene (FBP %u) into the display buffer", scene);
}

// Drops an empty off-screen overlay cleared to all-zero (0,0,0,0) and immediately additively blended (Cs + Cd = Cd)
// onto a 24-bit display buffer (PSMCT24) with nothing else drawn into or reading the cleared buffer (e.g. GT4's wet-weather
// rain spray buffer when Rygar's weather replaces GT4's spray). Running before TileSets lets FoldCurves fold the colour
// curves directly into the scene copy instead of falling back to a separate full-screen kCurvePass.
void DropZeroOverlay(hal::GsFrame& f)
{
    static const int mode = getenv("GT4_DROP_DEAD") ? atoi(getenv("GT4_DROP_DEAD")) : 1;
    if (!mode || (mode == 2 && (int(hal::GameSeconds()) & 1)) || hal::InBetweens() || GetSettings().ssLighting)
        return;
    std::vector<hal::GsPrim>& v = f.prims;
    const size_t n = v.size();
    const auto fbpOf = [](const hal::GsPrim& p) { return uint32_t(p.frame & 0x1FF) * 32; };
    const auto zbpOf = [](const hal::GsPrim& p) { return uint32_t(p.zbuf & 0x1FF) * 32; };
    for (size_t i = 0; i < n; )
    {
        const hal::GsPrim& c0 = v[i];
        // Untextured, unblended, unmasked 32-bit all-zero sprite clear with no alpha/date test and ZTST=ALWAYS (or ZTE=0)
        if (c0.type != 6 || c0.count != 2 || ((c0.prim >> 4) & 5) || c0.Mem() || c0.darken || c0.v[1].rgba != 0 ||
            (c0.frame >> 32) || ((c0.frame >> 24) & 0x3F) != 0 || (c0.test & 0x4001) ||
            (((c0.test >> 16) & 1) && ((c0.test >> 17) & 3) != 1))
        {
            i++;
            continue;
        }
        const uint32_t buf = fbpOf(c0), zbuf = zbpOf(c0);
        const bool writesZ = !((c0.zbuf >> 32) & 1);
        const uint64_t sc = c0.scissor;
        if ((sc & 0x7FF) != 0 || ((sc >> 32) & 0x7FF) != 0)
        {
            i++;
            continue;
        }
        const float sw = float((sc >> 16) & 0x7FF) + 1.0f, sh = float((sc >> 48) & 0x7FF) + 1.0f;
        size_t cEnd = i;
        float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f, area = 0.0f;
        while (cEnd < n && v[cEnd].type == 6 && v[cEnd].count == 2 && v[cEnd].frame == c0.frame && v[cEnd].prim == c0.prim &&
               v[cEnd].test == c0.test && v[cEnd].zbuf == c0.zbuf && v[cEnd].scissor == sc && !v[cEnd].Mem() && !v[cEnd].darken &&
               v[cEnd].v[1].rgba == 0)
        {
            x0 = std::min(x0, v[cEnd].v[0].x), y0 = std::min(y0, v[cEnd].v[0].y);
            x1 = std::max(x1, v[cEnd].v[1].x), y1 = std::max(y1, v[cEnd].v[1].y);
            area += (v[cEnd].v[1].x - v[cEnd].v[0].x) * (v[cEnd].v[1].y - v[cEnd].v[0].y);
            cEnd++;
        }
        if (x0 > 0.01f || y0 > 0.01f || x1 < sw - 0.6f || y1 < sh - 0.6f || area < sw * sh - 1.0f)
        {
            i = cEnd;
            continue;
        }
        // Immediately following (skipping dead prims / marks): additive sprite(s) reading buf into a 24-bit display target
        size_t o = cEnd;
        while (o < n && (v[o].type == kDeadPrim || v[o].Mark()))
            o++;
        if (o >= n)
        {
            i = cEnd;
            continue;
        }
        const uint32_t dst = fbpOf(v[o]);
        size_t oEnd = o;
        bool ok = dst != buf && ((v[o].frame >> 24) & 0x3F) == 1; // PSMCT24 (no alpha channel)
        while (ok && oEnd < n && v[oEnd].type == 6 && v[oEnd].count == 2 && v[oEnd].fbTex == int(buf) && fbpOf(v[oEnd]) == dst)
        {
            const hal::GsPrim& p = v[oEnd];
            const uint32_t tfx = uint32_t((p.tex0 >> 35) & 3);
            const bool addZero = ((p.prim >> 4) & 1) && ((p.prim >> 6) & 1) && !((p.prim >> 5) & 1) && !p.Mem() && !p.darken &&
                                 (p.alpha & 0xCF) == 0x48 && (tfx == 0 || tfx == 1) && ((p.zbuf >> 32) & 1) && !(p.test & 0x4001);
            // Sampling must stay strictly inside the cleared [0, sw) x [0, sh) box (REGION_CLAMP or in-bounds clamped UV)
            const uint32_t wms = uint32_t(p.clamp & 3), wmt = uint32_t((p.clamp >> 2) & 3);
            const bool uIn = (wms == 2 && float((p.clamp >> 14) & 0x3FF) < sw - 0.01f) ||
                             (wms == 1 && ((p.prim >> 8) & 1) && p.v[0].s >= 0.0f && p.v[1].s <= sw && p.v[0].s <= p.v[1].s);
            const bool vIn = (wmt == 2 && float((p.clamp >> 34) & 0x3FF) < sh - 0.01f) ||
                             (wmt == 1 && ((p.prim >> 8) & 1) && p.v[0].t >= 0.0f && p.v[1].t <= sh && p.v[0].t <= p.v[1].t);
            if (!addZero || !uIn || !vIn)
            {
                ok = false;
                break;
            }
            oEnd++;
        }
        if (!ok || oEnd == o)
        {
            i = cEnd;
            continue;
        }
        // Verify nothing after oEnd reads buf, reads zbuf (if written), or reads dst's alpha
        bool safe = true;
        bool dstOverwritten = false;
        for (size_t k = oEnd; k < n && safe; k++)
        {
            const hal::GsPrim& q = v[k];
            if (q.type == kDeadPrim || q.Mark())
                continue;
            if (q.ReadsTarget(buf))
                safe = false;
            if (writesZ)
            {
                if (q.ReadsTarget(zbuf))
                    safe = false;
                if (!q.IsLocalCopy() && zbpOf(q) == zbuf && (((q.test >> 16) & 1) && ((q.test >> 17) & 3) > 1))
                    safe = false;
            }
            if (!dstOverwritten && !q.IsLocalCopy() && fbpOf(q) == dst)
            {
                if (((q.test >> 14) & 1) || (((q.prim >> 6) & 1) && ((q.alpha >> 4) & 3) == 1))
                    safe = false;
            }
        }
        if (safe)
        {
            for (size_t k = i; k < cEnd; k++)
                v[k].type = kDeadPrim;
            for (size_t k = o; k < oEnd; k++)
                v[k].type = kDeadPrim;
            static bool told = false;
            if (!std::exchange(told, true))
                Log("gs renderer: empty overlay (FBP %u onto %u) dropped before colour curves", buf, dst);
        }
        i = oEnd;
    }
}

// The curves below come straight after the draw that puts the finished scene into the display buffer: that draw
// can send its colours through them itself (the pixel shader's IS_CURVED), and the eleven full-screen passes of
// the tiles are gone. Only as GT4 does it in a race: the whole picture, each channel its own curve of one CLUT,
// nothing in between but the flicker filter's second pass (left out anyway with deflicker off), and nothing
// reading the tiles' buffer after. Returns the primitives taken out before `at` (+ 1; 0: not folded).
// GT4_CURVES=0: never, 2: every other second.
// (present: the tiles that are there, fewer than `tiles` when only the first came (TileSets); box: then what they all cover.
// told, when asked for: what a fold went by)
struct FoldedTiles { size_t tiles = 0, nIn = 0, nOut = 0; uint32_t picture = 0, buffer = 0; float box[4] = {}; uint64_t number = 0; unsigned count = 0; } g_folded;
size_t FoldCurves(hal::GsFrame& f, size_t at, size_t tiles, size_t nIn, size_t nOut, uint32_t picture, uint32_t buffer, size_t present = 0, const float* covers = nullptr)
{
    if (!present)
        present = tiles;
    static const int mode = getenv("GT4_CURVES") ? atoi(getenv("GT4_CURVES")) : 1;
    if (!mode || (mode == 2 && (int(hal::GameSeconds()) & 1)) || GetSettings().deflicker)
        return 0;
    std::vector<hal::GsPrim>& v = f.prims; const auto why = [&](int k) { static int told = 0; if (told < 12) told++, Log("gs renderer: colour curves not folded: %d (%zu tiles, in %zu out %zu, picture %u)", k, tiles, nIn, nOut, picture); return size_t(0); };
    const size_t n = nIn + nOut, end = at + present * n;
    if (nIn % 3 || nIn < 3)
        return why(1);
    // red, blue, green: which byte of the pixel each third reads, and where it writes (its one channel, alone)
    const size_t third = nIn / 3;
    const hal::GsPrim &r = v[at], &b = v[at + third], &g = v[at + 2 * third];
    const auto rgb = [](const hal::GsPrim& p) { return p.v[1].rgba & 0xFFFFFF; };
    const auto samePal = [&](int k) {
        if (k == r.memPal || k < 0 || r.memPal < 0)
            return k == r.memPal;
        const hal::GsTexture &x = *f.textures[size_t(r.memPal)], &y = *f.textures[size_t(k)];
        return &x == &y || (x.hash && x.hash == y.hash && x.w == y.w && x.h == y.h);
    };
    if (rgb(r) != 0x80 || rgb(b) != 0x800000 || rgb(g) != 0x8000 || r.memPal < 0 || !samePal(b.memPal) || !samePal(g.memPal))
        return why(2);
    for (size_t t = 0; t < present; t++) // (one CLUT for them all)
        if (!samePal(v[at + t * n].memPal))
            return why(3);
    const auto box = [&](size_t a, size_t e, size_t step, size_t from, float* o) {
        o[0] = o[1] = 1e9f, o[2] = o[3] = -1e9f;
        for (size_t k = a; k < e; k++)
            if (step == 0 || (k - a) % step >= from)
                for (int c = 0; c < 2; c++)
                    o[0] = std::min(o[0], v[k].v[c].x), o[1] = std::min(o[1], v[k].v[c].y), o[2] = std::max(o[2], v[k].v[c].x), o[3] = std::max(o[3], v[k].v[c].y);
    };
    const auto readLater = [&] { // the tiles' buffer, after them
        for (size_t k = end; k < v.size(); k++)
        {
            if (v[k].ReadsTarget(buffer))
                return true;
            if (v[k].Destination() == buffer && v[k].type == 6 && v[k].fbTex < 0)
                break;
        }
        return false;
    };
    // Something was drawn over the scene's copy (a wet track's spray, a night track's lights): the curves go over all of the
    // picture then, as one pass of their own in place of the tiles (kCurvePass). GT4_CURVE_PASS=0: the tiles, 2: every
    // other second.
    const auto pass = [&](int k) -> size_t {
        static const int on = getenv("GT4_CURVE_PASS") ? atoi(getenv("GT4_CURVE_PASS")) : 1;
        float c[4];
        if (covers)
            memcpy(c, covers, sizeof c);
        else
            box(at, end, n, nIn, c);
        if (!on || (on == 2 && (int(hal::GameSeconds()) & 1)) || hal::InBetweens() || float(tiles) * 2048.0f != (c[2] - c[0]) * (c[3] - c[1]) || readLater() || (uint32_t(v[at + nIn].frame >> 32) & 0xFFFFFF))
            return why(k);
        hal::GsPrim p = v[at + nIn];
        p.type = kCurvePass, p.count = 2, p.prim = (p.prim & ~0x7F7u) | 0x16, p.test = 0, p.zbuf |= 1ull << 32;
        p.tex = p.memIdx = p.memIdxFbp = p.memClutFbp = -1, p.memIdxFbw = p.memClutFbw = 0, p.fbTex = int(picture), p.memPal = r.memPal;
        p.v[0].x = c[0], p.v[0].y = c[1], p.v[1].x = c[2], p.v[1].y = c[3];
        g_folded = { tiles, nIn, nOut, picture, buffer, { c[0], c[1], c[2], c[3] }, g_r.number, g_folded.count + 1 };
        v[at] = p;
        if (present < tiles)
            for (size_t d = at + 1; d < end; d++)
                v[d].type = kDeadPrim;
        else
            v.erase(v.begin() + ptrdiff_t(at + 1), v.begin() + ptrdiff_t(end));
        static bool toldPass = false;
        if (!toldPass)
            toldPass = true, Log("gs renderer: the colour curves (FBP %u through %u, %zu tiles) as one pass over the picture", picture, buffer, tiles);
        return 1;
    };
    // the picture's own draw before them (skipping primitives already dropped, e.g. DropZeroOverlay)
    const auto runBefore = [&](size_t e) {
        while (e > 0 && v[e - 1].type == kDeadPrim)
            e--;
        size_t a = e;
        while (a > 0 && uint32_t(v[a - 1].frame & 0x1FF) * 32 == picture && v[a - 1].type == 6 && v[a - 1].fbTex >= 0 && v[a - 1].alpha == v[e - 1].alpha && v[a - 1].prim == v[e - 1].prim &&
               v[a - 1].fbTex == v[e - 1].fbTex && v[a - 1].frame == v[e - 1].frame)
            a--;
        return std::pair<size_t, size_t>{ a, e };
    };
    auto [draw, drawEnd] = runBefore(at);
    if (draw < drawEnd && ((v[draw].prim >> 6) & 1))
    {
        if (v[draw].alpha != 0x4000000064ull)
            return pass(4);
        std::tie(draw, drawEnd) = runBefore(draw);
    }
    if (draw == drawEnd || ((v[draw].prim >> 6) & 1) || !((v[draw].prim >> 4) & 1) || uint32_t(v[draw].fbTex) == picture || (v[draw].test & 0x4001) || !((v[draw].zbuf >> 32) & 1))
        return pass(5);
    // both over the same rectangle
    float d[4], c[4];
    box(draw, drawEnd, 0, 0, d), box(at, end, n, nIn, c);
    if (covers)
        memcpy(c, covers, sizeof c);
    if (std::fabs(d[0] - c[0]) > 0.75f || std::fabs(d[1] - c[1]) > 0.75f || std::fabs(d[2] - c[2]) > 0.75f || std::fabs(d[3] - c[3]) > 0.75f || float(tiles) * 2048.0f != (c[2] - c[0]) * (c[3] - c[1]))
        return pass(6);
    if (readLater())
        return why(7);
    const int pal = r.memPal;
    for (size_t k = draw; k < drawEnd; k++)
        v[k].memPal = pal; // (a CLUT without 8-bit reads, GsPrim::Mem: the curves)
    g_folded = { tiles, nIn, nOut, picture, buffer, { c[0], c[1], c[2], c[3] }, g_r.number, g_folded.count + 1 };
    const size_t cut = at - drawEnd;
    if (present < tiles)
        for (size_t k = drawEnd; k < end; k++)
            v[k].type = kDeadPrim;
    else
        v.erase(v.begin() + ptrdiff_t(drawEnd), v.begin() + ptrdiff_t(end));
    static bool told = false;
    if (!told)
        told = true, Log("gs renderer: the colour curves (FBP %u through %u, %zu tiles) applied by the scene's own copy", picture, buffer, tiles);
    return cut + 1;
}
// GT4's colour curves are drawn tile by tile: a 64 x 32 tile of the picture (a page of GS memory) has its
// channels, read as 8-bit indices through the curve's CLUT, written side by side into a page-sized buffer (three
// runs of sprites), and is then written back from there (eight strips, the buffer their CLUT); the next tile does
// the same through the same buffer. Seventy tiles a race picture, the GPU finishing each half before the other
// starts and each strip a draw of its own: 770 draws and 140 waits, a third of the picture's GPU time.
// A tile reads and writes its own page of the picture only, so here each gets a page of the buffer to itself and
// the halves go together: all tiles' first run, the second, ... (eleven draws, two waits), the same texels read
// and written. Which tile a sprite is of goes with it as a page number (tilePage; the shader's g_page).
// The last tile takes the buffer's first page, where the game's own order leaves it.
void BatchTiles(hal::GsFrame& f);
// The sets of tiles a picture came with (hal::GsTileSet): one seen for the first time is kept, and once its picture has
// been drawn without the tiles (FoldCurves) a few times the GS side is told; from then on the first tile comes alone, and is
// folded by what was found about the whole set. Where that does not go (a picture put together differently), the others
// are made from the ones kept, and all is as if they had come.
void TileSets(hal::GsFrame& f)
{
    struct Kept { std::vector<hal::GsPrim> prims; FoldedTiles how; unsigned folded = 0; };
    static std::map<uint64_t, Kept> kept;
    std::vector<hal::GsPrim>& v = f.prims;
    static const bool plain = (!getenv("GT4_TILES") || atoi(getenv("GT4_TILES")) == 1) && (!getenv("GT4_CURVES") || atoi(getenv("GT4_CURVES")) == 1);
    for (size_t s = f.tileSets.size(); s-- > 0;)
    {
        const hal::GsTileSet& t = f.tileSets[s];
        if (!t.first || t.end > v.size() || t.begin >= t.end)
            continue;
        const auto k = kept.find(t.hash);
        if (k == kept.end() || k->second.prims.size() != size_t(t.end - t.begin) * t.count)
        {
            static int told = 0;
            if (told < 5)
                told++, Log("gs renderer: the colour curves' other tiles are not there (%u of %u)", t.end - t.begin, t.count);
            continue;
        }
        const Kept& whole = k->second;
        const FoldedTiles& h = whole.how;
        const size_t n = t.end - t.begin;
        // (the buffers may be elsewhere now; all else about the first tile is as it was)
        bool alike = h.nIn + h.nOut == n;
        for (size_t p = 0; p < n && alike; p++)
        {
            const hal::GsPrim &a = whole.prims[p], &b = v[t.begin + p];
            alike = a.type == b.type && a.prim == b.prim && a.count == b.count && a.tex1 == b.tex1 && a.clamp == b.clamp && a.alpha == b.alpha && a.test == b.test && ((a.frame ^ b.frame) & ~0x1FFull) == 0 && a.scissor == b.scissor &&
                    a.texa == b.texa && a.v[0].x == b.v[0].x && a.v[0].y == b.v[0].y && a.v[1].x == b.v[1].x && a.v[1].y == b.v[1].y && (a.memIdxFbp >= 0) == (b.memIdxFbp >= 0) && (a.memClutFbp >= 0) == (b.memClutFbp >= 0) &&
                    a.memIdxFbw == b.memIdxFbw && a.memClutFbw == b.memClutFbw && (a.memPal >= 0) == (b.memPal >= 0);
        }
        const uint32_t picture = alike ? uint32_t(v[t.begin].memIdxFbp) : 0, buffer = uint32_t(v[t.begin].frame & 0x1FF) * 32;
        alike = alike && v[t.begin].memIdxFbp >= 0 && uint32_t(v[t.begin].tex0 & 0x3FFF) - picture == uint32_t(whole.prims[0].tex0 & 0x3FFF) - h.picture && uint32_t(v[t.begin + h.nIn].frame & 0x1FF) * 32 == picture;
        static const bool make = getenv("GT4_TILE_SETS") && atoi(getenv("GT4_TILE_SETS")) == 2; // (to check the making of them)
        static const bool turns = getenv("GT4_TILE_SETS") && atoi(getenv("GT4_TILE_SETS")) == 4;
        if (plain && alike && !make && !(turns && (int(hal::GameSeconds()) & 1)) && FoldCurves(f, t.begin, h.tiles, h.nIn, h.nOut, picture, buffer, 1, h.box))
            continue;
        std::vector<hal::GsPrim> rest(whole.prims.begin() + ptrdiff_t(n), whole.prims.end());
        for (size_t p = 0; p < rest.size(); p++)
        {
            // (the first tile's draw of now, at the kept one's place in the picture)
            const hal::GsPrim was = rest[p], &first = whole.prims[p % n];
            hal::GsPrim& q = rest[p];
            q = v[t.begin + p % n];
            for (int c = 0; c < 2; c++)
                q.v[c].x += was.v[c].x - first.v[c].x, q.v[c].y += was.v[c].y - first.v[c].y, q.v[c].s = was.v[c].s, q.v[c].t = was.v[c].t;
            q.tex0 = (q.tex0 & ~0x3FFFull) | ((q.tex0 + (was.tex0 & 0x3FFF) - (first.tex0 & 0x3FFF)) & 0x3FFF);
        }
        v.insert(v.begin() + ptrdiff_t(t.end), rest.begin(), rest.end());
        static int told = 0;
        if (told < 5)
            told++, Log("gs renderer: the colour curves' other %zu tiles made from the ones kept", t.count - size_t(1));
    }
    // (a picture with one whole set of them)
    const hal::GsTileSet* set = plain && f.tileSets.size() == 1 && !f.tileSets[0].first ? &f.tileSets[0] : nullptr;
    const unsigned before = g_folded.count;
    static std::vector<hal::GsPrim> copy;
    if (set && set->end <= v.size() && set->begin < set->end && (set->end - set->begin) % set->count == 0)
    {
        if (kept.size() >= 16) // (about 1 MB each, never let go: one the GS side was told of must stay. A race has one or two)
            set = nullptr;
        else if (!kept.count(set->hash))
            copy.assign(v.begin() + set->begin, v.begin() + set->end);
    }
    else
        set = nullptr;
    BatchTiles(f);
    if (set && g_folded.count == before + 1 && g_folded.tiles == set->count && (g_folded.nIn + g_folded.nOut) * g_folded.tiles == set->end - set->begin)
    {
        Kept& k = kept[set->hash];
        if (k.prims.empty())
            k.prims = std::move(copy), copy.clear(), k.how = g_folded; // (both of the one picture: its buffers are in them)
        if (++k.folded == 3)
            hal::TilesLearned(set->hash), Log("gs renderer: the colour curves' tiles known (%016llX): the first will do", (unsigned long long)set->hash);
    }
}
void BatchTiles(hal::GsFrame& f)
{
    static const int mode = getenv("GT4_TILES") ? atoi(getenv("GT4_TILES")) : 1; // 0: off; 2: off every other second (tests)
    if (!mode || (mode == 2 && (int(hal::GameSeconds()) & 1)))
        return;
    std::vector<hal::GsPrim>& v = f.prims;
    const auto fbpOf = [](const hal::GsPrim& p) { return uint32_t(p.frame & 0x1FF) * 32; };
    // the first half's sprites: indices from a target, the CLUT from local memory, into another buffer
    const auto isIn = [&](const hal::GsPrim& p) { return p.memIdxFbp >= 0 && p.type == 6 && p.count == 2 && p.memClutFbp < 0 && uint32_t(p.memIdxFbp) != fbpOf(p); };
    const auto same = [](const hal::GsPrim& a, const hal::GsPrim& b, uint64_t tex0Mask) {
        return ((a.tex0 ^ b.tex0) & tex0Mask) == 0 && a.prim == b.prim && a.type == b.type && a.count == b.count && a.tex1 == b.tex1 && a.clamp == b.clamp && a.alpha == b.alpha && a.test == b.test &&
               a.frame == b.frame && a.zbuf == b.zbuf && a.scissor == b.scissor && a.texa == b.texa && a.fogcol == b.fogcol && a.xyoffset == b.xyoffset && a.regBits == b.regBits && a.memIdxFbp == b.memIdxFbp &&
               a.memClutFbp == b.memClutFbp && a.memIdxFbw == b.memIdxFbw && a.memClutFbw == b.memClutFbw;
    };
    const auto sameTexture = [&](int a, int b) {
        if (a == b)
            return true;
        if (a < 0 || b < 0)
            return false;
        const hal::GsTexture &x = *f.textures[size_t(a)], &y = *f.textures[size_t(b)];
        return &x == &y || (x.hash && x.hash == y.hash && x.w == y.w && x.h == y.h);
    };
    const auto inside = [](const hal::GsPrim& p, float x0, float y0, float x1, float y1) {
        for (int n = 0; n < 2; n++)
            if (p.v[n].x < x0 || p.v[n].x > x1 || p.v[n].y < y0 || p.v[n].y > y1)
                return false;
        return true;
    };
    constexpr uint64_t kTbp = 0x3FFF, kAll = ~0ull;
    static std::vector<uint32_t> pages;
    static std::vector<hal::GsPrim> out;
    for (size_t i = 0, vn = v.size(); i < vn; i++)
    {
        if (v[i].memIdxFbp < 0 || !isIn(v[i]))
            continue;
        const hal::GsPrim& p0 = v[i];
        const uint32_t buffer = fbpOf(p0), picture = uint32_t(p0.memIdxFbp), bufferW = uint32_t(p0.frame >> 16) & 0x3F;
        // a tile: nIn sprites in, nOut out
        size_t nIn = 0, nOut = 0;
        while (i + nIn < v.size() && isIn(v[i + nIn]) && fbpOf(v[i + nIn]) == buffer && uint32_t(v[i + nIn].memIdxFbp) == picture && (v[i + nIn].tex0 & kTbp) == (p0.tex0 & kTbp))
            nIn++;
        const auto isOut = [&](const hal::GsPrim& p) { return p.type == 6 && p.count == 2 && p.memIdxFbp < 0 && p.memClutFbp >= 0 && uint32_t(p.memClutFbp) == buffer && fbpOf(p) == picture; };
        while (i + nIn + nOut < v.size() && isOut(v[i + nIn + nOut]))
            nOut++;
        const size_t n = nIn + nOut;
        const uint32_t pictureW = nOut ? uint32_t(v[i + nIn].frame >> 16) & 0x3F : 0;
        size_t tiles = 0;
        pages.clear();
        if (nIn >= 1 && nOut >= 1 && n <= 256 && bufferW && pictureW && p0.memIdxFbw == pictureW && v[i + nIn].memClutFbw == bufferW && !((p0.prim >> 6) & 1))
            for (size_t at = i; at + n <= v.size() && tiles < 128; at += n, tiles++)
            {
                const uint32_t off = uint32_t(v[at].tex0 & kTbp) - picture, page = off / 32;
                if (uint32_t(v[at].tex0 & kTbp) < picture || off % 32 || page >= 512 || std::find(pages.begin(), pages.end(), page) != pages.end())
                    break;
                const float px = float(page % pictureW * 64), py = float(page / pictureW * 32);
                bool ok = true;
                for (size_t k = 0; k < n && ok; k++)
                {
                    const hal::GsPrim &a = v[i + k], &b = v[at + k];
                    const uint32_t test = uint32_t(b.test);
                    // (nothing that depends on depth or on the target as it was)
                    ok = ((b.zbuf >> 32) & 1) && (!((test >> 16) & 1) || ((test >> 17) & 3) == 1) && !((test >> 14) & 1) && b.tilePage == 0;
                    if (!ok)
                        break;
                    if (k < nIn)
                        ok = isIn(b) && same(a, b, ~kTbp) && (b.tex0 & kTbp) == (v[at].tex0 & kTbp) && sameTexture(a.memPal, b.memPal) && ((b.tex0 >> 20) & 0x3F) == 0x13 && ((b.tex0 >> 14) & 0x3F) == 2 &&
                             ((b.tex0 >> 26) & 0xF) <= 7 && ((b.tex0 >> 30) & 0xF) <= 6 && ((b.clamp >> 2) & 3) == 0 && ((b.clamp & 3) == 0 || (b.clamp & 3) == 3) && inside(b, 0, 0, 64, 32);
                    else
                    {
                        const uint32_t cbp = uint32_t((b.tex0 >> 37) & 0x3FFF);
                        ok = isOut(b) && same(a, b, kAll) && sameTexture(a.memIdx, b.memIdx) && cbp >= buffer && cbp + 4 <= buffer + 32 && !((b.prim >> 6) & 1) && inside(b, px, py, px + 64, py + 32);
                    }
                }
                if (!ok)
                    break;
                pages.push_back(page);
            }
        if (tiles < 2)
        {
            i += nIn ? nIn - 1 : 0;
            continue;
        }
        if (const size_t cut = FoldCurves(f, i, tiles, nIn, nOut, picture, buffer))
        {
            i -= cut; // (the tiles are gone, and the flicker filter's pass before them)
            vn = v.size();
            continue;
        }
        // run by run (GsPrims alike one after the other), each with every tile's sprites
        out.clear();
        const auto alike = [&](const hal::GsPrim& a, const hal::GsPrim& b) { return same(a, b, kAll) && a.memIdx == b.memIdx && a.memPal == b.memPal; };
        for (size_t from = 0; from < n;)
        {
            size_t to = from + 1;
            while (to < n && to != nIn && alike(v[i + from], v[i + to]))
                to++;
            for (size_t t = 0; t < tiles; t++)
            {
                const uint32_t place = uint32_t(tiles - 1 - t);
                for (size_t k = from; k < to; k++)
                {
                    hal::GsPrim p = v[i + t * n + k];
                    p.memIdx = v[i + from].memIdx, p.memPal = v[i + from].memPal;
                    if (k < nIn)
                    {
                        p.tex0 = (p.tex0 & ~kTbp) | picture;
                        p.tilePage = uint16_t(pages[t]);
                        for (int c = 0; c < 2; c++)
                            p.v[c].x += float(place % bufferW * 64), p.v[c].y += float(place / bufferW * 32);
                    }
                    else
                        p.tilePage = uint16_t(place);
                    out.push_back(p);
                }
            }
            from = to;
        }
        std::copy(out.begin(), out.end(), v.begin() + ptrdiff_t(i));
        static bool told = false;
        if (!told)
            told = true, Log("gs renderer: the colour curves' %zu tiles (FBP %u through %u, %zu sprites each) drawn together", tiles, picture, buffer, n);
        i += tiles * n - 1;
    }
}

// Which lamps show: GT4 tests each by itself, eight sprites in a row (LampTest). Every one of them turned the scene from drawn to read and
// back, and waited for the GPU to be through three times: eighteen lamps on Special Stage Route 5 were a quarter of the GPU's time and
// a fifth of the drawing thread's. All the lamps' first steps together, then all the second ones... is the same where no lamp's
// patch of the scene touches another's; those that do keep their order (Level). The small picture GT4 works each out in is one,
// used over and over: here each lamp gets a column of its own in a target at an address GT4 draws nothing to (kLampPage). The last
// lamp is tested as ever, so that GT4's own picture holds what it would.
// GT4_LAMP_TESTS=0: each by itself, 2: in turn each second, 3: both, and the lamps' results compared (CompareCopy)
constexpr uint32_t kLampPage = 511 * 32, kLampCheckPage = 510 * 32, kCopyCheckPage = 509 * 32;
struct LampTest
{
    uint32_t scene = 0, work = 0, out = 0; // the targets
    float box[4]{};                         // its patch of the scene
};
// v[i] to v[i + 7]: the scene's alpha cleared around a lamp, 0xFF where the lamp's depth passes, that patch taken into the small
// picture, made smaller there in four steps (the shader reads what was there before the first), and its first pixel kept
bool LampTestAt(const std::vector<hal::GsPrim>& v, size_t i, LampTest& l)
{
    if (i + 8 > v.size() || v[i].type != 6 || uint32_t(v[i].frame >> 32) != 0x00FFFFFF)
        return false;
    const auto tme = [&](size_t k) { return bool(v[k].prim >> 4 & 1); };
    const auto plain = [](const hal::GsPrim& p) { return !(p.test & 0x4001) && ((p.zbuf >> 32) & 1) && !((p.frame >> 24) & 0x3F) && !(p.regBits & 0x36) && !p.darken && !p.Mem(); };
    const auto always = [](const hal::GsPrim& p) { return !((p.test >> 16) & 1) || ((p.test >> 17) & 3) == 1; };
    for (size_t k = i; k < i + 8; k++)
        if (v[k].type != 6 || v[k].count != 2 || !plain(v[k]) || tme(k) != (k >= i + 2) || !(v[k].v[1].x > v[k].v[0].x) || !(v[k].v[1].y > v[k].v[0].y))
            return false;
    const hal::GsPrim &clear = v[i], &seen = v[i + 1], &take = v[i + 2], &last = v[i + 6], &keep = v[i + 7];
    l.scene = clear.Destination(), l.work = take.Destination(), l.out = keep.Destination();
    if (seen.Destination() != l.scene || !always(clear) || ((clear.prim >> 6) & 1) || ((seen.prim >> 6) & 1) || uint32_t(seen.frame >> 32) != 0x00FFFFFF || l.work == l.scene || l.out == l.scene || l.out == l.work)
        return false;
    for (const uint32_t t : { l.scene, l.work, l.out })
        if (t == kLampPage || t == kLampCheckPage)
            return false;
    const auto uv = [](const hal::GsPrim& p) { return (p.prim >> 8) & 1 && (p.clamp & 15) == 5 && !((p.tex0 >> 20) & 0x3F); }; // (texels, held at the edges, 32 bits)
    if (take.fbTex != int(l.scene) || !uv(take) || ((take.prim >> 6) & 1) || uint32_t(take.frame >> 32) != 0x00FFFFFF || !always(take) || take.v[0].x != -.5f || take.v[0].y != -.5f || take.v[1].x > 13 || take.v[1].y > 15)
        return false;
    for (size_t k = i + 3; k < i + 7; k++)
        if (v[k].fbTex != int(l.work) || v[k].Destination() != l.work || !uv(v[k]) || ((v[k].prim >> 6) & 1) || uint32_t(v[k].frame >> 32) != 0x00FFFFFF || !always(v[k]) || v[k].tex0 != last.tex0 || v[k].tex1 != last.tex1)
            return false;
    if (last.v[0].x != -.5f || last.v[0].y != -.5f || last.v[1].x < .5f || last.v[1].y < .5f || last.v[1].x > take.v[1].x || last.v[1].y > take.v[1].y || last.v[0].s < 0 || last.v[0].t < 0 ||
        last.v[1].s > take.v[1].x || last.v[1].t > take.v[1].y || last.v[1].s < last.v[0].s || last.v[1].t < last.v[0].t)
        return false;
    // (a single place of the small picture, its corner; Cs As >> 7 or just Cs)
    if (keep.fbTex != int(l.work) || !uv(keep) || !always(keep) || keep.v[0].s != 0 || keep.v[0].t != 0 || keep.v[1].s != 0 || keep.v[1].t != 0 || (((keep.prim >> 6) & 1) && (keep.alpha & 0xFF) != 0x88))
        return false;
    // (what is read of the scene and what is drawn there, a pixel to spare round it)
    l.box[0] = std::min({ clear.v[0].x, seen.v[0].x, take.v[0].s }) - 1, l.box[1] = std::min({ clear.v[0].y, seen.v[0].y, take.v[0].t }) - 1;
    l.box[2] = std::max({ clear.v[1].x, seen.v[1].x, take.v[1].s }) + 1, l.box[3] = std::max({ clear.v[1].y, seen.v[1].y, take.v[1].t }) + 1;
    return true;
}
void FoldLampTests(hal::GsFrame& f)
{
    static const int setting = getenv("GT4_LAMP_TESTS") ? atoi(getenv("GT4_LAMP_TESTS")) : 1;
    g_lampCheck = {};
    static bool taken = false; // (GT4 draws there after all)
    if (!setting || taken || (setting == 2 && (int(hal::GameSeconds()) & 1)))
        return;
    std::vector<hal::GsPrim>& v = f.prims;
    static std::vector<LampTest> lamps;
    size_t begin = 0;
    lamps.clear();
    for (size_t i = 0; i < v.size(); i++)
    {
        LampTest l;
        if (v[i].type != 6)
            continue;
        if (v[i].Destination() == kLampPage || v[i].fbTex == int(kLampPage))
            return void(taken = true);
        if (!lamps.empty() || !LampTestAt(v, i, l))
            continue;
        for (begin = i; LampTestAt(v, i, l) && (lamps.empty() || (l.scene == lamps[0].scene && l.work == lamps[0].work && l.out == lamps[0].out)); i += 8)
            lamps.push_back(l);
        if (lamps.size() < 3)
            lamps.clear();
        i--;
    }
    if (lamps.empty() || !begin)
        return;
    // the small picture's corner, which the steps leave its colour: drawn right before the first
    const hal::GsPrim corner = v[begin - 1];
    if (corner.type != 6 || corner.count != 2 || ((corner.prim >> 4) & 5) || corner.Destination() != lamps[0].work || corner.frame >> 32 || (corner.test & 0x4001) || ((corner.test >> 16) & 7) != 3 || !((corner.zbuf >> 32) & 1) ||
        corner.v[0].x != -.5f || corner.v[0].y != -.5f || corner.v[1].x < .5f || corner.v[1].y < .5f || corner.v[1].x > 15 || corner.v[1].y > 15)
        return;
    // the columns: whole samples from one to the next, or their pixels would lie otherwise than the small picture's
    float by[2], here[2];
    if (!GridAt(lamps[0].work, by) || (GridAt(kLampPage, here) && (here[0] != by[0] || here[1] != by[1])))
        return;
    int step = 16;
    while (step <= 128 && step * by[0] != std::floor(step * by[0]))
        step *= 2;
    const size_t n = lamps.size(), folded = n - 1;
    if (step > 128 || folded * step > 1024)
        return;
    // no two lamps' results in one place, and the lamps that touch one another one after the other
    static std::vector<int> level;
    level.assign(n, 0);
    int levels = 0;
    for (size_t a = 0; a < n; a++)
    {
        const hal::GsVertex* at = v[begin + a * 8 + 7].v;
        for (size_t b = 0; b < a; b++)
        {
            const hal::GsVertex* to = v[begin + b * 8 + 7].v;
            if (at[0].x < to[1].x && to[0].x < at[1].x && at[0].y < to[1].y && to[0].y < at[1].y)
                return;
            const float *p = lamps[a].box, *q = lamps[b].box;
            if (p[0] < q[2] && q[0] < p[2] && p[1] < q[3] && q[1] < p[3])
                level[a] = std::max(level[a], level[b] + 1);
        }
        if (a < folded)
            levels = std::max(levels, level[a] + 1);
    }
    static std::vector<hal::GsPrim> now;
    now.clear();
    const auto there = [&](const hal::GsPrim& p, size_t lamp, bool reads) { // (into its column; reads: from there as well)
        hal::GsPrim q = p;
        const float dx = float(lamp * size_t(step));
        q.frame = (q.frame & ~0x1FFull) | kLampPage / 32, q.scissor = (q.scissor & ~0x07FF07FFull) | 1023ull << 16;
        q.v[0].x += dx, q.v[1].x += dx;
        if (reads)
            q.fbTex = int(kLampPage), q.tex0 = (q.tex0 & ~0x3C003FFFull) | kLampPage | 10ull << 26, q.v[0].s += dx, q.v[1].s += dx;
        return q;
    };
    for (size_t k = 0; k < folded; k++)
        now.push_back(there(corner, k, false));
    for (int at = 0; at < levels; at++)
        for (const int which : { 0, 1, 2, 6, 7 })
            for (size_t k = 0; k < folded; k++)
            {
                if (level[k] != at)
                    continue;
                const hal::GsPrim& p = v[begin + k * 8 + size_t(which)];
                now.push_back(which == 2 || which == 6 ? there(p, k, which == 6) : p);
                if (which == 2 && k)
                {
                    // the GS's filter reads left of the small picture, where it is held at its first samples: these, there
                    hal::GsPrim edge = now.back();
                    edge.v[1].x = edge.v[0].x, edge.v[0].x -= 2, edge.v[0].s = edge.v[1].s = p.v[0].s + (p.v[1].s - p.v[0].s) / (p.v[1].x - p.v[0].x) * .5f / by[0];
                    now.push_back(edge);
                }
                if (which != 7)
                    continue;
                // the corner's first sample, as at 0, 0 held at the edges: its very middle, or by the GS's filter the texel's
                hal::GsPrim& q = now.back();
                q.fbTex = int(kLampPage), q.tex0 = (q.tex0 & ~0x3C003FFFull) | kLampPage | 10ull << 26;
                for (int c = 0; c < 2; c++)
                    q.v[c].s = float(k * size_t(step)) + (GetSettings().clarity ? .5f / by[0] : .5f), q.v[c].t = GetSettings().clarity ? .5f / by[1] : .5f;
                if (setting == 3)
                    q.frame = (q.frame & ~0x1FFull) | kLampCheckPage / 32;
            }
    if (setting == 3) // (GT4's own way first, then ours beside it)
    {
        const size_t end = begin + n * 8;
        g_lampCheck = { end + now.size() - 1, lamps[0].out, {} };
        for (size_t k = 0; k < folded; k++)
{
            const hal::GsVertex* to = v[begin + k * 8 + 7].v;
            g_lampCheck.of.push_back({ to[0].x + .5f, to[0].y + .5f, to[1].x + .5f, to[1].y + .5f });
        }
        v.insert(v.begin() + ptrdiff_t(end), now.begin(), now.end());
    }
    else
    {
        std::copy(now.begin(), now.end(), v.begin() + ptrdiff_t(begin)); // (seven for each eight at most)
        for (size_t k = begin + now.size(); k < begin + folded * 8; k++)
            v[k].type = kDeadPrim;
    }
    static size_t most = 0;
    if (n > most)
        most = n, Log("gs renderer: %zu lamps' tests in %d rounds, a column of %d for each", n, levels + 1, step);
}

// At night GT4 gives each car its own reflections: into one small buffer it draws the surroundings (another target, all over
// what was there) and the lamps over them, then the car with it, then the same for the next car. The pass over the whole scene
// ended and began again for every car, the scene stored and loaded each time on a tile based GPU. Here every car's picture but
// the last goes into a target of its own (OwnPicture), and all of them right behind the surroundings, before the scene: which
// then stays one pass. The last one keeps GT4's buffer, for whatever reads it later. FRAME's unused bits 9 to 15 carry the
// picture's number for what draws into it, fbTex's bits 16 and up for what reads it.
// A picture is made as large as its car needs (two texels a pixel of it on the screen), GT4's own size at most.
// GT4_OWN_REFLECT=0: as they come; GT4_OWN_SIZES=0: all of them of the full size.
constexpr size_t kMaxOwn = 125;
bool OwnReflectOn()
{
    static const bool on = !getenv("GT4_OWN_REFLECT") || atoi(getenv("GT4_OWN_REFLECT")) != 0;
    return on;
}
void OwnReflections(hal::GsFrame& f)
{
    if (!OwnReflectOn() || !f.own.empty() || hal::InBetweens() || GetSettings().ssLighting || f.view >= 0 || MultiviewCount() > 1)
        return;
    std::vector<hal::GsPrim>& v = f.prims;
    const auto no = [](int why, size_t at) { static const bool log = getenv("GT4_DROP_LOG") != nullptr; static int told = 0; if (log && told++ < 40) Log("own reflections: not, %d at %zu", why, at); };
    const auto drawn = [](const hal::GsPrim& p) { return p.type != hal::GsPrim::kDeadPrim && !p.IsLocalCopy(); };
    // a picture begins: sprites side by side over all of 256 x 256, from a target, nothing kept of what was there
    const auto over = [&](size_t i, uint32_t& from) -> size_t {
        const hal::GsPrim& a = v[i];
        if (a.type != 6 || a.darken || a.memPal >= 0 || a.Mem() || a.fbTex < 0 || !((a.prim >> 4) & 1) || ((a.frame >> 16) & 0x3F) != 4 || ((a.frame >> 24) & 0x3F) != 0 || (a.frame >> 32) || uint32_t(a.fbTex) == a.Destination())
            return 0;
        if ((a.test & 1) || ((a.test >> 14) & 1) || (((a.test >> 16) & 1) && (((a.test >> 17) & 3) != 1 || !((a.zbuf >> 32) & 1))) || ((a.regBits >> 4) & 3) || a.scissor != 0x00FF000000FF0000ull)
            return 0;
        if (const uint32_t al = uint32_t(a.alpha & 0xFF); ((a.prim >> 6) & 1) && ((al & 3) == 1 || ((al >> 2) & 3) == 1 || ((al >> 4) & 3) == 1 || ((al >> 6) & 3) == 1))
            return 0;
        size_t k = i;
        for (float x = 0.0f; k < v.size(); k++)
        {
            const hal::GsPrim& p = v[k];
            if (p.type != 6 || p.count != 2 || p.frame != a.frame || p.fbTex != a.fbTex || p.test != a.test || p.alpha != a.alpha || p.prim != a.prim || p.scissor != a.scissor || p.Mem() || p.darken || p.regBits != a.regBits ||
                p.v[0].x > x || p.v[0].y > 0.0f || p.v[1].y < 255.0f || p.v[1].x <= p.v[0].x)
                return 0;
            if ((x = p.v[1].x) >= 255.0f)
                return from = uint32_t(a.fbTex), k + 1;
        }
        return 0;
    };
    // the first one says which buffer it is
    size_t first = 0;
    uint32_t from = 0;
    while (first < v.size() && !over(first, from))
        first++;
    if (first == v.size())
        return;
    const uint32_t d = v[first].Destination(), dEnd = d + 4 * 32 * 8;
    if (from >= d && from < dEnd)
        return no(1, first);
    // the pictures: all that is drawn into it in a row
    struct Pic { size_t a, b, to; };
    static std::vector<Pic> pics;
    pics.clear();
    size_t behind = 0; // (they go here: behind the last that drew into the surroundings, or first of all)
    size_t bad = 0;    // (behind the last that no picture may be moved over)
    int why = 0;
    size_t stray = SIZE_MAX; // (what reads the buffer some other way after a picture: that picture has to stay in it, the last one)
    // (up to anything not as expected: what follows is left as it comes, the last picture before it in GT4's buffer as ever)
    size_t odd = SIZE_MAX;
    for (size_t i = 0; i < v.size() && odd == SIZE_MAX;)
    {
        const hal::GsPrim& p = v[i];
        if (p.type == hal::GsPrim::kDeadPrim || p.Mark())
        {
            i++;
            continue;
        }
        if (((p.frame >> 9) & 0x7F) || p.fbTex >= 0x4000)
            return no(2, i);
        if (drawn(p) && p.Destination() == from)
            behind = i + 1;
        if (!drawn(p) || p.type == hal::GsPrim::kCurvePass || p.Destination() != d)
        {
            const uint32_t to = p.Destination();
            if (p.memIdxFbp == int(d) || p.memClutFbp == int(d) || (pics.empty() && p.ReadsTarget(d)))
                bad = i + 1, why = 3;
            else if (p.IsLocalCopy()) // (its rectangles are not worked out here)
                bad = i + 1, why = 4;
            else if ((to > d && to < dEnd) || (p.fbTex > int(d) && p.fbTex < int(dEnd)))
                bad = i + 1, why = 5;
            if (!pics.empty() && bad == i + 1 && stray == SIZE_MAX)
                stray = i;
            i++;
            continue;
        }
        uint32_t its = 0;
        const size_t body = over(i, its);
        if (!body || its != from)
        {
            odd = i, why = 7;
            break;
        }
        if (stray != SIZE_MAX || bad > behind)
        {
            odd = stray != SIZE_MAX ? stray : bad - 1;
            break;
        }
        size_t b = body;
        for (; b < v.size() && odd == SIZE_MAX && (v[b].type == hal::GsPrim::kDeadPrim || (drawn(v[b]) && v[b].type != hal::GsPrim::kCurvePass && v[b].Destination() == d)); b++)
        {
            const hal::GsPrim& q = v[b];
            uint32_t next = 0;
            if (q.type == hal::GsPrim::kDeadPrim)
                continue;
            if (over(b, next)) // (another right behind it: the next picture)
                break;
            // (lamps: drawn over it from nothing but plain textures, no depth test or write)
            if (q.type < 3 || q.type > 6 || q.fbTex >= 0 || q.Mem() || q.darken || ((q.frame ^ v[i].frame) & 0x3F3FFFFF) || q.scissor != v[i].scissor)
                odd = b, why = 8;
            if (((q.test >> 16) & 1) && (((q.test >> 17) & 3) > 1 || !((q.zbuf >> 32) & 1)))
                odd = b, why = 9;
        }
        if (odd == SIZE_MAX)
            pics.push_back({ i, b, behind });
        i = b;
    }
    if (odd != SIZE_MAX)
        no(why, odd);
    if (pics.empty() || pics.size() > kMaxOwn)
        return;
    // whose they are: what reads the buffer up to the next picture
    const size_t last = pics.size() - 1;
    f.own.assign(last + 1, OwnPic{});
    for (size_t n = 0; n < last; n++)
    {
        OwnPic& own = f.own[n + 1];
        for (size_t k = pics[n].a; k < pics[n].b; k++)
            v[k].frame |= uint64_t(n + 1) << 9;
        for (size_t k = pics[n].b; k < pics[n + 1].a; k++)
        {
            hal::GsPrim& p = v[k];
            if (!drawn(p) || p.fbTex != int(d))
                continue;
            p.fbTex = int(d | uint32_t(n + 1) << 16);
            const float sc[4] = { float(p.scissor & 0x7FF), float((p.scissor >> 32) & 0x7FF), float((p.scissor >> 16) & 0x7FF) + 1.0f, float((p.scissor >> 48) & 0x7FF) + 1.0f };
            for (int c = 0; c < p.count; c++)
                own.box[0] = std::min(own.box[0], std::max(p.v[c].x, sc[0])), own.box[1] = std::min(own.box[1], std::max(p.v[c].y, sc[1])),
                own.box[2] = std::max(own.box[2], std::min(p.v[c].x, sc[2])), own.box[3] = std::max(own.box[3], std::min(p.v[c].y, sc[3]));
            own.into = p.Destination();
        }
    }
    // all of them behind the surroundings they show
    // (in place, from the last one's end back to the first one's new place: written anew, a picture's 10,000 primitives, 3 MB,
    // were an eighth of the renderer's time with 24 cars on an FX-8350)
    static_assert(std::is_trivially_copyable_v<hal::GsPrim>);
    static std::vector<hal::GsPrim> kept; // the pictures' own, one after another
    kept.clear();
    for (const Pic& p : pics)
        kept.insert(kept.end(), v.begin() + ptrdiff_t(p.a), v.begin() + ptrdiff_t(p.b));
    size_t from_ = pics.back().b, to_ = from_, own = kept.size(); // (all of v from to_ on is as it will be, all before from_ as it was)
    for (size_t put = pics.size(), skip = pics.size(); put > 0;)
    {
        if (pics[put - 1].to >= from_) // (more: its place was within another one, which has gone)
        {
            const size_t n = pics[put - 1].b - pics[put - 1].a;
            to_ -= n, own -= n, put--;
            std::copy_n(kept.begin() + ptrdiff_t(own), n, v.begin() + ptrdiff_t(to_));
        }
        else if (skip > 0 && pics[skip - 1].b == from_)
            from_ = pics[--skip].a;
        else
        {
            const size_t lo = std::max(pics[put - 1].to, skip > 0 ? pics[skip - 1].b : 0), n = from_ - lo;
            to_ -= n, from_ = lo;
            memmove(static_cast<void*>(&v[to_]), &v[lo], n * sizeof(hal::GsPrim));
        }
    }
    static size_t most = 0;
    if (pics.size() > most)
        most = pics.size(), Log("gs renderer: %zu cars' reflections (FBP %u) drawn before the scene, each its own", pics.size(), d);
}
