// Ray-traced reflections on the cars (src/host/renderer/rt_reflect.inl). GT4 draws a car's paint, then adds its reflection: a small
// picture of the surroundings, by which way the surface faces. Here a ray from the eye finds that surface, and one on from it finds
// what is really there: the other cars and the course, coloured as GT4 colours them. Where it finds nothing (alpha 0) GT4's own
// picture stays. Inline ray queries (DXR tier 1.1, shader model 6.5), compiled ahead with the Windows SDK's dxc into
// rt_reflect_vs.h and rt_reflect_ps.h by tools/build_rt_reflect.cmd.
cbuffer C : register(b0)
{
    float2 perPixel, first; // a pixel's place to X / W in the view: first + pixel * perPixel
    float2 slope;           // one over how wide a view it is
    float2 skew;
    float reach;            // metres a ray goes
    float debug;
    float2 deep;            // the Z buffer's depth to metres ahead: x / (depth - y)
    float3 sun;             // the way to it
    uint depths;            // the Z buffer, as it is counted in the heap
};
ByteAddressBuffer recs : register(t1);   // a record an instance (Rec in rt_reflect.inl)
ByteAddressBuffer lights : register(t2); // the lit shapes' lighting, 16 float4 each
ByteAddressBuffer data : register(t3);   // the meshes: 12 bytes a vertex (texture s, t, colour or direction), then 16-bit indices
RaytracingAccelerationStructure scene : register(t4);
Texture2D textures[] : register(t0, space1);
SamplerState wrapped : register(s0);

float4 VSMain(uint id : SV_VertexID) : SV_Position
{
    const float2 uv = float2((id << 1) & 2, id & 2);
    return float4(uv * float2(2, -2) + float2(-1, 1), 0, 1);
}

static const uint kSurface = 1; // instance masks: what reflects; 2 the course, 4 to 128 the cars by turns (InstanceID: a surface's own)

struct Rec { uint vertices, indices, tex, flags, light, group, aref, pad; };
Rec RecOf(uint i) { const uint4 a = recs.Load4(i * 32), b = recs.Load4(i * 32 + 16); Rec r = { a.x, a.y, a.z, a.w, b.x, b.y, b.z, b.w }; return r; }
struct Corner { float2 st; uint c; };
uint IndexAt(uint base, uint n) { const uint at = base + n * 2, w = data.Load(at & ~3u); return at & 2u ? w >> 16 : w & 0xFFFFu; }
Corner CornerAt(Rec r, uint n) { const uint3 v = data.Load3(r.vertices + IndexAt(r.indices, n) * 12); Corner c = { asfloat(v.xy), v.z }; return c; }
float3 WayOf(uint c) { return float3(int3(c << 22, c << 12, c << 2) >> 22) / 511.0; }

