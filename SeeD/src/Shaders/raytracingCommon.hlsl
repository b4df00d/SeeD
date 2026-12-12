#pragma once
//#include "common.hlsl"

#define SHADOW_RAY_INDEX                1

struct [raypayload] RayPayload
{
    float hitDistance       : read(caller) : write(closesthit, miss);
    uint instanceID         : read(caller) : write(closesthit);
    uint primitiveIndex     : read(caller) : write(closesthit);
    uint geometryIndex      : read(caller) : write(closesthit);
    float2 barycentrics     : read(caller) : write(closesthit);

    bool Hit() { return hitDistance > 0.0f; }
    bool IsFrontFacing() { return asuint(hitDistance) & 0x1; }
};

struct [raypayload] ShadowRayPayload
{
    float3 visibility       : read(caller, anyhit) : write(caller, closesthit, anyhit);
    // shadow rays skip the closest-hit shader: reaching the miss shader is the only
    // signal that the ray was NOT occluded
    uint missed             : read(caller) : write(caller, miss);
};

struct Attributes
{
    float2 uv;
};

#define FLT_MAX 3.402823466e+38f
#define M_PI 3.141592653589f
// PIs
#ifndef PI
#define PI 3.141592653589f
#endif

#ifndef TWO_PI
#define TWO_PI (2.0f * PI)
#endif

#ifndef ONE_OVER_PI
#define ONE_OVER_PI (1.0f / PI)
#endif

#ifndef ONE_OVER_TWO_PI
#define ONE_OVER_TWO_PI (1.0f / TWO_PI)
#endif

float square(float value)
{
    return value*value;
}

float luminance(float3 rgb)
{
    return dot(rgb, float3(0.2126f, 0.7152f, 0.0722f));
}

float3 GetPerpendicularVector(float3 u)
{
    float3 a = abs(u);
    uint xm = ((a.x - a.y) < 0 && (a.x - a.z) < 0) ? 1 : 0;
    uint ym = (a.y - a.z) < 0 ? (1 ^ xm) : 0;
    uint zm = 1 ^ (xm | ym);
    return cross(u, float3(xm, ym, zm));
}

// Clever offset_ray function from Ray Tracing Gems chapter 6
// Offsets the ray origin from current position p, along normal n (which must be geometric normal)
// so that no self-intersection can occur.
float3 OffsetRay(const float3 p, const float3 n)
{
    static const float origin = 1.0f / 32.0f;
    static const float float_scale = 1.0f / 65536.0f;
    static const float int_scale = 256.0f;

    int3 of_i = int3(int_scale * n.x, int_scale * n.y, int_scale * n.z);

    float3 p_i = float3(asfloat(asint(p.x) + ((p.x < 0) ? -of_i.x : of_i.x)), asfloat(asint(p.y) + ((p.y < 0) ? -of_i.y : of_i.y)), asfloat(asint(p.z) + ((p.z < 0) ? -of_i.z : of_i.z)));

    return float3(abs(p.x) < origin ? p.x + float_scale * n.x : p_i.x, abs(p.y) < origin ? p.y + float_scale * n.y : p_i.y, abs(p.z) < origin ? p.z + float_scale * n.z : p_i.z);
}

