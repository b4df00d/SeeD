#pragma once

// Procedural mesh building shared by the track (Track.h) and the gym (Gym.h): plain vector math, noise,
// the mesh accumulator and what one generation hands to the builder (pure CPU, no ECS), then the
// materials both create.

namespace TrackGen
{
    static constexpr float pi = 3.14159265358979f;

    // Own tiny vector types: plain floats, no hlslpp (its SIMD types and /fp:fast have bitten before).
    struct V2 { float x = 0.0f, y = 0.0f; };
    inline V2 operator+(V2 a, V2 b) { return { a.x + b.x, a.y + b.y }; }
    inline V2 operator-(V2 a, V2 b) { return { a.x - b.x, a.y - b.y }; }
    inline V2 operator-(V2 a) { return { -a.x, -a.y }; }
    inline V2 operator*(V2 a, float s) { return { a.x * s, a.y * s }; }
    inline V2 operator/(V2 a, float s) { return { a.x / s, a.y / s }; }
    inline float Dot(V2 a, V2 b) { return a.x * b.x + a.y * b.y; }
    inline float Cross(V2 a, V2 b) { return a.x * b.y - a.y * b.x; }
    inline float Length(V2 a) { return sqrtf(a.x * a.x + a.y * a.y); }
    inline V2 Normalize(V2 a) { float l = Length(a); return l > 1e-12f ? a / l : V2{ 1.0f, 0.0f }; }
    inline V2 Lerp(V2 a, V2 b, float t) { return a + (b - a) * t; }
    inline V2 Left(V2 v) { return { -v.y, v.x }; }
    inline V2 Rot(V2 v, float a) { float c = cosf(a), s = sinf(a); return { v.x * c - v.y * s, v.x * s + v.y * c }; }

