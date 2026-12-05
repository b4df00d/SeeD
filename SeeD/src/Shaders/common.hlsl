#pragma once

#include "binding.hlsl"
#include "structs.hlsl"
#include "atmosphere.hlsl"

#define PI 3.14159265358979323846f

static float4 complexity[10] =
{
#if 0
	float4(0.0,1.0,0.127,1.0),
	float4(0.0,1.0,0.0,1.0),
	float4(0.046,0.52,0.0,1.0),
	float4(0.215,0.215,0.0,1.0),
	float4(0.52,0.046,0.0,1.0),
	float4(0.7,0.0,0.0,1.0),
	float4(1.0,0.0,0.0,1.0),
	float4(1.0,0.0,0.5,1.0),
	float4(1.0,0.9,0.9,1.0),
	float4(1.0,1.0,1.0,1.0)
#else
    float4(0.0f / 255.0f, 2.0f / 255.0f, 91.0f / 255.0f, 1),
	float4(0.0f / 255.0f, 108.0f / 255.0f, 251.0f / 255.0f, 1),
	float4(0.0f / 255.0f, 221.0f / 255.0f, 221.0f / 255.0f, 1),
	float4(51.0f / 255.0f, 221.0f / 255.0f, 0.0f / 255.0f, 1),
	float4(255.0f / 255.0f, 252.0f / 255.0f, 0.0f / 255.0f, 1),
	float4(255.0f / 255.0f, 180.0f / 255.0f, 0.0f / 255.0f, 1),
	float4(255.0f / 255.0f, 104.0f / 255.0f, 0.0f / 255.0f, 1),
	float4(226.0f / 255.0f, 22.0f / 255.0f, 0.0f / 255.0f, 1),
	float4(191.0f / 255.0f, 0.0f / 255.0f, 83.0f / 255.0f, 1),
	float4(145.0f / 255.0f, 0.0f / 255.0f, 65.0f / 255.0f, 1)
#endif
};

// A normal through a world matrix (column vectors, mul(m, v)): the inverse transpose, as the
// cofactor matrix times sign(det) -- same direction, no inverse needed, unnormalized. Equals
// mul(m, n) up to scale for rotation + uniform scale; differs (correctly) for a non-uniform scale
// (the RC buggy's wheels are squashed to the setup's tire size).
float3 NormalToWorld(float3x3 m, float3 n)
{
    float3 c0 = float3(m[0][0], m[1][0], m[2][0]);
    float3 c1 = float3(m[0][1], m[1][1], m[2][1]);
    float3 c2 = float3(m[0][2], m[1][2], m[2][2]);
    float3 r = n.x * cross(c1, c2) + n.y * cross(c2, c0) + n.z * cross(c0, c1);
    return dot(c0, cross(c1, c2)) >= 0.0f ? r : -r;
}
// max / min column length: 1 for rotation + uniform scale
float MatrixAnisotropy(float3x3 m)
{
    float3 l = float3(length(float3(m[0][0], m[1][0], m[2][0])), length(float3(m[0][1], m[1][1], m[2][1])), length(float3(m[0][2], m[1][2], m[2][2])));
    return max(max(l.x, l.y), l.z) / max(min(min(l.x, l.y), l.z), 1e-20f);
}

float4 QuaternionFromMatrix(const in float3x3 mat)
{
    float4 quat;
    float trace = mat[0][0] + mat[1][1] + mat[2][2] + 1.0f;

    if (trace > 1.0f)
    {
        float k = sqrt(trace) * 2.0f;
        quat.x = mat[2][1] - mat[1][2];
        quat.y = mat[0][2] - mat[2][0];
        quat.z = mat[1][0] - mat[0][1];
        quat.w = trace;

        quat /= k;
    }
    else
    {
        uint x = mat[1][1] > mat[0][0] ? 1 : 0;
        if (mat[2][2] > mat[x][x])
            x = 2;

        const float next[3] = { 1, 2, 0 };
        uint y = next[x];
        uint z = next[y];

        trace = mat[x][x] - mat[y][y] - mat[z][z] + 1.0f;
        float k = sqrt(trace) * 2;

        float tmp[3];
        tmp[x] = trace;
        tmp[y] = mat[y][x] + mat[x][y];
        tmp[z] = mat[z][x] + mat[x][z];

        quat.x = tmp[0];
        quat.y = tmp[1];
        quat.z = tmp[2];
        quat.w = mat[z][y] - mat[y][z];

        quat /= k;
    }
    return quat;
}

float3 Max3(float a, float b, float c)
{
    return max(max(a, b), c);
}

float pow3(float x)
{
    return x * x * x;
}

float dot2(float3 p)
{
    return dot(p, p);
}

// Box-blur average of a single-channel texture around uv, radius texels out in each direction
// (radius=0 degenerates to exactly one SampleLevel, so this is a drop-in replacement with no
// behavior change at the default). Used by terrain height sampling (terrainMeshBake.hlsl,
// terrainmesh.hlsl) to soften banding from low-precision (e.g. 8-bit) imported heightmaps --
// shared here since both files sample through it identically and both already include this file.
float SampleHeightBlurred(Texture2D<float4> tex, SamplerState samp, float2 uv, float2 texel, uint radius)
{
    float sum = 0.0;
    float count = 0.0;
    for (int y = -(int)radius; y <= (int)radius; y++)
    {
        for (int x = -(int)radius; x <= (int)radius; x++)
        {
            sum += tex.SampleLevel(samp, uv + float2(x, y) * texel, 0).x;
            count += 1.0;
        }
    }
    return sum / count;
}

float3 WorldNormal(float3 nrm, float3x3 tbn, float scale)
{
	//nrm = float3(0.5, 0.5, 1);
    float3 tangentSpaceNorm = (nrm * 2 - 1) * scale;
    tangentSpaceNorm.z = 1 - sqrt(tangentSpaceNorm.x * tangentSpaceNorm.x + tangentSpaceNorm.y * tangentSpaceNorm.y);
    float3 worldSpaceNorm = mul(tangentSpaceNorm, tbn);
    return normalize(worldSpaceNorm);
}

// -------- RAND AND NOISE ------------------
//note: uniformly distributed, normalized rand, [0;1[
float Rand(float n)
{
    return frac(sin(dot(n.xx, float2(12.9898, 78.233))) * 43758.5453);
}

float3 Rand(float n, float seed)
{
    float a = Rand(n + seed);
    float b = Rand(n + seed - 0.1);
    float c = Rand(n + seed + 0.2);
    return float3(a, b, c);
}

float3 RandUINT(in uint seed)
{
    uint x = seed;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    float t = sin(x * .000000215453);

    float r = frac(t * 47582.415453);
    float g = frac(t * 14378.5453);
    float b = frac(t * 4375.95453);

    return float3(r, g, b);
}

float Rand(in float3 seed)
{
    uint x = frac(seed.x) * frac(seed.y) * frac(seed.z) * 503285920;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    float t = sin(x * .000000215453);
    return t;

    float r = (t * 1.415453);
    float g = (t * 2.5453);
    float b = (t * 3.95453);

    return frac(r + g + b);

	/*
	float noiseX = (frac(sin(dot(seed.xy, float2(12.9898, 78.233))) * 43758.5453));
	float noiseY = (frac(sin(dot(seed.yz, float2(12.9898, 78.233) * 2.0)) * 43758.5453));
	float noiseZ = (frac(sin(dot(seed.zx, float2(12.9898, 78.233) * 3.0)) * 43758.5453));
	return frac(noiseX + noiseY + noiseZ);
	*/
}

// https://www.shadertoy.com/view/wssfDl
// this noise, including the 5.58... scrolling constant are from Jorge Jimenez
float InterleavedGradientNoise(float2 pixel, int frame)
{
    pixel += (float(frame % 8) * 5.588238f);
    return frac(52.9829189f * frac(0.06711056f * float(pixel.x) + 0.00583715f * float(pixel.y)));
}

float RadicalInverse_VdC(uint bits)
{
    bits = (bits << 16u) | (bits >> 16u);
    bits = ((bits & 0x55555555u) << 1u) | ((bits & 0xAAAAAAAAu) >> 1u);
    bits = ((bits & 0x33333333u) << 2u) | ((bits & 0xCCCCCCCCu) >> 2u);
    bits = ((bits & 0x0F0F0F0Fu) << 4u) | ((bits & 0xF0F0F0F0u) >> 4u);
    bits = ((bits & 0x00FF00FFu) << 8u) | ((bits & 0xFF00FF00u) >> 8u);
    return float(bits) * 2.3283064365386963e-10; // / 0x100000000
}

//function to generate a hammersly low discrepency sequence for importance sampling
float2 Hammersley(uint i, uint N)
{
    return float2(float(i) / float(N), RadicalInverse_VdC(i));
}

// Generates a seed for a random number generator from 2 inputs plus a backoff
uint initRand(uint val0, uint val1, uint backoff = 16)
{
    uint v0 = val0, v1 = val1, s0 = 0;

    [unroll]
    for (uint n = 0; n < backoff; n++)
    {
        s0 += 0x9e3779b9;
        v0 += ((v1 << 4) + 0xa341316c) ^ (v1 + s0) ^ ((v1 >> 5) + 0xc8013ea4);
        v1 += ((v0 << 4) + 0xad90777d) ^ (v0 + s0) ^ ((v0 >> 5) + 0x7e95761e);
    }
    return v0;
}

uint xxhash(in uint p)
{
    const uint PRIME32_2 = 2246822519U, PRIME32_3 = 3266489917U;
    const uint PRIME32_4 = 668265263U,  PRIME32_5 = 374761393U;

    uint h32 = p + PRIME32_5;
    h32 = PRIME32_4 * ((h32 << 17) | (h32 >> (32 - 17)));
    h32 = PRIME32_2 * (h32 ^ (h32 >> 15));
    h32 = PRIME32_3 * (h32 ^ (h32 >> 13));

    return h32 ^ (h32 >> 16);
}

uint xxhash(in uint2 pixel)
{
    uint p = viewContext.frameNumber << 24 | pixel.x << 12 | pixel.y;
    //p += viewContext.frameTime;
    //p = 0 << 20 | pixel.x << 10 | pixel.y;
    return xxhash(p);
}

// Generates a seed for a random number generator from 2 inputs plus a backoff
uint initRand(uint2 pixel)
{
    //pixel *= 0.016612f;
    return xxhash(pixel);
    //return initRand(pixel.x + (uint(viewContext.frameTime) % 123) * 2.621f, pixel.y + (uint(viewContext.frameTime) % 431) * 9.432f, 3);
    //return initRand(pixel.x + viewContext.frameTime, pixel.y + viewContext.frameTime, 3);
    //return initRand(pixel.x, pixel.y, 3);
}

// Takes our seed, updates it, and returns a pseudorandom float in [0..1]
float nextRand(inout uint s)
{
    s = xxhash(s);
    //s = (1664525u * s + 1013904223u);
    //return RadicalInverse_VdC(s);
    return float(s & 0x00FFFFFF) / float(0x01000000);
}

