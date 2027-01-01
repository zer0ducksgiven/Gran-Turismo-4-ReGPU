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
    float3 up; float cosInner;     // (a lamp beside the track: up.x 1, and up.z 1 where its glass is drawn; a beam's: the cars before it, their boxes' numbers + 1, 8 bits each)
};
#ifdef GT4_SDL_BUFFERS // (the SDL layer's: no typed buffers, and a struct of numbers alone is packed as the 28 bytes it is)
struct Ground { float x, y, z, along; uint what; float slopeX, slopeZ, lapAt, aside; };
#else
struct Ground { float3 pos; float along; uint what; float2 slope; float lapAt, aside; }; // what: 1 road, 2 grass and gravel; slope: x and z of its upward normal
// (along: its triangle's place on the lap, for the ways before 5; lapAt, aside: its own, and how far from the racing line)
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
    float3 aside; float bare;         // the camera's right and where it looks, in the view: a side screen's is turned. bare: no lamp shines and nothing hangs in the air (no AirPS then)
    float3 onward; float cloudSun;    // how much of the sun there is on the clouds: sunOn without the one that is before it
    float4 cast[15];                  // a place in the world to each map of castMap: three rows each (src/host/castshadow.h)
    float4 castTexel;                 // metres along u
    float4 castTexelV;                // metres along v
    float3 sun; float sunOn;          // towards the sun, in the world; how much of its light there is, 0..1
    float3 sunOwn; float castOn;      // towards the one GT4 has painted the course for (0: none)
    float3 roadShine; float shineCell;   // how bright a dry road shines towards the sun; the map of where (casters.h): metres a place,
    float2 shineAt, shineSize;        // its corner, how many places
    float3 shadeAt; float shadeNew;   // the middle of the sun's maps; how much of what ShadePS finds there is new
    float wetOut, wetIn, coverOut, coverIn; // way >= 4: pre-existing vs shower-driven ground shares
    float way4, snowMost, fieldGain, snowShare; // way4: 1 for way 4, 2 since way 5; snowMost: peak snowfall on the course; field times fieldGain: how hard; how much of what falls is snow
    float3 fallFlake; float flakeSpeed; // as fall, of the flakes: with sleet both come down
    float3 flakeAt; float nearMost;     // as dropAt; the hardest rain or snow near the camera
    float2 blown, castWide;             // how far the wind has carried the sheets of rain; castTexel and castTexelV of the last map
    uint roofOpen; float dayPaint; float normals, roofMaxY; // where in roofTop RoofMap::open is, 0: nowhere; dayPaint: the course has the day's light in its own colours; normals: there is a carFaces; roofMaxY: highest roof in the course
};
#ifdef DRY // (nothing falls and nothing lies on the ground: Dry in envlight.cpp. Code for it costs time even where it isn't run)
#define wet 0.0
#define white 0.0
#define wetSoak 0.0
#define wetOut 0.0
#define wetIn 0.0
#define coverOut 0.0
#define coverIn 0.0
#define rain 0.0
#define snow 0.0
#define rainMost 0.0
#define snowMost 0.0
#define fieldSide 0.0
#endif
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
StructuredBuffer<uint> field : register(t12);  // the rain or snow (two places a number)
uint RoofTile(uint i) { return roofX ? roofTile[i] : 0; }
uint RoofTop(uint i) { return roofX ? (roofTop[i >> 1] >> ((i & 1) * 16)) & 0xFFFF : 0; }
float2 Field(uint i) { const uint v = field[i >> 1] >> ((i & 1) * 16); return float2(v & 0xFF, (v >> 8) & 0xFF) / 255.0; } // x: its rate, y: the shower mask
#else
Buffer<uint> roofTile : register(t6);
Buffer<uint> roofTop : register(t7);
Buffer<float2> field : register(t12); // x: rain or snow rate, y: shower mask
uint RoofTile(uint i) { return roofTile[i]; }
uint RoofTop(uint i) { return roofTop[i]; }
float2 Field(uint i) { return field[i]; }
#endif
Texture2D<float2> drops : register(t9);  // what comes down, a picture of its own: close by, and afar
Texture2D<float4> skyWas : register(t10); // the picture when it was sky alone
Texture2D<float> held : register(t11);   // a pixel a light: whether what it hangs on is in the picture
Texture2D<float4> nearLit : register(t14);   // what AirPS worked out, a pixel of it for four: the lamps' light, and how misty it is before it
Texture2D<float4> nearShine : register(t15); // what a wet road makes of them, and how open the way there
Texture2D<float4> nearGlow : register(t16);  // the glow of the lamps themselves, and how far away this was (60000: the sky)
Texture2D<float4> rough : register(t13); // 256 x 256 random numbers, each with its three neighbours' (Soft)
Texture2D<float2> maskDep : register(t8); // and the ground's slope (SlopeIn), beside the depth the mask was made with: what has come before it since is no road
Texture2D<float> eyes : register(t19);   // one pixel: how much shade there is around here, all told (ShadePS)
Texture2DArray<float> castMap : register(t17); // the course as the sun sees it, near to far, and from straight above
SamplerComparisonState behind_ : register(s0);
SamplerState nearest_ : register(s1), smooth_ : register(s2);
Texture2D<float> shineMap : register(t18);
struct Glass { float x, y, z, u, v; uint colour, what; float there; }; // (GlassCorner in envlight.cpp)
StructuredBuffer<Glass> glass : register(t20);
StructuredBuffer<float4> lap : register(t21); // since way 5, two for each of the lap's stretches (RygarGround): the water, that on the racing line, in the hollows; the snow, on the line, beside the road
Texture2D<float4> carFaces : register(t22); // which way the cars' surfaces face, from the corners of their meshes (car_normals.inl), where alpha is 1
Texture2DArray<float2> castBounds : register(t23); // 32x32x5 (min, max) shadow depth bounds (castshadow.h) for exact early-out
Texture2D<float> tile4 : register(t24);  // 1/4-res tile summary (min sky hill score over 4x4)
Texture2D<float> tile16 : register(t25); // 1/16-res tile summary (dilated min sky hill score for Hills() skip)
static const uint2 TILES = uint2(32, 18);
static const uint TILE = 159; // the most lights of one
static const float FAR = 1.5 / 16777216; // depths below: the sky's own scenery (race func_00342470 gives it 1)
static const float BEAM = 4; // how many times as strong as its lamp looks a car's beam is
static const float BACK = .34; // a rough thing throws a beam back at where it came from, however flat it falls on it: a road, a kerb and a wall along it alike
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
    if (any(at < 0) || any(at >= size))
        return -1e9;
    const uint2 c = uint2(at);
    const uint t = RoofTile((c.y >> 4) * roofX + (c.x >> 4));
    if (!t)
        return -1e9;
    const uint v = RoofTop((t * 16 + (c.y & 15)) * 16 + (c.x & 15));
    return v ? (v == 1 ? 1e9 : roofLow + v * .05) : -1e9; // (1e9: a wall beside one)
}
// Nothing comes down there: a roof is over it, and none was blown in from beside it. head: a roof is that much higher than what is on
// the ground (RoofMap::kHead)
bool Shut(float3 w, float head)
{
    if (w.y + head >= roofMaxY)
        return false;
    const float top = RoofAt(w.xz);
    return top > w.y + head && top < 1e8 && RoofAt(w.xz + lean * min(top - w.y, 6)) > w.y + head;
}
bool Shut(float3 w) { return Shut(w, 2); }
bool ShutAir(float3 w) { return Shut(w, -.2); } // up in the air: right up to the ceiling
float Open(float3 w) // the same with a soft edge
{
    if (!roofX || w.y + 2 >= roofMaxY)
        return 1;
    const float2 q = w.xz - roofAt - .5, a = floor(q), f = q - a;
    const float2 size = float2(roofX, roofZ) * 16;
    if (all(a >= 0) && all(a + 1 < size))
    {
        const uint2 c0 = uint2(a), c1 = c0 + 1;
        if (((c0.x ^ c1.x) | (c0.y ^ c1.y)) < 16 && !RoofTile((c0.y >> 4) * roofX + (c0.x >> 4)))
            return 1;
    }
    const float2 b = a + roofAt + .5;
    const float4 s = float4(Shut(float3(b.x, w.y, b.y)), Shut(float3(b.x + 1, w.y, b.y)), Shut(float3(b.x, w.y, b.y + 1)), Shut(float3(b.x + 1, w.y, b.y + 1)));
    return 1 - lerp(lerp(s.x, s.y, f.x), lerp(s.z, s.w, f.x), f.y);
}

// How hard it rains or snows there (x: rate, y: shower mask; since way 5 how white it is beside the road)
float Same() { return way4 > 1.5 ? rain + snow : max(rain, snow); } // (everywhere)
float2 FieldAt(float2 p)
{
    if (fieldSide <= 0)
        return float2(Same(), 1);
    const float2 q = clamp((p - fieldAt) / fieldCell - .5, 0, fieldSide - 1.001), a = floor(q), f = q - a;
    const uint2 c = uint2(a);
    const uint n = uint(fieldSide), k = c.y * n + c.x;
    return lerp(lerp(Field(k), Field(k + 1), f.x), lerp(Field(k + n), Field(k + n + 1), f.x), f.y) * float2(fieldGain, 1);
}
float RainAt(float2 p) { return rainMost > 0 ? (fieldSide <= 0 ? rain : FieldAt(p).x * (way4 > 1.5 ? 1 - snowShare : 1)) : 0; }
float PrecipAt(float2 p) { return max(rainMost, snowMost) > 0 ? (fieldSide <= 0 ? Same() : FieldAt(p).x) : 0; }
float ShowerFieldAt(float2 p) { return fieldSide <= 0 ? 1 : FieldAt(p).y; }
// What the air keeps back over that way: x the rain or snow wherever the way goes through it, y how much of the way is under the open sky (no
// rain and next to no fog hang in a tunnel)
float2 Veil(float3 dirW, float way)
{
    const bool hasPrecip = fieldSide > 0 && max(rainMost, snowMost) > 0;
    if (!hasPrecip && (fog <= 0 || !roofX))
        return float2(0, 1);
    const float far = min(way, min(700, 160 / max(dirW.y, 1e-3))); // (it falls from the clouds)
    const uint steps = clamp(uint(far / 12) + 1, 2, quality > 1 ? 14 : quality > 0 ? 9 : 5);
    const float3 from = float3(toWorld[0].w, toWorld[1].w, toWorld[2].w);
    const float invSteps = 1.0 / steps;
    const float3 stepV = dirW * (far * invSteps);
    // If the ray starts above roofMaxY and goes upward, no point on the ray can ever be under a roof
    const bool checkRoof = roofX && !(from.y - .2 >= roofMaxY && dirW.y >= 0);
    if (!hasPrecip && !checkRoof)
        return float2(0, 1);
    float sum = 0, open = checkRoof ? 0 : 1;
    bool dry = checkRoof && ShutAir(from);
    float3 wStart = from;
    [loop] for (uint k = 0; k < steps; k++, wStart += stepV)
    {
        // how much of this step is under the open sky: where a roof begins or ends in it is looked for (chance would show as grain)
        float part = 1;
        if (checkRoof)
        {
            const bool next = ShutAir(wStart + stepV);
            part = dry ? 0 : 1;
            if (next != dry)
            {
                float a = 0, b = 1;
                [unroll] for (int n = 0; n < 5; n++)
                {
                    const float m = (a + b) * .5;
                    if (ShutAir(wStart + stepV * m) == dry)
                        a = m;
                    else
                        b = m;
                }
                part = dry ? 1 - a : a;
            }
            dry = next;
            open += part * invSteps;
        }
        if (part <= 0)
            continue;
        [branch] if (hasPrecip)
        {
            const float3 w = wStart + stepV * .5;
            // it comes in sheets that stand in the world, slant as the drops do and drift with the wind
            const float2 sheet = w.xz - lean * w.y + blown;
            const float r = FieldAt(w.xz).x * (.5 + .65 * Soft(sheet / 34, 61) + .35 * Soft(sheet / 13, 62));
            sum += part * lerp(r * .0026 + saturate(r * 8) * .0017, r * .0052 + saturate(r * 6) * .0022, snowShare);
        }
    }
    if (sum <= 0)
        return float2(0, open);
    return float2(sum * invSteps * far, open);
}

// Something seen through so much fog and so much of that rain or snow
float3 Through(float3 c, float misty, float2 veil)
{
    const float wet_ = veil.x, all = misty * lerp(.1, 1, veil.y) + wet_;
    const float shade = lerp(lerp(1.1, .9, night), lerp(1.22, 1.05, night), snowShare);
    return lerp(c, fogColour * lerp(1, shade, wet_ / max(all, 1e-6)), saturate(1 - exp(-all)));
}