// Bounce heatmap visualization: https://developer.nvidia.com/blog/profiling-dxr-shaders-with-timer-instrumentation/
inline float3 Temperature(float t)
{
    const float3 c[10] = { float3(0.0f / 255.0f, 2.0f / 255.0f, 91.0f / 255.0f),    float3(0.0f / 255.0f, 108.0f / 255.0f, 251.0f / 255.0f),
                           float3(0.0f / 255.0f, 221.0f / 255.0f, 221.0f / 255.0f), float3(51.0f / 255.0f, 221.0f / 255.0f, 0.0f / 255.0f),
                           float3(255.0f / 255.0f, 252.0f / 255.0f, 0.0f / 255.0f), float3(255.0f / 255.0f, 180.0f / 255.0f, 0.0f / 255.0f),
                           float3(255.0f / 255.0f, 104.0f / 255.0f, 0.0f / 255.0f), float3(226.0f / 255.0f, 22.0f / 255.0f, 0.0f / 255.0f),
                           float3(191.0f / 255.0f, 0.0f / 255.0f, 83.0f / 255.0f),  float3(145.0f / 255.0f, 0.0f / 255.0f, 65.0f / 255.0f) };

    const float s = t * 10.0f;

    const int cur = int(s) <= 9 ? int(s) : 9;
    const int prv = cur >= 1 ? cur - 1 : 0;
    const int nxt = cur < 9 ? cur + 1 : 9;

    const float blur = 0.8f;

    const float wc = smoothstep(float(cur) - blur, float(cur) + blur, s) * (1.0f - smoothstep(float(cur + 1) - blur, float(cur + 1) + blur, s));
    const float wp = 1.0f - smoothstep(float(cur) - blur, float(cur) + blur, s);
    const float wn = smoothstep(float(cur + 1) - blur, float(cur + 1) + blur, s);

    const float3 r = wc * c[cur] + wp * c[prv] + wn * c[nxt];
    return float3(clamp(r.x, 0.0f, 1.0f), clamp(r.y, 0.0f, 1.0f), clamp(r.z, 0.0f, 1.0f));
}

inline float3 BounceHeatmap(uint bounce)
{
    switch (bounce)
    {
    case 0:
        return float3(0.0f, 0.0f, 1.0f);
    case 1:
        return float3(0.0f, 1.0f, 0.0f);
    default:
        return float3(1.0f, 0.0f, 0.0f);
    }
}