inline float Fade(float t)
{
    // 6t^5 - 15t^4 + 10t^3
    return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f);
}

inline float HashFloat3(in float3 p)
{
    // Simple hash -> [0,1)
    return frac(sin(dot(p, float3(127.1f, 311.7f,  74.7f))) * 43758.5453f);
}

inline float3 Grad3(in float3 p)
{
    // Generate a pseudo-random unit vector from integer corner position
    float h1 = HashFloat3(p + float3(0.0f, 0.0f, 0.0f));
    float h2 = HashFloat3(p + float3(12.9898f, 78.233f, 37.719f));
    float h3 = HashFloat3(p + float3(39.3467f, 11.135f, 83.155f));
    float3 r = float3(h1, h2, h3) * 2.0f - 1.0f;
    // Avoid costly normalize for tiny performance gain; normalizing gives slightly better isotropy
    return normalize(r);
}

float PerlinNoise3(in float3 p)
{
    // Integer lattice points
    float3 Pi = floor(p);
    float3 Pf = p - Pi; // fractional part

    // Compute fade curves for each component
    float3 f = float3(Fade(Pf.x), Fade(Pf.y), Fade(Pf.z));

    // Evaluate gradient dot distance for each of the 8 corners
    float3 c000 = Pi + float3(0.0f, 0.0f, 0.0f);
    float3 c100 = Pi + float3(1.0f, 0.0f, 0.0f);
    float3 c010 = Pi + float3(0.0f, 1.0f, 0.0f);
    float3 c110 = Pi + float3(1.0f, 1.0f, 0.0f);
    float3 c001 = Pi + float3(0.0f, 0.0f, 1.0f);
    float3 c101 = Pi + float3(1.0f, 0.0f, 1.0f);
    float3 c011 = Pi + float3(0.0f, 1.0f, 1.0f);
    float3 c111 = Pi + float3(1.0f, 1.0f, 1.0f);

    float n000 = dot(Grad3(c000), Pf - float3(0.0f, 0.0f, 0.0f));
    float n100 = dot(Grad3(c100), Pf - float3(1.0f, 0.0f, 0.0f));
    float n010 = dot(Grad3(c010), Pf - float3(0.0f, 1.0f, 0.0f));
    float n110 = dot(Grad3(c110), Pf - float3(1.0f, 1.0f, 0.0f));
    float n001 = dot(Grad3(c001), Pf - float3(0.0f, 0.0f, 1.0f));
    float n101 = dot(Grad3(c101), Pf - float3(1.0f, 0.0f, 1.0f));
    float n011 = dot(Grad3(c011), Pf - float3(0.0f, 1.0f, 1.0f));
    float n111 = dot(Grad3(c111), Pf - float3(1.0f, 1.0f, 1.0f));

    // Interpolate along X
    float nx00 = lerp(n000, n100, f.x);
    float nx10 = lerp(n010, n110, f.x);
    float nx01 = lerp(n001, n101, f.x);
    float nx11 = lerp(n011, n111, f.x);

    // Interpolate along Y
    float nxy0 = lerp(nx00, nx10, f.y);
    float nxy1 = lerp(nx01, nx11, f.y);

    // Interpolate along Z
    float nxyz = lerp(nxy0, nxy1, f.z);

    // Result is approximately in [-1,1]
    return nxyz;
}

float PerlinNoise3_Normalized(in float3 p)
{
    // Map [-1,1] -> [0,1]
    return PerlinNoise3(p) * 0.5f + 0.5f;
}


// Jenkins's "one at a time" hash function
uint JenkinsHash(uint x)
{
    x += x << 10;
    x ^= x >> 6;
    x += x << 3;
    x ^= x >> 11;
    x += x << 15;
    return x;
}

// ---- Surface haze maps (structs.hlsl HazeMap / HazeLayer) ----
// A texel holds the highest splatted surface of its layer as a 24-bit quantized world y, so a single
// InterlockedMax keeps the top surface. 0 = none.

float HazeTexelSize(HLSL::HazeLayer layer, uint level)
{
    return level == 0 ? layer.texelSize.x : layer.texelSize.y;
}

int2 HazeOrigin(int4 origins, uint level)
{
    return level == 0 ? origins.xy : origins.zw;
}

int2 HazeCell(float2 worldXZ, float texelSize)
{
    return int2(floor(worldXZ / texelSize));
}

// Toroidal addressing: the window [origin, origin + resolution) maps cell c to texel c mod resolution
bool HazeTexel(int2 cell, int2 origin, uint level, uint resolution, out uint2 texel)
{
    int2 local = cell - origin;
    int res = int(resolution);
    texel = uint2(((cell % res) + res) % res) + uint2(level * resolution, 0);
    return all(local >= 0) && all(local < res);
}

uint HazeQuantize(float worldY)
{
    return max(uint(saturate(worldY / HLSL::HazeHeightRange + 0.5f) * 16777215.0f), 1u);
}

float HazeHeight(uint quantized)
{
    return (float(quantized) / 16777215.0f - 0.5f) * HLSL::HazeHeightRange;
}

// Maps integers to colors using the hash function (generates pseudo-random colors)
float3 HashAndColor(int i)
{
    uint hash = JenkinsHash(i);
    float r = ((hash >> 0) & 0xFF) / 255.0f;
    float g = ((hash >> 8) & 0xFF) / 255.0f;
    float b = ((hash >> 16) & 0xFF) / 255.0f;
    return float3(r, g, b);
}

uint InitRNG(uint2 pixel, uint2 resolution, uint frame)
{
    uint rngState = dot(pixel, uint2(1, resolution.x)) ^ JenkinsHash(frame);
    return JenkinsHash(rngState);
}

float UintToFloat(uint x)
{
    return asfloat(0x3f800000 | (x >> 9)) - 1.f;
}

uint XorShift(inout uint rngState)
{
    rngState ^= rngState << 13;
    rngState ^= rngState >> 17;
    rngState ^= rngState << 5;
    return rngState;
}

float RNG(inout uint rngState)
{
    return UintToFloat(XorShift(rngState));
}


// ----------------- HEMISPHERE ---------------------------------------------
// Utility function to get a vector perpendicular to an input vector 
//    (from "Efficient Construction of Perpendicular Vectors Without Branching")
float3 getPerpendicularVector(float3 u)
{
    float3 a = abs(u);
    uint xm = ((a.x - a.y) < 0 && (a.x - a.z) < 0) ? 1 : 0;
    uint ym = (a.y - a.z) < 0 ? (1 ^ xm) : 0;
    uint zm = 1 ^ (xm | ym);
    return cross(u, float3(xm, ym, zm));
}

float3 getCosHemisphereSample(in uint randSeed, float3 hitNorm)
{
    hitNorm = normalize(hitNorm);
    // Get 2 random numbers to select our sample with
    float2 randVal = float2(nextRand(randSeed), nextRand(randSeed));

    // Cosine weighted hemisphere sample from RNG
    float3 bitangent = getPerpendicularVector(hitNorm);
    float3 tangent = cross(bitangent, hitNorm);
    float r = sqrt(randVal.x);
    float phi = 2.0f * PI * randVal.y;

    // Get our cosine-weighted hemisphere lobe sample direction
    float3 dir = normalize(tangent * (r * cos(phi)) + bitangent * (r * sin(phi)) + hitNorm.xyz * sqrt(1 - randVal.x));
    
    //int3 dirInt = dir * 128;
    //dir = normalize(float3(dirInt));
    
    return dir;
}
// ------------------ DEPTH ----------------------------------
// convert a point from post-projection space into view space
float3 ConvertProjToView(float4 p, HLSL::Camera camera)
{
    p = mul(p, camera.proj_inv);
    return (p.xyz / p.w);
}
// convert a depth value from post-projection space into view space
float ConvertProjDepthToView(float z, HLSL::Camera camera)
{
    return (1.f / (z * camera.proj_inv._34 + camera.proj_inv._44));
}

float4 WorldPosFromDepth(float d, float2 uvCoord, HLSL::Camera camera)
{
    float2 screenPos = uvCoord * 2.0 - 1.0;

	// Invert Y for DirectX-style coordinates.
    screenPos.y = -screenPos.y;
    // depth was rasterised with the jittered projection (meshCommon.hlsli) but viewProj_inv is unjittered
    screenPos -= viewContext.jitter.xy;

	// Unproject the pixel coordinate into a ray.
    float4 world = mul(float4(screenPos, d, 1), camera.viewProj_inv);
    world.xyz /= world.w;
    return world;
}
//Returns World Position of a pixel from clipspace depth map
float4 WorldPosFromDepth(Texture2D<float> depth, float2 uvCoord, float2 resolution, HLSL::Camera camera)
{
    float d = depth.SampleLevel(samplerPoint, uvCoord, 0);
    return WorldPosFromDepth(d, uvCoord, camera);
}

float4 WorldPosFromDepth(RWTexture2D<float> depth, float2 uvCoord, float2 resolution, HLSL::Camera camera)
{
    float d = depth.Load(int2(uvCoord));
    return WorldPosFromDepth(d, uvCoord, camera);
}

float linearZ(float z, float n, float f)
{
    return (n) / (f + z * (n - f));
}

float linearZ01(float z, float n, float f)
{
    return linearZ(z, n, f) / f;
}

float absolutZ(float z, float n, float f)
{
    return (n / z - f) / (n - f);
}

// ----------------- FROXEL ---------------------------------------------
// Froxel depth coordinate <-> view distance along the froxel's ray. Coordinate 1 is froxelsNear and
// the last one the far clip, exponential in between; below 1 it is linear down to the camera
// (continuous, slice 1 covers (0, froxelsNear]). linearZ is the distance / farClip.
float ZToFroxel(float linearZ, float froxelsZSize, float froxelsNear, float farClip)
{
    float distance = linearZ * farClip;
    if (distance < froxelsNear)
        return distance / froxelsNear;
    float B = -log2(linearZ);
    return B * ((froxelsZSize - 1) / log2(froxelsNear / farClip)) + froxelsZSize;
}

float FroxelToZ(float froxelZ, float froxelsZSize, float froxelsNear, float farClip)
{
    if (froxelZ < 1)
        return max(froxelZ, 0.0f) * froxelsNear;
    return exp2((froxelZ - froxelsZSize) * (-log2(froxelsNear / farClip) / (froxelsZSize - 1))) * farClip;
}

// World direction of a froxel column's ray, from its xy only: valid at distance 0 too, where
// normalize(FroxelToWorld - cameraPos) is normalize(0) = NaN
float3 FroxelViewDir(float2 froxelXY, float2 froxelsSizeXY, HLSL::Camera camera)
{
    float2 ndc = (froxelXY + 0.5) / froxelsSizeXY * 2 - 1;
    float4 viewPos = mul(camera.proj_inv, float4(ndc.x, -ndc.y, 1, 1));
    viewPos.xyz /= viewPos.w;
    return normalize(mul(camera.view_inv, float4(viewPos.xyz, 0)).xyz);
}