float4 Light(uint at, uint i) { return asfloat(lights.Load4(at + i * 16)); }
// GT4's lighting (shape_math.inl): four lights, and the lights' shine
float4 Lit(uint at, uint kind, float3 n)
{
    float4 d = max(Light(at, 0) * n.x + Light(at, 1) * n.y + Light(at, 2) * n.z, 0.0);
    if (kind >= 1 && kind <= 3) { d.zw *= d.zw; d.zw *= d.zw; if (kind >= 2) d.zw *= d.zw; if (kind == 3) d.zw *= d.zw; }
    float4 c = Light(at, 3) + Light(at, 4) * d.x + Light(at, 5) * d.y + Light(at, 6) * d.z + Light(at, 7) * d.w;
    if (kind <= 4) return min(max(c, 0.0), Light(at, 8));
    float4 s = max(Light(at, 8) * n.x + Light(at, 9) * n.y + Light(at, 10) * n.z, 0.0);
    s *= s; s *= s; if (kind >= 12) s *= s; if (kind == 13) s *= s;
    c += Light(at, 11) * s.x + Light(at, 12) * s.y + Light(at, 13) * s.z + Light(at, 14) * s.w;
    return min(max(c, 0.0), Light(at, 15));
}
// flags: 0-5 the light's kind, 6 textured, 7 the texture's alpha counts, 8-9 TFX, 10, 11 clamped, 12 cut out by its alpha
float4 Colour(Rec r, float3 bary, Corner a, Corner b, Corner c) // (0x80 = 1)
{
    const uint kind = r.flags & 63u;
    if ((kind >= 1 && kind <= 4) || (kind >= 11 && kind <= 13))
        return floor(Lit(r.light, kind, WayOf(a.c)) * bary.x + Lit(r.light, kind, WayOf(b.c)) * bary.y + Lit(r.light, kind, WayOf(c.c)) * bary.z) / 128.0;
    const float4 k = float4(uint4(a.c, a.c >> 8, a.c >> 16, a.c >> 24) & 255u) * bary.x + float4(uint4(b.c, b.c >> 8, b.c >> 16, b.c >> 24) & 255u) * bary.y +
                     float4(uint4(c.c, c.c >> 8, c.c >> 16, c.c >> 24) & 255u) * bary.z;
    if (kind == 7) return min(max(k * Light(r.light, 0) + Light(r.light, 2), 0.0), Light(r.light, 1)) / 128.0;
    return k / 128.0;
}
float4 Shade(uint instance, uint prim, float2 bc)
{
    const Rec r = RecOf(instance);
    const float3 bary = float3(1.0 - bc.x - bc.y, bc);
    const Corner a = CornerAt(r, prim * 3), b = CornerAt(r, prim * 3 + 1), c = CornerAt(r, prim * 3 + 2);
    const float4 k = Colour(r, bary, a, b, c);
    if (!(r.flags & 64u)) return float4(saturate(k.rgb * (128.0 / 255.0)), k.a);
    float2 st = a.st * bary.x + b.st * bary.y + c.st * bary.z;
    if (r.flags & 1024u) st.x = clamp(st.x, 0.002, 0.998);
    if (r.flags & 2048u) st.y = clamp(st.y, 0.002, 0.998);
    const float4 t = textures[NonUniformResourceIndex(r.tex)].SampleLevel(wrapped, st, 0);
    const uint tfx = (r.flags >> 8) & 3u;
    const float alpha = r.flags & 128u ? (tfx == 1 ? t.a : t.a * k.a) : k.a;
    return float4(saturate(tfx == 1 ? t.rgb : t.rgb * k.rgb), alpha);
}
bool Solid(uint instance, uint prim, float2 bc) // (a corner's alpha is nearly always whole: the texture's alone)
{
    const Rec r = RecOf(instance);
    const float2 st = CornerAt(r, prim * 3).st * (1.0 - bc.x - bc.y) + CornerAt(r, prim * 3 + 1).st * bc.x + CornerAt(r, prim * 3 + 2).st * bc.y;
    return textures[NonUniformResourceIndex(r.tex)].SampleLevel(wrapped, st, 0).a * 128.0 >= float(r.aref);
}
float3 Surface(uint instance, uint prim, float2 bc)
{
    const Rec r = RecOf(instance);
    return WayOf(CornerAt(r, prim * 3).c) * (1.0 - bc.x - bc.y) + WayOf(CornerAt(r, prim * 3 + 1).c) * bc.x + WayOf(CornerAt(r, prim * 3 + 2).c) * bc.y;
}

// One ray from the eye through a point of the picture, and on from the paint it meets. way: where that one goes
float4 Traced(float2 p, out float3 way)
{
    way = 0.0;
    const float2 xy = (first + p * perPixel - skew) * slope;
    RayDesc ray;
    ray.Origin = 0, ray.Direction = normalize(float3(xy, 1.0)), ray.TMin = 0.02, ray.TMax = 120.0;
    RayQuery<RAY_FLAG_FORCE_OPAQUE | RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES> eye;
    eye.TraceRayInline(scene, RAY_FLAG_NONE, kSurface, ray);
    eye.Proceed();
    if (eye.CommittedStatus() != COMMITTED_TRIANGLE_HIT) return 0.0;
    const uint own = eye.CommittedInstanceID();
    float3 n = mul((float3x3)eye.CommittedObjectToWorld3x4(), Surface(eye.CommittedInstanceIndex(), eye.CommittedPrimitiveIndex(), eye.CommittedTriangleBarycentrics()));
    if (!(dot(n, n) > 1e-20)) return 0.0;
    n = normalize(n);
    if (dot(n, ray.Direction) > 0.0) n = normalize(n - ray.Direction * (dot(n, ray.Direction) * 1.02)); // (seen from just past its edge)
    if (debug == 1.0) return float4(n * 0.5 + 0.5, 1.0);
    const float3 from = ray.Direction * eye.CommittedRayT();
    ray.Direction = way = reflect(ray.Direction, n), ray.Origin = from + n * 0.01, ray.TMin = 0.02, ray.TMax = reach;
    // (the car's own pieces are left out: its flat triangles do not lie where its round directions say, and it would be full of itself)
    RayQuery<RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES> q;
    q.TraceRayInline(scene, RAY_FLAG_NONE, 0xFEu & ~own, ray);
    while (q.Proceed())
        if (q.CandidateType() == CANDIDATE_NON_OPAQUE_TRIANGLE && Solid(q.CandidateInstanceIndex(), q.CandidatePrimitiveIndex(), q.CandidateTriangleBarycentrics()))
            q.CommitNonOpaqueTriangleHit();
    if (q.CommittedStatus() != COMMITTED_TRIANGLE_HIT) return 0.0;
    const float4 c = Shade(q.CommittedInstanceIndex(), q.CommittedPrimitiveIndex(), q.CommittedTriangleBarycentrics());
    return float4(c.rgb, 1.0) * (1.0 - smoothstep(reach * 0.6, reach, q.CommittedRayT()));
}
// (found by its share: what is not found is GT4's own there)
float4 RtPS(float4 p : SV_Position) : SV_Target
{
    float3 way;
    float4 sum = Traced(p.xy, way);
    if (!any(way)) return sum;
    // where the paint bends, a pixel reflects much of the world: as many rays as it takes, and where it is too much GT4's own soft picture
    const float wide = max(length(ddx_fine(way)), length(ddy_fine(way)));
    const int rays = wide < 0.006 ? 1 : wide < 0.03 ? 2 : 4;
    static const float2 at[4] = { { 0.125, -0.375 }, { -0.125, 0.375 }, { 0.375, 0.125 }, { -0.375, -0.125 } };
    if (rays > 1)
    {
        float3 other;
        [loop] for (int k = 1; k < rays; k++) sum += Traced(p.xy + at[k], other);
        sum /= float(rays);
    }
    sum *= 1.0 - smoothstep(0.1, 0.5, wide);
    return sum;
}