// Decodes light vector and distance from Light structure based on the light type.
// 'irradiance' is the *base* (distance-independent) radiometric weight and is what the RIS
// resampling target PDF should use. 'lightFalloff' carries the 1/d^2 (and range) distance
// attenuation and must be multiplied into the final shading AFTER a light has been selected.
// Keeping the falloff out of 'irradiance' is deliberate: if it were baked in here it would end
// up in both the RIS target PDF and the final term and cancel exactly (f / pHat == 1), so the
// per-light distance attenuation would be invisible in the image.
void GetLightData(HLSL::Light light, float3 surfacePos, float2 rand2, bool enableSoftShadows, out float3 incidentVector, out float lightDistance, out float irradiance, out float lightFalloff)
{
    incidentVector = 0;
    float halfAngularSize = 0;
    irradiance = 0;
    lightDistance = 0;
    lightFalloff = 1.0f;

    if (light.type == HLSL::LightType::Directional)
    {
        if (enableSoftShadows)
        {
            float3 bitangent = normalize(GetPerpendicularVector(light.dir.xyz));
            float3 tangent = cross(bitangent, light.dir.xyz);

            float angle = rand2.x * 2.0f * M_PI;
            float distance = sqrt(rand2.y);

            incidentVector = light.dir.xyz + (bitangent * sin(angle) + tangent * cos(angle)) * tan(light.size) * distance;
            incidentVector = normalize(incidentVector);
        }
        else
            incidentVector = normalize(light.dir.xyz);

        lightDistance = FLT_MAX;
        halfAngularSize = light.size * 0.5f;
        irradiance = light.color.w;
    }
    else if (light.type == HLSL::LightType::Spot || light.type == HLSL::LightType::Point)
    {
        float3 lightToSurface = surfacePos - light.pos.xyz;
        float distance = sqrt(dot(lightToSurface, lightToSurface));
        float rDistance = 1.0f / distance;
        incidentVector = lightToSurface * rDistance;
        lightDistance = distance;

        // Soft shadows: aim the shadow ray at a random point of the sphere (radius = size) on the
        // side facing the surface -- a point of the disk facing it, lifted onto the sphere -- instead
        // of always at its center. The disk alone sits inside whatever encloses the light's center
        // (a lamp shade the sphere pokes out of): every ray was blocked there. Falloff/cone below
        // keep using the center so only visibility gets the penumbra.
        if (enableSoftShadows && light.size > 0)
        {
            float3 bitangent = normalize(GetPerpendicularVector(incidentVector));
            float3 tangent = cross(bitangent, incidentVector);
            float angle = rand2.x * 2.0f * M_PI;
            float sphereRadius = min(light.size, distance * 0.99f);
            float radius = sqrt(rand2.y) * sphereRadius;
            float3 samplePos = light.pos.xyz + (bitangent * sin(angle) + tangent * cos(angle)) * radius
                             + incidentVector * sqrt(sphereRadius * sphereRadius - radius * radius);
            float3 sampleToSurface = surfacePos - samplePos;
            lightDistance = length(sampleToSurface);
            incidentVector = sampleToSurface / lightDistance;
        }

        // Irradiance from a point light of radiant power P watts is P / (4*pi*d^2).
        // This used to be 10/d^2 clamped at 100 -- off by 4*pi*10 and discontinuous.
        // max(d^2, size^2) keeps it finite inside the light's own radius instead of
        // relying on a clamp to hide the singularity.
        float softenedDistanceSquared = max(dot(lightToSurface, lightToSurface), square(light.size));
        float attenuation = 1.0f / (4.0f * M_PI * softenedDistanceSquared);
        if (light.range > 0)
        {
            float d2 = square(distance / light.range);
            attenuation *= square(saturate(1.0f - square(d2)));   // (1 - (d/range)^4)^2
        }

        float spotlight = 1.0f;
        if (light.type == HLSL::LightType::Spot)
        {
            float LdotD = dot(lightToSurface * rDistance, light.dir.xyz);
            float directionAngle = acos(LdotD);
            // light.angle is the OUTER cone half-angle in radians. It used to be
            // compared in radians while the editor authored degrees, so every spot
            // was effectively fully lit. SeeD has no separate inner cone yet, so the
            // edge softens over the outer fifth of the cone.
            spotlight = 1.0f - smoothstep(light.angle * 0.8f, light.angle, directionAngle);
            //if (spotlight == 0) return;
        }

        irradiance = light.color.w;

        // size is the emitter's physical radius, used for soft shadows only. It used
        // to also rewrite irradiance as a solid-angle integral, which already carries
        // its own 1/d^2 -- so with the attenuation above it counted distance twice and
        // a light with any radius fell off as 1/d^4. A sphere light of the same power
        // produces the same irradiance as a point one for d > r, so there is nothing
        // to substitute here.
        if (light.size > 0)
            halfAngularSize = atan(min(light.size * rDistance, 1.0f));

        // Spotlight cone is part of the base weight (it is angular, not distance based), but the
        // distance attenuation is returned separately so callers apply it once after RIS selection.
        irradiance *= spotlight;
        lightFalloff = attenuation;
    }
    else
        return;
}

// Casts a shadow ray and returns true if light is not occluded ie. it hits nothing
// Note that we use dedicated hit group with simpler shaders for shadow rays
float3 CastShadowRay(RaytracingAccelerationStructure accelerationStructure, float3 hitPosition, float3 surfaceNormal, float3 directionToLight, float tracingDistance, uint instanceMask = 0xFF)
{
    // No need to cast shadow rays for back-facing primitives if there is no transmission
    if (!rtParameters.enableTransmission && dot(surfaceNormal, directionToLight) < 0)
        return float3(0, 0, 0);

    RayDesc ray;
    ray.Origin = OffsetRay(hitPosition, surfaceNormal);
    ray.Direction = directionToLight;
    ray.TMin = 0.0f;
    ray.TMax = tracingDistance;

    ShadowRayPayload payload;
    payload.visibility = float3(1.0f, 1.0f, 1.0f);
    payload.missed = 0;

    // Cull backfaces : the ray origin can be inside the geometry when reconstructed from the gbuffer,
    // without culling the ray hits the backface of its own surface and wrongly shadows the pixel
    uint rayFlags = RAY_FLAG_ACCEPT_FIRST_HIT_AND_END_SEARCH
                  | RAY_FLAG_SKIP_CLOSEST_HIT_SHADER
                  | ((!rtParameters.enableBackFaceCull) ? RAY_FLAG_NONE : RAY_FLAG_CULL_BACK_FACING_TRIANGLES);

#if DISABLE_BACK_FACE_CULLING
    rayFlags &= (~RAY_FLAG_CULL_BACK_FACING_TRIANGLES);
#endif // DISABLE_BACK_FACE_CULLING
    //rayFlags &= (~RAY_FLAG_FORCE_OPAQUE);
    TraceRay(accelerationStructure, rayFlags, instanceMask, SHADOW_RAY_INDEX, 0, SHADOW_RAY_INDEX, ray, payload);

    return payload.missed ? payload.visibility : float3(0, 0, 0);
}