float4 FullVS(uint id : SV_VertexID) : SV_Position
{
    const float2 uv = float2((id << 1) & 2, id & 2);
    return float4(uv * float2(2, -2) + float2(-1, 1), 0, 1);
}

// --- what the weather has put on the ground: the course's collision mesh seen from the camera ---
struct GroundOut { float4 pos : SV_Position; float3 view : TEXCOORD0; float3 worldPos : TEXCOORD1; float along : TEXCOORD2; nointerpolation uint what : TEXCOORD3; float2 slope : TEXCOORD4; float2 place : TEXCOORD5; };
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
    o.worldPos = at, o.along = g.along, o.what = g.what, o.slope = slope, o.place = float2(g.lapAt, g.aside);
    return o;
}
float Ramp(float weight, float share, float soft) { return share <= 0 ? 0 : share >= 1 ? 1 : saturate((share - weight) / soft + .5); }
float Smooth(float a) { a = saturate(a); return a * a * (3 - 2 * a); }
// The film's thickness, in millimetres or so, in 8 bits: finest where there is next to none
float Packed(float film) { return film / (film + .6); }
float Unpacked(float r) { return .6 * r / max(1 - r, .02); }
// What lies there since way 5: rygar_climate_spot (src/game/include/rygar_climate.h), of which the tyres get their grip. Change both.
// r the film (Packed), g how white, b half and more: the puddle
float3 Spot(float2 p, float2 place, float up, bool road)
{
    float a = frac(place.x) * 256 - .5;
    a = a < 0 ? a + 256 : a;
    const uint i = uint(a) & 255, k = (i + 1) & 255;
    const float t = a - floor(a);
    const float3 water = lerp(lap[i * 2], lap[k * 2], t).xyz, snow_ = lerp(lap[i * 2 + 1], lap[k * 2 + 1], t).xyz;
    const float on = road ? 1 - Smooth((abs(place.y) - 1.1) / 2.2) : 0;
    const float film = lerp(water.x, water.y, on), white_ = road ? lerp(snow_.x, snow_.y, on) : snow_.z;
    float3 o = float3(0, 0, .5);
    [branch] if (film > 0 || water.z > 0)
    {
        const float hollow = .62 * Noise(float2(p.x * .1067 + p.y * .080, p.y * .1067 - p.x * .080), 0x3C6EF372u) + .38 * Noise(float2(p.x * .34 - p.y * .12 + 5.7, p.y * .34 + p.x * .12 + 1.3), 0xA54FF53Au);
        const float swept = water.x > .01 ? saturate(film / water.x) : 1;
        o.r = Packed(film * (.65 + .7 * hollow) * (road ? 1 : .5)); // (grass drinks half of it)
        // (a puddle's edge is frayed: centimetres, which no tyre feels)
        [branch] if (road && water.z > 0 && up > .985)
        {
            const float frayed = hollow + (Soft(p * 1.3, 5) - .5) * .07 + (Soft(p * 4.1, 6) - .5) * .04;
            o.b = .5 + .5 * Smooth((up - .985) / .013) * Smooth((frayed - (.775 - .172 * water.z * (.4 + .6 * swept))) / .20) * saturate(water.z * 4);
        }
    }
    [branch] if (white_ > 0)
        o.g = Smooth((white_ * (.45 + 1.1 * Noise(p * .015625, groundSeed)) - .06) / .40);
    return o;
}
float4 GroundPS(GroundOut i, out float2 made : SV_Target1) : SV_Target
{
    const float3 plane2 = cross(ddx(i.view), ddy(i.view)); // before discard for valid quad derivatives
    const float d = DepthAt(int2(i.pos.xy));
    if (debug > 4.5)
    {
        made = float2(d, SlopeIn(i.slope));
        const float q = WOf(d) - i.view.z;
        if (abs(q) > 2)
            discard;
        return float4(q > 0 ? q : 0, q < 0 ? -q : 0, 1, 1);
    }
    if (debug > 2.5)
    {
        made = float2(d, SlopeIn(i.slope));
        return float4(saturate((WOf(d) - i.view.z) * .1 + .5), frac(i.view.z * .1), 1, 1);
    }
    // the drawn road lies some centimetres off the mesh: what counts is the distance from the triangle's plane
    const float tol = .22 + i.view.z * .0015;
    const float dv = dot(plane2, i.view) * (WOf(d) / i.view.z - 1);
    if (d <= 0 || dv * dv > tol * tol * dot(plane2, plane2))
        discard;
    made = float2(d, SlopeIn(i.slope));
    const float2 xz = i.worldPos.xz;
    const float round_ = frac(i.along + (groundSeed & 65535) * (1.0 / 65536));
    float4 o = float4(0, 0, 1, (i.what & 1) ? 1 : 0); // (blue: the ground, road or not)
    [branch] if (way4 > 1.5)
    {
        o.rgb = wet > 0 || white > 0 ? Spot(xz, i.place, sqrt(max(1 - dot(i.slope, i.slope), 0)), (i.what & 1) != 0) : float3(0, 0, .5);
        [branch] if (o.r + o.g > 0 || o.b > .5)
        {
            const float open = Open(i.worldPos);
            o.rg *= open, o.b = .5 + (o.b - .5) * open;
        }
        return o;
    }
    if (way4 > .5)
    {
        float s = 1;
        if (showerLength < .999)
        {
            const float a = frac(i.along - showerStart + 2);
            s = a < showerLength ? saturate(min(a, showerLength - a) / .015) : 0;
        }
        const float cs = max(coverOut, coverIn * s);
        if (cs > 0)
        {
            const float w = Noise(xz * .015625, groundSeed);
            o.g = Ramp(w, cs, min((1 - cs) * .125 + .01, cs * .5));
        }
        const float ws = max(wetOut, wetIn * s);
        if (ws > 0)
        {
            const float w = Noise(xz * (wetMode >= .5 ? .125 : .015625), groundSeed);
            o.r = Ramp(w, ws, .12);
        }
    }
    else
    {
        if (white > 0)
        {
            const float w = wetMode == 1 ? round_ : Noise(xz * .015625, groundSeed);
            o.g = Ramp(w, white, min((1 - white) * .125 + .01, white * .5)); // (as wide as the grip's own edge is told)
        }
        if (wet > 0 || wetSoak > 0)
        {
            const float w = wetMode == 1 ? round_ : Noise(xz * (wetMode == 2 ? .125 : .015625), groundSeed);
            float share = wet;
            if (wetSoak > 0)
            {
                const float a = frac(i.along - showerStart + 2);
                share = max(share, a < showerLength ? saturate(min(a, showerLength - a) / .015) * wetSoak : 0);
            }
            o.r = Ramp(w, share, wetMode == 1 ? .004 : .12);
        }
    }
    if (o.r + o.g > 0)
        o.rg *= Open(i.worldPos);
    return o;
}

// --- the sky ---
// (hal/rygar/clouds.h works out the same for the one that is before the sun: change both)
float2 CloudPlace(float3 dir) { return dir.xz / (max(dir.y, 0) + .12) * 1.1; }
// How thick the clouds are over a place: heaps with frayed edges. parts: how fine; wide: a pixel's size there (finer than that is left out)
float Heaps(float2 p, int parts, float wide)
{
    p += cloudAt;
    p += (float2(Soft(p * .9 + 31, 15), Soft(p * .9 + 77, 16)) - .5) * .9; // (bent, so that no grid shows)
    float n = 0, all = 0, much = .5, fine = 1;
    [loop] for (int k = 0; k < parts; k++)
    {
        const float fw = fine * wide;
        if (fw >= .5)
            break;
        const float a = Soft(p, 11 + k), keep = much * saturate(2 - 4 * fw);
        n += keep * (k < 2 ? a : 1 - abs(2 * a - 1) * 1.1); // (the big shapes round, the small ones puffs)
        all += keep, much *= .52, fine *= 2.1;
        p = float2(p.x * .8 + p.y * .6, p.y * .8 - p.x * .6) * 2.1 + 5.3;
    }
    return n / max(all, 1e-3);
}
// 0 open, 1 cloud; light: how much of the sun gets to what one sees of it; thin: powder / optical edge boost
float Clouds(float3 dir, bool lit_, out float light, out float thin)
{
    light = 1;
    thin = 0;
    if (clouds <= 0)
        return 0;
    const float2 p = CloudPlace(dir);
    const float cover = saturate(clouds * .5), wide = .0022 / (max(dir.y, 0) + .06), from = .66 - cover * .62, soft_ = .12 + .20 * cover;
    const float n = Heaps(p, quality > 0 ? 7 : 5, wide), thick = n - from;
    const float c = smoothstep(0, soft_, thick);
    const float out_ = lerp(cover * cover, c, smoothstep(0, .09, dir.y)); // (at the horizon they lie behind one another)
    [branch] if (lit_ && out_ > 0)
    {
        const float2 to = CloudPlace(normalize(sun + float3(0, .05, 0))) - p, step_ = to * (.16 / max(length(to), .4));
        const float before = max(Heaps(p + step_, 4, wide) - from, 0) + max(Heaps(p + step_ * 2.4, 3, wide) - from, 0) * .6;
        light = exp(-before * 3.2 - max(thick, 0) * 1.5);
        thin = saturate(1 - exp(-max(thick, 0) * 3.2)) * exp(-max(thick, 0) * 2.0);
    }
    return out_;
}
float3 Sky(float3 dir, float3 day, const int skyTime)
{
    const float up = saturate(dir.y);
    float light, thin;
    const float c = Clouds(dir, skyTime != 2 && night < 1, light, thin);
    float3 s = 0;
    if (skyTime != 2)
    {
        [branch] if (night < 1)
        {
            float3 d_ = day;
            if (own > 0) // painted as a night or an evening: by day a sky of our own
                d_ = lerp(d_, lerp(float3(.105, .135, .155), float3(.010, .032, .095), pow(up, .42)), own * (1 - night));
            // by day GT4's own sky behind clouds: Henyey-Greenstein forward scattering (silver lining), powder edges,
            // warm sunlit cloud faces against cool violet-slate undersides at dawn/dusk, and darker bases in storms
            const float shut_ = saturate(clouds - 1), storm_ = saturate(max(rainMost, snowMost) * 1.1);
            const float cosT = dot(dir, sun), g = .72, g2 = g * g;
            const float hg = (1 - g2) / (4 * 3.14159 * pow(max(1 + g2 - 2 * g * cosT, .04), 1.5));
            const float silver = saturate(hg * .35) * (1 - shut_ * .75) * (light + thin * .65);
            float3 shady = lerp(float3(.070, .082, .105), float3(.056, .061, .070), shut_) * lerp(1, .76, storm_);
            float3 bright = lerp(float3(.215, .212, .205), float3(.110, .116, .128), shut_) * lerp(1, .80, storm_);
            if (warm > .01)
            {
                // at sunrise/sunset, direct light catches cloud sides & undersides in warm amber/coral while shadows stay cool violet-blue
                shady = lerp(shady, shady * float3(.86, .76, 1.04), warm * .65);
                bright = lerp(bright, bright * float3(1.52, .82, .46) + float3(.075, .024, .006) * (1 - shut_ * .5), warm * .85);
            }
            const float3 cloud = lerp(shady, bright, saturate(light * lerp(.55, 1, cloudSun) + thin * .12 * cloudSun)) + lerp(float3(.10, .09, .07), float3(.20, .10, .035), warm) * silver;
            s = lerp(d_, cloud, c);
            s = lerp(s, s * float3(1.25, .72, .45) + float3(.20, .07, .02) * (1 - up) * (1 - up), warm * .8 * (1 - .6 * saturate(clouds * .5)) * (1 - c * .55));
        }
    }
    float3 n = 0;
    if (skyTime != 1)
    {
        [branch] if (night > 0)
        {
            // the night: next to black overhead, a little lighter at the horizon, stars and the moon between the clouds. (GT4 shows a picture
            // twice as bright and then some, screen = (2 v)^0.8: what is .01 here is a third of the way to white there)
            n = lerp(float3(.00105, .00125, .0018), float3(.00016, .00024, .0006), sqrt(up)) + moonOn * float3(.0002, .0003, .0006);
            if (stars > 0 && dir.y > 0)
            {
                const float3 a = abs(dir);
                const float m = max(a.x, max(a.y, a.z));
                const float2 q = (a.y == m ? dir.xz : a.x == m ? dir.yz : dir.xy) / m * 190;
                const float px = max(fwidth(q.x), .02);
                const uint face = (a.y == m ? 0 : a.x == m ? 1 : 2) * 2 + (dot(dir, 1) > 0);
                const int2 cell = int2(floor(q));
                const float r = Rand(cell.x, cell.y, 77 + face);
                [branch] if (r > .975)
                {
                    const float2 at = float2(Rand(cell.x, cell.y, 78), Rand(cell.x, cell.y, 79)) * .7 + .15;
                    n += stars * (1 - c) * saturate(dir.y * 6) * pow((r - .975) / .025, 4) * .35 * min(1, .008 / (px * px)) * saturate(1.3 - length(q - floor(q) - at) / max(.09, px));
                }
            }
            if (moonOn > 0)
            {
                const float m = dot(dir, moon);
                [branch] if (m > .5)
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
                    n += moonOn * (1 - c * .92) * (disc + pow(saturate(m), 900) * .018 + pow(saturate(m), 40) * .0012);
                }
            }
            if (c > 0)
            {
                const float light_ = Soft(CloudPlace(dir) * 1.3 + cloudAt, 21);
                n = lerp(n, (float3(.00065, .00070, .00085) + moonOn * float3(.0006, .0007, .0009)) * (.6 + .6 * light_), c * .9);
            }
            n = lerp(n * skyTint, day * lerp(1, .30, c * .6), saturate(own * 1.2 - .2)); // (its own night sky is the better one)
        }
    }
    return (skyTime == 1 ? s : skyTime == 2 ? n : lerp(s, n, night)) + flash * float3(.55, .60, .75) * (.4 + .6 * c);
}