float3 FroxelToWorld(float3 froxel, float3 froxelsSize, float froxelsNear, HLSL::Camera camera)
{
    float3 viewDir = FroxelViewDir(froxel.xy, froxelsSize.xy, camera);
    float viewDist = FroxelToZ(froxel.z, froxelsSize.z, froxelsNear, camera.farClip);
    return camera.worldPos.xyz + viewDir * viewDist;
}

// Slice k holds the value at froxel coordinate k (FroxelToWorld(k)), and its texel center is at
// (k + 0.5) / size: the +0.5 keeps linear sampling from reading half a slice short.
float3 WorldToFroxelUVW(float3 pixelWorldPos, float3 froxelsSize, float froxelsNear, HLSL::Camera camera)
{
    float4 uvw = mul(camera.viewProj, float4(pixelWorldPos, 1));
    uvw.xyz = uvw.xyz / uvw.w;
    uvw.xy = uvw.xy * 0.5 + 0.5;
    float linearDepth = length(pixelWorldPos - camera.worldPos.xyz) / camera.farClip;
    uvw.z = (ZToFroxel(linearDepth, froxelsSize.z, froxelsNear, camera.farClip) + 0.5) / froxelsSize.z;
    uvw.y = 1-uvw.y;
    return uvw.xyz;
}

float3 WorldTohistoryFroxelUVW(float3 pixelWorldPos, float3 froxelsSize, float froxelsNear, HLSL::Camera camera)
{
    float4 uvw = mul(camera.previousViewProj, float4(pixelWorldPos, 1));
    uvw.xyz = uvw.xyz / uvw.w;
    uvw.xy = uvw.xy * 0.5 + 0.5;
    float linearDepth = length(pixelWorldPos - camera.previousWorldPos.xyz) / camera.farClip;
    uvw.z = (ZToFroxel(linearDepth, froxelsSize.z, froxelsNear, camera.farClip) + 0.5) / froxelsSize.z; // see WorldToFroxelUVW
    uvw.y = 1-uvw.y;
    return uvw.xyz;
}

float3 NDCToFroxel(float3 NDC, float3 pixelWorldPos, HLSL::Camera camera, uint2 resolution, float3 froxelsSize, float froxelsNear, float farClip)
{
    float3 uvw = NDC;
    uvw.xy /= resolution;
    uvw.y = 1 - uvw.y;
    uvw.xy *= froxelsSize.xy;
    float linearDepth = length(pixelWorldPos - camera.worldPos.xyz) / camera.farClip;
    uvw.z = ZToFroxel(linearDepth, froxelsNear, farClip, froxelsSize.z);

    return uvw;
}

// ----------------- LIGHTING ---------------------------------------------
float DistanceFromTriangle(in float3 v1, in float3 v2, in float3 v3, in float3 p)
{
	// prepare data    
    float3 v21 = v2 - v1;
    float3 p1 = p - v1;
    float3 v32 = v3 - v2;
    float3 p2 = p - v2;
    float3 v13 = v1 - v3;
    float3 p3 = p - v3;
    float3 nor = cross(v21, v13);

    return sqrt( // inside/outside test    
		(sign(dot(cross(v21, nor), p1)) +
			sign(dot(cross(v32, nor), p2)) +
			sign(dot(cross(v13, nor), p3)) < 2.0)
		?
		// 3 edges    
		min(min(
			dot2(v21 * saturate(dot(v21, p1) / dot2(v21)) - p1),
			dot2(v32 * saturate(dot(v32, p2) / dot2(v32)) - p2)),
			dot2(v13 * saturate(dot(v13, p3) / dot2(v13)) - p3))
		:
		// 1 face    
		dot(nor, p1) * dot(nor, p1) / dot2(nor)
	);
}

float4 PlaneFromPoints(float3 A, float3 B, float3 C)
{
    float3 N = normalize(cross(B - A, C - A));
    float d = -dot(N, A);
    return float4(N, d);
}

float3 ConstrainToSegment(float3 position, float3 a, float3 b)
{
    float3 ba = b - a;
    float t = dot(position - a, ba) / dot(ba, ba);
    return lerp(a, b, saturate(t));
}

float3 ClosestPointOnLineToSegment(float3 segA, float3 segB, float3 segC, float3 segD)
{
    float3 segDC = segD - segC;
    float lineDirSqrMag = dot(segDC, segDC);
    float3 inPlaneA = segA - ((dot(segA - segC, segDC) / lineDirSqrMag) * segDC);
    float3 inPlaneB = segB - ((dot(segB - segC, segDC) / lineDirSqrMag) * segDC);
    float3 inPlaneBA = inPlaneB - inPlaneA;
    float t = dot(segC - inPlaneA, inPlaneBA) / dot(inPlaneBA, inPlaneBA);
	//t = (inPlaneA != inPlaneB) ? t : 0f; // Zero's t if parallel
    float3 segABtoLineCD = lerp(segA, segB, saturate(t));

    return ConstrainToSegment(segABtoLineCD, segC, segD);
	//return constrainToSegment(segCDtoSegAB, segA, segB);
}

float3 ClosestPointPointCapsule(float3 position, float3 a, float3 b, float r)
{
    float3 pa = position - a;
    float3 ba = b - a;
    float t = saturate(dot(pa, ba) / dot(ba, ba));
    float3 h = lerp(a, b, t);
    float3 ph = h - position;
    float phDist = length(ph);
    ph = ph / phDist;
    float3 p = position + ph * (phDist - r);
    return p;
}

float3 ClosestPointOnPlane(float3 position, float3 a, float3 b, float3 c)
{
    float4 plane = PlaneFromPoints(a, b, c);
    float3 p = position - plane.xyz * dot(position - a, plane.xyz);
    return p;
}

float3 ClosestPointToTriangle(in float3 v1, in float3 v2, in float3 v3, in float3 p)
{
	// prepare data    
    float3 v21 = v2 - v1;
    float3 p1 = p - v1;
    float3 v32 = v3 - v2;
    float3 p2 = p - v2;
    float3 v13 = v1 - v3;
    float3 p3 = p - v3;
    float3 nor = cross(v21, v13);

    float3 q = ClosestPointOnPlane(p, v1, v2, v3);

    if (sign(dot(cross(v21, nor), p1)) +
		sign(dot(cross(v32, nor), p2)) +
		sign(dot(cross(v13, nor), p3)) < 2.0)
    {
		//outside triangle
        float3 q1 = ConstrainToSegment(p, v2, v1);
        float3 q2 = ConstrainToSegment(p, v3, v2);
        float3 q3 = ConstrainToSegment(p, v1, v3);

        float sqDist1 = dot(p, q1);
        float sqDist2 = dot(p, q2);
        float sqDist3 = dot(p, q3);

        if (sqDist1 < sqDist2 && sqDist1 < sqDist3)
            return q1;
        else if (sqDist2 < sqDist1 && sqDist2 < sqDist3)
            return q2;
        else
            return q3;
    }
    else
    {
		// in triangle
        return q;
    }
}

float3 BoxCubeMapLookup(float3 rayOrigin, float3 unitRayDir, float3 boxCenter, float3 boxExtents)
{
	// Based on slab method as described in Real-Time Rendering
	// 16.7.1 (3rd edition).
	// Make relative to the box center.
    float3 p = rayOrigin - boxCenter;

	// The ith slab ray/plane intersection formulas for AABB are:

	// t1 = (-dot(n_i, p) + h_i)/dot(n_i, d) = (-p_i + h_i)/d_i
	// t2 = (-dot(n_i, p) - h_i)/dot(n_i, d) = (-p_i - h_i)/d_i
	// 
	// Vectorize and do ray/plane formulas for every slab together.

    float3 t1 = (-p + boxExtents) / unitRayDir;
    float3 t2 = (-p - boxExtents) / unitRayDir;
	
	// Find max for each coordinate. Because we assume the ray is inside
	// the box, we only want the max intersection parameter.
    float3 tmax = max(t1, t2);

	// Take minimum of all the tmax components:
    float t = min(min(tmax.x, tmax.y), tmax.z);

	// This is relative to the box center so it can be used as a
	// cube map lookup vector.
    return p + t * unitRayDir;

}

//https://gist.github.com/JarkkoPFC/1186bc8a861dae3c8339b0cda4e6cdb3
float4 sphere_screen_extents(in const float3 pos_, in const float rad_, in const float4x4 v2p_)
{
  // calculate horizontal extents
    //assert(v2p_.z.w == 1 && v2p_.w.w == 0);
    float4 res;
    float rad2 = rad_ * rad_, d = pos_.z * rad_;
    float hv = sqrt(pos_.x * pos_.x + pos_.z * pos_.z - rad2);
    float ha = pos_.x * hv, hb = pos_.x * rad_, hc = pos_.z * hv;
    res.x = (ha - d) * v2p_[0][0] / (hc + hb); // left
    res.z = (ha + d) * v2p_[0][0] / (hc - hb); // right

  // calculate vertical extents
    float vv = sqrt(pos_.y * pos_.y + pos_.z * pos_.z - rad2);
    float va = pos_.y * vv, vb = pos_.y * rad_, vc = pos_.z * vv;
    res.y = (va - d) * v2p_[1][1] / (vc + vb); // bottom
    res.w = (va + d) * v2p_[1][1] / (vc - vb); // top
    return res;
}

float4 ScreenSpaceBB(in HLSL::Camera camera, float4 boundingSphere)
{
    //boundingSphere = float4(mul(camera.view, float4(boundingSphere.xyz, 1)).xyz, boundingSphere.w);
    return sphere_screen_extents(boundingSphere.xyz, boundingSphere.w, camera.proj);
}

bool FrustumCulling(in HLSL::Camera camera, float4 boundingSphere)
{
    bool culled = false;
    [unroll]
    for (uint i = 0; i < 6; ++i)
    {
        float distance = dot(camera.planes[i].xyz, boundingSphere.xyz) + camera.planes[i].w;
        culled |= distance < -boundingSphere.w;
    }
    culled &= distance(camera.worldPos.xyz, boundingSphere.xyz) > boundingSphere.w;
    return culled;
}

