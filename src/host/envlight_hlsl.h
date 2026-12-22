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
    float3 up; float cosInner;
};
struct Ground { float3 pos; float along; uint what; }; // what: 1 road, 2 grass and gravel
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
    float3 fall; float fallSpeed;     // which way the drops come past the camera (in the view), metres a second
    float fallen, drift, albedo, flash;
    uint groundSeed, airSeed, lights, quality;
    float2 cloudAt; float wetSoak, showerStart;
    float showerLength, moonAge, depthBase, debug;
    float3 skyDay; float own;         // a guess of the sky of the day, for what the road mirrors
    float2 roofAt; float roofLow; uint roofX; // the map of the roofs (src/hal/rygar/roofs.h): its corner, the height of 1, its tiles
    float2 lean; uint roofZ; float roofNone;  // lean: where what comes down was a metre higher
};
Texture2D<float4> scene : register(t0);
Texture2D<float> dep : register(t1);
Texture2D<float4> mask : register(t2);   // r wet, g snow, a road
StructuredBuffer<Light> light : register(t3);
StructuredBuffer<uint> tile : register(t4);
StructuredBuffer<Ground> ground : register(t5);
Buffer<uint> roofTile : register(t6); // 0: nothing over it, else its number in roofTop
Buffer<uint> roofTop : register(t7);  // 16 x 16 a tile, the first one all 0
Texture2D<float> maskDep : register(t8); // the depth the mask was made with: what has come before it since is no road
static const uint2 TILES = uint2(32, 18);
static const uint TILE = 64; // a count and up to 63 lights: their numbers, and what for
static const uint LIT = 0x10000, SEEN = 0x20000;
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
float3 Lin(float3 c) { return c * c; }
float3 Out(float3 c) { return sqrt(max(c, 0)); }

// --- what is overhead ---
// (the compiler may read before it has tested: every number is one that is there)
float RoofAt(float2 p) // RoofMap::Top
{
    const float2 size = float2(roofX, roofZ) * 16, at = floor(p - roofAt);
    const uint2 c = uint2(clamp(at, 0, max(size - 1, 0)));
    const uint t = roofTile[(c.y >> 4) * roofX + (c.x >> 4)];
    const uint v = roofTop[(t * 16 + (c.y & 15)) * 16 + (c.x & 15)];
    return v && all(at == float2(c)) ? roofLow + v * .05 : -1e9;
}
// Nothing comes down there: a roof is over it, and none was blown in from beside it
bool Shut(float3 w)
{
    const float top = RoofAt(w.xz);
    return top > w.y + 2 && RoofAt(w.xz + lean * min(top - w.y, 6)) > w.y + 2;
}
float Open(float3 w) // the same with a soft edge
{
    if (!roofX)
        return 1;
    const float2 q = w.xz - roofAt - .5, a = floor(q), f = q - a;
    const float2 b = a + roofAt + .5;
    const float4 s = float4(Shut(float3(b.x, w.y, b.y)), Shut(float3(b.x + 1, w.y, b.y)), Shut(float3(b.x, w.y, b.y + 1)), Shut(float3(b.x + 1, w.y, b.y + 1)));
    return 1 - lerp(lerp(s.x, s.y, f.x), lerp(s.z, s.w, f.x), f.y);
}

float4 FullVS(uint id : SV_VertexID) : SV_Position
{
    const float2 uv = float2((id << 1) & 2, id & 2);
    return float4(uv * float2(2, -2) + float2(-1, 1), 0, 1);
}

