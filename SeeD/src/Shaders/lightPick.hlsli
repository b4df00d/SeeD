#pragma once

// Picking a light of the list lightList.hlsl builds. Needs rtParameters.

// The share of the picks that come from the tile's own lights, the rest from the whole list, so that a
// light the tile has not seen yet still gets its chance.
#define LIGHT_TILE_SHARE 0.85f

// [0, triangleCount) are emissive triangles, the rest the scene's lights
struct LightList
{
    uint triangleCount;
    uint count;
    float totalWeight;
    uint tile; // invalidUINT: pick from the whole list only
};

LightList GetLightList(uint tile)
{
    RWStructuredBuffer<uint> emissiveCounter = ResourceDescriptorHeap[rtParameters.emissiveCounterIndex];
    RWStructuredBuffer<float> cdf = ResourceDescriptorHeap[rtParameters.lightCdfIndex];
    LightList list;
    list.triangleCount = emissiveCounter[0];
    list.count = list.triangleCount + commonResourcesIndices.lightCount;
    list.totalWeight = list.count > 0 ? cdf[list.count - 1] : 0.0f;
    list.tile = tile;
    return list;
}

// The tiles move every frame, so that their borders never settle in the image
uint2 LightTileOffset()
{
    uint hash = JenkinsHash(viewContext.frameNumber);
    return uint2(hash, hash >> 16) % HLSL::LightTileSize;
}

uint LightTileCountX()
{
    return HLSL::LightTileCount(uint(viewContext.renderResolution.x));
}

uint LightTile(uint2 pixel)
{
    uint2 tile = (pixel + LightTileOffset()) / HLSL::LightTileSize;
    return tile.y * LightTileCountX() + tile.x;
}

// The first entry of [lo, hi] whose cdf exceeds target, hi if none does
uint SearchCdf(RWStructuredBuffer<float> cdf, float target, uint lo, uint hi)
{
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

// How many of the tile's entries are this light. They are sorted: light << 8 | how many times it is there
uint CountInTile(uint lightIndex, uint tile)
{
    RWStructuredBuffer<uint> tiles = ResourceDescriptorHeap[rtParameters.lightTilesIndex];
    uint lo = tile * HLSL::LightTileEntries;
    uint hi = lo + HLSL::LightTileEntries - 1;
    while (lo < hi)
    {
        uint mid = (lo + hi) / 2;
        if ((tiles[mid] >> 8) < lightIndex)
            lo = mid + 1;
        else
            hi = mid;
    }
    return (tiles[lo] >> 8) == lightIndex ? tiles[lo] & 0xFF : 0;
}

// The probability that PickLight returns this light
float LightPickProbability(uint lightIndex, LightList list)
{
    RWStructuredBuffer<float> weights = ResourceDescriptorHeap[rtParameters.lightWeightsIndex];
    float probability = weights[lightIndex] / list.totalWeight;
    if (list.tile == HLSL::invalidUINT)
        return probability;
    return lerp(probability, CountInTile(lightIndex, list.tile) / float(HLSL::LightTileEntries), LIGHT_TILE_SHARE);
}

uint PickLight(inout uint rngState, LightList list)
{
    if (list.tile != HLSL::invalidUINT && RNG(rngState) < LIGHT_TILE_SHARE)
    {
        RWStructuredBuffer<uint> tiles = ResourceDescriptorHeap[rtParameters.lightTilesIndex];
        return tiles[list.tile * HLSL::LightTileEntries + uint(RNG(rngState) * HLSL::LightTileEntries)] >> 8;
    }

    // In proportion to the weights: the first light whose running weight exceeds u x the total, searched
    // between the guide entries of u's bucket and the next one (lightList.hlsl)
    RWStructuredBuffer<float> cdf = ResourceDescriptorHeap[rtParameters.lightCdfIndex];
    RWStructuredBuffer<uint> guide = ResourceDescriptorHeap[rtParameters.lightGuideIndex];
    float u = RNG(rngState);
    uint last = list.count - 1;
    uint bucket = min(uint(u * list.count), last);
    return SearchCdf(cdf, u * list.totalWeight, guide[bucket], bucket < last ? guide[bucket + 1] : last);
}