//https://youtu.be/EtX7WnFhxtQ?si=eUxHtsi2rsHYCWWC&t=1491  Erik Jansson - GPU driven Rendering with Mesh Shaders in Alan Wake 2
// il y a 4 sample plutot que 1 sample du mip du dessus car les 4 corners peuvent etre a cheval entre 2 pixel du sample du dessus
bool OcclusionCulling(in HLSL::Camera camera, float4 boundingSphere)
{
    if (distance(boundingSphere.xyz, camera.worldPos.xyz) < boundingSphere.w) return false; // BS intersecting the camera pos
    
    float4 viewSphere = float4(mul(camera.view, float4(boundingSphere.xyz, 1)).xyz, boundingSphere.w); // assume view matrix is not scaled

    // The screen-space silhouette (sphere_screen_extents) takes sqrt(x*x + z*z - r*r)
    // and sqrt(y*y + z*z - r*r). These go negative -> NaN when the sphere is closer in
    // depth than its own radius (camera near it, possibly off to the side), producing a
    // garbage screen AABB and false culls. Require z > r so both terms stay positive.
    if (viewSphere.z <= boundingSphere.w) return false; // too close to project reliably; keep it

    if (boundingSphere.w / saturate(viewSphere.z) < 0.0025f) return true; // BS too small
    
    float3 sphereClosestPointToCamera = viewSphere.xyz - normalize(viewSphere.xyz) * boundingSphere.w;
    float4 clipSphere = mul(camera.proj, float4(sphereClosestPointToCamera.xyz, 1));
    float fBoundSphereDepth = saturate(clipSphere.z / clipSphere.w + (HLSL::reverseZ ? 0.00005 : - 0.001));
    
    float3 vHZB = float3(viewContext.renderResolution.x, viewContext.renderResolution.y, viewContext.HZBMipCount);
    Texture2D<float> tHZB = ResourceDescriptorHeap[viewContext.HZB];
    float4 vLBRT = ScreenSpaceBB(camera, viewSphere);
    
    float4 vToUV = float4(0.5f, -0.5f, 0.5f, -0.5f);
    float4 vUV = saturate(vLBRT.xwzy * vToUV + 0.5f);
    float4 vAABB = vUV * vHZB.xyxy;
    float2 vExtents = vAABB.zw - vAABB.xy;
    
    float fMipLevel = ceil(log2(max(vExtents.x, vExtents.y)));
    fMipLevel = clamp(fMipLevel, 0.0f, vHZB.z - 1.0f);
    
    // HZB is a conservative min/max reduction; it must be point-sampled. A bilinear
    // sampler averages neighbouring texels and reports a surface closer than the true
    // farthest occluder near depth discontinuities, which falsely culls instances.
    float4 vOcclusionDepth = float4(tHZB.SampleLevel(samplerPointClamp, vUV.xy, fMipLevel),
                                    tHZB.SampleLevel(samplerPointClamp, vUV.zy, fMipLevel),
                                    tHZB.SampleLevel(samplerPointClamp, vUV.zw, fMipLevel),
                                    tHZB.SampleLevel(samplerPointClamp, vUV.xw, fMipLevel));
    
    float fMaxOcclusionDepth = max(max(max(vOcclusionDepth.x, vOcclusionDepth.y), vOcclusionDepth.z), vOcclusionDepth.w);
    bool bCulled = fMaxOcclusionDepth < fBoundSphereDepth;
    
    if(HLSL::reverseZ)
    {
        float fMinOcclusionDepth = min(min(min(vOcclusionDepth.x, vOcclusionDepth.y), vOcclusionDepth.z), vOcclusionDepth.w);
        bCulled = fMinOcclusionDepth > fBoundSphereDepth;
    }
    
    return bCulled;
}


// ------ Panini-------------------------------------

// Back-ported & adapted from the work of the Stockholm demo team - thanks Lasse
float2 Panini_UnitDistance(float2 view_pos)
{
	// Given
	//    S----------- E--X-------
	//    |      ` .  /,�
	//    |-- ---    Q
	//  1 |       ,�/  `
	//    |     ,� /    �
	//    |   ,�  /      `
	//    | ,�   /       .
	//    O`    /        .
	//    |    /         `
	//    |   /         �
	//  1 |  /         �
	//    | /        �
	//    |/_  .  �
	//    P
	//
	// Have E
	// Want to find X
	//
	// First apply tangent-secant theorem to find Q
	//   PE*QE = SE*SE
	//   QE = PE-PQ
	//   PQ = PE-(SE*SE)/PE
	//   Q = E*(PQ/PE)
	// Then project Q to find X

    const float d = 1.0;
    const float view_dist = 2.0;
    const float view_dist_sq = 4.0;

    float view_hyp = sqrt(view_pos.x * view_pos.x + view_dist_sq);

    float cyl_hyp = view_hyp - (view_pos.x * view_pos.x) / view_hyp;
    float cyl_hyp_frac = cyl_hyp / view_hyp;
    float cyl_dist = view_dist * cyl_hyp_frac;

    float2 cyl_pos = view_pos * cyl_hyp_frac;
    return cyl_pos / (cyl_dist - d);
}

float2 Panini_Generic(float2 view_pos, float d)
{
	// Given
	//    S----------- E--X-------
	//    |    `  ~.  /,�
	//    |-- ---    Q
	//    |        ,/    `
	//  1 |      ,�/       `
	//    |    ,� /         �
	//    |  ,�  /           �
	//    |,`   /             ,
	//    O    /
	//    |   /               ,
	//  d |  /
	//    | /                ,
	//    |/                .
	//    P 
	//    |              �
	//    |         , �
	//    +-    �
	//
	// Have E
	// Want to find X
	//
	// First compute line-circle intersection to find Q
	// Then project Q to find X

    float view_dist = 1.0 + d;
    float view_hyp_sq = view_pos.x * view_pos.x + view_dist * view_dist;

    float isect_D = view_pos.x * d;
    float isect_discrim = view_hyp_sq - isect_D * isect_D;

    float cyl_dist_minus_d = (-isect_D * view_pos.x + view_dist * sqrt(isect_discrim)) / view_hyp_sq;
    float cyl_dist = cyl_dist_minus_d + d;

    float2 cyl_pos = view_pos * (cyl_dist / view_dist);
    return cyl_pos / (cyl_dist - d);
}

inline uint3 ModulusUInt(uint3 a, uint3 b)
{
    return a % b;
}


float2 CalcVelocity(float4 newPos, float4 oldPos, float2 viewSize)
{
    oldPos /= oldPos.w;
    oldPos.xy = oldPos.xy * 0.5f + 0.5f;
    oldPos.y = 1 - oldPos.y;
    
    newPos /= newPos.w;
    newPos.xy = newPos.xy * 0.5f + 0.5f;
    newPos.y = 1 - newPos.y;
    
    return (oldPos - newPos).xy;
}

//  !! rip off from microsoft miniengine !!
// https://github.com/GPUOpen-LibrariesAndSDKs/nBodyD3D12/blob/master/MiniEngine/Core/Shaders/PixelPacking.hlsli

// RGBE, aka R9G9B9E5_SHAREDEXP, is an unsigned float HDR pixel format where red, green,
// and blue all share the same exponent.  The color channels store a 9-bit value ranging
// from [0/512, 511/512] which multiplies by 2^Exp and Exp ranges from [-15, 16].
// Floating point specials are not encoded.
uint PackRGBE(float3 rgb)
{
    // To determine the shared exponent, we must clamp the channels to an expressible range
    const float kMaxVal = asfloat(0x477F8000); // 1.FF x 2^+15
    const float kMinVal = asfloat(0x37800000); // 1.00 x 2^-16

    // Non-negative and <= kMaxVal
    rgb = clamp(rgb, 0, kMaxVal);

    // From the maximum channel we will determine the exponent.  We clamp to a min value
    // so that the exponent is within the valid 5-bit range.
    float MaxChannel = max(max(kMinVal, rgb.r), max(rgb.g, rgb.b));

    // 'Bias' has to have the biggest exponent plus 15 (and nothing in the mantissa).  When
    // added to the three channels, it shifts the explicit '1' and the 8 most significant
    // mantissa bits into the low 9 bits.  IEEE rules of float addition will round rather
    // than truncate the discarded bits.  Channels with smaller natural exponents will be
    // shifted further to the right (discarding more bits).
    float Bias = asfloat((asuint(MaxChannel) + 0x07804000) & 0x7F800000);

    // Shift bits into the right places
    uint3 RGB = asuint(rgb + Bias);
    uint E = (asuint(Bias) << 4) + 0x10000000;
    return E | RGB.b << 18 | RGB.g << 9 | (RGB.r & 0x1FF);
}

float3 UnpackRGBE(uint p)
{
    float3 rgb = uint3(p, p >> 9, p >> 18) & 0x1FF;
    return ldexp(rgb, (int)(p >> 27) - 24);
}

// This non-standard variant applies a non-linear ramp to the mantissa to get better precision
// with bright and saturated colors.  These colors tend to have one or two channels that prop
// up the shared exponent, leaving little to no information in the dark channels.
uint PackRGBE_sqrt(float3 rgb)
{
    // To determine the shared exponent, we must clamp the channels to an expressible range
    const float kMaxVal = asfloat(0x477FFFFF); // 1.FFFFFF x 2^+15
    const float kMinVal = asfloat(0x37800000); // 1.000000 x 2^-16

    rgb = clamp(rgb, 0, kMaxVal);

    float MaxChannel = max(max(kMinVal, rgb.r), max(rgb.g, rgb.b));

    // Scaling the maximum channel puts it into the range [0, 1).  It does this by negating
    // and subtracting one from the max exponent.
    float Scale = asfloat((0x7EFFFFFF - asuint(MaxChannel)) & 0x7F800000);
    uint3 RGB = sqrt(rgb * Scale) * 511.0 + 0.5;
    uint E = (0x47000000 - asuint(Scale)) << 4;
    return E | RGB.b << 18 | RGB.g << 9 | RGB.r;
}

float3 UnpackRGBE_sqrt(uint p)
{
    float3 rgb = (uint3(p, p >> 9, p >> 18) & 0x1FF) / 511.0;
    return ldexp(rgb * rgb, (int)(p >> 27) - 15);
}

// The standard 32-bit HDR color format
uint Pack_R11G11B10_FLOAT( float3 rgb )
{
	uint r = (f32tof16(rgb.x) << 17) & 0xFFE00000;
	uint g = (f32tof16(rgb.y) << 6 ) & 0x001FFC00;
	uint b = (f32tof16(rgb.z) >> 5 ) & 0x000003FF;
	return r | g | b;
}

float3 Unpack_R11G11B10_FLOAT( uint rgb )
{
	float r = f16tof32((rgb >> 17) & 0x7FF0);
	float g = f16tof32((rgb >> 6 ) & 0x7FF0);
	float b = f16tof32((rgb << 5 ) & 0x7FE0);
	return float3(r, g, b);
}

// end microsoft miniengine rip off


// octahedron encoding
uint octahedral_32(in float3 nor, uint sh)
{
    nor /= (abs(nor.x) + abs(nor.y) + abs(nor.z));
    nor.xy = (nor.z >= 0.0) ? nor.xy : (1.0 - abs(nor.yx)) * sign(nor.xy);
    float2 v = 0.5 + 0.5 * nor.xy;

    uint mu = (1u << sh) - 1u;
    uint2 d = uint2(floor(v * float(mu) + 0.5));
    return (d.y << sh) | d.x;
}

float3 OctTofloat3(float2 oct)
{
    float2 e = 2.0f * oct - 1.0f;
    
    float3 v = float3(e, 1.0f - abs(e.x) - abs(e.y));
    float t = max(-v.z, 0.0f);
    v.x += (v.x > 0.0f) ? -t : t;
    v.y += (v.y > 0.0f) ? -t : t;
    
    return normalize(v);
}