// --- the sun's shadows ---
static const float SUN_WIDE = .0093; // the sun's own width: a shadow's edge grows softer by it
static const float2 AROUND[16] = { float2(.25, 0), float2(-.319, .292), float2(.049, -.557), float2(.402, .525), float2(-.739, -.13), float2(.7, -.444), float2(-.234, .87), float2(-.447, -.859),
    float2(.95, .32), float2(-.95, .5), float2(.4, -.98), float2(.35, 1.02), float2(-1.05, -.5), float2(1.12, -.2), float2(-.62, .98), float2(-.12, -1.16) };
float CastSide() { return quality > 0 ? 2048 : 1024; }
static const int SKY = 3, WIDE = 4; // the maps from above and of the whole course (castshadow.h)
float DepthOf(int k) { return k == WIDE ? 8000 : 1200; } // metres a map is deep
float3 CastAt(int k, float3 w) { const float4 q = float4(w, 1); return float3(dot(cast[k * 3], q), dot(cast[k * 3 + 1], q), dot(cast[k * 3 + 2], q)); }
// How much of a map's light gets to a place on a surface that looks to N; wide: how soft, texels (0: by what throws the shadow)
float CastOne(int k, float3 w, float3 N, float wide)
{
    const float2 texel = k == WIDE ? castWide : float2(castTexel[min(k, 3)], castTexelV[min(k, 3)]);
    const float CAST_DEPTH = DepthOf(k);
    const float side_ = CastSide();
    const float step_ = 1 / side_;
    float2 slopeZ = 0;
    float3 offset = N * (texel.x * 1.6);
    float bias = (.02 + texel.x * .5) / CAST_DEPTH;
    if (k != SKY)
    {
        // cast[k*3].xyz = u / (2*halfU) and texel.x = 2*halfU / side_ -> u = cast[k*3].xyz * (texel.x * side_) exactly
        const float nu = dot(N, cast[k * 3].xyz) * (texel.x * side_), nv = dot(N, cast[k * 3 + 1].xyz) * (texel.y * side_);
        const float nl = max(dot(N, sun), .15);
        const float texelN = abs(nu) * texel.x + abs(nv) * texel.y;
        offset = N * min(texelN * .65 + .015, k == WIDE ? 1.5 : .07);
        bias = (.025 + min(texel.x, texel.y) * .35) / CAST_DEPTH;
        slopeZ = clamp(float2(nu * texel.x, nv * texel.y) / (CAST_DEPTH * nl), -.0025, .0025);
    }
    const float3 q = CastAt(k, w + offset);
    const float z = q.z - bias;
    // Exact (min, max) shadow depth bounds early-out:
    // Sun cascades (k != SKY, wide <= 0): mip 0 is side/16 (16x16 texels/block -> 2x2 gather covers +-8 texels >= 7.5 max PCF).
    // SKY cascade (k == SKY): 32x32 mip covers +-32 texels at 2048 (+-16 at 1024).
    if (k != SKY && wide <= 0)
    {
        const float maxSlope = min(.004, 6.0 * (abs(slopeZ.x) * 1.12 + abs(slopeZ.y) * 1.16));
        const float4 lo4 = castBounds.GatherRed(nearest_, float3(q.xy, k));
        if (min(min(lo4.x, lo4.y), min(lo4.z, lo4.w)) >= z + maxSlope)
            return 1;
        const float4 hi4 = castBounds.GatherGreen(nearest_, float3(q.xy, k));
        if (max(max(hi4.x, hi4.y), max(hi4.z, hi4.w)) < z - maxSlope)
            return 0;
    }
    else if (k == SKY && wide * 1.16 + .5 <= side_ * (1.0 / 64.0))
    {
        const int mip = quality > 0 ? 2 : 1;
        const float2 fc = clamp(q.xy * 32.0 - .5, 0.0, 31.0);
        const int2 c0 = int2(floor(fc)), c1 = min(c0 + 1, 31);
        const float2 b00 = castBounds.Load(int4(c0, k, mip));
        const float2 b10 = castBounds.Load(int4(c1.x, c0.y, k, mip));
        const float2 b01 = castBounds.Load(int4(c0.x, c1.y, k, mip));
        const float2 b11 = castBounds.Load(int4(c1, k, mip));
        if (min(min(b00.x, b10.x), min(b01.x, b11.x)) >= z)
            return 1;
        if (max(max(b00.y, b10.y), max(b01.y, b11.y)) < z)
            return 0;
    }
    float2 wideUV = wide;
    if (wide <= 0)
    {
        // what is between it and the sun, and how far from here (center 2x2 plus four corners so thin casters never fall in a hole)
        const float2 search = clamp(.16 / max(texel, .01), 1.5, 4.0);
        float sum = 0, n = 0;
        {
            const float4 d = castMap.GatherRed(nearest_, float3(q.xy, k));
            const float4 near_ = d < z;
            sum += dot(max(z - d, 0), near_), n += dot(near_, 1);
        }
        [unroll] for (int i = 0; i < 4; i++)
        {
            const float2 off = float2(i & 1 ? search.x : -search.x, i & 2 ? search.y : -search.y);
            const float zi = z + clamp(dot(off, slopeZ), -.004, .004);
            const float4 d = castMap.GatherRed(nearest_, float3(q.xy + off * step_, k));
            const float4 near_ = d < zi;
            sum += dot(max(zi - d, 0), near_), n += dot(near_, 1);
        }
        if (n <= 0)
            return 1;
        const float penumbra = (sum / n) * CAST_DEPTH * SUN_WIDE * .75;
        wideUV = clamp(penumbra / max(texel, .01), .20, 6.0);
    }
    float lit = 0;
    [unroll] for (int i = 0; i < 16; i += 2)
    {
        const float2 off = AROUND[i] * wideUV;
        const float zi = z + clamp(dot(off, slopeZ), -.004, .004);
        lit += castMap.SampleCmpLevelZero(behind_, float3(q.xy + off * step_, k), zi);
    }
    [branch] if (lit <= 0 || lit >= 8) // (most places are wholly in or out of it)
        return lit / 8;
    [unroll] for (int j = 1; j < 16; j += 2)
    {
        const float2 off = AROUND[j] * wideUV;
        const float zi = z + clamp(dot(off, slopeZ), -.004, .004);
        lit += castMap.SampleCmpLevelZero(behind_, float3(q.xy + off * step_, k), zi);
    }
    return lit / 16;
}
float Sunny(float3 w, float3 N)
{
    [loop] for (int i = 0; i < 4; i++)
    {
        const int k = i < 3 ? i : WIDE;
        const float3 q = abs(CastAt(k, w) - .5);
        const float edge = saturate((.47 - max(q.x, q.y)) / .06);
        if (edge <= 0)
            continue;
        const float here = CastOne(k, w, N, 0);
        if (edge >= 1)
            return here;
        return lerp(i < 3 ? CastOne(i < 2 ? i + 1 : WIDE, w, N, 0) : 1, here, edge);
    }
    return 1;
}
// How much of the sky a place under a roof sees (RoofMap::open), 1 out in the open. A tunnel sees none but at its ends, a bridge's road much.
// And how near the lamps of a tunnel are there (RoofMap::lit)
float2 UnderRoof(float3 w, float3 N)
{
    if (!roofOpen)
        return float2(1, 0);
    const float2 size = float2(roofX, roofZ) * 16;
    const float2 q = w.xz + N.xz * 1.2 - roofAt - .5, a = floor(q), f = q - a; // (from a wall or a ceiling into the room before it)
    const uint2 c0 = uint2(clamp(a, 0, size - 1)), c1 = uint2(clamp(a + 1, 0, size - 1));
    if (((c0.x ^ c1.x) | (c0.y ^ c1.y)) < 16 && !RoofTile((c0.y >> 4) * roofX + (c0.x >> 4)))
        return float2(1, 0);
    const float y = w.y + N.y * .6 + .3;
    float2 sum = 0;
    float all = 0;
    [unroll] for (int k = 0; k < 4; k++)
    {
        const uint2 c = uint2((k & 1) ? c1.x : c0.x, (k >> 1) ? c1.y : c0.y);
        const uint t = RoofTile((c.y >> 4) * roofX + (c.x >> 4));
        uint v = 0, has = 255;
        if (t)
        {
            const uint i = (t * 16 + (c.y & 15)) * 16 + (c.x & 15);
            v = RoofTop(i);
            if (v > 1 && roofLow + v * .05 > y)
                has = RoofTop(roofOpen + i);
        }
        const float part = (k & 1 ? f.x : 1 - f.x) * (k >> 1 ? f.y : 1 - f.y) * (v == 1 ? .001 : 1); // (1: the wall itself)
        sum += part * float2(has & 255, has >> 8) / 255.0, all += part;
    }
    return sum / all;
}
float SkySeen(float3 w, float3 N, float wide) // how open it is above, that many metres round
{
    const float3 q = abs(CastAt(3, w) - .5);
    const float edge = saturate((.47 - max(q.x, q.y)) / .06);
    return edge > 0 ? lerp(1, CastOne(3, w + float3(0, .4, 0), N, wide / castTexel.w), edge) : 1;
}

// How much of what is around the camera lies in the shade: the eye gets used to it (GT4's streets between high houses are painted that
// way). All the shadows in the picture go by it, so it must not jump: a pixel keeps it from picture to picture (eyes), and ShadePS adds a
// little of what is there now, by how far the camera has come (Shade in envlight.cpp)
float4 ShadePS() : SV_Target
{
    float dark_ = 0;
    [loop] for (int i = 0; i < 256; i++)
    {
        const float a = i * 2.39996, r = 48 * sqrt((i + .5) / 256);
        const float3 q = CastAt(1, shadeAt + float3(cos(a) * r, 1.5, sin(a) * r));
        dark_ += 1 - castMap.SampleCmpLevelZero(behind_, float3(q.xy, 1), q.z - .001);
    }
    return float4(smoothstep(.55, 1, dark_ / 256), 0, 0, shadeNew);
}
static float shut = 0;
static float3 vAmbientLit = 1;
static float2 vRayScale = 0, vRayBias = 0;
static float3 vFallLight = 0;
struct EnvOut
{
    float4 pos : SV_Position;
    nointerpolation float shut : TEXCOORD0;
    nointerpolation float3 ambientLit : TEXCOORD1;
    nointerpolation float4 raySB : TEXCOORD2;
    nointerpolation float3 fallLight : TEXCOORD3;
};
EnvOut EnvVS(uint id : SV_VertexID)
{
    EnvOut o;
    const float2 uv = float2((id << 1) & 2, id & 2);
    o.pos = float4(uv * float2(2, -2) + float2(-1, 1), 0, 1);
    o.shut = castOn > 0 ? eyes.Load(int3(0, 0, 0)) * sunOn : 0;
    o.ambientLit = pow(ambient, 1 - own * night);
    o.raySB = float4(2.0 / (area.z * fx), -2.0 / (area.w * fy), (-2.0 * area.x / area.z - 1.0 - ox) / fx, (2.0 * area.y / area.w + 1.0 - oy) / fy);
    o.fallLight = lerp(fogColour * 1.2 + .06 * (1 - night), float3(.0025, .0027, .0032), night) * 1.1;
    return o;
}