// --- what the weather has put on the ground: the course's collision mesh seen from the camera ---
struct GroundOut { float4 pos : SV_Position; float3 view : TEXCOORD0; float2 xz : TEXCOORD1; float along : TEXCOORD2; nointerpolation uint what : TEXCOORD3; };
GroundOut GroundVS(uint id : SV_VertexID)
{
    const Ground g = ground[id];
    GroundOut o;
    o.view = float3(dot(toView[0].xyz, g.pos) + toView[0].w, dot(toView[1].xyz, g.pos) + toView[1].w, dot(toView[2].xyz, g.pos) + toView[2].w);
    o.pos = float4(fx * o.view.x + ox * o.view.z, fy * o.view.y + oy * o.view.z, .5 * o.view.z, o.view.z);
    o.xz = g.pos.xz, o.along = g.along, o.what = g.what;
    return o;
}
float Ramp(float weight, float share, float soft) { return share <= 0 ? 0 : share >= 1 ? 1 : saturate((share - weight) / soft + .5); }
float4 GroundPS(GroundOut i, out float made : SV_Target1) : SV_Target
{
    const float d = made = DepthAt(int2(i.pos.xy));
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
    float n = Noise(p, 11) * .5 + Noise(p * 2.1 + 7, 12) * .27 + Noise(p * 4.3 + 3, 13) * .15 + Noise(p * 9.1, 14) * .08;
    const float cover = saturate(clouds * .5);
    return smoothstep(1.02 - cover * .95, 1.25 - cover * .9, n + .35);
}
float3 Sky(float3 dir, float3 day)
{
    const float up = saturate(dir.y);
    const float c = Clouds(dir);
    // by day GT4's own sky under a cover of grey
    const float bright = dot(day, float3(.3, .59, .11));
    const float3 grey = lerp(float3(.52, .55, .60), float3(.30, .32, .36), saturate(clouds - 1)) * (.65 + .5 * Noise(dir.xz / (up + .12) * 2.3 + cloudAt, 21));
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
            const float seas = smoothstep(.35, .7, Noise(q * 2.1 + 7, 33)) * .7 + Noise(q * 6 + 3, 34) * .3;
            disc = smoothstep(1, .86, r2) * (.012 + lit) * (.52 - .34 * seas) * float3(.86, .85, .80);
        }
        n += moonOn * (1 - c * .92) * (disc + pow(saturate(m), 900) * .035 + pow(saturate(m), 40) * .008);
    }
    n = lerp(n, float3(.0060, .0068, .0085) * (.6 + .6 * Noise(dir.xz / (up + .12) * 2.3 + cloudAt, 21)), c * .9);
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
float3 Lit(float3 P, float3 N, float3 V, float gloss, float3 albedo, uint2 at, float dist, out float3 glow)
{
    float3 sum = 0, spec = 0;
    glow = 0;
    const uint t = (min(at.y, TILES.y - 1) * TILES.x + min(at.x, TILES.x - 1)) * TILE;
    const uint n = min(tile[t], TILE - 1);
    const float haze = 1 + 7 * saturate(fog * 60) + 3 * saturate(rain + snow);
    [loop] for (uint k = 0; k < n; k++)
    {
        const uint entry = tile[t + 1 + k];
        const Light s = light[entry & 0xFFFF];
        const float3 to = s.pos - P;
        const float d2 = dot(to, to), reach2 = s.reach * s.reach;
        [branch] if ((entry & LIT) && d2 < reach2)
        {
            const float3 l = to / max(sqrt(d2), 1e-3);
            const float ahead = dot(-l, s.dir);
            const float3 h = gloss > 0 ? normalize(l + V) : 0;
            const float streak = gloss > 0 ? pow(saturate(dot(N, h)), 90) * gloss : 0; // (the long one a wet road makes of a lamp)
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
                spec += s.colour * a * (s.kind > .5 ? .15 * saturate(ahead * 4) + .85 * shape : 1) * streak * 1.6;
            }
        }
        [branch] if (entry & SEEN)
        {
            // the lamp itself, seen from here through the damp air
            const float along = dot(s.pos, -V);
            if (along > .3 && along < dist + .6)
            {
                const float3 off = s.pos + V * along;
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
    return sum * albedo + spec;
}

// --- rain and snow: the drops come past the camera along one way (fall); each layer is a tube around that way, its drops cells of it ---
float3 Falling(float3 dir, float dist, float3 around, float3 headlight)
{
    const float amount = max(rain, snow);
    if (amount <= 0)
        return 0;
    const bool flakes = snow > rain;
    const float3 axis = -fall; // towards where they come from
    const float3 side = normalize(abs(axis.y) < .9 ? cross(axis, float3(0, 1, 0)) : cross(axis, float3(1, 0, 0))), other = cross(axis, side);
    const float ca = dot(dir, axis), sa = sqrt(max(1 - ca * ca, 1e-6));
    const float turn = atan2(dot(dir, other), dot(dir, side)) / 6.2831853 + .5;
    const uint layers = flakes ? 4 + quality * 3 : 3 + quality * 3;
    float sum = 0;
    [loop] for (uint k = 0; k < layers; k++)
    {
        const float r = (flakes ? 1.3 : 1.1) * pow(flakes ? 1.6 : 1.5, k);
        const float ray = r / sa;
        if (ray > dist)
            continue;
        const float place = ray * ca + fallen; // along the way
        const float columns = floor(6.2831853 * r / (flakes ? .60 : .26));
        const float x = turn * columns, column = floor(x);
        const float gap = flakes ? 1.1 : 3.2;
        const float y = place / gap + Rand((int)column, (int)k, 31) * 97, cell = floor(y);
        const float chance = Rand((int)column + 911 * (int)k, (int)cell, 32);
        if (chance > (flakes ? .15 + .75 * amount : .12 + .85 * amount))
            continue;
        if (roofX && Shut(World(dir * ray)))
            continue;
        const float2 at = float2(Rand((int)column, (int)cell, 33 + k), Rand((int)cell, (int)column, 57 + k)) * .6 + .2;
        const float2 f = frac(float2(x, y));
        const float across = abs(f.x - at.x) / columns * 6.2831853 * r;  // metres
        const float px = ray / (abs(fx) * .5 * area.z);          // a pixel's, there
        if (flakes)
        {
            const float along = (f.y - at.y) * gap;
            const float size = .007 + .009 * chance, blur = max(fallSpeed * .006, size);
            const float q = across * across / (size * size + px * px) + along * along / (blur * blur + px * px);
            sum += exp(-q * 1.4) * saturate(size / max(px, size * .5)) * .6;
        }
        else
        {
            const float length_ = clamp(fallSpeed * .016, .16, 1.4) / gap;
            const float along = saturate(1 - abs(f.y - at.y) / (length_ * .5));
            const float width = .0016 + .0016 * chance;
            sum += saturate(1.4 - across / (width + px * .7)) * along * saturate(width / max(px * .6, width)) * (.30 + .5 * amount);
        }
    }
    return min(sum, flakes ? .8 : 1) * saturate(sa * 3.5) * (around + headlight); // (thinned where they all come from)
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

float4 EnvPS(float4 sv : SV_Position) : SV_Target
{
    const int2 tc = int2(sv.xy);
    const float4 was = scene.Load(int3(tc, 0));
    const float d = dep.Load(int3(tc, 0));
    const float3 ray = ViewPos(sv.xy, depthK + depthBase); // (at the distance 1)
    const float3 dirV = normalize(ray), dirW = WorldDir(dirV);
    const float3 day = Lin(was.rgb);
    const float3 V = -dirV;
    const uint2 at = uint2((sv.xy - area.xy) / area.zw * float2(TILES));
    float3 c, glow = 0;
    float dist = 1e5;
    if (d <= 0 && dirW.y < -.01) // (the sea is drawn without a depth)
        c = lerp(day * ambient, fogColour, saturate(1 - exp(-fog * min(3 / -dirW.y, 900))));
    else if (d <= 0)
    {
        // wires and the lattice of a pylon are drawn over the sky without a depth of their own: what is darker than the sky at both its sides
        const int s1 = max(int(area.w * .0045), 2);
        float thin = 1;
        [unroll] for (int k = 0; k < 4; k++)
        {
            const int2 o = k == 0 ? int2(s1, 0) : k == 1 ? int2(0, s1) : k == 2 ? int2(s1, s1) : int2(s1, -s1);
            thin = min(thin, (dot(day, float3(.3, .59, .11)) + .004) / (min(dot(Lin(scene.Load(int3(tc + o, 0)).rgb), float3(.3, .59, .11)), dot(Lin(scene.Load(int3(tc - o, 0)).rgb), float3(.3, .59, .11))) + .004));
        }
        c = Sky(dirW, day) * lerp(1, smoothstep(.35, .85, thin), max(night, saturate(clouds)) * (1 - own));
        float3 none;
        none = Lit(float3(0, 0, 1e6), float3(0, 0, -1), V, 0, 0, at, 1e5, glow);
        // the fog over the horizon
        c = lerp(c, fogColour, saturate(1 - exp(-fog * 900 * exp(-max(dirW.y, 0) * 9))));
    }
    else
    {
        const float3 P = ray * WOf(d);
        dist = length(P);
        const float3 l = PosAt(tc - int2(1, 0)), r = PosAt(tc + int2(1, 0)), u = PosAt(tc - int2(0, 1)), b = PosAt(tc + int2(0, 1));
        const float3 dx = abs(r.z - P.z) < abs(P.z - l.z) ? r - P : P - l;
        const float3 dy = abs(b.z - P.z) < abs(P.z - u.z) ? b - P : P - u;
        float3 N = normalize(cross(dx, dy));
        if (dot(N, V) < 0)
            N = -N;
        const float3 up = ViewDir(float3(0, 1, 0));
        const float3 NW = WorldDir(N);
        const float4 on = WOf(d) > WOf(maskDep.Load(int3(tc, 0))) * .996 ? mask.Load(int3(tc, 0)) : 0;
        const float3 PW = World(P);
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
        const float pool = wetness > 0 ? smoothstep(.45, .8, Noise(PW.xz * .23, 5) * .65 + Noise(PW.xz * .9, 6) * .35 + (wetness - .5) * .5) : 0;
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
        const float speck = Noise(PW.xz * 1.7, 9) * .6 + Noise(PW.xz * 6.1, 10) * .4;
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
        const float gloss = wetness * (.45 + .55 * pool) * smoothstep(.6, .9, level);
        float3 wetN = N;
        if (wetness > 0)
        {
            // the road's ripples: many and small in the rain, none in a still pool
            const float2 q = PW.xz * 9;
            const float amp = lerp(.045, .008, pool) + rain * .02;
            const float e = .35;
            const float n0 = Noise(q + clock * rain * 5, 41);
            wetN = normalize(up + ViewDir(float3(Noise(q + float2(e, 0) + clock * rain * 5, 41) - n0, 0, Noise(q + float2(0, e) + clock * rain * 5, 41) - n0)) * amp);
        }
        c = base * light_;
        const float3 rough = base * albedo * lerp(1.15, 1.7, wetness) + lerp(.003, .015, smoothstep(.75, .95, level)) * (1 - cover); // (GT4's asphalt is painted for the sun: nearly black)
        c += Lit(P, wetness > 0 ? normalize(lerp(N, wetN, .7)) : N, V, gloss, rough, at, dist, glow);
        if (gloss > .01)
        {
            // the world upside down in the road
            const float3 R = reflect(dirV, wetN);
            const float cosV = saturate(dot(wetN, V));
            const float fresnel = .03 + .97 * pow(1 - cosV, 5);
            const float3 RW = WorldDir(R);
            float3 mirror = Sky(normalize(float3(RW.x, abs(RW.y) + .02, RW.z)), skyDay);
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
                    const float2 p = PixelOf(q);
                    if (any(p < area.xy) || any(p >= area.xy + area.zw))
                        break;
                    const float dq = dep.Load(int3(p, 0));
                    const float wq = dq > 0 ? WOf(dq) : 1e6;
                    if (wq < q.z && q.z - wq < max(s - was_, .3) * 1.8)
                    {
                        const float3 m = Lin(scene.Load(int3(p, 0)).rgb) * ambient;
                        const float2 edge = saturate(min(p - area.xy, area.xy + area.zw - p) / (area.zw * .06));
                        float3 g2;
                        const float3 mp = ViewPos(p, dq);
                        const float3 ml = quality > 1 ? Lit(mp, -R, -normalize(mp), 0, Lin(scene.Load(int3(p, 0)).rgb) * albedo, uint2((p - area.xy) / area.zw * float2(TILES)), 0, g2) : 0;
                        mirror = lerp(mirror, m + ml, edge.x * edge.y);
                        break;
                    }
                    was_ = s;
                    s *= quality > 1 ? 1.22 : 1.45;
                }
            }
            c = lerp(c, mirror, saturate(fresnel * gloss * (.55 + .45 * pool)));
        }
        const float veil = 1 - exp(-max(dist - 2, 0) * fog);
        c = lerp(c, fogColour, saturate(veil));
        c += flash * day * .8;
        if (debug > 5.5)
        {
            float3 g3;
            return float4(Lit(P, N, V, 0, 1, at, dist, g3) * .5, 1);
        }
        if (debug > .5)
            return float4(debug > 3.5 && debug < 4.5 ? float3(frac(P.z * .1), frac(PW.y), frac(P.z * .01)) : debug > 2.5 ? on.rgb : debug > 1.5 ? N * .5 + .5 : float3(on.r, on.g, on.a), was.a);
    }
    c += glow;
    // in the air: lit by the sky and by the car's own beams
    const float3 fallLight = lerp(fogColour * 1.2 + .06 * (1 - night), float3(.012, .013, .016), night * .5) * 1.1;
    const float beam = exp(-pow((dirV.y + .02) / .16, 2)) * exp(-pow(dirV.x / .5, 2));
    c += Falling(dirV, dist, fallLight, float3(.32, .32, .30) * beam);
    // (the night's dark shades are few in 8 bits: a fine grain between them)
    const float grain = Rand(tc.x, tc.y, asuint(clock)) + Rand(tc.y, tc.x, asuint(clock) + 1) - 1;
    return float4(Out(c) + grain / 255, was.a);
}
)";
}
