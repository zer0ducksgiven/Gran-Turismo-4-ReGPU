// A small picture the HUD puts together first and then copies onto the screen (the tyre display's, 64 wide), told by its
// size: the world's own buffers are as wide as the screen. Not by what was drawn at its address: the game takes the
// buffer from a pool each race and lends the same addresses to shadows and reflections in between, and the tyre display
// jumped out of the HUD's place whenever one of those had been drawn there last.
bool HudPiece(const hal::GsPrim& p, float w)
{
    const uint32_t tbw = uint32_t(p.tex0 >> 14) & 63;
    return p.fbTex >= 0 && p.type >= 3 && tbw && float(tbw * 64) <= w * 0.5f;
}
// Ultrawide (src/hal/ultrawide.h): a race picture whose projection was widened is shown across the whole
// window, so what is drawn over the world in the shown buffer (the HUD, the pause menu, messages) is
// squeezed back by the same factor into the middle 16:9. Left as they are: the world's own buffers, the
// passes that read a frame buffer back (the composite of the world into the shown buffer, the colour
// passes' tiles), 3D drawn there (light flares: a perspective Q) and anything across the whole width (a
// fade, a clear, a vignette: a primitive, or a VU1 batch as a whole). A small buffer the HUD is put together
// in first (the tyre display's) is HUD too (HudPiece).
//
// Whether a picture is a wide one goes by what is in the screen buffer it is in, not by the time since the
// last race draw: the race's last picture stays up while the next page loads (it shrank to 16:9 after a tenth of
// a second, and grew again with the results' scene), and a menu's while a race does (it was stretched as soon as
// the first race picture was begun). What is drawn into a buffer as wide as the screen behind a race draw's mark
// (GsPrim::kMarkWide) makes it wide, a copy of one buffer onto another hands that on (the pause menu lies over a
// copy the game keeps, with nothing drawn anew), and a fill of the whole of a screen buffer, which every menu page begins
// with, makes it the menu's.
//
// A camera cut's crossfade lays the picture before over the new one, out of a copy the game keeps in the alpha bytes of its
// buffers, a colour in each (RacePS2Base: func_003429E0 copies, func_00342B28 draws). A 16:9 picture's (the page before a
// race) was stretched over the wide race as it faded: it is squeezed like the HUD, between black sides that fade with it.
void UltrawideHud(hal::GsFrame& f)
{
    struct Screen { float k = 1.0f; int64_t at = 0; bool world = false; }; // the factor of what it holds (1: 16:9), when it was put there, and whether a picture was copied there since it was last shown
    static Screen screens[512]; // by FBP
    static float keptK = 1.0f;  // the factor of the picture kept in the alpha bytes
    static float markK = 1.0f;  // the last race draw's factor
    static int sinceMark = 1000; // and the frames since
    static int wides = 0;       // frames to go through yet once no race draw is wide any more
    g_r.wide = false;
    float now = 1.0f;
    if (UltrawideFrame(now))
        wides = 1000;
    else if (wides > 0)
        wides--;
    // The game's screen buffers: those shown in the last second's frames. Now and then it starts drawing the next
    // picture into the other one before this frame closes (one frame in ten at the pre-race page's flyby), and that
    // picture, drawn while this one was shown, came up unsqueezed: what goes into either is the screen's.
    static uint32_t shownAt[512]{};
    static uint32_t frames = 0;
    shownAt[f.displayFb & 0x1FF] = ++frames;
    Screen& front = screens[f.displayFb & 0x1FF];
    if (!wides && front.k >= 1.0f)
    {
        keptK = 1.0f; // (what is kept from here on is 16:9)
        return;
    }
    sinceMark = std::min(sinceMark + 1, 1000);
    const int64_t at = std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
    struct Shown { Screen& s; int64_t at; ~Shown() { s.world = false, g_r.wide = s.k < 1.0f && at - s.at < 10'000'000'000; } } shown{ front, at }; // (10 s: nothing the game does holds a picture so long)
    const uint32_t fbp = uint32_t(f.displayFb & 0x1FF) * 32;
    const uint64_t display = f.display;
    const uint32_t magh = uint32_t((display >> 23) & 0xF) + 1, dw = uint32_t((display >> 32) & 0xFFF) + 1;
    float w = float(dw) / float(magh);
    if (w < 64 || w > 1024)
        w = 640;
    float h = float(uint32_t((display >> 44) & 0x7FF) + 1) / float((uint32_t(display >> 27) & 3) + 1);
    if ((f.smode2 & 3) == 3)
        h *= 0.5f;
    if (h < 64 || h > 1024)
        h = 224;
    const float x0 = float((f.displayFb >> 32) & 0x7FF), c = x0 + w * 0.5f;
    const auto screen = [&](uint32_t into) { return into * 32 == fbp || (shownAt[into & 0x1FF] && frames - shownAt[into & 0x1FF] < 60); };
    // a VU1 batch's extent as a whole: an overlay over the whole screen made of many pieces (the menus'
    // and replays' vignette, a ring of triangles reaching past every edge) stays as wide as the window
    static std::unordered_map<uint64_t, std::pair<float, float>> extent;
    extent.clear();
    for (const hal::GsPrim& p : f.prims)
        if (p.batch && screen(uint32_t(p.frame & 0x1FF)))
        {
            auto [it, fresh] = extent.try_emplace(p.batch, p.v[0].x, p.v[0].x);
            for (int n = 0; n < p.count; n++)
                it->second.first = std::min(it->second.first, p.v[n].x), it->second.second = std::max(it->second.second, p.v[n].x);
        }
    // a fill of the whole screen (a replay's fade) is sprites side by side, 64 pixels wide each: the
    // last of those that together reach from edge to edge
    size_t across = 0;
    std::vector<std::pair<size_t, hal::GsPrim>> sides; // the black beside a 16:9 picture that fades out, and before which primitive
    const auto fill = [&](const hal::GsPrim& p) {
        return p.type == 6 && p.count == 2 && !((p.prim >> 4) & 1) && screen(uint32_t(p.frame & 0x1FF));
    };
    for (size_t i = 0; i < f.prims.size(); i++)
    {
        hal::GsPrim& p = f.prims[i];
        if (p.type == kDeadPrim)
            continue;
        if (p.Mark() == hal::GsPrim::kMarkWide)
        {
            const uint32_t bits = p.MarkId();
            memcpy(&markK, &bits, sizeof markK), sinceMark = 0;
        }
        const uint32_t into = uint32_t(p.frame & 0x1FF);
        if (p.IsLocalCopy())
        {
            if (!p.Mark() && (p.tex0 & 31) == 0)
                screens[into] = { screens[(p.tex0 >> 5) & 0x1FF].k, at, true };
            continue;
        }
        const bool piece = HudPiece(p, w), full = float(((p.frame >> 16) & 63) * 64) >= w;
        if (p.Mem() && ((p.frame >> 32) & 0xFFFFFF) == 0xFFFFFF) // (alpha alone: the copy for a crossfade)
        {
            // (a page of it at a time first goes into a buffer one page wide, its bytes read as PSMT8)
            if (p.type == 6 && !full && p.memIdxFbp >= 0 && screen(uint32_t(p.memIdxFbp) / 32))
                keptK = screens[(uint32_t(p.memIdxFbp) / 32) & 0x1FF].k;
            continue;
        }
        if (p.type == 6 && p.fbTex >= 0 && !piece && full && ((p.tex0 >> 20) & 0x30) != 0x30) // a picture's copy (not a Z buffer's)
        {
            if (const uint32_t from = (uint32_t(p.fbTex) / 32) & 0x1FF; from != into)
                screens[into] = { screens[from].k, at, true };
        }
        else if (p.fbTex < 0 && full && !screen(into)) // the world: this picture's own mark is a few frames back at most
            screens[into] = { sinceMark <= 8 ? markK : 1.0f, at };
        if (!screen(into))
            continue;
        if (p.type == 6 && p.count == 2 && p.memIdxFbp >= 0 && ((p.tex0 >> 20) & 0x3F) == 0x1B) // the crossfade's
        {
            if (const float k = screens[into].k; k < 1.0f && keptK >= 1.0f)
            {
                const auto side = [&](float a, float b) {
                    hal::GsPrim& s = sides.emplace_back(i, p).second;
                    s.prim &= ~uint32_t(1 << 4), s.tex = s.fbTex = s.memIdx = s.memPal = s.memIdxFbp = s.memClutFbp = -1;
                    for (int n = 0; n < 2; n++)
                        s.v[n].x = n ? b : a, s.v[n].rgba &= 0xFF000000u;
                };
                if (p.v[0].x <= x0 + 1)
                    side(p.v[0].x, c + (p.v[0].x - c) * k);
                if (p.v[1].x >= x0 + w - 1)
                    side(c + (p.v[1].x - c) * k, p.v[1].x);
                for (int n = 0; n < p.count; n++)
                    p.v[n].x = c + (p.v[n].x - c) * k;
            }
            continue;
        }
        if ((p.fbTex >= 0 && !piece) || p.Mem() || p.count < 1)
            continue;
        if (i >= across && fill(p) && p.v[0].x <= x0 + 1)
        {
            size_t e = i + 1;
            while (e < f.prims.size() && fill(f.prims[e]) && std::abs(f.prims[e].v[0].x - f.prims[e - 1].v[1].x) < 1 && f.prims[e].v[0].y == p.v[0].y && f.prims[e].v[1].y == p.v[1].y)
                e++;
            if (f.prims[e - 1].v[1].x >= x0 + w - 1)
            {
                across = e;
                // (not one over the world's copy: the pause menu, too, begins with one, of nothing but depth like the pages')
                if (!((p.prim >> 6) & 1) && std::abs(p.v[1].y - p.v[0].y) >= h * 0.9f && !screens[into].world)
                    screens[into] = { 1.0f, at };
            }
        }
        const float k = screens[into].k;
        if (i < across || k >= 1.0f)
            continue;
        if (p.batch)
            if (const auto& e = extent[p.batch]; e.first <= x0 + 1 && e.second >= x0 + w - 1)
                continue;
        // (wheel dust and smoke, drawn here after the composite at Q 1: tested against the world's depth,
        // which nothing 2D is)
        if (((p.test >> 16) & 1) && ((p.test >> 17) & 3) >= 2)
            continue;
        // 2D: UV addressing, or Q 1 at every vertex (the world's light flares, drawn here after the
        // composite, carry their perspective Q even untextured)
        float lo = p.v[0].x, hi = p.v[0].x;
        bool perspective = false;
        for (int n = 0; n < p.count; n++)
            lo = std::min(lo, p.v[n].x), hi = std::max(hi, p.v[n].x), perspective = perspective || p.v[n].q != 1.0f;
        if ((perspective && !((p.prim >> 8) & 1)) || (lo <= x0 + 1 && hi >= x0 + w - 1))
            continue;
        for (int n = 0; n < p.count; n++)
            p.v[n].x = c + (p.v[n].x - c) * k;
    }
    for (size_t n = sides.size(); n--;)
        f.prims.insert(f.prims.begin() + ptrdiff_t(sides[n].first), sides[n].second);
}
// Triple screen (src/hal/triple.h): each race pass is a frame of its own, tagged with its screen. Its
// picture goes into that screen's third of a wide picture (g_tri), presented once the right screen's is
// in. The side screens get no HUD: what UltrawideHud would squeeze (2D drawn over the world in the shown
// buffer) is left out of their frames.
struct TripleState
{
    ComPtr<ID3D12Resource> tex; // the window's picture, a third per screen
    UINT rtv = 0, srv = 0, w = 0, h = 0;
    int view = -1;              // the screen of the last frame taken (-1: not a triple screen pass)
    bool untagged = false;      // this frame is not a view's, while the views show: drawn, not shown
    int otherRun = 0;           // frames in a row since the last view's that drew something (not a view's)
    // A frame closed between two views' (a readback's: the game reading GS memory) takes the first part
    // of the next view's drawing with it; what is left of that view's frame (a third of its primitives)
    // made a wrong picture in its place. That view keeps its last picture for the step instead.
    bool split = false;
    int64_t at = 0;             // when the last screen's frame was taken (steady_clock ns)
} g_tri;
// GT4_SPLIT_KEEP=1: a view's frame after one closed between views keeps its last picture (A/B; the
// frame between is drawn as ever, so the view's picture is whole without it)
bool SplitKeeps() { static const bool on = getenv("GT4_SPLIT_KEEP") != nullptr; return on; }
int g_drawView = -1; // the triple screen / VR view the picture being drawn is (-1: none)
// Each view's own copy of the frame buffers the game reads back as last picture's (GT4's crash and
// speed blur blends the last picture into the new one): with several views the buffer holds the
// last pass's picture, another view's, and each screen showed the others' pictures blended in. Such
// buffers are learnt when a view reads one another view drew (g_viewFeedback, with the picture that
// last did), and copied for the view at the end of each of its pictures (ViewHistoryKeep).
std::map<uint64_t, Target> g_viewHist;           // view << 32 | FBP
std::map<uint32_t, uint64_t> g_viewFeedback;     // FBP -> the last picture that read it
bool g_triSkipSlot = false; // this view's frame was split (TripleState::split): its slot keeps its last picture
// VR (src/host/xr.h): the images the headset thread reads, a few of each so the next frame's drawing
// waits for no read (they go on the same queue, in order)
struct VrImage
{
    ComPtr<ID3D12Resource> tex;
    UINT rtv = 0, w = 0, h = 0;
};
constexpr int kVrRing = 3;
VrImage g_vrPair[kVrRing], g_vrFlat[kVrRing];
int g_vrPairCur = 0, g_vrFlatCur = 0;
OverlayPicture g_vrHudPage; // VR's F7 HUD adjust mode's panel (VrHudAdjustOpen), drawn into each eye
float g_vrHudPageKey = 0;
OverlayPicture g_vrSeatPage; // the cockpit seat's page likewise (hal/cockpit_seat.h)
uint32_t g_vrSeatPageVersion = 0;
bool g_vrPairBad = false; // an eye of the pair being drawn was left out (a split frame)
int64_t TriNow() { return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
// the window shows the views' wide picture: from the first view's frame until the game draws something
// else for a while (20 frames that drew and were no view's: a menu). A stall that draws nothing (the race
// streaming its scenery) keeps it: it timed out after 100 ms before, and the GS buffer shown instead, one
// pass's world without the HUD, flashed up in the middle.
// VR stereo: the game draws its HUD over each eye's picture as over a flat screen, so it filled each eye's
// whole field of view, and with the headset's lopsided eye fields (each narrower towards the nose) the same
// pixel points a different way in each eye: the eyes converged on it as on something a hand's width away.
// The HUD (what UltrawideHud squeezes: 2D in the shown buffer) is put on a panel locked to the head
// instead, vr_hud_distance in front and vr_hud_size degrees wide, and drawn into each eye as that eye sees it.
void VrHud(hal::GsFrame& f, int eye)
{
    XrEyePoses ps;
    if (eye < 0 || eye > 1 || !XrPoses(f.pose, ps))
        return;
    const float tl = tanf(ps.fov[eye][0]), tr = tanf(ps.fov[eye][1]), tu = tanf(ps.fov[eye][2]), td = tanf(ps.fov[eye][3]);
    if (tr <= tl || tu <= td)
        return;
    const float dx = ps.position[1][0] - ps.position[0][0], dy = ps.position[1][1] - ps.position[0][1], dz = ps.position[1][2] - ps.position[0][2];
    const float ipd = std::clamp(sqrtf(dx * dx + dy * dy + dz * dz), 0.0f, 0.1f);
    const VrSettings& vs = GetSettings().vr;
    const float D = vs.hudDistance, ex = (eye ? 0.5f : -0.5f) * ipd;
    const float hx = tanf(vs.hudFov * 0.5f * 3.14159265f / 180.0f), hy = hx / (MultiviewGameWide() ? 16.0f / 9.0f : 4.0f / 3.0f);
    const uint32_t fbp = uint32_t(f.displayFb & 0x1FF) * 32;
    const uint64_t display = f.display;
    const uint32_t magh = uint32_t((display >> 23) & 0xF) + 1, magv = uint32_t((display >> 27) & 3) + 1;
    float w = float(uint32_t((display >> 32) & 0xFFF) + 1) / float(magh), h = float(uint32_t((display >> 44) & 0x7FF) + 1) / float(magv);
    if (w < 64 || w > 1024)
        w = 640;
    if ((f.smode2 & 3) == 3)
        h *= 0.5f;
    if (h < 64 || h > 1024)
        h = 448;
    const float x0 = float((f.displayFb >> 32) & 0x7FF), y0 = float((f.displayFb >> 43) & 0x7FF);
    const float cx = x0 + w * 0.5f, cy = y0 + h * 0.5f;
    static std::unordered_map<uint64_t, std::pair<float, float>> extent;
    extent.clear();
    for (const hal::GsPrim& p : f.prims)
        if (p.batch && uint32_t(p.frame & 0x1FF) * 32 == fbp)
        {
            auto [it, fresh] = extent.try_emplace(p.batch, p.v[0].x, p.v[0].x);
            for (int n = 0; n < p.count; n++)
                it->second.first = std::min(it->second.first, p.v[n].x), it->second.second = std::max(it->second.second, p.v[n].x);
        }
    for (hal::GsPrim& p : f.prims)
    {
        if (p.type == kDeadPrim)
            continue;
        const uint32_t into = uint32_t(p.frame & 0x1FF);
        if (into * 32 != fbp)
            continue;
        if ((p.fbTex >= 0 && !HudPiece(p, w)) || p.Mem() || p.count < 1)
            continue;
        if (p.batch)
            if (const auto& e = extent[p.batch]; e.first <= x0 + 1 && e.second >= x0 + w - 1)
                continue;
        float lo = p.v[0].x, hi = p.v[0].x;
        bool perspective = false;
        for (int n = 0; n < p.count; n++)
            lo = std::min(lo, p.v[n].x), hi = std::max(hi, p.v[n].x), perspective = perspective || p.v[n].q != 1.0f;
        if ((perspective && !((p.prim >> 8) & 1)) || (lo <= x0 + 1 && hi >= x0 + w - 1))
            continue;
        // the interlaced field's quarter-line nudge (taken out again when drawn: DrawPicture's dy) is taken
        // out before the panel's scaling and put back after, or a part of it was left: the HUD shook up and
        // down a fraction of a line every frame
        const float fd = (f.smode2 & 3) == 3 ? (float((p.xyoffset >> 32) & 0xF) - 8.0f) / 16.0f : 0.0f;
        for (int n = 0; n < p.count; n++)
        {
            // the panel's point (head space, y up), seen from this eye: its tangents, then the eye image's NDC
            const float u = (p.v[n].x - cx) / (w * 0.5f), v = (p.v[n].y + fd - cy) / (h * 0.5f);
            const float tx = (u * hx * D - ex) / D, ty = -v * hy;
            const float nx = (2 * tx - (tr + tl)) / (tr - tl), ny = (2 * ty - (tu + td)) / (tu - td);
            p.v[n].x = cx + nx * w * 0.5f, p.v[n].y = cy - ny * h * 0.5f - fd;
        }
        // what it is cut to moves with it (the position's numeral rolls inside a window of its own); a cut at
        // the picture's own edge stays there
        const auto px = [&](float x) { return cx + (2 * (((x - cx) / (w * 0.5f) * hx * D - ex) / D) - (tr + tl)) / (tr - tl) * w * 0.5f; };
        const auto py = [&](float y) { return cy - (2 * (-(y - cy) / (h * 0.5f) * hy) - (tu + td)) / (tu - td) * h * 0.5f; };
        float c[4] = { float(p.scissor & 0x7FF), float((p.scissor >> 16) & 0x7FF) + 1, float((p.scissor >> 32) & 0x7FF), float((p.scissor >> 48) & 0x7FF) + 1 };
        if (c[0] > x0)
            c[0] = floorf(px(c[0]));
        if (c[1] < x0 + w)
            c[1] = ceilf(px(c[1]));
        if (c[2] > y0)
            c[2] = floorf(py(c[2]));
        if (c[3] < y0 + h)
            c[3] = ceilf(py(c[3]));
        const auto bits = [](float v) { return uint64_t(std::clamp(v, 0.0f, 2047.0f)); };
        p.scissor = bits(c[0]) | bits(c[1] - 1) << 16 | bits(c[2]) << 32 | bits(c[3] - 1) << 48;
    }
}

bool TripleShowing() { return MultiviewCount() > 1 && g_tri.at && g_tri.otherRun < 20; }
void TripleHud(hal::GsFrame& f)
{
    const uint32_t fbp = uint32_t(f.displayFb & 0x1FF) * 32;
    const uint64_t display = f.display;
    const uint32_t magh = uint32_t((display >> 23) & 0xF) + 1, dw = uint32_t((display >> 32) & 0xFFF) + 1;
    float w = float(dw) / float(magh);
    if (w < 64 || w > 1024)
        w = 640;
    const float x0 = float((f.displayFb >> 32) & 0x7FF);
    size_t dropped = 0;
    std::erase_if(f.prims, [&](const hal::GsPrim& p) {
        if (p.type == kDeadPrim)
            return false;
        const uint32_t into = uint32_t(p.frame & 0x1FF);
        if (into * 32 != fbp)
            return false;
        if ((p.fbTex >= 0 && !HudPiece(p, w)) || p.Mem() || p.count < 1)
            return false;
        float lo = p.v[0].x, hi = p.v[0].x;
        bool perspective = false;
        for (int n = 0; n < p.count; n++)
            lo = std::min(lo, p.v[n].x), hi = std::max(hi, p.v[n].x), perspective = perspective || p.v[n].q != 1.0f;
        if ((perspective && !((p.prim >> 8) & 1)) || (lo <= x0 + 1 && hi >= x0 + w - 1))
            return false;
        dropped++;
        return true;
    });
    static int told = 0;
    if (told < 2 && dropped)
        told++, Log("triple: side screen frame: %zu HUD primitives left out", dropped);
}