// 1/4-res tile summary: min sky hill score over 4x4 (scissored on CPU to the horizon band)
float Tile4PS(float4 sv : SV_Position) : SV_Target
{
    const int2 base = int2(sv.xy) * 4;
    float minHill = 1.0;
    [unroll] for (int dy = 0; dy < 4; dy++)
        [unroll] for (int dx = 0; dx < 4; dx++)
        {
            const float4 s = skyWas.Load(int3(base + int2(dx, dy), 0));
            const float score = s.a > 0 ? 1.0 : saturate(max(s.r, max(s.g, s.b)) + 1.1 * max(s.b - s.r, 0));
            minHill = min(minHill, score);
        }
    return minHill;
}
// 1/16-res tile summary: dilated min sky hill score (covering Hills() +-2*s1, -5*s1 for s1 <= 3)
float Tile16PS(float4 sv : SV_Position) : SV_Target
{
    const int2 t = int2(sv.xy), b = t * 4;
    uint t4w, t4h;
    tile4.GetDimensions(t4w, t4h);
    // Any tap outside [0, t4w) x [0, t4h) may read out-of-bounds skyWas (0,0,0,0) -> score 0
    if (b.x < 2 || b.y < 4 || b.x + 5 >= int(t4w) || b.y + 3 >= int(t4h))
        return 0.0;
    float minHill = 1.0;
    for (int dy = -4; dy <= 3; dy++)
        for (int dx = -2; dx <= 5; dx++)
            minHill = min(minHill, tile4.Load(int3(b + int2(dx, dy), 0)));
    return minHill;
}

// --- light ---
// Which way the surface there faces for a lamp's light. N: the flat triangle's, from the depths. A car is made of few and large ones, and
// was seen to be; its meshes know how round it is
float3 Round(int2 tc, float3 N, uint2 at)
{
    [branch] if (normals <= 0 || !(tile[(min(at.y, TILES.y - 1) * TILES.x + min(at.x, TILES.x - 1)) * 2 + 1] >> 24))
        return N;
    const float4 s = carFaces.Load(int3(tc, 0));
    const float3 n = normalize((s.rgb * 2 - 1) * float3(fx < 0 ? -1 : 1, fy < 0 ? -1 : 1, 1) + 1e-6); // (a mirror's picture is the other way round)
    return s.a < .5 ? N : normalize(lerp(N, n, smoothstep(0, .3, dot(N, n)))); // (what looks quite another way is not that surface's)
}
// A car's beam: flat, brightest just below its axis, with a weak wide light around that
float Beam(float3 l, const Light s)
{
    const float z = dot(l, s.dir);
    if (z < .05)
        return 0;
    const float x = dot(l, cross(s.up, s.dir)) / z, y = dot(l, s.up) / z;
    const float low = (y + .045) / (y > -.045 ? .045 : .10);
    return exp(-x * x / .035) * exp(-low * low) + .16 * exp(-x * x / .42) * exp(-y * y / (y > 0 ? .004 : .05));
}
// How much of a lamp's light a car keeps from P: l the way to the lamp, that far away. A car is a box; how far the way goes through it
// makes the edge soft, and what lies on the car itself is not in its own shadow
float Past(float3 P, float3 l, float away, uint box)
{
    const float3 q = P - light[box].pos, ahead = light[box].dir, above = light[box].up, side = cross(above, ahead);
    const float3 from = float3(dot(q, side), dot(q, above), dot(q, ahead)), way = float3(dot(l, side), dot(l, above), dot(l, ahead));
    const float3 per = 1 / (abs(way) < 1e-5 ? 1e-5 : way), a = (float3(-.82, -.47, -2.0) - from) * per, b = (float3(.82, .60, 2.0) - from) * per;
    const float3 in_ = min(a, b), out_ = max(a, b);
    const float through = min(min(out_.x, min(out_.y, out_.z)), away) - max(max(in_.x, max(in_.y, in_.z)), 0);
    return 1 - smoothstep(.12, .85, through);
}
// A tile's lights in `tile`: (offset, nBoxes, nLit, nSeen), stored contiguously as [boxes][lit][seen].
uint4 TileHeader(uint2 at)
{
    const uint idx = (min(at.y, TILES.y - 1) * TILES.x + min(at.x, TILES.x - 1)) * 2;
    const uint off = tile[idx], counts = tile[idx + 1];
    return uint4(off, counts & 255, (counts >> 8) & 255, (counts >> 16) & 255);
}
// sum: the lamps' light; shine: what a wet road mirrors of them; glow: the lamps themselves in the damp air
void Lamps(float3 P, float3 N, float3 V, float gloss, uint2 at, float dist, bool isSurface, out float3 sum, out float3 shine, out float3 glow)
{
    float3 spec = 0, masts = 0, beams = 0;
    sum = shine = glow = 0;
    const uint4 hdr = TileHeader(at);
    const uint tBox = hdr.x, nBox = hdr.y, tLit = tBox + nBox, nLit = hdr.z, tSeen = tLit + nLit, nSeen = hdr.w;
    const float haze = 1 + 7 * saturate(fog * 60) + 3 * saturate(rain + snow);
    // a bridge over this place keeps the light of the masts that are higher than it
    float under = castOn > 0 ? -1 : 0, roof = 0; // (-1: not looked for yet)
    [branch] if (isSurface && nLit > 0)
    {
        [loop] for (uint k = 0; k < nLit; k++)
        {
            const uint which = tile[tLit + k];
            const float3 place = light[which].pos, to = place - P;
            const float d2 = dot(to, to), reach = light[which].reach, reach2 = reach * reach;
            bool on = false;
            [branch] if (d2 < reach2)
            {
                const float kind = light[which].kind;
#ifdef DRY
                on = kind < .5 || (kind < 1.5 && dot(to, light[which].dir) < 0);
#else
                on = kind < .5 || ((kind < 1.5 || gloss > 0) && dot(to, light[which].dir) < 0); // (a car's shine only ahead; tail lights only on glossy surfaces)
#endif
            }
            [branch] if (on)
            {
                const Light s = light[which];
                const float away = sqrt(d2);
                const float3 l = to / max(away, 1e-3);
                const float ahead = dot(-l, s.dir);
#ifndef DRY
                float3 h = 0;
                float streak = 0;
                [branch] if (gloss > 0)
                {
                    h = normalize(l + V);
                    streak = pow(saturate(dot(N, h)), s.kind < .5 ? 320 : 90) * gloss; // (the long one a wet road makes of a lamp)
                }
                [branch] if (s.kind > 1.5)
                    spec += s.colour * saturate(ahead * 2) * streak * 2.2 / (1 + d2 * .02);
                else
#endif
                {
                    float a = 1 - d2 / reach2;
                    a *= a;
                    float shape;
                    if (s.kind > .5)
                        a *= 1 / (1 + d2 / 500), shape = Beam(-l, s);
                    else
                        a *= 1.5 / (1 + 14 * d2 / reach2), shape = s.cosOuter <= -1 ? 1 : smoothstep(s.cosOuter, s.cosInner, ahead);
                    const float nl = saturate(dot(N, l));
                    [branch] if (a * shape > .002)
                    {
                        // the cars that stand in the way of a beam; and round a car, those between it and a lamp of the track
                        if (s.kind > .5)
                        {
                            [loop] for (uint v = uint(s.cosInner); v > 0; v >>= 8)
                                a *= Past(P, l, away, (v & 255) - 1);
                        }
                        else
                        {
                            [branch] if (under < 0)
                            {
                                const float3 PW = World(P), q = CastAt(3, PW);
                                under = 1 - SkySeen(PW, float3(0, 1, 0), 3);
                                roof = PW.y + (castMap.SampleLevel(nearest_, float3(q.xy, 3), 0) - q.z) / cast[11].y;
                            }
                            if (under > 0 && dot(toWorld[1], float4(place, 1)) > roof)
                                a *= 1 - under;
                            [loop] for (uint c = 0; c < nBox; c++)
                                a *= Past(P, l, away, tile[tBox + c]);
                        }
                    }
                    if (s.kind > .5)
                        beams += s.colour * (a * shape * smoothstep(-.02, .03, dot(N, l)) * (BACK + (1 - BACK) * nl));
                    else
                        sum += s.colour * (a * shape * (.15 + .85 * nl));
#ifndef DRY
                    if (s.kind > .5)
                        spec += s.colour * a * (.15 * saturate(ahead * 4) + .85 * shape) * streak * .5;
                    else if (streak > 0) // (water mirrors what is seen in it at a flat angle, far ahead, and little of what stands above the road just before the car)
                        masts += s.colour * a * streak * saturate(.1 + 2.5 * pow(1 - saturate(dot(V, h)), 5));
#endif
                }
            }
        }
        // (no brighter than a sunny day: one car's beams close by just reach it, a whole grid's together aren't more)
        const float full = dot(sum, float3(.3, .59, .11)), eased = full / (1 + .3 * full);
        sum *= (eased > 1 ? 1 + (eased - 1) / (1 + 2 * (eased - 1)) : eased) / max(full, 1e-6);
        // (eyes used to the night see what a beam falls on brighter than that: up to MOST times, and a whole grid's no more)
        static const float MOST = 3.2;
        sum += beams / (1 + dot(beams, float3(.3, .59, .11)) / MOST);
#ifndef DRY
        // (a mast's many lamps mirrored in a wet road, one over the other: a streak, not a white sheet; paler the lighter the day is)
        masts *= lerp(.35, 1, night * night) * (.3 + .7 * pow(1 - saturate(dot(N, V)), 5)) / (1 + 5 * dot(masts, float3(.3, .59, .11))); // (and less of it at one's feet)
        shine = masts + spec / (1 + 2.8 * dot(spec, float3(.3, .59, .11)));
#endif
    }
    [branch] if (nSeen > 0)
    {
        [loop] for (uint k = 0; k < nSeen; k++)
        {
            const uint which = tile[tSeen + k];
            const float3 place = light[which].pos;
            // the lamp itself, seen from here through the damp air
            const float along = dot(place, -V);
            const float r2 = max(dot(place, place) - along * along, 0);
            bool there = false;
            [branch] if (along > .3 && along < dist + .6 && r2 < GLOW * GLOW)
                there = held.Load(int3(which, 0, 0)) > .5;
            [branch] if (there)
            {
                const Light s = light[which];
                const float size = s.kind > .5 ? .05 : .16;
                const float facing = s.kind > 1.5 ? saturate(dot(V, s.dir) * 1.5) : s.kind > .5 ? pow(saturate(dot(V, s.dir)), 6) : 1;
                // (how far away it seems: through a long lens it is no bigger than the lens shows it)
                const float seems = along / max(1, abs(fx) / 1.75);
                const float near = saturate(1 - seems / 420), edge = saturate(1.2 - r2 / (GLOW * GLOW) * 1.2);
                // (what shines of a car nearby is its lamp's own shape: gs.cpp, LampsAgain; of the track: GlassPS. From afar that is no more than a dot)
                const float dot_ = s.kind > .5 ? lerp(.07, .55, smoothstep(12, 60, seems)) : s.up.z > .5 ? lerp(.1, .55, smoothstep(20, 90, seems)) : .55;
                // (BEAM, kBeam in envlight.cpp: how strong a beam is goes on the road, not in one's eyes)
                glow += s.colour * ((s.kind > .5 && s.kind < 1.5 ? 1 / BEAM : 1) * facing * near * edge * (dot_ * exp(-r2 / (size * size + seems * seems * 1.6e-6)) + haze * .0016 / (.02 + r2 * 1.5 + seems * seems * 1e-5)));
            }
        }
    }
}
// The lamps and the mist for this pixel from the four of AirPS around it, as far as they show the same surface (P, N; far: the sky).
// False: none does
static float above = 0; // DRY: SkySeen, 3.5 m wide (there is no rain for that place in AirPS's)
static bool carNear = false; // it is a car's (AirPS looks for that at night only: a depth below 0)
bool Around(int2 tc, float3 P, float3 N, bool far, float2 rayScale, float2 rayBias, out float3 sum, out float3 shine, out float3 glow, out float2 veil)
{
    above = 0, carNear = false;
    const int2 first = tc >> 1, odd = tc & 1, last = (int2(area.xy + area.zw) - 1) >> 1;
    float n = 0;
    sum = shine = glow = 0, veil = float2(0, 1);
    if (bare > 0)
        return true;
    veil = 0;
    [unroll] for (int k = 0; k < 4; k++)
    {
        const int2 o = int2(k & 1, k >> 1);
        if (any(o > odd)) // (every fourth pixel has its own)
            continue;
        const int2 c = min(first + o, last);
        const float4 way = nearGlow.Load(int3(c, 0)), g = float4(way.rgb, abs(way.a));
        // (far hills are as good as sky: no lamp's light gets there)
        const float3 cRay = float3((float2(c * 2) + .5) * rayScale + rayBias, 1.0);
        const bool same = far || P.z > 1500 ? g.w > 1500 : g.w < 5e4 && abs(dot(N, cRay * g.w - P)) < .03 + P.z * .003;
        if (!same)
            continue;
#ifdef DRY
        const float4 a = far ? 0 : nearLit.Load(int3(c, 0));
#else
        const float4 a = nearLit.Load(int3(c, 0));
#endif
        float4 b = float4(0, 0, 0, 1);
#ifdef DRY
        [branch] if (fog > 0) // (all there is to know from it then)
#endif
            b = nearShine.Load(int3(c, 0));
        carNear = carNear || way.a < 0;
        n++, sum += a.rgb, shine += b.rgb, glow += g.rgb, veil += float2(a.a, b.a);
#ifdef DRY
        above += a.a;
#endif
    }
    const float per = 1 / max(n, 1);
    sum *= per, shine *= per, glow *= per, veil *= per;
#ifdef DRY
    above *= per, veil.x = 0, shine = 0;
#endif
    return n > 0;
}