uint octahedral_32P(in float3 nor, uint sh)
{
    float3 N = nor;
    nor /= (abs(nor.x) + abs(nor.y) + abs(nor.z));
    nor.xy = (nor.z >= 0.0) ? nor.xy : (1.0 - abs(nor.yx)) * sign(nor.xy);
    float2 v = clamp(0.5 + 0.5 * nor.xy, 0, 1);
    
    float m = float((1u << sh) - 1u);
    float2 s = floor(m * v) / m;
    float2 bestP = s;
    float bestCosine = dot(N, OctTofloat3(s));

    for (int i = 0; i <= 1; ++i)
    {
        for (int j = 0; j <= 1; ++j)
        {
            if (i != 0 || j != 0)
            {
                float2 newP = s + float2(i, j) / m;
                float newCosine = dot(N, OctTofloat3(newP));
                if (newCosine > bestCosine)
                {
                    bestCosine = newCosine;
                    bestP = newP;
                }
            }
        }
    }

    uint mu = (1u << sh) - 1u;
    uint2 d = uint2(floor(bestP * float(mu) + 0.5));
    return (d.y << sh) | d.x;
}

float3 i_octahedral_32(uint data, uint sh)
{
    uint mu = (1u << sh) - 1u;
    
    uint2 d = uint2(data, data >> sh) & mu;
    float2 v = float2(d) / float(mu);
    
    v = -1.0 + 2.0 * v;
#if 1
    // Rune Stubbe's version, much faster than original
    float3 nor = float3(v, 1.0 - abs(v.x) - abs(v.y));
    float t = max(-nor.z,0.0);
    nor.x += (nor.x>0.0)?-t:t;
    nor.y += (nor.y>0.0)?-t:t;
#endif
#if 0
    // is there was a copysign() in GLSL...
    float3 nor = float3(v, 1.0 - abs(v.x) - abs(v.y));
    nor.xy -= copysignp(max(-nor.z, 0.0), nor.xy);
#endif
#if 0
    // original
    float3 nor;
    nor.z = 1.0 - abs(v.x) - abs(v.y);
    nor.xy = (nor.z>=0.0) ? v.xy : (1.0-abs(v.yx))*sign(v.xy);
#endif    
    return normalize(nor);
}
// end octahedron encodeing

// The normal gbuffer is R16G16B16A16_FLOAT: store the full-range world normal directly, which is
// also the layout DLSS-RR reads. No pass may rewrite it in place: lighting.hlsl used to decode it
// while its own spatial-reuse neighbours were still reading it, a race that showed as horizontal bands.
float3 StoreNormal(float3 normal)
{
    return normal;
}
float3 ReadNormal(float3 normal)
{
    return normal;
}

struct GBufferCameraData
{
    HLSL::Camera camera;
    float3 worldPos;
    float reverseZ;
    float3 offsetedWorldPos;
    float previousViewDist;
    float3 worldNorm;
    float viewDist;
    float3 viewDir;
    float viewDistDiff;
    uint2 pixel;
    uint2 previousPixel;
    float2 previousUV;
};
bool GetVisibilityNormal(uint2 pixel, out float3 normal);

// withNormal: also fetch worldNorm (the interpolated vertex normal, no normal map) from the visibility
// buffer -- a triangle fetch, so only the callers that use worldNorm / offsetedWorldPos ask for it.
// Without it worldNorm is 0 and offsetedWorldPos is only pulled back toward the camera. There is no
// normal GBuffer to read before DLSS: DLSS-RR's guides are resolved by the DLSS pass itself.
GBufferCameraData GetGBufferCameraData(uint2 pixel, bool withNormal = false)
{
    GBufferCameraData cd;
    
    cd.pixel = pixel;
    
    StructuredBuffer<HLSL::Camera> cameras = ResourceDescriptorHeap[commonResourcesIndices.camerasHeapIndex];
    cd.camera = cameras[0]; //viewContext.cameraIndex];
    
    cd.worldNorm = 0.0f;
    float3 visibilityNormal;
    if (withNormal && GetVisibilityNormal(pixel, visibilityNormal))
        cd.worldNorm = visibilityNormal;
    
    // inverse y depth depth[uint2(launchIndex.x, rtParameters.resolution.y - launchIndex.y)]
    Texture2D<float> depth = ResourceDescriptorHeap[viewContext.depthIndex];
    cd.reverseZ = depth[pixel];
    // +0.5 to land on the pixel CENTRE. The depth being read was rasterised at the
    // centre, so reconstructing from the top-left corner puts every world position
    // half a pixel off -- and on a surface seen at a grazing angle half a pixel is a
    // long way in world space. Every shadow and GI ray starts here, so it showed up
    // as contact shadows sitting a couple of pixels away from the object casting them.
    float3 clipSpace = float3((pixel + 0.5f) * viewContext.renderResolution.zw * 2 - 1, cd.reverseZ);
    clipSpace.y = -clipSpace.y;
    // The depth was rasterised with the jittered projection (meshCommon.hlsli adds jitter.xy in NDC)
    // but viewProj_inv is unjittered: the surface seen at this pixel centre sits at centre - jitter.
    clipSpace.xy -= viewContext.jitter.xy;
    #if 1
    float4 worldSpace = mul(cd.camera.viewProj_inv, float4(clipSpace.x, clipSpace.y, clipSpace.z, 1));
    cd.worldPos = worldSpace.xyz / worldSpace.w;
    #else
    float4 worldSpace = mul(cd.camera.proj_inv, float4(clipSpace.x, clipSpace.y, clipSpace.z, 1));
    worldSpace.xyzw /= worldSpace.w;
    worldSpace = mul(cd.camera.view_inv, worldSpace);
    cd.worldPos = worldSpace.xyz;
    #endif
    
    float3 rayDir = cd.worldPos.xyz - cd.camera.worldPos.xyz;
    cd.viewDist = length(rayDir);
    cd.viewDir = rayDir / cd.viewDist;
    //cd.viewDist = linearZ(cd.reverseZ, cd.camera.nearClip, cd.camera.farClip);
    //cd.viewDist = ConvertProjDepthToView(cd.reverseZ, cd.camera) * 0.03;
    
    //float viewDistSqr = cd.viewDist * cd.viewDist;
    //cd.offsetedWorldPos = cd.worldPos + (cd.worldNorm * (0.0015 * viewDistSqr + 0.001)); // -(cd.viewDir * viewDistSqr * 0.0001);
    
    Texture2D<float2> motionT = ResourceDescriptorHeap[viewContext.motionIndex];
    float2 motion = motionT[pixel.xy];
    //cd.previousPixel = min(max(1, pixel.xy + int2(motion * (viewContext.renderResolution.xy))), (viewContext.renderResolution.xy-1));
    float2 previousPixel = ((pixel.xy+0.5f)*viewContext.renderResolution.zw) + motion;
    //previousPixel = min(max(1, previousPixel), (viewContext.renderResolution.xy-1));
    cd.previousUV = saturate(previousPixel);
    cd.previousPixel = cd.previousUV * viewContext.renderResolution.xy;
    
    Texture2D<float> previousDepth = ResourceDescriptorHeap[viewContext.HZB];
    float3 previousClipSpace = float3(cd.previousUV * 2 - 1, previousDepth[cd.previousPixel]);
    float4 previousWorldSpace = mul(cd.camera.previousViewProj_inv, float4(previousClipSpace.x, -previousClipSpace.y, previousClipSpace.z, 1));
    previousWorldSpace.xyz /= previousWorldSpace.w;
    
    float3 previousRayDir = previousWorldSpace.xyz - cd.camera.previousWorldPos.xyz;
    float previousRayLength = length(previousRayDir);
    //previousRayDir /= previousRayLength;
    
    cd.viewDistDiff = abs(cd.viewDist - previousRayLength);
    cd.previousViewDist = previousRayLength;
    
    if(previousClipSpace.z >= 1.0f)
    {
        const float backgroundDist = 10000.0f;
        cd.viewDist = backgroundDist;
        cd.worldPos = cd.camera.worldPos.xyz + cd.viewDir * backgroundDist;
    }
    
    cd.offsetedWorldPos = cd.worldPos.xyz - cd.viewDir * 0.002 * cd.viewDist + cd.worldNorm * 0.002 * cd.viewDist;
    
    return cd;
}

float Luminance(float3 color)
{
    return dot(float3(0.299, 0.587, 0.114), color);
}

// Exact sRGB transfer functions (IEC 61966-2-1).
// Color textures (albedo, emissive) are stored sRGB-encoded in plain UNORM formats, so they are
// decoded here after sampling; the post process encodes the final image for the UNORM backbuffer.
float3 SRGBToLinear(float3 c)
{
    c = max(c, 0);
    return lerp(pow((c + 0.055) / 1.055, 2.4), c / 12.92, (float3)(c <= 0.04045)); // HLSL 2021: no vector ternary
}
float3 LinearToSRGB(float3 c)
{
    c = saturate(c);
    return lerp(1.055 * pow(c, 1.0 / 2.4) - 0.055, c * 12.92, (float3)(c <= 0.0031308));
}

#include "openpbr.hlsli"

/// ---- mesh vertex / meshlet decode, shared by the mesh shaders (meshCommon.hlsli) and the
// visibility buffer resolve below ---------------------------------------------------------------

// SNORM16 position, local to the mesh AABB. packedPos.x = [x|y<<16], packedPos.y = [z|handedness<<16].
float3 DecodeMeshVertexPosition(HLSL::Mesh m, HLSL::Vertex v)
{
    int3 qi = int3(int(v.packedPos.x << 16) >> 16, int(v.packedPos.x) >> 16, int(v.packedPos.y << 16) >> 16);
    float3 q = max(float3(qi) / 32767.0f, -1.0f);
    return m.aabbMin.xyz + (q * 0.5f + 0.5f) * m.aabbExtent.xyz;
}

// object-space binormal sign (the world-space one also takes the instance's determinant sign)
float DecodeMeshVertexHandedness(HLSL::Vertex v)
{
    return (int(v.packedPos.y) >> 16) >= 0 ? 1.0f : -1.0f;
}

// The three meshlet-local vertex indices of one meshlet triangle (uint8 triplets).
uint3 DecodeMeshletTriangleIndices(uint triangleOffset, uint triangleIndex)
{
    ByteAddressBuffer trianglesData = ResourceDescriptorHeap[commonResourcesIndices.meshletTrianglesHeapIndex];
    uint offset = triangleOffset + triangleIndex * 3;
    uint alignedOffset = offset & ~3;
    uint shift = (offset - alignedOffset) * 8;
    uint2 packedData = trianglesData.Load2(alignedOffset);
    // Funnel-shift the 3 index bytes down to bit 0 (HLSL shifts are mod-32: guard shift==0).
    uint tri3 = (packedData.x >> shift) | (shift == 0 ? 0 : packedData.y << (32 - shift));
    return uint3(tri3 & 0xff, (tri3 >> 8) & 0xff, (tri3 >> 16) & 0xff);
}