    struct V3 { float x = 0.0f, y = 0.0f, z = 0.0f; };
    inline V3 operator+(V3 a, V3 b) { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
    inline V3 operator-(V3 a, V3 b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
    inline V3 operator-(V3 a) { return { -a.x, -a.y, -a.z }; }
    inline V3 operator*(V3 a, float s) { return { a.x * s, a.y * s, a.z * s }; }
    inline float Dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
    inline V3 Cross(V3 a, V3 b) { return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; }
    inline float Length(V3 a) { return sqrtf(Dot(a, a)); }
    inline V3 Normalize(V3 a) { float l = Length(a); return l > 1e-20f ? a * (1.0f / l) : V3{ 0.0f, 1.0f, 0.0f }; }

    // 2D ground point / direction -> track local 3D
    inline V3 Ground(V2 p, float height) { return { p.x, height, p.y }; }
    inline V3 Flat(V2 d) { return { d.x, 0.0f, d.y }; }
    static const V3 up = { 0.0f, 1.0f, 0.0f };

    inline float Clamp(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }

    // SeeD builds with /fp:fast: no IEEE infinities or NaN tests are relied on. "big" is the
    // "no value yet" sentinel, and finiteness of user data is checked on the bits.
    static constexpr float big = 1e30f;
    inline bool IsFinite(float v)
    {
        uint32_t bits;
        memcpy(&bits, &v, 4);
        return (bits & 0x7F800000u) != 0x7F800000u;
    }

    // lowbias32, from Chris Wellons' "Prospecting for Hash Functions" (nullprogram.com, 2018)
    inline uint Hash(uint x)
    {
        x ^= x >> 16; x *= 0x7feb352du;
        x ^= x >> 15; x *= 0x846ca68bu;
        x ^= x >> 16;
        return x;
    }
    inline float Random01(uint x, uint seed) { return Hash(x ^ Hash(seed)) * (1.0f / 4294967296.0f); }
    inline float Lattice(int x, int y, uint seed) { return Random01((uint)x * 0x8da6b343u ^ Hash((uint)y * 0xd8163841u), seed) * 2.0f - 1.0f; }

    // Value noise in [-1, 1], quintic fade (C2 across cells). It repeats every periodX x periodY cells when given.
    static float Noise(V2 p, uint seed, int periodX = 0, int periodY = 0)
    {
        float fx = floorf(p.x), fy = floorf(p.y);
        int x = (int)fx, y = (int)fy;
        int x1 = periodX > 0 && x + 1 == periodX ? 0 : x + 1, y1 = periodY > 0 && y + 1 == periodY ? 0 : y + 1;
        float tx = p.x - fx, ty = p.y - fy;
        tx = tx * tx * tx * (tx * (tx * 6 - 15) + 10);
        ty = ty * ty * ty * (ty * (ty * 6 - 15) + 10);
        float a = Lattice(x, y, seed) + (Lattice(x1, y, seed) - Lattice(x, y, seed)) * tx;
        float b = Lattice(x, y1, seed) + (Lattice(x1, y1, seed) - Lattice(x, y1, seed)) * tx;
        return a + (b - a) * ty;
    }
    // Octaves of halving amplitude, still in [-1, 1].
    static float Fractal(V2 p, uint seed, uint octaves)
    {
        float sum = 0.0f, amplitude = 1.0f, total = 0.0f;
        for (uint o = 0; o < octaves; o++, amplitude *= 0.5f, p = p * 2.03f)
        {
            sum += Noise(p, seed + o) * amplitude;
            total += amplitude;
        }
        return sum / total;
    }

    struct Issue { V2 pos; uint kind; std::string text; };
    struct Polyline { std::vector<V2> pts; bool closed = false; };

    // ---------------------------------------------------------------------------------------------
    //  Mesh accumulation. Faces are n-gons on a shared position list, each oriented against an
    //  explicit outward hint (front faces are clockwise seen from outside in SeeD; the hint makes that
    //  a non-issue), each with a material and a smoothing group (0 = flat). ToMesh splits by material.
    // ---------------------------------------------------------------------------------------------
    struct MeshSet
    {
        struct Face { uint first; uint count; uint material; int group; V3 normal; };
        std::vector<V3> pos;
        std::vector<Face> faces;
        std::vector<uint> corners;
        std::vector<V2> uvs;
        bool worldUV = false;   // jumps: UVs projected from the position (top-down, or side on steep faces)
        float tile = 1.0f;

        uint Add(V3 p) { pos.push_back(p); return (uint)pos.size() - 1; }

        void AddFace(const uint* idx, const V2* uv, uint count, uint material, int group, V3 hint)
        {
            if (count < 3)
                return;
            V3 p0 = pos[idx[0]];
            V3 n = {};
            for (uint k = 1; k + 1 < count; k++)
                n = n + Cross(pos[idx[k]] - p0, pos[idx[k + 1]] - p0);
            if (Length(n) < 1e-14f)
                return;                                 // degenerate (zero area)
            bool flip = Dot(n, hint) < 0.0f;
            Face f;
            f.first = (uint)corners.size();
            f.count = count;
            f.material = material;
            f.group = group;
            f.normal = flip ? -n : n;
            for (uint k = 0; k < count; k++)
            {
                uint j = flip ? count - 1 - k : k;
                corners.push_back(idx[j]);
                uvs.push_back(uv ? uv[j] : V2{});
            }
            faces.push_back(f);
        }
        void AddQuad(uint a, uint b, uint c, uint d, V2 ua, V2 ub, V2 uc, V2 ud, uint material, int group, V3 hint)
        {
            uint idx[4] = { a, b, c, d };
            V2 uv[4] = { ua, ub, uc, ud };
            AddFace(idx, uv, 4, material, group, hint);
        }
        bool Uses(uint material) const
        {
            for (const Face& f : faces)
                if (f.material == material)
                    return true;
            return false;
        }

        // The faces of one material as an engine mesh, centred on its bounds (centre = where the
        // entity goes). Smooth normals average every face of the group, whatever its material.
        bool ToMesh(uint material, MeshLoader::MeshOriginal& out, V3& centre) const
        {
            struct Key
            {
                uint pos; uint group; float u, v;
                bool operator==(const Key& o) const { return pos == o.pos && group == o.group && u == o.u && v == o.v; }
            };
            struct KeyHash
            {
                size_t operator()(const Key& k) const
                {
                    size_t h = std::hash<uint>()(k.pos) * 0x9E3779B97F4A7C15ull;
                    h ^= std::hash<uint>()(k.group) + 0x7F4A7C15ull + (h << 6) + (h >> 2);
                    h ^= std::hash<float>()(k.u) + (h << 6) + (h >> 2);
                    h ^= std::hash<float>()(k.v) + (h << 6) + (h >> 2);
                    return h;
                }
            };

            std::unordered_map<uint64_t, V3> smooth;    // (pos, group) -> summed area-weighted normals
            for (const Face& f : faces)
            {
                if (f.group <= 0)
                    continue;
                for (uint k = 0; k < f.count; k++)
                {
                    uint64_t key = ((uint64_t)corners[f.first + k] << 32) | (uint)f.group;
                    smooth[key] = smooth[key] + f.normal;
                }
            }

            std::vector<V3> P, N, T, B;
            std::vector<V2> UV;
            std::vector<uint> indices;
            std::unordered_map<Key, uint, KeyHash> remap;
            for (uint fi = 0; fi < (uint)faces.size(); fi++)
            {
                const Face& f = faces[fi];
                if (f.material != material)
                    continue;
                V3 fn = Normalize(f.normal);
                uint local[64];
                uint count = std::min(f.count, 64u);
                for (uint k = 0; k < count; k++)
                {
                    uint p = corners[f.first + k];
                    V2 uv = uvs[f.first + k];
                    if (worldUV)
                    {
                        V3 q = pos[p];
                        if (fabsf(fn.y) >= 0.5f) uv = { q.x / tile, q.z / tile };
                        else if (fabsf(fn.x) > fabsf(fn.z)) uv = { q.z / tile, q.y / tile };
                        else uv = { q.x / tile, q.y / tile };
                    }
                    Key key = { p, f.group > 0 ? (uint)f.group : (0x80000000u | fi), uv.x, uv.y };
                    auto found = remap.find(key);
                    if (found != remap.end())
                    {
                        local[k] = found->second;
                        continue;
                    }
                    V3 n = fn;
                    if (f.group > 0)
                        n = Normalize(smooth[((uint64_t)p << 32) | (uint)f.group]);
                    uint v = (uint)P.size();
                    P.push_back(pos[p]);
                    N.push_back(n);
                    UV.push_back(uv);
                    T.push_back({});
                    B.push_back({});
                    remap[key] = v;
                    local[k] = v;
                }
                for (uint k = 1; k + 1 < count; k++)
                {
                    uint i0 = local[0], i1 = local[k], i2 = local[k + 1];
                    indices.push_back(i0);
                    indices.push_back(i1);
                    indices.push_back(i2);
                    V3 e1 = P[i1] - P[i0], e2 = P[i2] - P[i0];
                    V2 d1 = UV[i1] - UV[i0], d2 = UV[i2] - UV[i0];
                    float r = d1.x * d2.y - d2.x * d1.y;
                    if (fabsf(r) < 1e-12f)
                        continue;
                    float inv = 1.0f / r;
                    V3 t = (e1 * d2.y - e2 * d1.y) * inv;
                    V3 b = (e2 * d1.x - e1 * d2.x) * inv;
                    for (uint c : { i0, i1, i2 })
                    {
                        T[c] = T[c] + t;
                        B[c] = B[c] + b;
                    }
                }
            }
            if (indices.empty())
                return false;

            V3 mn = P[0], mx = P[0];
            for (const V3& p : P)
            {
                mn = { std::min(mn.x, p.x), std::min(mn.y, p.y), std::min(mn.z, p.z) };
                mx = { std::max(mx.x, p.x), std::max(mx.y, p.y), std::max(mx.z, p.z) };
            }
            centre = (mn + mx) * 0.5f;

            out.vertices.resize(P.size());
            for (uint i = 0; i < (uint)P.size(); i++)
            {
                V3 n = N[i];
                V3 t = T[i] - n * Dot(n, T[i]);
                if (Length(t) < 1e-8f)
                    t = Cross(fabsf(n.y) < 0.9f ? up : V3{ 1, 0, 0 }, n);
                t = Normalize(t);
                float handed = Dot(Cross(n, t), B[i]) < 0.0f ? -1.0f : 1.0f;
                V3 b = Cross(n, t) * handed;
                V3 p = P[i] - centre;
                Vertex& v = out.vertices[i];
                v = {};
                v.px = p.x; v.py = p.y; v.pz = p.z;
                v.nx = n.x; v.ny = n.y; v.nz = n.z;
                v.tx = t.x; v.ty = t.y; v.tz = t.z;
                v.bx = b.x; v.by = b.y; v.bz = b.z;
                v.u = UV[i].x; v.v = UV[i].y;
                v.u1 = v.u; v.v1 = v.v;
            }
            out.indices = indices;
            V3 half = (mx - mn) * 0.5f;
            out.boundingSphere = float4(0.0f, 0.0f, 0.0f, std::max(Length(half), 1e-3f));
            return true;
        }
    };

    struct Piece
    {
        std::string name;
        MeshSet mesh;
        bool collider = true;
        // When set, the collider is not the mesh but one convex copy of hull (material 0) at each
        // hullAt: a hull is one GJK test where its triangles were dozens.
        MeshSet hull;
        std::vector<V3> hullAt;
    };

    struct JumpPreview
    {
        uint index = 0;
        V2 corners[4];
        V2 centre;
        V2 dir;
    };

    // A lap gate (StartLine / Checkpoint): centred on pos, across the road, driven through along dir.
    struct Gate { V2 pos, dir; float halfWidth = 0.0f; };

    // A light the builder spawns as a transient child (the gym's sun).
    struct LightSpec
    {
        V3 pos;
        V3 dir;                 // direction the light travels (directional lights)
        uint type = 2;          // HLSL::LightType: 0 directional, 1 spot, 2 point
        V3 color = { 1, 1, 1 };
        float power = 1.0f;     // point: watts, directional: irradiance
        float size = 0.0f;      // point: radius, directional: angular size (radians)
        bool shadow = true;
    };

    // Everything one generation produces: the meshes (when asked for) and what the editor draws.
    struct Build
    {
        std::vector<Gate> checkpoints;      // in lap order, after the start line
        std::vector<LightSpec> lights;
        bool ok = false;
        std::string message;
        // resampled centerline
        std::vector<V2> pts, tans, nors;
        std::vector<float> hws, curv;
        std::vector<float> heights;         // of the samples, above the track's plane. Empty: a flat track
        std::vector<float> pointArc;        // per clicked point: arc length where the centerline passes it
        bool cyclic = false;
        float ds = 0.0f;
        float total = 0.0f;
        float minRadius = 0.0f;
        // editor preview
        std::vector<Polyline> walls;        // shared cell walls (centerlines of the wall)
        std::vector<uint> wallTypes;        // per wall: its BorderType, borderNone = hidden
        std::vector<Polyline> curbLines;    // stripe curbs, along their outer edge
        std::vector<V3> discs;              // marker discs: x, y, radius
        std::vector<V3> relief;             // potholes and bumps: x, y, radius (negative = pothole)
        std::vector<JumpPreview> jumps;
        bool hasStart = false;
        V2 startPos, startDir;
        float startHalfWidth = 0.0f;
        V2 areaMin, areaMax;                // the carpet strips
        std::vector<float> carpetHeights;   // their collider: carpetSamples^2 heights over areaMin..areaMax, one Jolt height field (no seams)
        uint carpetSamples = 0;
        std::vector<Issue> issues;
        double milliseconds = 0.0;
        // geometry
        std::vector<Piece> pieces;
    };

}

static Components::Handle<Components::Shader> MakeDefaultMeshShader()
{
    World::Entity shaderEnt;
    shaderEnt.Make(Components::Shader::mask);
    auto& sh = shaderEnt.Get<Components::Shader>();
    sh.id = assetLibrary.Add("src\\Shaders\\mesh.hlsl|DefaultG", "src\\Shaders\\mesh.hlsl|DefaultG");
    strcpy_s(sh.path, ECS_SHADER_PATH, "src\\Shaders\\mesh.hlsl|DefaultG");
    return Components::Handle<Components::Shader>{ shaderEnt };
}

static Components::Handle<Components::Material> MakeTrackMaterial(const char* name, Components::Handle<Components::Shader> shader,
                                                                  float3 color, float roughness, float metalness)
{
    World::Entity e;
    e.Make(Components::Material::mask | Components::Name::mask, name);
    auto& m = e.Get<Components::Material>();
    m.shader = shader;
    m.baseColor = color;
    m.specularRoughness = roughness;
    m.baseMetalness = metalness;
    return Components::Handle<Components::Material>{ e };
}