// --- rain and snow: each drop has its own place in the world and falls through it; what the camera does only changes how it is seen.
// They fill boxes around the camera, one in the other (the two great ones have few and long ones: rain seen from afar), and one that leaves its box comes in again at the other side. In dropAt
// is where the camera is among them: its place less how far they have all fallen, so that a drop's own place there never changes ---
struct DropOut { float4 pos : SV_Position; float2 at : TEXCOORD0; nointerpolation float4 how : TEXCOORD1; };
DropOut DropVS(uint corner : SV_VertexID, uint id : SV_InstanceID)
{
    const bool flakes = Rand((int)id, 6, 36) < snowShare;
    const float3 fall_ = flakes ? fallFlake : fall, dropAt_ = flakes ? flakeAt : dropAt;
    const float fallSpeed_ = flakes ? flakeSpeed : fallSpeed;
    const uint part = id % 96;
    const float box = part < 2 ? 8 : part < 12 ? 16 : part < 32 ? 32 : part < 56 ? 128 : 384; // metres; the nearest has the most of them
    const float great = part < 32 ? 1 : part < 56 ? 3 : 7;
    const float3 room = float3(box, part < 32 ? box : part < 56 ? 48 : 96, box);
    const float3 place = float3(Rand((int)id, 1, 31), Rand((int)id, 2, 32), Rand((int)id, 3, 33));
    const float size = Rand((int)id, 4, 34);
    float3 rel = (frac(place - dropAt_ / room + .5) - .5) * room + float3(0, great > 1 ? room.y * .3 : 0, 0); // from the camera, along the world's axes
    if (flakes)
        rel.xz += float2(sin(clock * (1.2 + size * .9) + float(id) * 1.7), cos(clock * (1.0 + size * .7) + float(id) * 2.3)) * (.22 * (1 + size * .5) * (great > 1 ? 1.5 : 1));
    const float away = length(rel);
    DropOut o;
    o.pos = float4(0, 0, -1, 1), o.at = 0, o.how = 0;
    const float seen = smoothstep(great > 1 ? box * .09 : .5, great > 1 ? box * .16 : 1.1, away) * smoothstep(box * .5, box * .4, away);
    if (seen <= 0)
        return o;
    // it rains or snows there, or it doesn't
    const float amount = PrecipAt(float2(toWorld[0].w, toWorld[2].w) + rel.xz), most = nearMost;
    if (Rand((int)id, 5, 35) * (.12 + .85 * most) >= (.12 * saturate(amount * 40) + .85 * amount) * (great > 1 ? 3 : 1))
        return o;
    // a streak along its own fall: the camera's movement has no part in it
    const float3 c = ViewDir(rel);
    const float along = flakes ? max(fallSpeed_ * .006, .007 + .009 * size) * 1.8 : clamp(fallSpeed_ * .016, .16, 1.4) * .5;
    const float longer = flakes ? 1 : great * (great > 1 ? 1.6 : 1);
    float3 a = c - fall_ * (along * longer), b = c + fall_ * (along * longer);
    if (max(a.z, b.z) < .2)
        return o;
    // cull sheltered drops once per quad in VS instead of per pixel in DropPS
    if (roofX && ShutAir(World(c)))
        return o;
    if (a.z < .2)
        a = lerp(a, b, (.2 - a.z) / (b.z - a.z));
    if (b.z < .2)
        b = lerp(b, a, (.2 - b.z) / (a.z - b.z));
    const bool end = (corner & 1) == 0, right = corner > 1; // (a strip of two triangles)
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
    return o;
}
float2 DropPS(DropOut i) : SV_Target
{
    const float d = dep.Load(int3(i.pos.xy, 0));
    if (d > 0 && WOf(d) < i.pos.w)
        discard;
    const float much = i.how.x * (i.how.y > 0 ? exp(-dot(i.at, i.at) * 4.5) : saturate(1.4 - abs(i.at.x) * 1.4) * saturate(1 - abs(i.at.y)));
    return i.how.z > 0 ? float2(0, much) : float2(much, 0);
}

// On a car itself, not on the road round it
bool OfCar(float3 P, uint2 at)
{
    const uint4 hdr = TileHeader(at);
    const uint t = hdr.x, n = hdr.y;
    [loop] for (uint k = 0; k < n; k++)
    {
        const uint box = tile[t + k];
        const float3 q = P - light[box].pos;
        const float high = dot(q, light[box].up);
        if (abs(dot(q, light[box].dir)) < 2.7 && high > -.5 && high < 1.5 && abs(dot(q, cross(light[box].up, light[box].dir))) < 1.1)
            return true;
    }
    return false;
}
bool OnCar(float3 P, uint2 at)
{
    const uint4 hdr = TileHeader(at);
    const uint t = hdr.x, n = hdr.y;
    [loop] for (uint k = 0; k < n; k++)
    {
        const Light s = light[tile[t + k]];
        const float3 q = P - s.pos;
        if (abs(dot(q, s.dir)) < 2.9 && abs(dot(q, s.up)) < 1.9 && abs(dot(q, cross(s.up, s.dir))) < 1.35)
            return true;
    }
    return false;
}

