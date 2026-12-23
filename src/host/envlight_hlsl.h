#pragma once
// envlight.cpp's shaders (shader model 5.0, compiled as the first weather comes up)
namespace envlight
{
inline constexpr char kShader[] = R"(
struct Light // in the view: x right, y up, z ahead
{
    float3 pos; float reach;
    float3 colour; float kind;     // 0 a lamp beside the track, 1 a car's beam, 2 a point (its tail lamps), 3 a car's own box
    float3 dir; float cosOuter;
    float3 up; float cosInner;     // (a lamp beside the track: up.x 1)
};
#ifdef GT4_SDL_BUFFERS // (the SDL layer's: no typed buffers, and a struct of numbers alone is packed as the 28 bytes it is)
struct Ground { float x, y, z, along; uint what; float slopeX, slopeZ; };
#else
struct Ground { float3 pos; float along; uint what; float2 slope; }; // what: 1 road, 2 grass and gravel; slope: x and z of its upward normal
#endif
cbuffer C : register(b0)
{
    float4 toWorld[3];    // rows: the world's axes in the view; .w the camera's place in the world
    float4 toView[3];     // rows: the view's axes in the world; .w the shift
    float4 area;          // the picture's pixels in the target: from, size
    float2 texSize; float fx, ox;
    float fy, oy, depthK, clock;
    float3 ambient; float night;      // what is left of the day's light
    float3 skyTint; float warm;
    float3 fogColour; float fog;      // fog: per metre
    float clouds, rain, snow, stars;  // rain, snow: in the air, at the camera's place on the lap
    float wet, white, wetMode, rainLevel;
    float3 moon; float moonOn;        // where the moon is, in the world
    float3 fall; float fallSpeed;     // which way the drops fall with the wind (in the view), metres a second
    float drift, albedo, flash, skyKept; // skyKept: skyWas is this picture's
    uint groundSeed, airSeed, lights, quality;
    float2 cloudAt; float wetSoak, showerStart;
    float showerLength, moonAge, depthBase, debug;
    float3 skyDay; float own;         // a guess of the sky of the day, for what the road mirrors
    float2 roofAt; float roofLow; uint roofX; // the map of the roofs (src/hal/rygar/roofs.h): its corner, the height of 1, its tiles
    float2 lean; uint roofZ; float roofNone; // lean: where what comes down was a metre higher
    float3 dropAt; float rainMost;    // the camera's place among the drops, metres; the hardest rain anywhere round here
    float2 fieldAt; float fieldCell, fieldSide; // where on the course it rains how hard: fieldSide squared places; 0: the same everywhere
    float3 aside; float pad0;         // the camera's right and where it looks, in the view: a side screen's is turned
    float3 onward; float pad1;
};
Texture2D<float4> scene : register(t0);
Texture2D<float> dep : register(t1);
Texture2D<float4> mask : register(t2);   // r wet, g snow, a road
StructuredBuffer<Light> light : register(t3);
StructuredBuffer<uint> tile : register(t4);
StructuredBuffer<Ground> ground : register(t5);
// roofs: a tile's number in roofTop (0: nothing over it), then the tops, 16 x 16 a tile, the first one all 0
#ifdef GT4_SDL_BUFFERS
StructuredBuffer<uint> roofTile : register(t6);
StructuredBuffer<uint> roofTop : register(t7); // (two a number)
StructuredBuffer<uint> field : register(t12);  // the rain (four a number)
uint RoofTile(uint i) { return roofX ? roofTile[i] : 0; }
uint RoofTop(uint i) { return roofX ? (roofTop[i >> 1] >> ((i & 1) * 16)) & 0xFFFF : 0; }
float Field(uint i) { return float((field[i >> 2] >> ((i & 3) * 8)) & 0xFF) / 255.0; }
#else
Buffer<uint> roofTile : register(t6);
Buffer<uint> roofTop : register(t7);
Buffer<float> field : register(t12); // the rain
uint RoofTile(uint i) { return roofTile[i]; }
uint RoofTop(uint i) { return roofTop[i]; }
float Field(uint i) { return field[i]; }
#endif
Texture2D<float2> drops : register(t9);  // what comes down, a picture of its own: close by, and afar
Texture2D<float4> skyWas : register(t10); // the picture when it was sky alone
Texture2D<float> held : register(t11);   // a pixel a light: whether what it hangs on is in the picture
Texture2D<float4> nearLit : register(t14);   // what AirPS worked out, a pixel of it for four: the lamps' light, and how misty it is before it
Texture2D<float4> nearShine : register(t15); // what a wet road makes of them, and how open the way there
Texture2D<float4> nearGlow : register(t16);  // the glow of the lamps themselves, and how far away this was (60000: the sky)
Texture2D<float4> rough : register(t13); // 256 x 256 random numbers, each with its three neighbours' (Soft)
Texture2D<float2> maskDep : register(t8); // and the ground's slope (SlopeIn), beside the depth the mask was made with: what has come before it since is no road
static const uint2 TILES = uint2(32, 18);
static const uint TILE = 64; // a count and up to 63 lights: their numbers, and what for
static const uint LIT = 0x10000, SEEN = 0x20000;
static const float FAR = 1.5 / 16777216; // depths below: the sky's own scenery (race func_00342470 gives it 1)
static const float GLOW = 5; // metres around a lamp its glow is drawn

// --- helpers ---
float WOf(float d) { return depthK / max(d - depthBase, 1e-7); }
float3 ViewPos(float2 tc, float d)
{
    const float2 at = (tc - area.xy) / area.zw;
    const float2 ndc = float2(at.x * 2 - 1, 1 - at.y * 2);
    const float w = WOf(d);
    return float3((ndc.x - ox) / fx * w, (ndc.y - oy) / fy * w, w);
}
float2 PixelOf(float3 v) { return float2((fx * v.x / v.z + ox + 1) * .5, (1 - (fy * v.y / v.z + oy)) * .5) * area.zw + area.xy; }
float DepthAt(int2 tc) { return dep.Load(int3(clamp(tc, int2(area.xy), int2(area.xy + area.zw) - 1), 0)); }
float3 PosAt(int2 tc) { return ViewPos(float2(tc) + .5, DepthAt(tc)); }
float3 World(float3 v) { return float3(dot(toWorld[0].xyz, v) + toWorld[0].w, dot(toWorld[1].xyz, v) + toWorld[1].w, dot(toWorld[2].xyz, v) + toWorld[2].w); }
float3 WorldDir(float3 v) { return float3(dot(toWorld[0].xyz, v), dot(toWorld[1].xyz, v), dot(toWorld[2].xyz, v)); }
float3 ViewDir(float3 v) { return float3(dot(toView[0].xyz, v), dot(toView[1].xyz, v), dot(toView[2].xyz, v)); }
uint Mix(uint v) { v ^= v >> 16; v *= 0x7FEB352Du; v ^= v >> 15; v *= 0x846CA68Bu; return v ^ (v >> 16); }
float Rand(int x, int z, uint seed) { return (Mix((uint)x * 0x9E3779B9u ^ (uint)z * 0x85EBCA6Bu ^ seed) >> 8) * (1.0 / 16777216); }
float Noise(float2 p, uint seed) // rygar_weather_region's field, on a grid of 1
{
    const float2 i = floor(p);
    float2 t = p - i;
    t = t * t * (3 - 2 * t);
    const int2 k = int2(i);
    return lerp(lerp(Rand(k.x, k.y, seed), Rand(k.x + 1, k.y, seed), t.x), lerp(Rand(k.x, k.y + 1, seed), Rand(k.x + 1, k.y + 1, seed), t.x), t.y);
}
// The same kind of field for what is only looked at, many times cheaper: not the numbers the grip is worked out from
float Soft(float2 p, uint seed)
{
    const float2 i = floor(p);
    float2 t = p - i;
    t = t * t * (3 - 2 * t);
    const float4 c = rough.Load(int3((int2(i) + int2(seed * 73, seed * 151)) & 255, 0));
    return lerp(lerp(c.x, c.y, t.x), lerp(c.z, c.w, t.x), t.y);
}
float3 Lin(float3 c) { return c * c; }
float3 Out(float3 c) { return sqrt(max(c, 0)); }

// --- what is overhead ---
// (the compiler may read before it has tested: every number is one that is there)
float RoofAt(float2 p) // RoofMap::Top
{
    const float2 size = float2(roofX, roofZ) * 16, at = floor(p - roofAt);
    const uint2 c = uint2(clamp(at, 0, max(size - 1, 0)));
    const uint t = RoofTile((c.y >> 4) * roofX + (c.x >> 4));
    const uint v = RoofTop((t * 16 + (c.y & 15)) * 16 + (c.x & 15));
    return v && all(at == float2(c)) ? v == 1 ? 1e9 : roofLow + v * .05 : -1e9; // (1e9: a wall beside one)
}
// Nothing comes down there: a roof is over it, and none was blown in from beside it. head: a roof is that much higher than what is on
// the ground (RoofMap::kHead)
bool Shut(float3 w, float head)
{
    const float top = RoofAt(w.xz);
    return top > w.y + head && top < 1e8 && RoofAt(w.xz + lean * min(top - w.y, 6)) > w.y + head;
}
bool Shut(float3 w) { return Shut(w, 2); }
bool ShutAir(float3 w) { return Shut(w, -.2); } // up in the air: right up to the ceiling
float Open(float3 w) // the same with a soft edge
{
    if (!roofX)
        return 1;
    const float2 q = w.xz - roofAt - .5, a = floor(q), f = q - a;
    const float2 b = a + roofAt + .5;
    const float4 s = float4(Shut(float3(b.x, w.y, b.y)), Shut(float3(b.x + 1, w.y, b.y)), Shut(float3(b.x, w.y, b.y + 1)), Shut(float3(b.x + 1, w.y, b.y + 1)));
    return 1 - lerp(lerp(s.x, s.y, f.x), lerp(s.z, s.w, f.x), f.y);
}

// How hard it rains there
float RainAt(float2 p)
{
    if (fieldSide <= 0)
        return rain;
    const float2 q = clamp((p - fieldAt) / fieldCell - .5, 0, fieldSide - 1.001), a = floor(q), f = q - a;
    const uint2 c = uint2(a);
    const uint n = uint(fieldSide), k = c.y * n + c.x;
    return lerp(lerp(Field(k), Field(k + 1), f.x), lerp(Field(k + n), Field(k + n + 1), f.x), f.y);
}
// What the air keeps back over that way: x the rain wherever the way goes through it, y how much of the way is under the open sky (no
// rain and next to no fog hang in a tunnel)
float2 Veil(float3 dirW, float way)
{
    if (fieldSide <= 0 && (fog <= 0 || !roofX))
        return float2(0, 1);
    const float far = min(way, min(700, 160 / max(dirW.y, 1e-3))); // (it falls from the clouds)
    const uint steps = clamp(uint(far / 12) + 1, 2, quality > 1 ? 14 : quality > 0 ? 9 : 5);
    const float3 from = float3(toWorld[0].w, toWorld[1].w, toWorld[2].w);
    const float2 blown = lean * 8.5 * clock; // (Drops: 8.5 metres a second)
    float sum = 0, open = roofX ? 0 : 1;
    bool dry = roofX && ShutAir(from);
    [loop] for (uint k = 0; k < steps; k++)
    {
        // how much of this step is under the open sky: where a roof begins or ends in it is looked for (chance would show as grain)
        float part = 1;
        if (roofX)
        {
            const bool next = ShutAir(from + dirW * (far * (k + 1) / steps));
            part = dry ? 0 : 1;
            if (next != dry)
            {
                float a = 0, b = 1;
                [unroll] for (int n = 0; n < 5; n++)
                {
                    const float m = (a + b) * .5;
                    if (ShutAir(from + dirW * (far * (k + m) / steps)) == dry)
                        a = m;
                    else
                        b = m;
                }
                part = dry ? 1 - a : a;
            }
            dry = next;
            open += part / steps;
        }
        if (part <= 0)
            continue;
        const float3 w = from + dirW * (far * (k + .5) / steps);
        // it comes in sheets that stand in the world, slant as the drops do and drift with the wind
        const float2 sheet = w.xz - lean * w.y + blown;
        const float r = fieldSide > 0 ? RainAt(w.xz) * (.5 + .65 * Soft(sheet / 34, 61) + .35 * Soft(sheet / 13, 62)) : 0;
        sum += part * (r * .0026 + saturate(r * 8) * .0017); // (a light one is seen from afar too)
    }
    if (sum <= 0)
        return float2(0, open);
    return float2(sum / steps * far, open);
}

// Something seen through so much fog and so much of that rain (which is grey, where the fog is bright)
float3 Through(float3 c, float misty, float2 veil)
{
    const float wet_ = veil.x, all = misty * lerp(.1, 1, veil.y) + wet_;
    return lerp(c, fogColour * lerp(1, lerp(.42, .9, night), wet_ / max(all, 1e-6)), saturate(1 - exp(-all)));
}

float4 FullVS(uint id : SV_VertexID) : SV_Position
{
    const float2 uv = float2((id << 1) & 2, id & 2);
    return float4(uv * float2(2, -2) + float2(-1, 1), 0, 1);
}

// --- what the weather has put on the ground: the course's collision mesh seen from the camera ---
struct GroundOut { float4 pos : SV_Position; float3 view : TEXCOORD0; float2 xz : TEXCOORD1; float along : TEXCOORD2; nointerpolation uint what : TEXCOORD3; float2 slope : TEXCOORD4; };
float SlopeIn(float2 s) { const float2 q = round(clamp(s, -1, 1) * 2000 + 2000); return q.x * 4096 + q.y; } // (whole numbers below 2^24: exact)
float3 SlopeOf(float p) { const float x = floor(p / 4096); const float2 s = (float2(x, p - x * 4096) - 2000) / 2000; return float3(s.x, sqrt(max(1 - dot(s, s), 0)), s.y); }
GroundOut GroundVS(uint id : SV_VertexID)
{
    const Ground g = ground[id];
#ifdef GT4_SDL_BUFFERS
    const float3 at = float3(g.x, g.y, g.z);
    const float2 slope = float2(g.slopeX, g.slopeZ);
#else
    const float3 at = g.pos;
    const float2 slope = g.slope;
#endif
    GroundOut o;
    o.view = float3(dot(toView[0].xyz, at) + toView[0].w, dot(toView[1].xyz, at) + toView[1].w, dot(toView[2].xyz, at) + toView[2].w);
    o.pos = float4(fx * o.view.x + ox * o.view.z, fy * o.view.y + oy * o.view.z, .5 * o.view.z, o.view.z);
    o.xz = at.xz, o.along = g.along, o.what = g.what, o.slope = slope;
    return o;
}
float Ramp(float weight, float share, float soft) { return share <= 0 ? 0 : share >= 1 ? 1 : saturate((share - weight) / soft + .5); }
float4 GroundPS(GroundOut i, out float2 made : SV_Target1) : SV_Target
{
    const float d = DepthAt(int2(i.pos.xy));
    made = float2(d, SlopeIn(i.slope));
    if (debug > 4.5)
    {
        const float q = WOf(d) - i.view.z;
        if (abs(q) > 2)
            discard;
        return float4(q > 0 ? q : 0, q < 0 ? -q : 0, 1, 1);
    }
    if (debug > 2.5)
        return float4(saturate((WOf(d) - i.view.z) * .1 + .5), frac(i.view.z * .1), 1, 1);
    // the drawn road lies some centimetres off the mesh: what counts is the distance from the triangle's plane
    const float3 plane = normalize(cross(ddx(i.view), ddy(i.view)));
    if (d <= 0 || abs(dot(plane, i.view) * (WOf(d) / i.view.z - 1)) > .22 + i.view.z * .0015)
        discard;
    const float round_ = frac(i.along + (groundSeed & 65535) * (1.0 / 65536));
    float4 o = float4(0, 0, 1, (i.what & 1) ? 1 : 0); // (blue: the ground, road or not)
    if (white > 0)
    {
        const float w = wetMode == 1 ? round_ : Noise(i.xz * .015625, groundSeed);
        o.g = Ramp(w, white, min((1 - white) * .125 + .01, white * .5)); // (as wide as the grip's own edge is told)
    }
    if (wet > 0 || wetSoak > 0)
    {
        const float w = wetMode == 1 ? round_ : Noise(i.xz * (wetMode == 2 ? .125 : .015625), groundSeed);
        float share = wet;
        if (wetSoak > 0)
        {
            const float a = frac(i.along - showerStart + 2);
            share = max(share, a < showerLength ? saturate(min(a, showerLength - a) / .015) * wetSoak : 0);
        }
        o.r = Ramp(w, share, wetMode == 1 ? .004 : .12);
    }
    if (o.r + o.g > 0)
        o.rg *= Open(World(i.view));
    return o;
}

// --- the sky ---
float Clouds(float3 dir) // 0 open, 1 cloud
{
    if (dir.y <= .02)
        return clouds * .5;
    const float2 p = dir.xz / (dir.y + .12) * 1.6 + cloudAt;
    float n = Soft(p, 11) * .5 + Soft(p * 2.1 + 7, 12) * .27 + Soft(p * 4.3 + 3, 13) * .15 + Soft(p * 9.1, 14) * .08;
    const float cover = saturate(clouds * .5);
    return smoothstep(1.02 - cover * .95, 1.25 - cover * .9, n + .35);
}
float3 Sky(float3 dir, float3 day)
{
    const float up = saturate(dir.y);
    const float c = Clouds(dir);
    // by day GT4's own sky under a cover of grey
    const float bright = dot(day, float3(.3, .59, .11));
    const float3 grey = lerp(float3(.52, .55, .60), float3(.30, .32, .36), saturate(clouds - 1)) * (.65 + .5 * Soft(dir.xz / (up + .12) * 2.3 + cloudAt, 21));
    if (own > 0) // painted as a night or an evening: by day a sky of our own
        day = lerp(day, lerp(float3(.42, .56, .74), float3(.10, .22, .50), sqrt(up)), own * (1 - night));
    float3 s = lerp(day, lerp(bright.xxx * .5, Lin(grey) * 1.25, .85), saturate(c * saturate(clouds)));
    s = lerp(s, s * float3(1.25, .72, .45) + float3(.20, .07, .02) * (1 - up) * (1 - up), warm * .8 * (1 - .6 * saturate(clouds * .5)));
    // the night: a dark blue, lighter at the horizon, stars and the moon between the clouds
    float3 n = lerp(float3(.0105, .0135, .022), float3(.0022, .0033, .0075), sqrt(up));
    if (stars > 0 && dir.y > 0)
    {
        const float3 a = abs(dir);
        const float m = max(a.x, max(a.y, a.z));
        const float2 q = (a.y == m ? dir.xz : a.x == m ? dir.yz : dir.xy) / m * 190;
        const uint face = (a.y == m ? 0 : a.x == m ? 1 : 2) * 2 + (dot(dir, 1) > 0);
        const int2 cell = int2(floor(q));
        const float r = Rand(cell.x, cell.y, 77 + face);
        const float2 at = float2(Rand(cell.x, cell.y, 78), Rand(cell.x, cell.y, 79)) * .7 + .15;
        const float px = max(fwidth(q.x), .02);
        n += r > .975 ? stars * (1 - c) * saturate(dir.y * 6) * pow((r - .975) / .025, 4) * .5 * min(1, .008 / (px * px)) * saturate(1.3 - length(q - floor(q) - at) / max(.09, px)) : 0;
    }
    const float m = dot(dir, moon);
    if (moonOn > 0)
    {
        float3 disc = 0;
        if (m > .9997)
        {
            // a ball lit from one side by its age (moonAge), with its grey seas
            const float3 side = normalize(cross(float3(0, 1, 0), moon));
            const float2 q = float2(dot(dir, side), dot(dir, cross(moon, side))) / .0135;
            const float r2 = dot(q, q);
            const float3 ball = float3(q, sqrt(saturate(1 - r2)));
            const float lit = smoothstep(-.05, .35, dot(ball, normalize(float3(sin(moonAge), .25, -cos(moonAge)))));
            const float seas = smoothstep(.35, .7, Soft(q * 2.1 + 7, 33)) * .7 + Soft(q * 6 + 3, 34) * .3;
            disc = smoothstep(1, .86, r2) * (.012 + lit) * (.52 - .34 * seas) * float3(.86, .85, .80);
        }
        n += moonOn * (1 - c * .92) * (disc + pow(saturate(m), 900) * .035 + pow(saturate(m), 40) * .008);
    }
    n = lerp(n, float3(.0060, .0068, .0085) * (.6 + .6 * Soft(dir.xz / (up + .12) * 2.3 + cloudAt, 21)), c * .9);
    n = lerp(n * skyTint, day * lerp(1, .30, c * .6), saturate(own * 1.2 - .2)); // (its own night sky is the better one)
    return lerp(s, n, night) + flash * float3(.55, .60, .75) * (.4 + .6 * c);
}

// --- light ---
// A car's beam: wide, flat, brightest just below its axis
float Beam(float3 l, const Light s)
{
    const float z = dot(l, s.dir);
    if (z < .05)
        return 0;
    const float x = dot(l, cross(s.up, s.dir)) / z, y = dot(l, s.up) / z;
    const float low = (y + .045) / (y > -.045 ? .045 : .10);
    return exp(-x * x / .16) * exp(-low * low) + .30 * exp(-x * x / .55) * exp(-y * y / (y > 0 ? .006 : .09));
}
// sum: the lamps' light; shine: what a wet road mirrors of them; glow: the lamps themselves in the damp air
void Lamps(float3 P, float3 N, float3 V, float gloss, uint2 at, float dist, out float3 sum, out float3 shine, out float3 glow)
{
    float3 spec = 0, masts = 0;
    sum = glow = 0;
    const uint t = (min(at.y, TILES.y - 1) * TILES.x + min(at.x, TILES.x - 1)) * TILE;
    const uint n = min(tile[t], TILE - 1);
    const float haze = 1 + 7 * saturate(fog * 60) + 3 * saturate(rain + snow);
    [loop] for (uint k = 0; k < n; k++)
    {
        const uint entry = tile[t + 1 + k];
        const uint which = entry & 0xFFFF; // (all of a lamp is read only where it counts)
        const float3 place = light[which].pos, to = place - P;
        const float d2 = dot(to, to), reach = light[which].reach, reach2 = reach * reach;
        [branch] if ((entry & LIT) && d2 < reach2 && (light[which].kind < .5 || dot(to, light[which].dir) < 0)) // (a car's shine only ahead)
        {
            const Light s = light[which];
            const float3 l = to / max(sqrt(d2), 1e-3);
            const float ahead = dot(-l, s.dir);
            const float3 h = gloss > 0 ? normalize(l + V) : 0;
            const float streak = gloss > 0 ? pow(saturate(dot(N, h)), s.kind < .5 ? 320 : 90) * gloss : 0; // (the long one a wet road makes of a lamp)
            [branch] if (s.kind > 1.5)
                spec += s.colour * saturate(ahead * 2) * streak * 2.2 / (1 + d2 * .02);
            else
            {
                float a = 1 - d2 / reach2;
                a *= a;
                float shape;
                if (s.kind > .5)
                    a *= 1 / (1 + d2 / 900), shape = Beam(-l, s);
                else
                    a *= 1 / (1 + 2 * d2 / reach2), shape = s.cosOuter <= -1 ? 1 : smoothstep(s.cosOuter, s.cosInner, ahead);
                const float nl = saturate(dot(N, l));
                sum += s.colour * (a * shape * (s.kind > .5 ? .45 + .55 * nl : .15 + .85 * nl)); // (a road throws a beam back at the driver)
                if (s.kind > .5)
                    spec += s.colour * a * (.15 * saturate(ahead * 4) + .85 * shape) * streak * 1.6;
                else if (streak > 0) // (water mirrors what is seen in it at a flat angle, far ahead, and little of what stands above the road just before the car)
                    masts += s.colour * a * streak * saturate(.1 + 2.5 * pow(1 - saturate(dot(V, h)), 5));
            }
        }
        [branch] if (entry & SEEN)
        {
            // the lamp itself, seen from here through the damp air
            const float along = dot(place, -V);
            const float3 off = place + V * along;
            [branch] if (along > .3 && along < dist + .6 && dot(off, off) < GLOW * GLOW && held.Load(int3(which, 0, 0)) > .5)
            {
                const Light s = light[which];
                const float r2 = dot(off, off), size = s.kind > .5 ? .05 : .16;
                const float facing = s.kind > 1.5 ? saturate(dot(V, s.dir) * 1.5) : s.kind > .5 ? pow(saturate(dot(V, s.dir)), 6) : 1;
                // (how far away it seems: through a long lens it is no bigger than the lens shows it)
                const float seems = along / max(1, abs(fx) / 1.75);
                const float near = saturate(1 - seems / 420), edge = saturate(1.2 - r2 / (GLOW * GLOW) * 1.2);
                glow += s.colour * (facing * near * edge * (.55 * exp(-r2 / (size * size + seems * seems * 1.6e-6)) + haze * .0016 / (.02 + r2 * 1.5 + seems * seems * 1e-5)));
            }
        }
    }
    // (no brighter than a sunny day: one car's beams close by just reach it, a whole grid's together aren't more)
    const float full = dot(sum, float3(.3, .59, .11)), eased = full / (1 + .3 * full);
    sum *= (eased > 1 ? 1 + (eased - 1) / (1 + 2 * (eased - 1)) : eased) / max(full, 1e-6);
    // (a mast's many lamps mirrored in a wet road, one over the other: a streak, not a white sheet; paler the lighter the day is)
    masts *= lerp(.35, 1, night * night) * (.3 + .7 * pow(1 - saturate(dot(N, V)), 5)) / (1 + 5 * dot(masts, float3(.3, .59, .11))); // (and less of it at one's feet)
    shine = masts + spec / (1 + 2.8 * dot(spec, float3(.3, .59, .11)));
}
float3 Lit(float3 P, float3 N, float3 V, uint2 at)
{
    float3 sum, shine, glow;
    Lamps(P, N, V, 0, at, 0, sum, shine, glow);
    return sum;
}
// The lamps and the mist for this pixel from the four of AirPS around it, as far as they show the same surface (P, N; far: the sky).
// False: none does
bool Around(int2 tc, float3 P, float3 N, bool far, out float3 sum, out float3 shine, out float3 glow, out float2 veil)
{
    const int2 first = tc >> 1, odd = tc & 1, last = (int2(area.xy + area.zw) - 1) >> 1;
    float n = 0;
    sum = shine = glow = 0, veil = 0;
    [unroll] for (int k = 0; k < 4; k++)
    {
        const int2 o = int2(k & 1, k >> 1);
        if (any(o > odd)) // (every fourth pixel has its own)
            continue;
        const int2 c = min(first + o, last);
        const float4 g = nearGlow.Load(int3(c, 0));
        const bool same = far ? g.w > 5e4 : g.w < 5e4 && abs(dot(N, ViewPos(float2(c * 2) + .5, depthK + depthBase) * g.w - P)) < .03 + P.z * .003;
        if (!same)
            continue;
        const float4 a = nearLit.Load(int3(c, 0)), b = nearShine.Load(int3(c, 0));
        n++, sum += a.rgb, shine += b.rgb, glow += g.rgb, veil += float2(a.a, b.a);
    }
    const float per = 1 / max(n, 1);
    sum *= per, shine *= per, glow *= per, veil *= per;
    return n > 0;
}

// --- rain and snow: each drop has its own place in the world and falls through it; what the camera does only changes how it is seen.
// They fill boxes around the camera, one in the other (the two great ones have few and long ones: rain seen from afar), and one that leaves its box comes in again at the other side. In dropAt
// is where the camera is among them: its place less how far they have all fallen, so that a drop's own place there never changes ---
struct DropOut { float4 pos : SV_Position; float2 at : TEXCOORD0; nointerpolation float4 how : TEXCOORD1; nointerpolation float3 centre : TEXCOORD2; };
DropOut DropVS(uint corner : SV_VertexID, uint id : SV_InstanceID)
{
    const bool flakes = snow > rainMost;
    const uint part = id % 96;
    const float box = part < 2 ? 8 : part < 12 ? 16 : part < 32 ? 32 : part < 56 ? 128 : 384; // metres; the nearest has the most of them
    const float great = part < 32 ? 1 : part < 56 ? 3 : 7;
    const float3 room = float3(box, part < 32 ? box : part < 56 ? 48 : 96, box);
    const float3 place = float3(Rand((int)id, 1, 31), Rand((int)id, 2, 32), Rand((int)id, 3, 33));
    const float size = Rand((int)id, 4, 34);
    const float3 rel = (frac(place - dropAt / room + .5) - .5) * room + float3(0, great > 1 ? room.y * .3 : 0, 0); // from the camera, along the world's axes
    const float away = length(rel);
    DropOut o;
    o.pos = float4(0, 0, -1, 1), o.at = 0, o.how = 0, o.centre = 0;
    const float seen = smoothstep(great > 1 ? box * .09 : .5, great > 1 ? box * .16 : 1.1, away) * smoothstep(box * .5, box * .4, away);
    if (seen <= 0)
        return o;
    // it rains there, or it doesn't
    const float amount = flakes ? snow : RainAt(float2(toWorld[0].w, toWorld[2].w) + rel.xz), most = max(rainMost, snow);
    if (Rand((int)id, 5, 35) * (.12 + .85 * most) >= (.12 * saturate(amount * 40) + .85 * amount) * (great > 1 ? 3 : 1))
        return o;
    // a streak along its own fall: the camera's movement has no part in it
    const float3 c = ViewDir(rel);
    const float along = flakes ? max(fallSpeed * .006, .007 + .009 * size) * 1.8 : clamp(fallSpeed * .016, .16, 1.4) * .5;
    const float longer = flakes ? 1 : great * (great > 1 ? 1.6 : 1);
    float3 a = c - fall * (along * longer), b = c + fall * (along * longer);
    if (max(a.z, b.z) < .2)
        return o;
    if (a.z < .2)
        a = lerp(a, b, (.2 - a.z) / (b.z - a.z));
    if (b.z < .2)
        b = lerp(b, a, (.2 - b.z) / (a.z - b.z));
    const bool end = corner == 1 || corner == 2 || corner == 4, right = corner == 2 || corner == 4 || corner == 5;
    float3 v = end ? b : a;
    const float px = v.z / (abs(fx) * .5 * area.z); // a pixel's metres, there
    float3 side = cross(b - a, c);
    side = dot(side, side) > 1e-10 ? normalize(side) : float3(1, 0, 0);
    const float thick = (flakes ? .007 + .009 * size : .0016 + .0016 * size) * great, wide = flakes ? 1.8 * sqrt(thick * thick + px * px) : 1.4 * (thick + px * .7);
    // (never less than a pixel long: one that comes straight at the camera is a point)
    if (length(b.xy / b.z - a.xy / a.z) * v.z < px * 2)
        v += normalize(cross(side, c)) * (end ? px : -px);
    v += side * (right ? wide : -wide);
    o.pos = float4(fx * v.x + ox * v.z, fy * v.y + oy * v.z, .5 * v.z, v.z);
    o.at = float2(right ? 1 : -1, end ? 1 : -1);
    o.how = float4(seen * (great > 1 ? 2.2 : 1) * (flakes ? saturate(thick / max(px, thick * .5)) * .6 : saturate(thick / max(px * .6, thick)) * (.30 + .5 * amount)), flakes, great > 1, 0);
    o.centre = World(c);
    return o;
}
float2 DropPS(DropOut i) : SV_Target
{
    const float d = dep.Load(int3(i.pos.xy, 0));
    if (d > 0 && WOf(d) < i.pos.w)
        discard;
    if (roofX && ShutAir(i.centre))
        discard;
    const float much = i.how.x * (i.how.y > 0 ? exp(-dot(i.at, i.at) * 4.5) : saturate(1.4 - abs(i.at.x) * 1.4) * saturate(1 - abs(i.at.y)));
    return i.how.z > 0 ? float2(0, much) : float2(much, 0);
}

bool OnCar(float3 P, uint2 at)
{
    const uint t = (min(at.y, TILES.y - 1) * TILES.x + min(at.x, TILES.x - 1)) * TILE;
    const uint n = min(tile[t], TILE - 1);
    [loop] for (uint k = 0; k < n; k++)
    {
        const Light s = light[tile[t + 1 + k] & 0xFFFF];
        if (s.kind < 2.5) // (the boxes come first)
            return false;
        const float3 q = P - s.pos;
        if (abs(dot(q, s.dir)) < 2.9 && abs(dot(q, s.up)) < 1.9 && abs(dot(q, cross(s.up, s.dir))) < 1.35)
            return true;
    }
    return false;
}

// A way through a car: what the road under it mirrors is its floor, which the picture doesn't show
bool ThroughCar(float3 P, float3 R, uint2 at)
{
    const uint t = (min(at.y, TILES.y - 1) * TILES.x + min(at.x, TILES.x - 1)) * TILE;
    const uint n = min(tile[t], TILE - 1);
    [loop] for (uint k = 0; k < n; k++)
    {
        const Light s = light[tile[t + 1 + k] & 0xFFFF];
        if (s.kind < 2.5)
            return false;
        const float3 side = cross(s.up, s.dir), q = P - s.pos;
        const float3 from = float3(dot(q, side), dot(q, s.up), dot(q, s.dir)), way = float3(dot(R, side), dot(R, s.up), dot(R, s.dir));
        const float3 per = 1 / (abs(way) < 1e-5 ? 1e-5 : way), a = (float3(-.75, -.45, -1.95) - from) * per, b = (float3(.75, .5, 1.95) - from) * per;
        const float3 in_ = min(a, b), out_ = max(a, b);
        if (max(in_.x, max(in_.y, in_.z)) < min(out_.x, min(out_.y, out_.z)) && min(out_.x, min(out_.y, out_.z)) > 0)
            return true;
    }
    return false;
}

// Whether what a lamp beside the track hangs on is in the picture: GT4 leaves out what a stretch isn't meant to see, and a lamp
// alone would float in the sky. A pixel a light
float HeldPS(float4 sv : SV_Position) : SV_Target
{
    const uint i = uint(sv.x);
    if (i >= lights)
        return 0;
    const Light s = light[i];
    if (s.kind > .5 || s.up.x < .5 || s.pos.z < .5)
        return 1;
    const float2 at = PixelOf(s.pos);
    const float r = max(abs(fx) * .5 * area.z * 2.5 / s.pos.z, 3);
    if (any(at < area.xy - r) || any(at >= area.xy + area.zw + r))
        return 1;
    [loop] for (int y = -5; y <= 5; y++)
        [loop] for (int x = -5; x <= 5; x++)
        {
            const float2 p = at + float2(x, y) * (r / 5);
            if (any(p < area.xy) || any(p >= area.xy + area.zw))
                continue;
            const float d = dep.Load(int3(p, 0));
            if (d > 0 && abs(WOf(d) - s.pos.z) < 3 + s.pos.z * .01)
                return 1;
        }
    return 0;
}

// The sky without what is drawn over it, near there
float3 ClearSky(int2 tc, float3 none)
{
    const int s1 = max(int(area.w / 448), 1);
    [loop] for (int r = 1; r < 9; r++)
        [unroll] for (int k = 0; k < 4; k++)
        {
            const float4 s = skyWas.Load(int3(tc + int2(k == 0 ? -1 : k == 1 ? 1 : 0, k == 2 ? -1 : k == 3 ? 1 : 0) * r * s1, 0));
            if (s.a <= 0 && any(s.rgb > 0))
                return s.rgb;
        }
    return none;
}

// Hills in the sky's own photograph (Mid-Field's), which GT4 has no mark for: low, and far darker than the sky above them
float Hills(int2 tc, float height)
{
    if (height > .32 || own > .6)
        return 0;
    float sky = .28;
    [unroll] for (int k = 0; k < 6; k++)
    {
        const float4 s = skyWas.Load(int3(tc.x, lerp(area.y, tc.y, (k + .5) / 6), 0));
        if (s.a <= 0)
            sky = max(sky, max(s.r, max(s.g, s.b)));
    }
    // (its own light spots go with what is round them: above and at the sides, as a hill goes down to the horizon)
    float self = 0, round_ = 0;
    const int s1 = max(int(area.w / 448), 1);
    [unroll] for (int j = 0; j < 9; j++)
    {
        const int2 o = j == 0 ? 0 : int2((j % 3 - 1) * 2, j < 3 ? 0 : j < 6 ? -2 : -5) * s1;
        const float4 s = skyWas.Load(int3(tc + o, 0));
        const float hill = s.a > 0 ? 0 : 1 - smoothstep(.42, .54, (max(s.r, max(s.g, s.b)) + 1.1 * max(s.b - s.r, 0)) / sky); // (blue is sky)
        if (j == 0)
            self = hill;
        round_ += hill / 9;
    }
    return max(self * smoothstep(.1, .3, round_), smoothstep(.3, .5, round_));
}

struct Air { float4 lit : SV_Target0, shine : SV_Target1, glow : SV_Target2; };
// The pixel tc; coarse: only what of it goes into air
float4 Env(const bool coarse, int2 tc, out Air air)
{
    air = (Air)0;
    const float2 px = float2(tc) + .5;
    const float4 was = scene.Load(int3(tc, 0));
    float d = dep.Load(int3(tc, 0));
    const float3 ray = ViewPos(px, depthK + depthBase); // (at the distance 1)
    const float3 dirV = normalize(ray), dirW = WorldDir(dirV);
    // What of this pixel is scenery (part), and its own colour (raw). GT4 draws leaves, wires and whole rows of far trees over the sky
    // without a depth, or half through: skyWas, the picture when it was sky alone, tells them
    float part = d > 0 ? 1 : 0;
    float3 raw = was.rgb, sky_ = was.rgb;
    bool flat_ = false, painted = d > 0 && d < FAR; // no shape to read from the depths; the sky's own
    if (skyKept > 0)
    {
        const float4 before = skyWas.Load(int3(tc, 0));
        const float3 off = was.rgb - before.rgb;
        const float differs = max(abs(off.r), max(abs(off.g), abs(off.b)));
        const float hills = d <= 0 && dirW.y >= -.01 ? Hills(tc, dirW.y) : 0;
        if (d <= 0)
        {
            sky_ = before.rgb;
            const float3 least = float3(off.r < 0 ? -off.r / max(before.r, .004) : off.r / max(1 - before.r, .004), off.g < 0 ? -off.g / max(before.g, .004) : off.g / max(1 - before.g, .004), off.b < 0 ? -off.b / max(before.b, .004) : off.b / max(1 - before.b, .004));
            part = saturate(max(least.r, max(least.g, least.b)) * 1.6) * smoothstep(1.5 / 255, 6.0 / 255, differs);
            if (dirW.y < -.01) // (no sky down there to show through)
                part = 0;
            if (part > 0)
            {
                // as far away as what is round it: the leaves of a tree that is there; else a far row of them
                float away = 0, round_ = 0;
                const int s2 = max(int(area.w / 448 * 2), 2);
                [unroll] for (int k = 0; k < 8; k++)
                {
                    const int2 o = int2(k < 3 ? -1 : k < 5 ? 0 : 1, k == 0 || k == 3 || k == 5 ? -1 : k == 1 || k == 6 ? 0 : 1);
                    const float dk = DepthAt(tc + o * s2);
                    if (dk > FAR)
                        away = max(away, WOf(dk)), round_++;
                }
                d = depthK / (round_ > 3 ? min(away, 500) : 400) + depthBase, flat_ = true;
            }
        }
        if (hills > part) // (some of the sky shows through, as through a mile of air; what is drawn over them is as they are)
            part = hills * (differs < 4.0 / 255 ? .9 : 1), raw = was.rgb, painted = flat_ = true, d = depthBase + FAR * .7;
        else if (painted && differs < 4.0 / 255) // the sky's own scenery: how much it covers is in its alpha
        {
            part = saturate(before.a * (255.0 / 128)), flat_ = true;
            if (part < .97)
                sky_ = ClearSky(tc, was.rgb);
        }
        if (part > 0 && part < .97 && hills < part)
            raw = saturate((was.rgb - sky_ * (1 - part)) / part);
    }
    const float3 day = Lin(raw);
    const float3 V = -dirV;
    const uint2 at = uint2((px - area.xy) / area.zw * float2(TILES));
    float3 sum, shine;
    float2 veil;
    float3 c = 0, glow = 0, behind = 0;
    float dist = 1e5;
    if (coarse && part <= 0)
    {
        Lamps(float3(0, 0, 1e6), float3(0, 0, -1), V, 0, at, 1e5, sum, shine, glow);
        veil = Veil(dirW, 1e5);
        air.lit = float4(sum, veil.x), air.shine = float4(shine, veil.y), air.glow = float4(glow, 6e4);
        return 0;
    }
    if (coarse)
        ;
    else if (part < 1 && dirW.y < -.01) // (the sea is drawn without a depth)
        behind = lerp(Lin(was.rgb) * ambient, fogColour, saturate(1 - exp(-fog * min(3 / -dirW.y, 900))));
    else if (part < 1)
    {
        const float3 day = Lin(sky_);
        // wires and the lattice of a pylon are drawn over the sky without a depth of their own: what is darker than the sky at both its sides
        const int s1 = max(int(area.w * .0045), 2);
        float thin = 1;
        [unroll] for (int k = 0; k < 4; k++)
        {
            const int2 o = k == 0 ? int2(s1, 0) : k == 1 ? int2(0, s1) : k == 2 ? int2(s1, s1) : int2(s1, -s1);
            thin = min(thin, (dot(day, float3(.3, .59, .11)) + .004) / (min(dot(Lin(scene.Load(int3(tc + o, 0)).rgb), float3(.3, .59, .11)), dot(Lin(scene.Load(int3(tc - o, 0)).rgb), float3(.3, .59, .11))) + .004));
        }
        behind = Sky(dirW, day) * (skyKept > 0 ? 1 : lerp(1, smoothstep(.35, .85, thin), max(night, saturate(clouds)) * (1 - own)));
        [branch] if (part > 0)
            veil = Veil(dirW, 1e5); // (the glow is the nearer thing's)
        else if (quality > 1 || !Around(tc, 0, 0, true, sum, shine, glow, veil))
        {
            Lamps(float3(0, 0, 1e6), float3(0, 0, -1), V, 0, at, 1e5, sum, shine, glow);
            veil = Veil(dirW, 1e5);
        }
        // the fog over the horizon
        behind = Through(behind, fog * 900 * exp(-max(dirW.y, 0) * 9), veil);
    }
    if (part > 0) // (its d may be below 0: depthBase is, on some courses)
    {
        const float3 P = ray * WOf(d);
        dist = length(P);
        const float3 l = PosAt(tc - int2(1, 0)), r = PosAt(tc + int2(1, 0)), u = PosAt(tc - int2(0, 1)), b = PosAt(tc + int2(0, 1));
        const float3 dx = abs(r.z - P.z) < abs(P.z - l.z) ? r - P : P - l;
        const float3 dy = abs(b.z - P.z) < abs(P.z - u.z) ? b - P : P - u;
        float3 N = normalize(cross(dx, dy));
        if (dot(N, V) < 0)
            N = -N;
        if (flat_)
            N = V;
        const float3 up = ViewDir(float3(0, 1, 0));
        const float3 NW = WorldDir(N);
        const float4 on = !flat_ && WOf(d) > WOf(maskDep.Load(int3(tc, 0)).x) * .996 ? mask.Load(int3(tc, 0)) : 0;
        const float3 PW = World(P);
        const float rain = RainAt(PW.xz); // (there)
        // the surface as the day shows it, wet or white
        float3 base = day;
        if (own > 0 && night < 1) // (the lamps' painted light goes, the dark comes up)
        {
            const float3 up_ = 1 - pow(1 - saturate(lerp(day, dot(day, float3(.3, .59, .11)).xxx, .35)), 1 + 6 * own);
            base = lerp(day, up_ * .8, (1 - night) * saturate(own * 1.2));
        }
        float wetness = on.r * (1 - on.g);
        const float level = saturate(NW.y);
        // on a road that is being rained on: puddles where the noise is low
        // (which way is up there: a road on banking or a hill mirrors along its own slope, and no water stands on it)
        const float3 ground_up = wetness > 0 ? SlopeOf(maskDep.Load(int3(tc, 0)).y) : float3(0, 1, 0);
        const float pool = wetness > 0 ? smoothstep(.985, .998, ground_up.y) * smoothstep(.45, .8, Soft(PW.xz * .23, 5) * .65 + Soft(PW.xz * .9, 6) * .35 + (wetness - .5) * .5) : 0;
        base *= lerp(1, .52, wetness);
        const float open = rain > 0 || white > 0 ? Open(PW) : 1;
        if (rain > 0)
            base *= lerp(1, .86, saturate(rain * 2) * (1 - wetness) * open);
        float cover = max(on.g, 0);
        // the scenery whitens as the course does, where it faces the sky
        cover *= smoothstep(.3, .6, level);
        const bool ours = on.b > 0;
        float ground_ = ours ? 0 : saturate((white - .35) / .5) * smoothstep(.55, .8, level) * open;
        if (ground_ > 0 && OnCar(P, at))
            ground_ = 0;
        const float speck = Soft(PW.xz * 1.7, 9) * .6 + Soft(PW.xz * 6.1, 10) * .4;
        cover = max(cover * smoothstep(.05, .5, cover + speck * .5), ground_ * smoothstep(.2, .5, ground_ + speck * .4));
        const float shade = saturate(dot(day, float3(.3, .59, .11)) * 1.5 + .35);
        base = lerp(base, float3(.62, .66, .72) * shade * (.9 + .1 * speck), cover * .94);
        // what is left of the day, the night's own, and the lamps
        // (what shines of itself in a night's or an evening's painting stays bright)
        float3 light_ = pow(ambient, 1 - own * night);
        if (own > 0 && own < 1)
            light_ = lerp(light_, 1, night * smoothstep(.12, .45, max(day.r, max(day.g, day.b))));
        if (moonOn > 0)
            light_ *= lerp(1, .72 + .55 * saturate(dot(NW, moon)), night * moonOn);
        const float gloss = wetness * (.45 + .55 * pool) * smoothstep(.6, .85, ground_up.y) * smoothstep(.3, .6, level);
        float3 wetN = N;
        float seen_ = 1; // how much of the ripples a pixel can still show: from afar they are finer than that, and only dull the mirror
        if (wetness > 0)
        {
            // the road's ripples: many and small in the rain, none in a still pool
            const float2 q = PW.xz * 9;
            const float across = dist * 2 / (fx * area.z);
            seen_ = saturate(.11 / max(across / sqrt(max(dot(ViewDir(ground_up), V), .004)), 1e-4));
            const float amp = (lerp(.045, .008, pool) + rain * .02) * seen_;
            const float e = .35;
            const float n0 = Soft(q + clock * rain * 5, 41);
            wetN = normalize(ViewDir(ground_up) + ViewDir(float3(Soft(q + float2(e, 0) + clock * rain * 5, 41) - n0, 0, Soft(q + float2(0, e) + clock * rain * 5, 41) - n0)) * amp);
        }
        c = base * light_;
        const float3 rough = base * albedo * lerp(1.15, 1.7, wetness) + lerp(.003, .015, smoothstep(.75, .95, level)) * (1 - cover); // (GT4's asphalt is painted for the sun: nearly black)
        [branch] if (coarse || quality > 1 || !Around(tc, P, N, false, sum, shine, glow, veil))
        {
            Lamps(P, wetness > 0 ? normalize(lerp(N, wetN, .7)) : N, V, gloss, at, dist, sum, shine, glow);
            veil = Veil(dirW, dist);
        }
        if (coarse)
        {
            air.lit = float4(sum, veil.x), air.shine = float4(shine, veil.y), air.glow = float4(glow, min(P.z, 4e4));
            return 0;
        }
        c += sum * rough + shine;
        if (gloss > .01)
        {
            // the world upside down in the road
            const float3 R = reflect(dirV, wetN);
            const float cosV = saturate(dot(wetN, V));
            const float fresnel = .03 + .97 * pow(1 - max(cosV, (1 - seen_) * .2), 5);
            const float3 RW = WorldDir(R);
            float3 mirror = Sky(normalize(float3(RW.x, max(RW.y, 0) + .02, RW.z)), skyDay) * lerp(1, .3, smoothstep(0, -.12, RW.y)); // (below the horizon: some land)
            if (ThroughCar(P, R, at))
                mirror = ambient * .012;
            if (quality > 0)
            {
                const uint steps = quality > 1 ? 28 : 14;
                float s = .4 + dist * .02, was_ = 0;
                [loop] for (uint k = 0; k < steps; k++)
                {
                    const float3 q = P + R * s;
                    if (q.z < .1)
                        break;
                    float2 p = PixelOf(q);
                    if (p.y < area.y || p.y >= area.y + area.w)
                        break;
                    p.x = clamp(p.x, area.x, area.x + area.z - 1); // (what stands beside the picture is taken to be as at its edge)
                    const float dq = dep.Load(int3(p, 0));
                    const float wq = dq > 0 ? WOf(dq) : 1e6;
                    if (wq < q.z && q.z - wq < max(s - was_, .3) * 1.8)
                    {
                        const float3 m = Lin(scene.Load(int3(p, 0)).rgb) * ambient;
                        const float edge = saturate(min(p.y - area.y, area.y + area.w - p.y) / (area.w * .06));
                        const float3 mp = ViewPos(p, dq);
                        const float3 ml = quality > 1 ? Lit(mp, -R, -normalize(mp), uint2((p - area.xy) / area.zw * float2(TILES))) * Lin(scene.Load(int3(p, 0)).rgb) * albedo : 0;
                        mirror = lerp(mirror, m + ml, edge);
                        break;
                    }
                    was_ = s;
                    s *= quality > 1 ? 1.22 : 1.45;
                }
            }
            c = lerp(c, mirror, saturate(fresnel * gloss * (.55 + .45 * pool)));
        }
        c = Through(c, fog * (painted ? 900 * exp(-max(dirW.y, 0) * 9) : max(dist - 2, 0)), veil);
        c += flash * day * .8;
        if (debug > 5.5)
            return float4(Lit(P, N, V, at) * .5, 1);
        if (debug > .5)
            return float4(debug > 3.5 && debug < 4.5 ? float3(frac(P.z * .1), frac(PW.y), frac(P.z * .01)) : debug > 2.5 ? on.rgb : debug > 1.5 ? N * .5 + .5 : float3(on.r, on.g, on.a), was.a);
    }
    c = lerp(behind, c, part) + glow;
    // in the air: lit by the sky and by the car's own beams
    const float3 fallLight = lerp(fogColour * 1.2 + .06 * (1 - night), float3(.012, .013, .016), night * .5) * 1.1;
    const float beam = dot(dirV, onward) > 0 ? exp(-pow((dirV.y + .02) / .16, 2)) * exp(-pow(dot(dirV, aside) / .5, 2)) : 0;
    if (max(rainMost, snow) > 0)
    {
        const float2 fallen = drops.Load(int3(tc, 0));
        c = lerp(c, fogColour * (snow > rainMost ? 1.25 : lerp(.5, 1.2, night)) + .01 * night, min(fallen.y, .7)); // (from afar it is grey, not bright)
        c += min(fallen.x, snow > rainMost ? .8 : 1) * (fallLight + float3(.32, .32, .30) * beam);
    }
    // (the night's dark shades are few in 8 bits: a fine grain between them)
    const float grain = Rand(tc.x, tc.y, asuint(clock)) + Rand(tc.y, tc.x, asuint(clock) + 1) - 1;
    return float4(Out(c) + grain / 255, was.a);
}
float4 EnvPS(float4 sv : SV_Position) : SV_Target
{
    Air none;
    return Env(false, int2(sv.xy), none);
}
// The dear and smooth part of it at half the width and height
Air AirPS(float4 sv : SV_Position)
{
    Air o;
    Env(true, clamp(int2(sv.xy) * 2, int2(area.xy), int2(area.xy + area.zw) - 1), o);
    return o;
}
)";
}