// ---- visibility buffer -------------------------------------------------------------------------
// The GBuffer pixel shaders (mesh.hlsl, terrainmesh.hlsl) only write which triangle covers the
// pixel: .x instance index, .y meshlet index << VisibilityTriangleBits | triangle within the meshlet.
// Everything else is rebuilt from it: the triangle's vertices, the barycentrics of the camera ray
// through the pixel, and the uv footprint from the rays through the next pixels.

static const uint VisibilityTriangleBits = 7; // HLSL::max_triangles (124) < 128

uint2 PackVisibility(uint instanceIndex, uint meshletIndex, uint triangleIndex)
{
    return uint2(instanceIndex, (meshletIndex << VisibilityTriangleBits) | triangleIndex);
}

struct VisibilityHit
{
    HLSL::Material material;
    uint instanceIndex;
    uint meshletIndex;
    uint triangleIndex;
    float3 position;        // world
    float3 normal;          // interpolated world vertex frame (not normalized)
    float3 tangent;
    float3 bitangent;
    OpenPBRTexCoord uv;
};

// Camera ray through a render-target position (pixels), at the sample the rasterizer used: the
// projection was jittered, viewProj_inv is not (same convention as GetGBufferCameraData).
float3 CameraRayDirection(HLSL::Camera camera, float2 pixelPosition)
{
    float2 ndc = pixelPosition * viewContext.renderResolution.zw * 2.0f - 1.0f;
    ndc.y = -ndc.y;
    ndc -= viewContext.jitter.xy;
    float4 p = mul(camera.viewProj_inv, float4(ndc, 0.5f, 1.0f));
    return normalize(p.xyz / p.w - camera.worldPos.xyz);
}

// Barycentrics (of p1, p2) where the ray meets the triangle's plane, inside the triangle or not
// (the neighbour-pixel rays of the uv footprint may miss it).
float2 RayTriangleBarycentrics(float3 origin, float3 direction, float3 p0, float3 p1, float3 p2)
{
    float3 e1 = p1 - p0;
    float3 e2 = p2 - p0;
    float3 pv = cross(direction, e2);
    float det = dot(e1, pv);
    float invDet = abs(det) > 1.0e-20f ? 1.0f / det : 0.0f;
    float3 tv = origin - p0;
    float3 qv = cross(tv, e1);
    return float2(dot(tv, pv), dot(direction, qv)) * invDet;
}

// The world-space triangle the visibility buffer holds at a pixel (shared by GetVisibilityHit and
// GetVisibilityNormal)
struct VisibilityTriangle
{
    uint instanceIndex;
    uint meshletIndex;
    uint triangleIndex;
    HLSL::Instance instance;
    HLSL::Vertex v0, v1, v2;
    float3 p0, p1, p2;
    float4x4 worldMatrix;
    HLSL::Camera camera;
};
bool LoadVisibilityTriangle(uint2 pixel, out VisibilityTriangle t)
{
    t = (VisibilityTriangle)0;
    Texture2D<float> depth = ResourceDescriptorHeap[viewContext.depthIndex];
    if (depth[pixel] <= 0.0f) // reverse Z: nothing rasterized here
        return false;

    Texture2D<uint2> visibility = ResourceDescriptorHeap[viewContext.visibilityIndex];
    uint2 packed = visibility[pixel];
    t.instanceIndex = packed.x;
    t.meshletIndex = packed.y >> VisibilityTriangleBits;
    t.triangleIndex = packed.y & ((1u << VisibilityTriangleBits) - 1u);
    if (t.instanceIndex >= commonResourcesIndices.instanceCount)
        return false;

    StructuredBuffer<HLSL::Instance> instances = ResourceDescriptorHeap[commonResourcesIndices.instancesHeapIndex];
    StructuredBuffer<HLSL::Mesh> meshes = ResourceDescriptorHeap[commonResourcesIndices.meshesHeapIndex];
    StructuredBuffer<HLSL::Meshlet> meshlets = ResourceDescriptorHeap[commonResourcesIndices.meshletsHeapIndex];
    StructuredBuffer<uint> meshletVertices = ResourceDescriptorHeap[commonResourcesIndices.meshletVerticesHeapIndex];
    StructuredBuffer<HLSL::Vertex> vertices = ResourceDescriptorHeap[commonResourcesIndices.verticesHeapIndex];
    StructuredBuffer<HLSL::Camera> cameras = ResourceDescriptorHeap[commonResourcesIndices.camerasHeapIndex];

    t.instance = instances[t.instanceIndex];
    HLSL::Mesh mesh = meshes[t.instance.meshIndex];
    HLSL::Meshlet meshlet = meshlets[t.meshletIndex];

    uint3 tri = DecodeMeshletTriangleIndices(meshlet.triangleOffset, t.triangleIndex);
    t.v0 = vertices[meshletVertices[meshlet.vertexOffset + tri.x] + mesh.vertexOffset];
    t.v1 = vertices[meshletVertices[meshlet.vertexOffset + tri.y] + mesh.vertexOffset];
    t.v2 = vertices[meshletVertices[meshlet.vertexOffset + tri.z] + mesh.vertexOffset];

    t.worldMatrix = t.instance.unpack(t.instance.current);
    t.p0 = mul(t.worldMatrix, float4(DecodeMeshVertexPosition(mesh, t.v0), 1.0f)).xyz;
    t.p1 = mul(t.worldMatrix, float4(DecodeMeshVertexPosition(mesh, t.v1), 1.0f)).xyz;
    t.p2 = mul(t.worldMatrix, float4(DecodeMeshVertexPosition(mesh, t.v2), 1.0f)).xyz;
    t.camera = cameras[0];
    return true;
}

// Interpolated world vertex normal (normalized, no normal map: == OpenPBRSurface::geometricNormal) at
// a pixel. What GetGBufferCameraData's worldNorm / offsetedWorldPos use.
bool GetVisibilityNormal(uint2 pixel, out float3 normal)
{
    normal = 0.0f;
    VisibilityTriangle t;
    if (!LoadVisibilityTriangle(pixel, t))
        return false;
    float2 b = RayTriangleBarycentrics(t.camera.worldPos.xyz, CameraRayDirection(t.camera, pixel + 0.5f), t.p0, t.p1, t.p2);
    float3 w = float3(1.0f - b.x - b.y, b.x, b.y);
    normal = normalize(NormalToWorld((float3x3)t.worldMatrix, w.x * i_octahedral_32(t.v0.normalOct, 16) + w.y * i_octahedral_32(t.v1.normalOct, 16) + w.z * i_octahedral_32(t.v2.normalOct, 16)));
    return true;
}

bool GetVisibilityHit(uint2 pixel, out VisibilityHit hit)
{
    hit = (VisibilityHit)0;
    VisibilityTriangle t;
    if (!LoadVisibilityTriangle(pixel, t))
        return false;
    hit.instanceIndex = t.instanceIndex;
    hit.meshletIndex = t.meshletIndex;
    hit.triangleIndex = t.triangleIndex;

    StructuredBuffer<HLSL::Material> materials = ResourceDescriptorHeap[commonResourcesIndices.materialsHeapIndex];
    hit.material = materials[t.instance.materialIndex];

    HLSL::Vertex v0 = t.v0, v1 = t.v1, v2 = t.v2;
    float3 p0 = t.p0, p1 = t.p1, p2 = t.p2;
    float4x4 worldMatrix = t.worldMatrix;
    HLSL::Camera camera = t.camera;
    float3 origin = camera.worldPos.xyz;
    float2 b = RayTriangleBarycentrics(origin, CameraRayDirection(camera, pixel + 0.5f), p0, p1, p2);
    float2 bx = RayTriangleBarycentrics(origin, CameraRayDirection(camera, pixel + float2(1.5f, 0.5f)), p0, p1, p2);
    float2 by = RayTriangleBarycentrics(origin, CameraRayDirection(camera, pixel + float2(0.5f, 1.5f)), p0, p1, p2);
    float3 w = float3(1.0f - b.x - b.y, b.x, b.y);

    hit.position = w.x * p0 + w.y * p1 + w.z * p2;

    float2 uv = w.x * v0.uv + w.y * v1.uv + w.z * v2.uv;
    float2 dUVdb1 = v1.uv - v0.uv;
    float2 dUVdb2 = v2.uv - v0.uv;
    float2 uvDdx = dUVdb1 * (bx.x - b.x) + dUVdb2 * (bx.y - b.y);
    float2 uvDdy = dUVdb1 * (by.x - b.x) + dUVdb2 * (by.y - b.y);
    hit.uv = OpenPBRTexCoordGrad(uv, uvDdx, uvDdy);

    // same frame as the mesh shaders' BuildOutputVertex + the pixel shaders' binormal rebuild
    float3x3 rotation = (float3x3)worldMatrix;
    float detSign = determinant(rotation) >= 0.0f ? 1.0f : -1.0f;
    hit.normal = NormalToWorld(rotation, w.x * i_octahedral_32(v0.normalOct, 16) + w.y * i_octahedral_32(v1.normalOct, 16) + w.z * i_octahedral_32(v2.normalOct, 16));
    hit.tangent = mul(rotation, w.x * i_octahedral_32(v0.tangentOct, 16) + w.y * i_octahedral_32(v1.tangentOct, 16) + w.z * i_octahedral_32(v2.tangentOct, 16));
    hit.bitangent = cross(hit.normal, hit.tangent) * (DecodeMeshVertexHandedness(v0) * detSign);
    return true;
}

// The full OpenPBR surface seen at a pixel; the spec defaults (an opaque grey) where nothing was
// rasterized, so callers can stay branch-free on sky pixels.
OpenPBRSurface GetPrimarySurface(uint2 pixel)
{
    VisibilityHit hit;
    if (GetVisibilityHit(pixel, hit))
        return ResolveOpenPBR(hit.material, hit.uv, hit.normal, hit.tangent, hit.bitangent);

    OpenPBRSurface s = (OpenPBRSurface)0;
    s.base_weight = 1.0f;
    s.base_color = 0.8f;
    s.specular_weight = 1.0f;
    s.specular_color = 1.0f;
    s.specular_roughness = 0.3f;
    s.specular_ior = 1.5f;
    s.coat_ior = 1.6f;
    s.fuzz_roughness = 0.5f;
    s.geometry_opacity = 1.0f;
    s.normal = float3(0.0f, 1.0f, 0.0f);
    s.geometricNormal = s.normal;
    return s;
}

// Sky luminance along direction, from the camera's sky-view LUT (see atmosphere.hlsl). The sun disk
// is NOT included: path tracer misses get the sun through next event estimation on the directional
// light, primary sky pixels add SunDiskLuminance themselves.
float3 Sky(float3 direction)
{
    StructuredBuffer<HLSL::Camera> cameras = ResourceDescriptorHeap[commonResourcesIndices.camerasHeapIndex];
    return SkyViewLuminance(viewContext.atmosphere, cameras[viewContext.cameraIndex].worldPos.xyz, direction);
}