// A way through a car: what the road under it mirrors is its floor, which the picture doesn't show
bool ThroughCar(float3 P, float3 R, uint2 at)
{
    const uint4 hdr = TileHeader(at);
    const uint t = hdr.x, n = hdr.y;
    [loop] for (uint k = 0; k < n; k++)
    {
        const Light s = light[tile[t + k]];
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

// The glass of a lamp beside the track: white in its middle, its light's colour towards its edge. What stands before it hides it
struct GlassOut { float4 pos : SV_Position; float3 view : TEXCOORD0; float2 at : TEXCOORD1; nointerpolation float4 colour : TEXCOORD2; nointerpolation uint what : TEXCOORD3; };
GlassOut GlassVS(uint id : SV_VertexID)
{
    const Glass g = glass[id];
    GlassOut o;
    o.view = float3(g.x, g.y, g.z);
    o.pos = float4(fx * g.x + ox * g.z, fy * g.y + oy * g.z, .5 * g.z, g.z);
    const float3 c = Lin(float3((g.colour >> 16) & 255, (g.colour >> 8) & 255, g.colour & 255) / 255);
    o.at = float2(g.u, g.v), o.colour = float4(c / max(max(c.r, max(c.g, c.b)), 1e-3), g.there), o.what = g.what;
    return o;
}
float4 GlassPS(GlassOut i, bool front : SV_IsFrontFace) : SV_Target
{
    if ((i.what & 2) && !front)
        discard;
    const float r = (i.what & 1) ? max(abs(i.at.x), abs(i.at.y)) : length(i.at), soft = max(fwidth(r), .02);
    const float3 plane = normalize(cross(ddx(i.view), ddy(i.view)));
    const float d = DepthAt(int2(i.pos.xy));
    if (d > 0 && WOf(d) < i.view.z && abs(dot(plane, i.view) * (WOf(d) / i.view.z - 1)) > .12 + i.view.z * .003)
        discard;
    const float there = saturate((1 - r) / soft) * i.colour.a;
    const float3 c = lerp(i.colour.rgb * lerp(.7, 1, smoothstep(1, .75, r)), 1, smoothstep(.85, .15, r));
    return float4(Out(c) * there, there);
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
float Hills(int2 tc, float height, float4 before)
{
    if (height > .32 || own > .6)
        return 0;
    const int s1 = max(int(area.w / 448), 1);
    // Exact skip: if every pixel in the reachable 9-tap neighbourhood has score >= 0.55 (> 0.54, since sky <= 1),
    // every hill tap is guaranteed 0 and Hills() == 0 without any skyWas.Load.
    [branch] if (s1 <= 3 && all(area.xy == 0) && tile16.Load(int3(tc >> 4, 0)) >= .55)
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
    [unroll] for (int j = 0; j < 9; j++)
    {
        const int2 o = j == 0 ? 0 : int2((j % 3 - 1) * 2, j < 3 ? 0 : j < 6 ? -2 : -5) * s1;
        const float4 s = j == 0 ? before : skyWas.Load(int3(tc + o, 0));
        const float hill = s.a > 0 ? 0 : 1 - smoothstep(.42, .54, (max(s.r, max(s.g, s.b)) + 1.1 * max(s.b - s.r, 0)) / sky); // (blue is sky)
        if (j == 0)
            self = hill;
        round_ += hill / 9;
    }
    return max(self * smoothstep(.1, .3, round_), smoothstep(.3, .5, round_));
}

// Domain-warped, rotated multi-octave noise for puddles (no axis-aligned grid artifacts at grazing angles)
float PuddleNoise(float2 p)
{
    float2 q = p * .16;
    q += (float2(Soft(q * .7 + 19, 5), Soft(q * .7 + 53, 6)) - .5) * .85;
    float n = Soft(q, 5) * .55;
    q = float2(q.x * .8 + q.y * .6, q.y * .8 - q.x * .6) * 2.15 + 3.7;
    n += Soft(q, 6) * .30;
    q = float2(q.x * .8 + q.y * .6, q.y * .8 - q.x * .6) * 2.25 + 7.1;
    n += Soft(q, 7) * .15;
    return n;
}
// Procedural expanding concentric raindrop ripples (normal perturbation in world XZ)
float2 RainRippleLayer(float2 p, float t, uint seed)
{
    const float2 cell = floor(p), f = p - cell;
    const float4 r = rough.Load(int3((int2(cell) + int2(seed * 73, seed * 151)) & 255, 0));
    const float2 center = .2 + .6 * r.xy;
    const float age = frac(t + r.z);
    const float2 d = f - center;
    const float d2 = dot(d, d);
    if (d2 >= .25)
        return 0;
    const float dist_ = sqrt(d2);
    const float radius = age * .48;
    const float ring = dist_ - radius;
    if (abs(ring) >= .30)
        return 0;
    const float env = exp(-ring * ring * 180) * (1 - age) * (1 - age) * smoothstep(0, .06, age) * smoothstep(.5, .36, dist_);
    const float wave = cos(ring * 38) * env;
    return d * (wave / max(dist_, .02));
}
float2 RainRipples(float2 p, float t, float intensity)
{
    const float rate = t * (1.2 + intensity * .9);
    float2 n = RainRippleLayer(p * 1.85, rate, 41) + RainRippleLayer(p * 2.55 + float2(7.3, 4.1), rate * 1.17 + .37, 43);
    if (intensity > .35)
        n += RainRippleLayer(p * 3.4 + float2(13.7, 9.2), rate * 1.31 + .63, 47) * saturate((intensity - .35) * 1.6);
    return n;
}

// The sun's shine on a dry road, by the way one looks: GT4's own is a glow round the bearing of its sun, as wide as this and hardly less
// far away or near. (Nothing here may end by how far away the road is or how high in the picture: such an end goes along with the camera,
// and what lies past it looks like a shadow that is taken away ahead of the car. Only the road shines: its mask sees to the sky)
float Shine(float3 dir)
{
    const float2 a = dir.xz, b = sun.xz;
    const float off = acos(clamp(dot(a, b) / max(length(a) * length(b), 1e-4), -1, 1));
    return exp(-off * off * 1.85) * smoothstep(1.6, 1.1, off) * lerp(1, .7, saturate((-dir.y - .25) * 3));
}

float3 WetMirror(int2 tc, float3 P, float3 dirV, float3 V, float3 wetN, float dist, float within, uint2 at, const int skyTime)
{
    const float3 R = reflect(dirV, wetN);
    bool ssrHit = false;
    float3 ssrCol = 0;
    float ssrWeight = 0;
    if (quality > 0)
    {
        const uint steps = quality > 1 ? 32 : 18;
        const float grow = quality > 1 ? 1.18 : 1.32;
        // Interleaved Gradient Noise jitter breaks up discrete raymarch rings without temporal flicker
        const float jitter = frac(52.9829189 * frac(dot(float2(tc), float2(.06711056, .00583715))));
        const float3 origin = P + wetN * .04;
        float s = (.35 + dist * .015) * lerp(.80, 1.0, jitter), was_ = 0;
        [loop] for (uint k = 0; k < steps; k++)
        {
            const float3 q = origin + R * s;
            if (q.z < .1)
                break;
            const float invZ = rcp(q.z);
            const float2 p = float2((fx * q.x * invZ + ox + 1) * .5, (1 - (fy * q.y * invZ + oy)) * .5) * area.zw + area.xy;
            if (p.y < area.y || p.y >= area.y + area.w)
                break;
            const float2 pc = float2(clamp(p.x, area.x, area.x + area.z - 1), p.y);
            const float dq = dep.Load(int3(pc, 0));
            if (dq > 0 && dq > depthK * invZ + depthBase)
            {
                // Binary refinement inside [was_, s] eliminates horizontal stepping bands on walls, hills and bridges
                float lo = was_, hi = s;
                float2 bestP = pc;
                float bestD = dq, bestQz = q.z;
                [unroll] for (uint b = 0; b < 4; b++)
                {
                    const float mid = (lo + hi) * .5;
                    const float3 qm = origin + R * mid;
                    const float invMz = rcp(qm.z);
                    const float2 pm = float2((fx * qm.x * invMz + ox + 1) * .5, (1 - (fy * qm.y * invMz + oy)) * .5) * area.zw + area.xy;
                    if (pm.y >= area.y && pm.y < area.y + area.w)
                    {
                        const float2 pmc = float2(clamp(pm.x, area.x, area.x + area.z - 1), pm.y);
                        const float dm = dep.Load(int3(pmc, 0));
                        if (dm > 0 && dm > depthK * invMz + depthBase)
                            hi = mid, bestP = pmc, bestD = dm, bestQz = qm.z;
                        else
                            lo = mid;
                    }
                    else
                        lo = mid;
                }
                const float bestErr = bestQz - WOf(bestD);
                const float span = max(s - was_, .35);
                const float thick = 1 - smoothstep(span * 1.2, span * 3.0, bestErr);
                if (thick > .01)
                {
                    const float3 sc = Lin(scene.Load(int3(bestP, 0)).rgb);
                    const float3 m = sc * lerp(ambient, 1, within);
                    const float edgeY = saturate(min(bestP.y - area.y, area.y + area.w - bestP.y) / (area.w * .06));
                    const float edgeX = 1 - smoothstep(area.z * .04, area.z * .22, max(area.x - p.x, p.x - (area.x + area.z - 1)));
                    const float3 ml = (bare > 0 ? 0 : nearLit.Load(int3(bestP / 2, 0)).rgb) * sc * albedo;
                    ssrHit = true, ssrCol = m + ml, ssrWeight = edgeY * edgeX * thick;
                    break;
                }
            }
            was_ = s;
            s *= grow;
        }
    }
    if (ssrHit && ssrWeight >= 1)
        return ssrCol;
    float3 mirror;
    if (ThroughCar(P, R, at))
        mirror = lerp(ambient, 1, within) * .012;
    else
    {
        const float3 RW = WorldDir(R);
        mirror = Sky(normalize(float3(RW.x, max(RW.y, 0) + .02, RW.z)), skyDay, skyTime) * lerp(1, .35, smoothstep(.02, -.18, RW.y)); // (below the horizon: some land)
    }
    return ssrHit ? lerp(mirror, ssrCol, ssrWeight) : mirror;
}

struct Air { float4 lit : SV_Target0, shine : SV_Target1, glow : SV_Target2; };
// The pixel tc; mode:
//   0: full (EnvPS / EnvNightPS / EnvRest / High / debug)
//   1: opaque dry world only (d >= FAR, wetness == 0 in wet weather; no Sky/Hills/ClearSky/Veil/Lamps/SSR/Ripples)
//   2: wet road only (d >= FAR, wetness > 0; no Hills/ClearSky/Veil/Lamps)
//   3: sky and flat distant scenery only (d < FAR; no Shadows/Roofs/Wet/SSR/Lamps/Veil)
// dark: the sun is down, so shadow/sun math is omitted at compile time.
// skyTime: 0 = twilight/any, 1 = day only (night <= 0), 2 = night only (night >= 1)
float4 Env(const int mode, const bool most, const bool dark, const int skyTime, int2 tc)
{
    const float sun_ = dark ? 0 : sunOn;
    const float2 px = float2(tc) + .5;
    float d = dep.Load(int3(tc, 0));
    if (mode == 1 || mode == 2)
    {
        if (d < FAR)
            discard;
    }
    else if (mode == 3)
    {
        if (d >= FAR)
            discard;
    }
    float4 on = 0;
    float2 md = 0;
    float rains = 0 /* there */, wetness = 0, level = 0, pool = 0, gloss = 0, deep_ = 0 /* the film, since way 5 */, dark_ = 0 /* the water's own shade, 0..1 */, slush = 0;
#ifndef DRY
    // In wet weather, discard mode 1 (wet pixels) and mode 2 (dry pixels) BEFORE 4x DepthAt normal computation, scene.Load and Around().
    if (mode == 1 || mode == 2)
    {
        md = maskDep.Load(int3(tc, 0));
        on = WOf(d) > WOf(md.x) * .996 ? mask.Load(int3(tc, 0)) : 0;
        wetness = on.r * (1 - on.g);
        dark_ = wetness;
        if (way4 > 1.5)
        {
            const float film_ = deep_ = Unpacked(on.r), bare_ = 1 - on.g;
            pool = saturate((on.b * 255 - 128) / 127) * bare_; // (a half is 128 of 255: none must stay none)
            wetness = max(smoothstep(.05, 1.0, film_) * bare_, pool);
            dark_ = max((1 - exp(-film_ * 9)) * bare_, pool);
            slush = 1 - exp(-film_ * 6);
        }
        if (mode == 1 && wetness > 0)
            discard;
        if (mode == 2 && wetness <= 0)
            discard;
    }
#endif
    float4 was = (mode == 1 || mode == 2) ? 0 : scene.Load(int3(tc, 0));
    const float2 rayScale = vRayScale, rayBias = vRayBias;
    const float3 ray = float3(px * rayScale + rayBias, 1.0); // (at the distance 1)
    const float3 dirV = normalize(ray), dirW = WorldDir(dirV);
    // What of this pixel is scenery (part), and its own colour (raw). GT4 draws leaves, wires and whole rows of far trees over the sky
    // without a depth, or half through: skyWas, the picture when it was sky alone, tells them
    float part = (mode == 1 || mode == 2) ? 1.0 : (d > 0 ? 1 : 0);
    float3 raw = was.rgb, sky_ = was.rgb;
    bool flat_ = false, painted = (mode == 1 || mode == 2) ? false : (d > 0 && d < FAR); // no shape to read from the depths; the sky's own
    if (mode != 1 && mode != 2 && skyKept > 0)
    {
        const float4 before = skyWas.Load(int3(tc, 0));
        const float3 off = was.rgb - before.rgb;
        const float differs = max(abs(off.r), max(abs(off.g), abs(off.b)));
        const float hills = d <= 0 && dirW.y >= -.01 ? Hills(tc, dirW.y, before) : 0;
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
        else if (mode == 3 && painted)
            discard; // rare non-flat object at d < FAR: leave for EnvRest
        if (part > 0 && part < .97 && hills < part)
            raw = saturate((was.rgb - sky_ * (1 - part)) / part);
    }
    else if (mode == 3 && d > 0)
        discard; // skyKept <= 0 with non-zero d < FAR: leave for EnvRest
    if (mode == 3 && part > 0)
    {
        // Semi-transparent foliage needing Veil(dirW, 1e5) or snowy flat scenery: leave for EnvRest so SkyPass stays tiny
        if (part < 1 && ((fieldSide > 0 && max(rainMost, snowMost) > 0) || (fog > 0 && roofX)))
            discard;
#ifndef DRY
        if (snowMost > 0 || white > 0 || coverOut > 0 || coverIn > 0)
            discard;
#endif
    }
    const float3 V = -dirV;
    const uint2 at = uint2((px - area.xy) / area.zw * float2(TILES));
    float3 sum, shine;
    float2 veil;
    float3 c = 0, glow = 0, behind = 0;
    float dist = 1e5;
    // what is there: a surface, or the sky far away
    float3 P = float3(0, 0, 1e6), N = float3(0, 0, -1), NW = 0, PW = 0, wetN = 0;
    float seen_ = 1; // how much of the ripples a pixel can still show: from afar they are finer than that, and only dull the mirror
    float cachedOpen = -1;
    if (part > 0) // (its d may be below 0: depthBase is, on some courses)
    {
        P = ray * WOf(d);
        dist = length(P);
        if (mode == 3 || flat_)
            N = V;
        else
        {
            const float3 l = float3(ray.x - rayScale.x, ray.y, 1.0) * WOf(DepthAt(tc - int2(1, 0)));
            const float3 r = float3(ray.x + rayScale.x, ray.y, 1.0) * WOf(DepthAt(tc + int2(1, 0)));
            const float3 u = float3(ray.x, ray.y - rayScale.y, 1.0) * WOf(DepthAt(tc - int2(0, 1)));
            const float3 b = float3(ray.x, ray.y + rayScale.y, 1.0) * WOf(DepthAt(tc + int2(0, 1)));
            const float3 dx = abs(r.z - P.z) < abs(P.z - l.z) ? r - P : P - l;
            const float3 dy = abs(b.z - P.z) < abs(P.z - u.z) ? b - P : P - u;
            N = normalize(cross(dx, dy));
            if (dot(N, V) < 0)
                N = -N;
        }
    }
    if (most && !Around(tc, P, N, part <= 0, rayScale, rayBias, sum, shine, glow, veil))
        discard;
    if (mode == 1 || mode == 2)
        was = scene.Load(int3(tc, 0)), raw = was.rgb;
    float3 day = Lin(raw);
    if (part > 0 && mode != 3)
    {
        NW = WorldDir(N);
#ifdef DRY
        on = dark || flat_ ? 0 : float4(0, 0, WOf(d) > WOf(maskDep.Load(int3(tc, 0)).x) * .996 ? mask.Load(int3(tc, 0)).ba : 0);
        wetness = on.r * (1 - on.g);
        dark_ = wetness;
#else
        if (mode == 0)
        {
            md = flat_ ? 0 : maskDep.Load(int3(tc, 0));
            on = !flat_ && WOf(d) > WOf(md.x) * .996 ? mask.Load(int3(tc, 0)) : 0;
            wetness = on.r * (1 - on.g);
            dark_ = wetness;
            if (way4 > 1.5)
            {
                const float film_ = deep_ = Unpacked(on.r), bare_ = 1 - on.g;
                pool = saturate((on.b * 255 - 128) / 127) * bare_; // (a half is 128 of 255: none must stay none)
                wetness = max(smoothstep(.05, 1.0, film_) * bare_, pool);
                dark_ = max((1 - exp(-film_ * 9)) * bare_, pool);
                slush = 1 - exp(-film_ * 6);
            }
        }
#endif
        PW = World(P);
        rains = RainAt(PW.xz);
        level = saturate(NW.y);
        wetN = N;
#ifndef DRY
        if (mode != 1)
        {
            [branch] if (wetness > 0)
            {
                const float3 ground_up = SlopeOf(md.y);
                const float openRoad = rains > .01 ? (cachedOpen = Open(PW)) : 1;
                [branch] if (way4 < 1.5)
                    pool = smoothstep(.985, .998, ground_up.y) * smoothstep(.36, .76, PuddleNoise(PW.xz) + (wetness - .42) * .62);
                // (a wet road is rough: it dulls what it mirrors, and only a cloudburst's film closes over the stones)
                const float film = way4 > 1.5 ? lerp(.16, .34, smoothstep(.3, 1.1, deep_)) + .30 * smoothstep(1.2, 2.8, deep_) : lerp(.52, .74, smoothstep(.45, 1.0, wetness));
                gloss = wetness * lerp(film, 1.0, pool) * smoothstep(.6, .85, ground_up.y) * smoothstep(.3, .6, level);
                const float across = dist * 2 / (fx * area.z);
                seen_ = saturate(.11 / max(across / sqrt(max(dot(ViewDir(ground_up), V), .004)), 1e-4));
                float2 pert = 0;
                [branch] if ((!most || gloss > .01) && seen_ > .02)
                {
                    // subtle rotated centered-difference micro-roughness on damp asphalt (calm on puddles)
                    const float roughAmp = lerp(way4 > 1.5 ? lerp(.060, .022, smoothstep(.6, 2.6, deep_)) : .022, .002, pool) * seen_;
                    if (roughAmp > .001)
                    {
                        const float2 q = float2(PW.x * .8 + PW.z * .6, PW.z * .8 - PW.x * .6) * 7.5;
                        const float e = .3;
                        const float gx = Soft(q + float2(e, 0), 41) - Soft(q - float2(e, 0), 41);
                        const float gz = Soft(q + float2(0, e), 41) - Soft(q - float2(0, e), 41);
                        pert += float2(gx * .8 - gz * .6, gx * .6 + gz * .8) * roughAmp;
                    }
                    // expanding concentric raindrop ripples where rain is actively falling on open road
                    const float dropAmp = rains * openRoad * (.35 + .65 * pool) * .045 * seen_;
                    if (dropAmp > .0008)
                        pert += RainRipples(PW.xz, clock, rains) * dropAmp;
                }
                wetN = normalize(ViewDir(ground_up) + ViewDir(float3(pert.x, 0, pert.y)));
            }
        }
#endif
    }
    else if (part > 0)
    {
        NW = WorldDir(N);
        PW = World(P);
        level = saturate(NW.y);
    }
#ifdef DRY
    const bool halved = most && bare <= 0;
#else
    const bool halved = false;
#endif
    if (most)
        ;
    else [branch] if (quality > 1 || !Around(tc, P, N, part <= 0, rayScale, rayBias, sum, shine, glow, veil))
    {
        Lamps(P, wetness > 0 ? normalize(lerp(N, wetN, .7)) : flat_ ? N : Round(tc, N, at), V, gloss, at, dist, part > 0, sum, shine, glow);
        veil = Veil(dirW, dist);
    }
    if (mode != 1 && mode != 2)
    {
        if (part < 1 && dirW.y < -.01) // (the sea is drawn without a depth)
            behind = lerp(Lin(was.rgb) * ambient, fogColour, saturate(1 - exp(-fog * min(3 / -dirW.y, 900))));
        else if (part < 1)
        {
            const float3 day = Lin(sky_);
            // wires and the lattice of a pylon are drawn over the sky without a depth of their own: what is darker than the sky at both its sides
            const int s1 = max(int(area.w * .0045), 2);
            float thin = 1;
            [branch] if (skyKept <= 0) // (else the sky alone is known)
                [unroll] for (int k = 0; k < 4; k++)
                {
                    const int2 o = k == 0 ? int2(s1, 0) : k == 1 ? int2(0, s1) : k == 2 ? int2(s1, s1) : int2(s1, -s1);
                    thin = min(thin, (dot(day, float3(.3, .59, .11)) + .004) / (min(dot(Lin(scene.Load(int3(tc + o, 0)).rgb), float3(.3, .59, .11)), dot(Lin(scene.Load(int3(tc - o, 0)).rgb), float3(.3, .59, .11))) + .004));
                }
            behind = Sky(dirW, day, skyTime) * lerp(1, smoothstep(.35, .85, thin), max(night, saturate(clouds)) * (1 - own));
            float2 veil_ = veil;
            if (mode == 0)
            {
                [branch] if (part > 0) // (that one is the nearer thing's)
                    veil_ = Veil(dirW, 1e5);
            }
            // the fog over the horizon
            behind = Through(behind, fog * 900 * exp(-max(dirW.y, 0) * 9), veil_);
        }
    }
    if (part > 0)
    {
        // in a tunnel GT4 has painted what its lamps light, at any hour: none of it is the day's
        // (what is painted bright and has no lamp's colour is daylight all the same: the ground by its mouths, a rock seen past its pillars)
        const float2 roof_ = (mode == 3 || flat_) ? float2(1, 0) : UnderRoof(PW, NW);
        const float bright = max(day.r, max(day.g, day.b)), room = roof_.x;
        const float within = (mode == 3 || flat_) ? 0 : roof_.y * (1 - smoothstep(.03, .22, room)) * (1 - smoothstep(.12, .35, bright) * smoothstep(.35, .7, min(day.r, min(day.g, day.b)) / max(bright, 1e-4)));
        // the sun's shadows. GT4's walls are painted brighter where its own sun is; ours is somewhere else
        float3 sunny = 1;
        float S = 1;
        if (mode != 3)
        {
            [branch] if (castOn > 0 && !flat_)
            {
                const bool car = dark && most ? carNear : OfCar(P, at);
                float now_ = 1;
                if (!dark)
                {
                    // clear midday shadows are sky-blue; partial clouds soften/desaturate them and golden hour shifts skylight subtly violet-warm
                    const float3 clearShade = lerp(float3(.17, .245, .32), float3(.22, .225, .285), warm * .65);
                    const float3 cloudShade = lerp(clearShade, float3(.30, .325, .36), saturate(clouds * .7) * .55);
                    const float3 SHADE = lerp(cloudShade, float3(.48, .52, .55), shut); // (as dark and as blue as the painted ones were: measured at Seattle)
                    S = sun_ <= 0 ? 1 : !car && dot(NW, sun) <= -.05 ? 0 : Sunny(PW, NW); // (what looks away from it has none anyhow)
                    now_ = S * (car ? 1 : smoothstep(-.05, .22, dot(NW, sun)));
                    const float was_ = car || !any(sunOwn) ? 1 : smoothstep(-.12, .25, dot(NW, sunOwn));
                    const float3 shade_ = car ? lerp(SHADE * 1.7, .7, shut) : SHADE;
                    sunny = lerp(1, min(lerp(shade_, 1, now_) / lerp(shade_, 1, was_), 1.3), sun_); // (a side that is dark in the painting isn't darkened twice)
                }
                // By day the sky throws a shadow of its own under a bridge or a tree. At night it has no light to keep off: what is dark there is
                // what no lamp reaches
                const float shaded = saturate(NW.y * 2.5 - .75) * (1 - sun_ * now_) * (1 - night); // (what looks down or aside has it painted in)
                [branch] if (shaded > .004 && !car)
                {
                    float up_ = above; // (no ?: here, it works both out)
                    [branch] if (!halved)
                        up_ = SkySeen(PW, NW, 3.5);
                    sunny *= lerp(1, lerp(.55, 1, up_), shaded);
                }
                // A tunnel is painted dark all over, and what drives in it GT4 darkens: no shadow there but the painted one
                const float outside = smoothstep(.015, .06, room);
                sunny = lerp(1, sunny, outside);
                if (!dark)
                {
                    const float dry = !any(roadShine) ? 0 : on.a * shineMap.SampleLevel(smooth_, (PW.xz - shineAt) / (shineCell * shineSize), 0) * (1 - max(on.r, on.g)) * (car ? 0 : 1) * (1 - night) * sun_ * outside;
                    [branch] if (dry > 0)
                        day = Lin(raw + roadShine * (.5 + .5 * min(raw.g / .11, 2)) * lerp(float3(1.15, .9, .62), 1, smoothstep(.05, .4, sun.y)) * (dry * Shine(dirW) * lerp(.12, 1, S)));
                }
            }
        }
        // the surface as the day shows it, wet or white
        float3 base = day;
        [branch] if (own > 0 && night < 1 && dayPaint <= 0) // (the lamps' painted light goes, the dark comes up)
        {
            const float3 up_ = 1 - pow(1 - saturate(lerp(day, dot(day, float3(.3, .59, .11)).xxx, .35)), 1 + 6 * own);
            base = lerp(day, up_ * .8, (1 - night) * saturate(own * 1.2));
        }
        else if (mode != 3 && own > 0 && night < 1) // (the course has the day in its own colours: only a car is lit by GT4's night still. Its paint keeps its colour)
        {
            [branch] if (OfCar(P, at))
            {
                const float is = max(dot(day, float3(.3, .59, .11)), 1e-4), up_ = .6 * (1 - exp(-5 * is)) / is;
                base = day * lerp(1, max(up_, 1), (1 - night) * saturate(own * 1.2) * smoothstep(0, .3, SkySeen(PW, NW, 13)));
            }
        }
        base *= lerp(1, .52, dark_);
        float cover = 0;
#ifndef DRY
        if (mode == 3)
        {
            rains = RainAt(PW.xz);
            if (rains > 0)
                base *= lerp(1, .86, saturate(rains * 2) * Open(PW));
        }
        else
        {
            const float localWhite = way4 > .5 ? max(coverOut, coverIn * ShowerFieldAt(PW.xz)) : white;
            const float open = rains > 0 || localWhite > 0 ? (cachedOpen >= 0 ? cachedOpen : Open(PW)) : 1;
            if (rains > 0)
                base *= lerp(1, .86, saturate(rains * 2) * (1 - wetness) * open);
            cover = max(on.g, 0);
            // the scenery whitens as the course does, where it faces the sky (only where snow fell in way >= 4)
            cover *= smoothstep(.3, .6, level);
            const bool ours = on.b > 0;
            float ground_ = ours ? 0 : saturate((localWhite - .35) / .5) * smoothstep(.55, .8, level) * open;
            if (ground_ > 0 && OnCar(P, at))
                ground_ = 0;
            if (cover > 0 || ground_ > 0)
            {
                const float speck = Soft(PW.xz * 1.7, 9) * .6 + Soft(PW.xz * 6.1, 10) * .4;
                cover = max(cover * smoothstep(.05, .5, cover + speck * .5), ground_ * smoothstep(.2, .5, ground_ + speck * .4));
                const float shade = saturate(dot(day, float3(.3, .59, .11)) * 1.5 + .35);
                base = lerp(base, float3(.62, .66, .72) * lerp(1, .62, slush * (1 - .6 * cover)) * shade * (.9 + .1 * speck), cover * .94); // (slush is grey)
            }
        }
#endif
        // what is left of the day, the night's own, and the lamps
        // (what shines of itself in a night's or an evening's painting stays bright)
        float3 light_ = vAmbientLit;
        if (own > 0 && own < 1)
            light_ = lerp(light_, 1, night * smoothstep(.12, .45, max(day.r, max(day.g, day.b))));
        if (moonOn > 0) // (moonlight comes from somewhere: Fill has added what it makes of a level road)
            light_ *= lerp(1, .55 + .75 * saturate(dot((mode == 3 || flat_) ? NW : WorldDir(Round(tc, N, at)), moon)), night * moonOn);
        light_ = lerp(light_, 1, within) * sunny; // (a tunnel's lamps burn at night as they do by day)
        c = base * light_;
        // (GT4's asphalt is painted for the sun, nearly black: lifted as a share of itself, so that its grain, its patches and its lines stay)
        // (under a tunnel's roof the painting has little light in it, not a black road: beams show it as they show the one outside)
        const float3 bare_ = base * lerp(1, max(.07 / (dot(base, float3(.3, .59, .11)) + .008), 1), within);
        const float3 rough = bare_ * albedo * (lerp(1.15, 1.7, wetness) + .034 * (1 - cover) / (dot(bare_, float3(.3, .59, .11)) + .022));
        c += sum * rough + shine;
        // (a beam on snow or on a white wall close by: bright, with its shapes still in it)
        const float strong = max(dot(sum * rough, float3(.3, .59, .11)) - .4, 0);
        c -= sum * rough * (1 - (.4 + strong / (1 + 2.5 * strong)) / (.4 + strong));
#ifndef DRY
        if (mode != 1 && mode != 3 && gloss > .01)
        {
            const float cosV = saturate(dot(wetN, V));
            const float fresnel = .02 + .98 * pow(1 - max(cosV, (1 - seen_) * .2), 5);
            const float3 mirror = WetMirror(tc, P, dirV, V, wetN, dist, within, at, skyTime);
            c = lerp(c, mirror, saturate(fresnel * gloss));
        }
#endif
        c = Through(c, fog * (painted ? 900 * exp(-max(dirW.y, 0) * 9) : max(dist - 2, 0)), veil);
        c += flash * day * .8;
        if (mode == 0 && !most && debug > 6.5) // (where the sun gets to, how open it is above, and how much of the sky is seen from under a roof)
            return float4(flat_ ? float3(0, 0, .3) : float3(S, SkySeen(PW, NW, 3.5), room), 1);
        if (mode == 0 && !most && debug > 5.5)
            return float4(sum * .5, 1);
        if (mode == 0 && !most && debug > .5)
            return float4(debug > 3.5 && debug < 4.5 ? float3(frac(P.z * .1), frac(PW.y), frac(P.z * .01)) : debug > 2.5 ? on.rgb : debug > 1.5 ? Round(tc, N, at) * .5 + .5 : float3(on.r, on.g, on.a), was.a);
    }
    c = (mode == 1 || mode == 2 ? c : lerp(behind, c, part)) + glow;
    // in the air: lit by the sky and by the car's own beams
    if (max(rainMost, snowMost) > 0)
    {
        const float beam = dot(dirV, onward) > 0 ? length(onward) * exp(-pow((dirV.y + .02) / .16, 2)) * exp(-pow(dot(dirV, aside) / .5, 2)) : 0;
        const float2 fallen = drops.Load(int3(tc, 0));
        c = lerp(c, fogColour * lerp(lerp(.5, 1.2, night), 1.25, snowShare) + .0012 * night, min(fallen.y, .7)); // (from afar it is grey, not bright)
        c += min(fallen.x, lerp(1, .8, snowShare)) * (vFallLight + float3(.32, .32, .30) * beam);
    }
    // (the night's dark shades are few in 8 bits: a fine grain between them)
    const float grain = Rand(tc.x, tc.y, asuint(clock)) + Rand(tc.y, tc.x, asuint(clock) + 1) - 1;
    return float4(Out(c) + grain / 255, was.a);
}
void LoadEnvOut(EnvOut i) { shut = i.shut, vAmbientLit = i.ambientLit, vRayScale = i.raySB.xy, vRayBias = i.raySB.zw, vFallLight = i.fallLight; }
float4 EnvPS(EnvOut i) : SV_Target { LoadEnvOut(i); return Env(0, false, false, 0, int2(i.pos.xy)); }
float4 EnvMostPS(EnvOut i) : SV_Target { LoadEnvOut(i); return Env(1, true, false, 0, int2(i.pos.xy)); }
float4 EnvDarkPS(EnvOut i) : SV_Target { LoadEnvOut(i); return Env(1, true, true, 0, int2(i.pos.xy)); }
float4 EnvWetPS(EnvOut i) : SV_Target { LoadEnvOut(i); return Env(2, true, false, 0, int2(i.pos.xy)); }
float4 EnvWetDayPS(EnvOut i) : SV_Target { LoadEnvOut(i); return Env(2, true, false, 1, int2(i.pos.xy)); }
float4 EnvWetDarkPS(EnvOut i) : SV_Target { LoadEnvOut(i); return Env(2, true, true, 0, int2(i.pos.xy)); }
float4 EnvWetNightPS(EnvOut i) : SV_Target { LoadEnvOut(i); return Env(2, true, true, 2, int2(i.pos.xy)); }
float4 EnvSkyPS(EnvOut i) : SV_Target { LoadEnvOut(i); return Env(3, true, false, 0, int2(i.pos.xy)); }
float4 EnvSkyDayPS(EnvOut i) : SV_Target { LoadEnvOut(i); return Env(3, true, false, 1, int2(i.pos.xy)); }
float4 EnvSkyNightPS(EnvOut i) : SV_Target { LoadEnvOut(i); return Env(3, true, false, 2, int2(i.pos.xy)); }
// Every pixel with its own lamps, for the high quality, while the sun is down
float4 EnvNightPS(EnvOut i) : SV_Target { LoadEnvOut(i); return Env(0, false, true, 0, int2(i.pos.xy)); }
// Dedicated lightweight half-resolution pass for lamps, mist (Veil) and daytime sky occlusion (no Sky/Hills/SSR/shadows)
void AirCore(float4 sv, out float4 outLit, out float4 outShine, out float4 outGlow)
{
    outLit = outShine = outGlow = 0;
    const int2 tc = clamp(int2(sv.xy) * 2, int2(area.xy), int2(area.xy + area.zw) - 1);
    const float2 px = float2(tc) + .5;
    float d = dep.Load(int3(tc, 0));
    const float2 rayScale = float2(2.0 / (area.z * fx), -2.0 / (area.w * fy));
    const float2 rayBias = float2((-2.0 * area.x / area.z - 1.0 - ox) / fx, (2.0 * area.y / area.w + 1.0 - oy) / fy);
    const float3 ray = float3(px * rayScale + rayBias, 1.0);
    const float3 dirV = normalize(ray), dirW = WorldDir(dirV);
    const float3 V = -dirV;
    const uint2 at = uint2((px - area.xy) / area.zw * float2(TILES));
    float part = d > 0 ? 1 : 0;
    bool flat_ = false;
    if (d <= 0 && skyKept > 0 && dirW.y >= -.01)
    {
        const float4 was = scene.Load(int3(tc, 0)), before = skyWas.Load(int3(tc, 0));
        const float3 off = was.rgb - before.rgb;
        const float differs = max(abs(off.r), max(abs(off.g), abs(off.b)));
        if (differs > 1.5 / 255)
        {
            const float3 least = float3(off.r < 0 ? -off.r / max(before.r, .004) : off.r / max(1 - before.r, .004), off.g < 0 ? -off.g / max(before.g, .004) : off.g / max(1 - before.g, .004), off.b < 0 ? -off.b / max(before.b, .004) : off.b / max(1 - before.b, .004));
            part = saturate(max(least.r, max(least.g, least.b)) * 1.6) * smoothstep(1.5 / 255, 6.0 / 255, differs);
            if (part > 0)
            {
                float away = 0, round_ = 0;
                const int s2 = max(int(area.w / 448 * 2), 2);
                [unroll] for (int k = 0; k < 8; k++)
                {
                    const int2 oo = int2(k < 3 ? -1 : k < 5 ? 0 : 1, k == 0 || k == 3 || k == 5 ? -1 : k == 1 || k == 6 ? 0 : 1);
                    const float dk = DepthAt(tc + oo * s2);
                    if (dk > FAR)
                        away = max(away, WOf(dk)), round_++;
                }
                d = depthK / (round_ > 3 ? min(away, 500) : 400) + depthBase, flat_ = true;
            }
        }
    }
    else if (d > 0 && d < FAR && skyKept > 0)
    {
        const float4 was = scene.Load(int3(tc, 0)), before = skyWas.Load(int3(tc, 0));
        const float3 off = was.rgb - before.rgb;
        if (max(abs(off.r), max(abs(off.g), abs(off.b))) < 4.0 / 255)
            part = saturate(before.a * (255.0 / 128)), flat_ = true;
    }
    float3 P = float3(0, 0, 1e6), N = float3(0, 0, -1), NW = 0, PW = 0, wetN = 0;
    float dist = 1e5, gloss = 0, wetness = 0;
    const uint nLit = TileHeader(at).z;
#ifdef DRY
    const bool needN = part > 0 && !flat_ && (nLit > 0 || (castOn > 0 && night < 1));
#else
    const bool needN = part > 0 && !flat_ && nLit > 0;
#endif
    if (part > 0)
    {
        P = ray * WOf(d);
        dist = length(P);
        if (flat_)
            N = V;
        else if (needN)
        {
            const float3 l = float3(ray.x - rayScale.x, ray.y, 1.0) * WOf(DepthAt(tc - int2(1, 0)));
            const float3 r = float3(ray.x + rayScale.x, ray.y, 1.0) * WOf(DepthAt(tc + int2(1, 0)));
            const float3 u = float3(ray.x, ray.y - rayScale.y, 1.0) * WOf(DepthAt(tc - int2(0, 1)));
            const float3 b = float3(ray.x, ray.y + rayScale.y, 1.0) * WOf(DepthAt(tc + int2(0, 1)));
            const float3 dx = abs(r.z - P.z) < abs(P.z - l.z) ? r - P : P - l;
            const float3 dy = abs(b.z - P.z) < abs(P.z - u.z) ? b - P : P - u;
            N = normalize(cross(dx, dy));
            if (dot(N, V) < 0)
                N = -N;
        }
        wetN = N;
#ifndef DRY
        // Only compute wet normal / gloss when this tile actually has lighting lamps (skip in daytime storms!)
        [branch] if (!flat_ && nLit > 0)
        {
            const float2 md = maskDep.Load(int3(tc, 0));
            const float4 on = WOf(d) > WOf(md.x) * .996 ? mask.Load(int3(tc, 0)) : 0;
            float pool = 0, deep_ = 0;
            wetness = on.r * (1 - on.g);
            if (way4 > 1.5)
            {
                const float film_ = deep_ = Unpacked(on.r), bare_ = 1 - on.g;
                pool = saturate((on.b * 255 - 128) / 127) * bare_;
                wetness = max(smoothstep(.05, 1.0, film_) * bare_, pool);
            }
            [branch] if (wetness > 0)
            {
                PW = World(P);
                NW = WorldDir(N);
                const float level = saturate(NW.y), rains = RainAt(PW.xz);
                const float3 ground_up = SlopeOf(md.y);
                const float openRoad = rains > .01 ? Open(PW) : 1;
                [branch] if (way4 < 1.5)
                    pool = smoothstep(.985, .998, ground_up.y) * smoothstep(.36, .76, PuddleNoise(PW.xz) + (wetness - .42) * .62);
                const float film = way4 > 1.5 ? lerp(.16, .34, smoothstep(.3, 1.1, deep_)) + .30 * smoothstep(1.2, 2.8, deep_) : lerp(.52, .74, smoothstep(.45, 1.0, wetness));
                gloss = wetness * lerp(film, 1.0, pool) * smoothstep(.6, .85, ground_up.y) * smoothstep(.3, .6, level);
                const float across = dist * 2 / (fx * area.z);
                const float seen_ = saturate(.11 / max(across / sqrt(max(dot(ViewDir(ground_up), V), .004)), 1e-4));
                float2 pert = 0;
                if (seen_ > .02)
                {
                    const float roughAmp = lerp(way4 > 1.5 ? lerp(.060, .022, smoothstep(.6, 2.6, deep_)) : .022, .002, pool) * seen_;
                    if (roughAmp > .001)
                    {
                        const float2 q = float2(PW.x * .8 + PW.z * .6, PW.z * .8 - PW.x * .6) * 7.5;
                        const float e = .3;
                        const float gx = Soft(q + float2(e, 0), 41) - Soft(q - float2(e, 0), 41);
                        const float gz = Soft(q + float2(0, e), 41) - Soft(q - float2(0, e), 41);
                        pert += float2(gx * .8 - gz * .6, gx * .6 + gz * .8) * roughAmp;
                    }
                    const float dropAmp = rains * openRoad * (.35 + .65 * pool) * .045 * seen_;
                    if (dropAmp > .0008)
                        pert += RainRipples(PW.xz, clock, rains) * dropAmp;
                }
                wetN = normalize(ViewDir(ground_up) + ViewDir(float3(pert.x, 0, pert.y)));
            }
        }
#endif
    }
    float3 sum, shine, glow;
    const float3 lampN = (part > 0 && nLit > 0) ? (wetness > 0 ? normalize(lerp(N, wetN, .7)) : flat_ ? N : Round(tc, N, at)) : N;
    Lamps(P, lampN, V, gloss, at, dist, part > 0, sum, shine, glow);
    float2 veil = Veil(dirW, dist);
#ifdef DRY
    veil.x = 1;
    // Env only uses `above` when (1 - night) > 0: skip SkySeen completely at full night
    [branch] if (part > 0 && !flat_ && castOn > 0 && night < 1)
    {
        NW = WorldDir(N);
        if (NW.y > .3)
            veil.x = SkySeen(World(P), NW, 3.5);
    }
#endif
    outLit = float4(sum, veil.x), outShine = float4(shine, veil.y), outGlow = float4(glow, part > 0 ? min(P.z, 4e4) * (sunOn <= 0 && OfCar(P, at) ? -1 : 1) : 6e4);
}
Air AirPS(float4 sv : SV_Position)
{
    Air o;
    AirCore(sv, o.lit, o.shine, o.glow);
    return o;
}
struct AirNoShine { float4 lit : SV_Target0, glow : SV_Target1; };
AirNoShine AirNoShinePS(float4 sv : SV_Position)
{
    AirNoShine o;
    float4 unused;
    AirCore(sv, o.lit, unused, o.glow);
    return o;
}
)";
}