// Samples a random light from the pool of all lights using RIS (Resampled Importance Sampling)
// -------------------------------------------------------------------------
//    Light sampling (next event estimation)
// -------------------------------------------------------------------------
// One light sample per shading point, picked by RIS among candidates drawn from a mixture: the analytic
// lights uniformly, the emissive triangles (emissiveTriangles.hlsl) in proportion to their power.
// The RIS target is the luminance of the unshadowed radiance before the BSDF.

#define LIGHT_EMISSIVE_BIT 0x80000000u

struct LightSample
{
    float3 direction;   // toward the light
    float distance;     // to the sampled point, FLT_MAX for a directional light
    float3 radiance;    // unshadowed, before the BSDF, divided by the probability of this sample
    bool castShadow;
    float lightPdf;     // solid-angle pdf for MIS (EmissiveTriangleLightPdf), 0: a light BSDF rays never hit
};

// How SampleLight splits its candidates between the two pools
struct LightPools
{
    uint triangleCount;
    float totalPower;
    float analyticProbability;
};

LightPools GetLightPools()
{
    RWStructuredBuffer<uint> emissiveCounter = ResourceDescriptorHeap[rtParameters.emissiveCounterIndex];
    RWStructuredBuffer<float> cdf = ResourceDescriptorHeap[rtParameters.emissiveCdfIndex];
    LightPools pools;
    pools.triangleCount = emissiveCounter[0];
    pools.totalPower = pools.triangleCount > 0 ? cdf[pools.triangleCount - 1] : 0.0f;
    if (!(pools.totalPower > 0.0f))
        pools.triangleCount = 0;
    pools.analyticProbability = pools.triangleCount == 0 ? 1.0f : (commonResourcesIndices.lightCount == 0 ? 0.0f : 0.5f);
    return pools;
}

// The solid-angle pdf of a point of a listed triangle, seen from distance along direction, among SampleLight's
// candidates: the pool, the triangle by power, the point by area. The RIS selection on top is left out, which
// MIS allows: both of its weights are built from these same two pdfs, so they still sum to one.
float EmissiveTriangleLightPdf(uint triangleIndex, float3 direction, float distance, LightPools pools)
{
    RWStructuredBuffer<HLSL::EmissiveTriangle> triangles = ResourceDescriptorHeap[rtParameters.emissiveTrianglesIndex];
    HLSL::EmissiveTriangle tri = triangles[triangleIndex];
    float3 doubleAreaNormal = cross(tri.e1.xyz, tri.e2.xyz);
    float doubleArea = max(length(doubleAreaNormal), 1e-12f);
    float cosLight = max(abs(dot(doubleAreaNormal, direction)) / doubleArea, 1e-6f);
    float areaPdf = (1.0f - pools.analyticProbability) * tri.p0.w / pools.totalPower / (0.5f * doubleArea);
    return areaPdf * distance * distance / cosLight;
}