// The cars' shadows, drawn onto the course before the cars are: from what is seen here (its place by the Z buffer: GT4 draws the road
// close by in pieces that are not in the scene) rays go towards the light, two, and four at a shadow's edge. How dark: an instance's own,
// GT4's for that car there
float Shadow(float3 from, float3 way, float tmin, float tmax)
{
    RayDesc ray;
    ray.Origin = from, ray.Direction = way, ray.TMin = tmin, ray.TMax = tmax;
    RayQuery<RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES | RAY_FLAG_FORCE_OPAQUE | RAY_FLAG_ACCEPT_FIRST_HIT_AND_END_SEARCH> q, wall;
    q.TraceRayInline(scene, RAY_FLAG_NONE, 0xFCu, ray);
    q.Proceed();
    if (q.CommittedStatus() != COMMITTED_TRIANGLE_HIT) return 0.0;
    // (a wall between: its far side is not the car's to darken. Not the road itself, which may lie a little over where it is seen)
    ray.TMin = 0.4, ray.TMax = max(q.CommittedRayT(), 0.4);
    wall.TraceRayInline(scene, RAY_FLAG_NONE, 2, ray);
    wall.Proceed();
    return wall.CommittedStatus() == COMMITTED_TRIANGLE_HIT ? 0.0 : float(recs.Load(q.CommittedInstanceIndex() * 32 + 28)) / 255.0;
}
float4 ShadePS(float4 p : SV_Position) : SV_Target
{
    const float d = textures[depths].Load(int3(p.xy, 0)).r, far = deep.x / (d - deep.y);
    if (!(d > 0.0 && far > 0.1 && far < 400.0)) return 0.0;
    const float3 from = float3((first + p.xy * perPixel - skew) * slope, 1.0) * far;
    const float3 a = normalize(cross(sun, abs(sun.y) < 0.9 ? float3(0, 1, 0) : float3(1, 0, 0))), b = cross(sun, a);
    const float tmin = 0.02 + far * 0.002, tmax = min(1.0 + 3.0 / max(sun.y, 0.1), 30.0); // (as far as a car is high)
    static const float2 at[4] = { { 0.35, -0.9 }, { -0.35, 0.9 }, { 0.9, 0.35 }, { -0.9, -0.35 } };
    float dark[2];
    [unroll] for (int k = 0; k < 2; k++) dark[k] = Shadow(from, normalize(sun + (a * at[k].x + b * at[k].y) * 0.012), tmin, tmax);
    float sum = (dark[0] + dark[1]) * 0.5;
    [branch] if (dark[0] != dark[1])
        sum = sum * 0.5 + (Shadow(from, normalize(sun + (a * at[2].x + b * at[2].y) * 0.012), tmin, tmax) + Shadow(from, normalize(sun + (a * at[3].x + b * at[3].y) * 0.012), tmin, tmax)) * 0.25;
    return float4(0, 0, 0, sum);
}