// Material, uv and (if needNormal) world vertex normal of a ray-traced triangle hit.
struct RTHit
{
    HLSL::Material material;
    float2 uv;
    float3 normal;
};
RTHit GetRTHit(uint committedInstanceIndex, uint committedPrimitiveIndex, float2 bary, bool needNormal)
{
    RTHit hit;

    // culling.hlsl packs the low-BLAS bit into the 24-bit InstanceID: triangles must be fetched
    // from the LOD the hit BLAS was built from (LOD0 or the coarsest one).
    bool lowLod = (committedInstanceIndex & HLSL::RTInstanceLowLodBit) != 0;
    uint instanceIndex = committedInstanceIndex & ~HLSL::RTInstanceLowLodBit;

    StructuredBuffer<HLSL::Instance> instances = ResourceDescriptorHeap[commonResourcesIndices.instancesHeapIndex];
    HLSL::Instance instance = instances[instanceIndex];

    StructuredBuffer<HLSL::Material> materials = ResourceDescriptorHeap[commonResourcesIndices.materialsHeapIndex];
    hit.material = materials[instance.materialIndex];

    StructuredBuffer<HLSL::Mesh> meshes = ResourceDescriptorHeap[commonResourcesIndices.meshesHeapIndex];
    HLSL::Mesh mesh = meshes[instance.meshIndex];
    StructuredBuffer<HLSL::Vertex> verticesData = ResourceDescriptorHeap[commonResourcesIndices.verticesHeapIndex];
    StructuredBuffer<uint> indicesData = ResourceDescriptorHeap[commonResourcesIndices.indicesHeapIndex];

    uint iBase = committedPrimitiveIndex * 3 + mesh.LODs[lowLod ? mesh.lodCount - 1 : mesh.rtHighLod].indexOffset;
    uint i1 = indicesData[iBase + 0] + mesh.vertexOffset;
    uint i2 = indicesData[iBase + 1] + mesh.vertexOffset;
    uint i3 = indicesData[iBase + 2] + mesh.vertexOffset;

    float3 w = float3(1 - bary.x - bary.y, bary.x, bary.y);
    hit.uv = w.x * verticesData[i1].uv + w.y * verticesData[i2].uv + w.z * verticesData[i3].uv;

    hit.normal = 0;
    if (needNormal)
    {
        float3 normal = w.x * i_octahedral_32(verticesData[i1].normalOct, 16)
                      + w.y * i_octahedral_32(verticesData[i2].normalOct, 16)
                      + w.z * i_octahedral_32(verticesData[i3].normalOct, 16);
        float4x4 worldMatrix = instance.unpack(instance.current);
        hit.normal = normalize(NormalToWorld((float3x3)worldMatrix, normal));
    }
    return hit;
}

// The surface at a ray-traced hit. No tangent frame there yet: no normal map, no anisotropy.
OpenPBRSurface GetRTSurface(uint committedInstanceIndex, uint committedPrimitiveIndex, float2 bary)
{
    RTHit hit = GetRTHit(committedInstanceIndex, committedPrimitiveIndex, bary, true);
    return ResolveOpenPBR(hit.material, OpenPBRTexCoordRay(hit.uv), hit.normal, 0, 0);
}

// Coverage for the alpha-test any-hit shaders: only the opacity, one texture fetch.
float GetRTOpacity(uint committedInstanceIndex, uint committedPrimitiveIndex, float2 bary)
{
    RTHit hit = GetRTHit(committedInstanceIndex, committedPrimitiveIndex, bary, false);
    return OpenPBROpacity(hit.material, OpenPBRTexCoordRay(hit.uv));
}
struct RESTIRRay
{
    float3 Origin;
    float3 Direction;
    float3 HitPosition;
    float3 HitRadiance;
    float3 HitNormal;
    float proba;
};

static const uint octahedralPrecision = 16; //per axis
HLSL::GIReservoirCompressed PackGIReservoir(HLSL::GIReservoir r)
{
    HLSL::GIReservoirCompressed result = (HLSL::GIReservoirCompressed) 0;
    result.color = PackRGBE_sqrt(r.color);
    result.Wcount_W = (asuint(f32tof16(r.Wcount)) << 16) | asuint(f32tof16(log2(r.W)));
    
    // store dist and Wsum in log2 space before converting to half-float
    // this preserves orders-of-magnitude differences (common for distances/weights)
    float distLog = log2(max(r.dist, 1e-6f));
    float WsumLog = log2(max(r.Wsum, 1e-6f));
    result.dist_Wsum = (asuint(f32tof16(distLog)) << 16) | asuint(f32tof16(WsumLog));
    
    result.dir = octahedral_32P(r.dir, octahedralPrecision);
    result.hitNormal = octahedral_32P(r.hitNormal, octahedralPrecision);
    return result;
}

HLSL::GIReservoir UnpackGIReservoir(HLSL::GIReservoirCompressed r)
{
    HLSL::GIReservoir result = (HLSL::GIReservoir)0;
    result.color = UnpackRGBE_sqrt(r.color);
    result.Wcount = f16tof32(r.Wcount_W >> 16u);
    result.W = exp2(f16tof32(r.Wcount_W & 0xffff));
    
    // dist and Wsum were stored in log2 half-floats -> convert back
    float distLog = f16tof32(r.dist_Wsum >> 16u);
    float WsumLog = f16tof32(r.dist_Wsum & 0xffff);
    result.dist = exp2(distLog);
    result.Wsum = exp2(WsumLog);
    
    result.dir = i_octahedral_32(r.dir, octahedralPrecision);
    result.hitNormal = i_octahedral_32(r.hitNormal, octahedralPrecision);
    return result;
}

bool UpdateGIReservoir(inout HLSL::GIReservoir previous, HLSL::GIReservoir current, float rand)
{
    // Canonical weighted reservoir sampling (Chao '82 / ReSTIR streaming update).
    // current.Wsum carries this candidate's resampling weight (pHat / sourcePdf),
    // current.Wcount its sample count (1 for a fresh sample, M for a merged reservoir).
    // The selection probability MUST be based on the resampling weight, not on the
    // target function pHat (== current.W) as it was before, otherwise the estimator
    // is biased towards bright samples and ignores the accumulated history weight.
    previous.Wsum   += current.Wsum;
    previous.Wcount += current.Wcount;

    bool accept = previous.Wsum > 0.0f && (rand * previous.Wsum < current.Wsum);
    if(accept)
    {
        previous.color     = current.color;
        previous.W         = current.W; // target function pHat of the now-selected sample
        previous.dist      = current.dist;
        previous.dir       = current.dir;
        previous.hitNormal = current.hitNormal;
    }
    return accept;
}

void ScaleGIReservoir(inout HLSL::GIReservoir r, uint frameFilteringCount)
{
    if (r.Wcount > frameFilteringCount)
    {
        float factor = max(0, float(frameFilteringCount) / max(r.Wcount, 1.0f));
        //r.W *= factor;
        r.Wsum *= factor;
        r.Wcount *= factor;
    }
}

// ============================================================================
// ReSTIR GI status / TODO.
//   Pass 1 (raytracing2.hlsl) = temporal reuse here + writes the reservoir.
//   Pass 2 (lighting.hlsl)    = spatial reuse, resolve, composite lighted += indirect.
//
//   [x] Reconnection Jacobian for reusing a sample whose origin differs from the
//       current pixel's (see lighting.hlsl spatial loop).
//   [x] Spatial resampling pass over screen-space neighbours (canonical WRS +
//       depth/normal validity + a visibility ray on the selected reconnection).
//   [x] Store the sample-point normal in the reservoir (needed by the Jacobian).
//
//   Still approximate / open:
//   [ ] Store raw incoming radiance Lo instead of the shaded estimate
//       (today HitRadiance = f0*cos0/p0 * Lo, so proba must stay 1).
//   [ ] Set restirRay.proba = the primary BRDF sample pdf p0 (real source pdf).
//       NOTE: only valid once Lo is stored raw - otherwise we divide by pdf twice.
//   [ ] pHat = luminance(f*cos*Lo) RE-EVALUATED at the receiver, and re-evaluate
//       the BRDF at resolve - removes the "similar-surface only" restriction that
//       the spatial depth/normal gates currently enforce.
//   [ ] Unbiased spatial combine (pairwise-MIS / 1/Z) - the current combine is the
//       biased estimator, kept small by the validity gates + visibility ray.
// ============================================================================
// ---- Temporal reprojection validity ------------------------------------
// Reject history that reprojected off-screen (disocclusion at frame edges,
// where previousUV gets saturate-clamped onto an unrelated border pixel) or
// onto a geometrically inconsistent surface. Use a *relative* depth test so
// the rejection threshold is scale independent instead of the old absolute
// (viewDistDiff - 0.001) * 10 form.
// Split out of RESTIR() so the path tracer can evaluate it before its path loop and carry only
// this + the packed previous pixel across the TraceRays, instead of recomputing GBufferCameraData.
float ReprojectionConfidence(in GBufferCameraData cd)
{
    bool  onScreen     = all(cd.previousUV > 0.0f) && all(cd.previousUV < 1.0f);
    float relDepthDiff = cd.viewDistDiff / max(cd.viewDist, 1e-4f);
    return onScreen ? saturate(1.0f - relDepthDiff * 8.0f) : 0.0f;
}

uint PackPixel(uint2 pixel) { return (pixel.y << 16) | (pixel.x & 0xFFFF); }
uint2 UnpackPixel(uint packed) { return uint2(packed & 0xFFFF, packed >> 16); }