// Veach's power heuristic, written so an infinite other pdf gives 0 and an infinite own pdf gives 1
float PowerHeuristic(float pdf, float otherPdf)
{
    if (!(pdf > 0.0f))
        return 0.0f;
    float ratio = otherPdf / pdf;
    return 1.0f / (1.0f + ratio * ratio);
}

struct LightCandidate
{
    float3 direction;
    float distance;
    float3 radiance;    // unshadowed, before the BSDF. Emissive triangle: the geometry term alone until picked
    float targetPdf;
    float sourcePdf;
    uint light;         // analytic light index, or emissive triangle index | LIGHT_EMISSIVE_BIT
    float2 barycentrics;
};

LightCandidate AnalyticLightCandidate(uint lightIndex, float3 position, float sourcePdf, inout uint rngState)
{
    StructuredBuffer<HLSL::Light> lights = ResourceDescriptorHeap[commonResourcesIndices.lightsHeapIndex];
    HLSL::Light light = lights[lightIndex];
    float3 incidentVector;
    float lightDistance;
    float irradiance;
    float lightFalloff;
    float2 rand2 = float2(RNG(rngState), RNG(rngState));
    GetLightData(light, position, rand2, rtParameters.enableSoftShadows, incidentVector, lightDistance, irradiance, lightFalloff);

    LightCandidate c;
    c.direction = -incidentVector;
    c.distance = lightDistance;
    c.radiance = light.color.rgb * irradiance * lightFalloff;
    c.targetPdf = Luminance(c.radiance);
    c.sourcePdf = sourcePdf;
    c.light = lightIndex;
    c.barycentrics = 0;
    return c;
}