bool RESTIR(HLSL::RTParameters rtParameters, inout RESTIRRay restirRay, uint previousReservoirIndex, uint currentReservoirIndex, uint2 pixel, uint2 prevPixel, float reprojectionConfidence, uint seed, float bias)
{
    float confidence   = saturate(reprojectionConfidence - bias); // glossy / secondary-bounce bias

    // History length clamp (M-cap): fewer frames of reuse when confidence is low.
    uint frameFilteringCount = (uint) max(0.0f, confidence * rtParameters.maxFrameFilteringCount);

    RWStructuredBuffer<HLSL::GIReservoirCompressed> previousgiReservoir = ResourceDescriptorHeap[previousReservoirIndex];
    HLSL::GIReservoir r = UnpackGIReservoir(previousgiReservoir[prevPixel.x + prevPixel.y * viewContext.renderResolution.x]);

    // Drop the history on the first frame, after the world was cleared, or whenever it failed validation.
    if (viewContext.frameNumber == 0 || rtParameters.resetHistory || frameFilteringCount == 0)
        r = (HLSL::GIReservoir) 0;
    else
        ScaleGIReservoir(r, frameFilteringCount);

    // ---- New path-traced candidate -----------------------------------------
    float pHat = Luminance(restirRay.HitRadiance.xyz); // target function (proper luma)
    HLSL::GIReservoir newR;
    newR.color  = restirRay.HitRadiance.xyz;
    newR.W      = pHat;
    newR.dir    = restirRay.Direction;
    newR.dist   = length(restirRay.HitPosition - restirRay.Origin);
    newR.Wcount = 1;
    newR.Wsum   = pHat / max(restirRay.proba, 0.00001f); // RIS weight pHat / sourcePdf
    newR.hitNormal = restirRay.HitNormal;

    // Keep the random strictly in [0,1) so the very first candidate is always
    // selected into an empty reservoir (rand * Wsum < Wsum requires rand < 1).
    float rand = clamp(RNG(seed) + rtParameters.reservoirRandBias, 0.0f, 0.999999f);
    bool accept = UpdateGIReservoir(r, newR, rand);

    // ---- Resolve the reservoir back into a radiance estimate ----------------
    // Unbiased contribution weight: UCW = Wsum / (M * pHat_selected).
    // Always resolve (not only on reject) so the accept path stays consistent.
    float ucw = r.Wsum / max(r.Wcount * r.W, 0.00001f);
    restirRay.HitRadiance = r.color * ucw;
    restirRay.Direction   = r.dir;
    restirRay.HitPosition = restirRay.Origin + r.dir * r.dist;

    RWStructuredBuffer<HLSL::GIReservoirCompressed> giReservoir = ResourceDescriptorHeap[currentReservoirIndex];
    giReservoir[pixel.x + pixel.y * viewContext.renderResolution.x] = PackGIReservoir(r);

    return accept;
}

// world space positions
void DrawLine(float3 begin, float3 end)
{
    RWStructuredBuffer<uint> counter = ResourceDescriptorHeap[editorContext.debugVerticesCountHeapIndex];
    uint index = 0;
    counter[0] = 1;
    InterlockedAdd(counter[1], 2, index);
    
    RWStructuredBuffer<HLSL::DebugVertex> debugVertices = ResourceDescriptorHeap[editorContext.debugVerticesHeapIndex];
    HLSL::DebugVertex vertex1;
    HLSL::DebugVertex vertex2;

    vertex1.pos = begin;
    vertex1.color = RandUINT(asuint(Rand(begin)));

    vertex2.pos = end;
    vertex2.color = vertex1.color;

    debugVertices[index] = vertex1;
    debugVertices[index+1] = vertex2;
    
    RWStructuredBuffer<HLSL::IndirectCommand> debugIndirects = ResourceDescriptorHeap[editorContext.debugBufferHeapIndex];
    HLSL::IndirectCommand di = debugIndirects[counter[0]-1];
    
	//di.cbv = debugParameters.cbv;
	//di.index = 0;
    //di.stuff = 0;
	di.drawArguments.InstanceCount = 1;
    di.drawArguments.VertexCountPerInstance = index+2;
	//di.drawArguments.IndexCountPerInstance = index+2;
	//di.drawArguments.StartIndexLocation = 0;
	//di.drawArguments.BaseVertexLocation = 0;
	//di.drawArguments.StartInstanceLocation = 0;
    
    debugIndirects[counter[0]-1] = di;
}

// https://ai.stackexchange.com/questions/14041/how-can-i-derive-the-rotation-matrix-from-the-axis-angle-rotation-vector
// https://en.wikipedia.org/wiki/Rotation_matrix
float4x4 GetMatrix(float3 position, float3 axis, float angle, float scale)
{
    float3 k = axis;
    float oneMinuscosO, cosO, sinO;
    sincos(angle, sinO, cosO);
    oneMinuscosO = 1-cosO;
    
    float4x4 mat;
    
    mat[0][0] = cosO + k.x*k.x*oneMinuscosO;
    mat[1][0] = k.x*k.y*oneMinuscosO - k.z*sinO;
    mat[2][0] = k.x*k.z*oneMinuscosO + k.y*sinO;
    mat[3][0] = 0;
    
    mat[0][1] = k.y*k.x*oneMinuscosO + k.z*sinO;
    mat[1][1] = cosO + k.y*k.y*oneMinuscosO;
    mat[2][1] = k.y*k.z*oneMinuscosO - k.x*sinO;
    mat[3][1] = 0;
    
    mat[0][2] = k.z*k.x*oneMinuscosO - k.y*sinO;
    mat[1][2] = k.z*k.y*oneMinuscosO + k.x*sinO;
    mat[2][2] = cosO + k.z*k.z*oneMinuscosO;
    mat[3][2] = 0;
    
    mat[0][3] = position.x;
    mat[1][3] = position.y;
    mat[2][3] = position.z;
    mat[3][3] = 1;
    
    return mat;
}

// world space positions
void DrawCircle(float3 center, float radius, float3 axis)
{
    #define steps 16.0
    float stepsAngle = (2.0*PI) / steps;
    RWStructuredBuffer<uint> counter = ResourceDescriptorHeap[editorContext.debugVerticesCountHeapIndex];
    uint index = 0;
    counter[0] = 1;
    InterlockedAdd(counter[1], steps*2, index);
    
    float3 color = RandUINT(asuint(Rand(center)));
    
    RWStructuredBuffer<HLSL::DebugVertex> debugVertices = ResourceDescriptorHeap[editorContext.debugVerticesHeapIndex];

    float4 p = float4(radius, 0, 0, 1);
    if(axis.x > 0.66)
        p = float4(0, radius, 0, 1);

    for (float i = 0; i < steps; i++)
    {
        float4x4 mat1 = GetMatrix(center, axis, stepsAngle * i, radius);
        float4x4 mat2 = GetMatrix(center, axis, stepsAngle * (i+1), radius);

        HLSL::DebugVertex vertex1;
        HLSL::DebugVertex vertex2;

        float3 begin = mul(mat1, p).xyz;
        float3 end = mul(mat2, p).xyz;

        vertex1.pos = begin;
        vertex1.color = color;

        vertex2.pos = end;
        vertex2.color = color;

        debugVertices[index + i * 2] = vertex1;
        debugVertices[index + i * 2 + 1] = vertex2;
    }
    
    
    RWStructuredBuffer<HLSL::IndirectCommand> debugIndirects = ResourceDescriptorHeap[editorContext.debugBufferHeapIndex];
    HLSL::IndirectCommand di = debugIndirects[counter[0]-1];
    
	di.drawArguments.InstanceCount = 1;
    di.drawArguments.VertexCountPerInstance = index+steps*2;
    
    debugIndirects[counter[0]-1] = di;
}

void DrawSphere(float3 center, float radius)
{
    DrawCircle(center, radius, float3(1, 0, 0));
    DrawCircle(center, radius, float3(0, 1, 0));
    DrawCircle(center, radius, float3(0, 0, 1));
}


/*
LightComp GetLightComp(in uint globalLightIndex, float3 normal, float3 position, float clipZ, float3 viewDir, bool shadows = true)
{
	//https://www.shadertoy.com/view/ldfGWs
	//https://www.gamedev.net/forums/topic/649245-spherical-area-lights/
	//https://www.shadertoy.com/view/lsfGDN
	//https://wickedengine.net/2017/09/07/area-lights/

    Light currentLight = lights[globals.lightHeapIndex][globalLightIndex];

    LightComp l;
    l.color = currentLight.color;
    l.attenuation = 1;
    l.dir = viewDir;
    l.dist = 1;
    l.ndotl = 1;
    l.reflDir = l.dir;
    l.reflDist = l.dist;
    if (currentLight.lightType == 1) // directionnal
    {
        l.dir = -currentLight.lightsPos.xyz;
        l.dist = 1;
        if (shadows && currentLight.shadowIndex != -1)
        {
            l.attenuation = GetShadow(globalLightIndex, position, clipZ);
        }

        l.ndotl = saturate(dot(normal, l.dir));

        l.reflDir = l.dir;
        l.reflDist = l.dist;

		//l.color *= 0.01;
    }
    else if (currentLight.lightType == 2) // omni
    {
        l.dir = currentLight.lightsPos.xyz - position.xyz;
        l.dist = length(l.dir);
        if (shadows && currentLight.shadowIndex != -1)
        {
            l.attenuation = GetOmniShadow(globalLightIndex, -l.dir, l.dist);
        }

        l.dir = l.dir / l.dist;
        l.ndotl = saturate(dot(normal, l.dir));

        l.reflDir = l.dir;
        l.reflDist = l.dist;

        l.color *= 1 / (l.dist * l.dist + 0.01);
        l.color *= (currentLight.lightsPos.w - l.dist) / currentLight.lightsPos.w;
    }
    else if (currentLight.lightType == 5) // sphere
    {
        l.dir = currentLight.lightsPos.xyz - position.xyz;
        l.dist = length(l.dir);
        if (shadows && currentLight.shadowIndex != -1)
        {
            l.attenuation = GetOmniShadow(globalLightIndex, -l.dir, l.dist);
        }

        l.dir = l.dir - (l.dir / l.dist * currentLight.color.a);
        l.dist = length(l.dir);
        l.dir = l.dir / l.dist;
        l.ndotl = saturate(dot(normal, l.dir));

        l.reflDir = (currentLight.lightsPos.xyz - position.xyz);
        float3 R = reflect(viewDir, normal);
        float3 centerToRay = dot(l.reflDir, R) * R - l.reflDir;
        l.reflDir = l.reflDir + centerToRay * saturate(currentLight.color.a / length(centerToRay));
        l.reflDist = length(l.reflDir);
        l.reflDir = l.reflDir / l.reflDist;

        l.color *= 1 / (l.dist * l.dist + 0.01);
		//l.color *= (currentLight.lightsPos.w - l.dist) / currentLight.lightsPos.w;
    }
    else if (currentLight.lightType == 7) // tube
    {
        float3 p = ClosestPointPointCapsule(position, currentLight.lightsPos.xyz, currentLight.lightsPosEnd.xyz, currentLight.lightsPos.w);
        l.dir = p - position;
        l.dist = length(l.dir);
        l.dir = l.dir / l.dist;
        l.ndotl = saturate(dot(normal, l.dir));
		
        float3 l0 = currentLight.lightsPos.xyz - position;
        float3 l1 = currentLight.lightsPosEnd.xyz - position;
        float lengthL0 = length(l0);
        float lengthL1 = length(l1);
        float NdotL0 = dot(normal, l0) / (2. * lengthL0);
        float NdotL1 = dot(normal, l1) / (2. * lengthL1);
        l.ndotl = (2. * saturate(NdotL0 + NdotL1)) /
			(lengthL0 * lengthL1 + dot(l0, l1) + 2.);
		
		// do a segment segment distance and ...
		// https://zalo.github.io/blog/closest-point-between-segments/
        l.reflDir = ClosestPointOnLineToSegment(position, position + reflect(viewDir, normal) * 1000, currentLight.lightsPos.xyz, currentLight.lightsPosEnd.xyz) - position;
        l.reflDist = length(l.reflDir);
        l.reflDir = l.reflDir / l.reflDist;

        l.color *= 1 / (l.dist * l.dist + 0.01);
    }
    return l;
}
*/