// A triangle in proportion to its power: the first whose running power exceeds u x the total, searched
// between the guide entries of u's bucket and the next one (emissiveTriangles.hlsl)
uint PickEmissiveTriangle(float u, uint triangleCount)
{
    RWStructuredBuffer<float> cdf = ResourceDescriptorHeap[rtParameters.emissiveCdfIndex];
    RWStructuredBuffer<uint> guide = ResourceDescriptorHeap[rtParameters.emissiveGuideIndex];
    float target = u * cdf[triangleCount - 1];
    uint bucket = min(uint(u * triangleCount), triangleCount - 1);
    uint lo = guide[bucket];
    uint hi = bucket + 1 < triangleCount ? guide[bucket + 1] : triangleCount - 1;
    while (lo < hi)
    {
        uint mid = (lo + hi) / 2;
        if (cdf[mid] <= target)
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo;
}

// A point uniform on the triangle (area measure). Emission is two-sided, as a ray hitting it sees it.
LightCandidate EmissiveTriangleCandidate(uint triangleIndex, float3 position, float pickProbability, float totalPower, inout uint rngState)
{
    RWStructuredBuffer<HLSL::EmissiveTriangle> triangles = ResourceDescriptorHeap[rtParameters.emissiveTrianglesIndex];
    HLSL::EmissiveTriangle tri = triangles[triangleIndex];

    float su = sqrt(RNG(rngState));
    float u2 = RNG(rngState);
    float2 barycentrics = float2(su * (1.0f - u2), su * u2);
    float3 toLight = tri.p0.xyz + barycentrics.x * tri.e1.xyz + barycentrics.y * tri.e2.xyz - position;
    float distanceSquared = max(dot(toLight, toLight), 1e-8f);
    float3 doubleAreaNormal = cross(tri.e1.xyz, tri.e2.xyz);
    float doubleArea = max(length(doubleAreaNormal), 1e-12f);

    LightCandidate c;
    c.distance = sqrt(distanceSquared);
    c.direction = toLight / c.distance;
    float geometry = abs(dot(doubleAreaNormal, c.direction)) / doubleArea / distanceSquared;
    c.radiance = geometry;
    c.targetPdf = tri.p0.w / (0.5f * doubleArea) * geometry; // power / area = luminance of the emission
    c.sourcePdf = pickProbability * tri.p0.w / totalPower / (0.5f * doubleArea);
    c.light = triangleIndex | LIGHT_EMISSIVE_BIT;
    c.barycentrics = barycentrics;
    return c;
}

bool SampleLight(inout uint rngState, float3 position, out LightSample sample)
{
    sample = (LightSample)0;

    uint lightCount = commonResourcesIndices.lightCount;
    LightPools pools = GetLightPools();
    uint triangleCount = pools.triangleCount;
    float totalPower = pools.totalPower;
    float analyticProbability = pools.analyticProbability;
    if (lightCount + triangleCount == 0)
        return false;

    uint candidateCount = triangleCount == 0 ? min(lightCount, RIS_CANDIDATES_LIGHTS) : RIS_CANDIDATES_LIGHTS;

    LightCandidate selected = (LightCandidate)0;
    float weightSum = 0.0f;
    for (uint i = 0; i < candidateCount; i++)
    {
        LightCandidate c;
        if (RNG(rngState) < analyticProbability)
            c = AnalyticLightCandidate(min(uint(RNG(rngState) * lightCount), lightCount - 1), position, analyticProbability / lightCount, rngState);
        else
            c = EmissiveTriangleCandidate(PickEmissiveTriangle(RNG(rngState), triangleCount), position, 1.0f - analyticProbability, totalPower, rngState);

        float weight = c.targetPdf / c.sourcePdf;
        weightSum += weight;
        if (RNG(rngState) * weightSum < weight)
            selected = c;
    }
    if (!(weightSum > 0.0f))
        return false;

    float3 radiance = selected.radiance;
    if (selected.light & LIGHT_EMISSIVE_BIT)
    {
        RWStructuredBuffer<HLSL::EmissiveTriangle> triangles = ResourceDescriptorHeap[rtParameters.emissiveTrianglesIndex];
        HLSL::EmissiveTriangle tri = triangles[selected.light & ~LIGHT_EMISSIVE_BIT];
        RTHit hit = GetRTHit(tri.instanceID, tri.primitiveIndex, selected.barycentrics, false);
        radiance *= OpenPBREmission(hit.material, OpenPBRTexCoordRay(hit.uv));
        sample.castShadow = true;
        sample.lightPdf = EmissiveTriangleLightPdf(selected.light & ~LIGHT_EMISSIVE_BIT, selected.direction, selected.distance, pools);
        selected.distance *= 0.999f; // the shadow ray stops short of the emitter itself
    }
    else
    {
        StructuredBuffer<HLSL::Light> lights = ResourceDescriptorHeap[commonResourcesIndices.lightsHeapIndex];
        HLSL::Light light = lights[selected.light];
        sample.castShadow = light.castShadow;
        // Directional lights are defined at the top of the atmosphere (as the sky is)
        if (light.type == HLSL::LightType::Directional && viewContext.atmosphere.transmittanceLUT != HLSL::invalidUINT)
            radiance *= SampleTransmittance(viewContext.atmosphere, AtmospherePosition(viewContext.atmosphere, position), selected.direction);
    }

    sample.direction = selected.direction;
    sample.distance = selected.distance;
    sample.radiance = radiance * (weightSum / candidateCount) / selected.targetPdf;
    return true;
}

// The listed emissive triangle a ray hit, or invalidUINT: not an emitter, not listed, or not a ray hit
uint EmissiveTriangleIndex(uint instanceID, uint primitiveIndex)
{
    uint instanceIndex = instanceID & ~HLSL::RTInstanceLowLodBit;
    if (instanceIndex >= commonResourcesIndices.instanceCount)
        return HLSL::invalidUINT;
    RWStructuredBuffer<HLSL::EmissiveInstance> emissiveInstances = ResourceDescriptorHeap[rtParameters.emissiveInstancesIndex];
    RWStructuredBuffer<uint> emissiveCounter = ResourceDescriptorHeap[rtParameters.emissiveCounterIndex];
    HLSL::EmissiveInstance emissive = emissiveInstances[instanceIndex];
    uint triangleIndex = emissive.triangleOffset + primitiveIndex;
    if (emissive.triangleCount == 0 || triangleIndex >= emissiveCounter[0])
        return HLSL::invalidUINT;
    return triangleIndex;
}

// MIS weight of the emission a BSDF ray finds on the surface it hit: NEE samples the listed triangles too.
// bsdfPdf: the mixture pdf the ray's direction was sampled with, FLT_MAX for a direction only BSDF rays take.
float BsdfHitEmissionWeight(uint instanceID, uint primitiveIndex, float3 direction, float distance, float bsdfPdf)
{
    uint triangleIndex = EmissiveTriangleIndex(instanceID, primitiveIndex);
    if (!rtParameters.enableLighting || triangleIndex == HLSL::invalidUINT)
        return 1.0f;
    return PowerHeuristic(bsdfPdf, EmissiveTriangleLightPdf(triangleIndex, direction, distance, GetLightPools()));
}

// MIS weight of a NEE sample against the BSDF rays that could have found the same light
float LightSampleWeight(LightSample light, float bsdfPdf)
{
    return light.lightPdf > 0.0f ? PowerHeuristic(light.lightPdf, bsdfPdf) : 1.0f;
}


// -------------------------------------------------------------------------
//    Alpha test
// -------------------------------------------------------------------------
// Only TLAS instances of alpha-tested materials (alphaCutoff != 0) run any-hit shaders, every other
// one is FORCE_OPAQUE (culling.hlsl). Coverage below 0.5 lets the ray through.

// any-hit of the radiance rays: keep looking for the closest hit
void AlphaTestAnyHit(Attributes attrib)
{
    if (GetRTOpacity(InstanceID(), PrimitiveIndex(), attrib.uv) < 0.5f)
        IgnoreHit();
}

// any-hit of the shadow rays (closest hit skipped): any covered hit occludes
void AlphaTestAnyHitShadow(Attributes attrib)
{
    if (GetRTOpacity(InstanceID(), PrimitiveIndex(), attrib.uv) < 0.5f)
        IgnoreHit();
    else
        AcceptHitAndEndSearch();
}


// -------------------------------------------------------------------------
//    Hit groups, shared by every ray tracing library that includes this file
// -------------------------------------------------------------------------
[shader("miss")]
void Miss(inout RayPayload payload : SV_RayPayload)
{
    payload.hitDistance = -1.0f;
}

[shader("closesthit")]
void ClosestHit(inout RayPayload payload : SV_RayPayload, in Attributes attrib : SV_IntersectionAttributes)
{
    payload.instanceID = InstanceID();
    payload.primitiveIndex = PrimitiveIndex();
    payload.geometryIndex = GeometryIndex();
    payload.barycentrics = attrib.uv;

    uint packedDistance = asuint(RayTCurrent()) & (~0x1u);
    packedDistance |= HitKind() == HIT_KIND_TRIANGLE_FRONT_FACE ? 0x1 : 0x0;
    payload.hitDistance = asfloat(packedDistance);
}

[shader("anyhit")]
void AnyHit(inout RayPayload payload : SV_RayPayload, in Attributes attrib : SV_IntersectionAttributes)
{
    AlphaTestAnyHit(attrib);
}


// Load-bearing: shadow rays trace with RAY_FLAG_SKIP_CLOSEST_HIT_SHADER, so reaching
// the miss shader is the only signal that the ray was not occluded
[shader("miss")]
void MissShadow(inout ShadowRayPayload payload : SV_RayPayload)
{
    payload.missed = 1;
}

[shader("closesthit")]
void ClosestHitShadow(inout ShadowRayPayload payload : SV_RayPayload, in Attributes attrib : SV_IntersectionAttributes)
{
    payload.visibility = float3(0.0f, 0.0f, 0.0f);
}

[shader("anyhit")]
void AnyHitShadow(inout ShadowRayPayload payload : SV_RayPayload, in Attributes attrib : SV_IntersectionAttributes)
{
    AlphaTestAnyHitShadow(attrib);
}
